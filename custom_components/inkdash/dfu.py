"""Firmware-Update über Bluetooth (Legacy-DFU des Adafruit-Bootloaders).

Ablauf und Hintergrund: docs/ble.md, Abschnitt «Firmware-Update». Läuft über
die Bluetooth-Proxys wie jede andere Verbindung von Home Assistant.
"""

from __future__ import annotations

import asyncio
from collections.abc import Callable
from dataclasses import dataclass
import io
import json
import logging
import time
import zipfile

from bleak import BleakClient
from bleak.backends.device import BLEDevice
from bleak_retry_connector import BleakClientWithServiceCache, establish_connection

from homeassistant.components import bluetooth
from homeassistant.core import HomeAssistant

from .const import UUID_CTRL

_LOGGER = logging.getLogger(__name__)

UUID_DFU_SERVICE = "00001530-1212-efde-1523-785feabcd123"
UUID_DFU_CONTROL = "00001531-1212-efde-1523-785feabcd123"
UUID_DFU_PACKET = "00001532-1212-efde-1523-785feabcd123"

OP_START = 0x01
OP_INIT = 0x02
OP_RECEIVE = 0x03
OP_VALIDATE = 0x04
OP_ACTIVATE = 0x05
OP_PRN = 0x08
OP_RESPONSE = 0x10
OP_PRN_NOTIFY = 0x11
IMAGE_APPLICATION = 0x04

CHUNK = 20      # Legacy-DFU: höchstens 20 Byte je Paket
PRN = 8         # Quittung nach so vielen Paketen
CMD_BOOTLOADER = 0x10

RESULT_TEXT = {
    1: "ok",
    2: "ungültiger Zustand",
    3: "nicht unterstützt",
    4: "Daten zu gross",
    5: "CRC falsch",
    6: "Vorgang fehlgeschlagen",
}


class DfuError(Exception):
    """Das Update ist fehlgeschlagen."""


@dataclass
class Package:
    """Inhalt der firmware.zip aus dem Build (adafruit-nrfutil)."""

    firmware: bytes
    init: bytes


def read_package(data: bytes) -> Package:
    """firmware.zip lesen: manifest.json nennt .bin und .dat der Anwendung."""
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            manifest = json.loads(z.read("manifest.json"))
            app = manifest["manifest"]["application"]
            return Package(firmware=z.read(app["bin_file"]), init=z.read(app["dat_file"]))
    except (zipfile.BadZipFile, KeyError, ValueError) as err:
        raise DfuError(f"Kein gültiges DFU-Paket: {err}") from err


def _bootloader_addresses(address: str) -> set[str]:
    """Der Bootloader wirbt unter der eigenen oder der um eins höheren Adresse."""
    value = int(address.replace(":", ""), 16)
    plus = (value + 1) & 0xFFFFFFFFFFFF
    fmt = lambda v: ":".join(f"{v:012X}"[i : i + 2] for i in range(0, 12, 2))  # noqa: E731
    return {fmt(value), fmt(plus)}


async def _enter_bootloader(device: BLEDevice) -> None:
    client = await establish_connection(
        BleakClientWithServiceCache, device, device.name or device.address, max_attempts=3
    )
    try:
        await client.write_gatt_char(UUID_CTRL, bytes([CMD_BOOTLOADER]), response=True)
    finally:
        await client.disconnect()


def _is_bootloader(info: bluetooth.BluetoothServiceInfoBleak, candidates: set[str]) -> bool:
    if info.address.upper() not in candidates or not info.connectable:
        return False
    name = info.name or ""
    _LOGGER.debug("%s: %r, Dienste %s", info.address, name, info.service_uuids)
    return name.startswith("AdaDFU") or UUID_DFU_SERVICE in info.service_uuids


def _visible_bootloader(hass: HomeAssistant, address: str) -> BLEDevice | None:
    """Bootloader schon da, etwa nach einem abgebrochenen Versuch?"""
    candidates = _bootloader_addresses(address)
    for info in bluetooth.async_discovered_service_info(hass, connectable=True):
        if _is_bootloader(info, candidates) and info.time > time.monotonic() - 10:
            return info.device
    return None


async def _find_bootloader(hass: HomeAssistant, address: str, timeout: float) -> BLEDevice:
    candidates = _bootloader_addresses(address)

    def is_bootloader(info: bluetooth.BluetoothServiceInfoBleak) -> bool:
        return _is_bootloader(info, candidates)

    if (found := _visible_bootloader(hass, address)) is not None:
        return found
    try:
        info = await bluetooth.async_process_advertisements(
            hass, is_bootloader, {"connectable": True}, bluetooth.BluetoothScanningMode.PASSIVE, timeout
        )
    except TimeoutError as err:
        raise DfuError("Bootloader meldet sich nicht") from err
    return info.device


async def async_dfu(
    hass: HomeAssistant,
    address: str,
    package: Package,
    progress: Callable[[int], None] | None = None,
) -> None:
    """Gerät in den Bootloader schicken und die Firmware übertragen."""
    if (boot := _visible_bootloader(hass, address)) is None:
        device = bluetooth.async_ble_device_from_address(hass, address, connectable=True)
        if device is None:
            raise DfuError("Gerät nicht in Reichweite")
        _LOGGER.info("%s: in den Bootloader", address)
        await _enter_bootloader(device)
        boot = await _find_bootloader(hass, address, timeout=30)
    _LOGGER.info("%s: Bootloader unter %s (%s)", address, boot.address, boot.name)

    last_err: Exception | None = None
    for attempt in range(1, 4):
        try:
            await _transfer(boot, package, progress)
            return
        except Exception as err:  # noqa: BLE001 – Bleak-Fehler sind nicht einheitlich
            last_err = err
            _LOGGER.warning("%s: Versuch %d fehlgeschlagen: %s", address, attempt, err)
            await asyncio.sleep(3)
            fresh = bluetooth.async_ble_device_from_address(hass, boot.address, connectable=True)
            if fresh is not None:
                boot = fresh
    raise DfuError(f"Update nach 3 Versuchen fehlgeschlagen: {last_err}")


async def _transfer(device: BLEDevice, package: Package, progress: Callable[[int], None] | None) -> None:
    notes: asyncio.Queue[bytes] = asyncio.Queue()

    def on_notify(_sender, data: bytearray) -> None:
        notes.put_nowait(bytes(data))

    async def response(op: int, timeout: float = 15) -> None:
        while True:
            data = await asyncio.wait_for(notes.get(), timeout)
            if len(data) >= 3 and data[0] == OP_RESPONSE and data[1] == op:
                if data[2] != 1:
                    raise DfuError(f"Bootloader auf {op:#04x}: {RESULT_TEXT.get(data[2], data[2])}")
                return

    fw = package.firmware
    # Ohne Dienst-Cache: der Bootloader hat andere Dienste als die Firmware,
    # unter Umständen an derselben Adresse
    client = await establish_connection(
        BleakClient, device, device.name or device.address, max_attempts=3
    )
    try:
        await client.start_notify(UUID_DFU_CONTROL, on_notify)

        # START: löscht die alte Firmware, das dauert einige Sekunden
        await client.write_gatt_char(UUID_DFU_CONTROL, bytes([OP_START, IMAGE_APPLICATION]), response=True)
        sizes = (0).to_bytes(4, "little") * 2 + len(fw).to_bytes(4, "little")
        await client.write_gatt_char(UUID_DFU_PACKET, sizes, response=False)
        await response(OP_START, timeout=60)

        await client.write_gatt_char(UUID_DFU_CONTROL, bytes([OP_INIT, 0x00]), response=True)
        await client.write_gatt_char(UUID_DFU_PACKET, package.init, response=False)
        await client.write_gatt_char(UUID_DFU_CONTROL, bytes([OP_INIT, 0x01]), response=True)
        await response(OP_INIT)

        await client.write_gatt_char(UUID_DFU_CONTROL, bytes([OP_PRN]) + PRN.to_bytes(2, "little"), response=True)
        await client.write_gatt_char(UUID_DFU_CONTROL, bytes([OP_RECEIVE]), response=True)

        sent = 0
        packets = 0
        last_pct = -1
        while sent < len(fw):
            part = fw[sent : sent + CHUNK]
            await client.write_gatt_char(UUID_DFU_PACKET, part, response=False)
            sent += len(part)
            packets += 1
            if packets % PRN == 0 and sent < len(fw):
                while True:
                    data = await asyncio.wait_for(notes.get(), 15)
                    if data and data[0] == OP_PRN_NOTIFY:
                        got = int.from_bytes(data[1:5], "little")
                        if got != sent:
                            raise DfuError(f"Bootloader hat {got} statt {sent} Byte")
                        break
            pct = sent * 100 // len(fw)
            if progress and pct != last_pct:
                last_pct = pct
                progress(pct)
        await response(OP_RECEIVE, timeout=30)

        await client.write_gatt_char(UUID_DFU_CONTROL, bytes([OP_VALIDATE]), response=True)
        await response(OP_VALIDATE, timeout=30)
        try:
            await client.write_gatt_char(UUID_DFU_CONTROL, bytes([OP_ACTIVATE]), response=True)
        except Exception:  # noqa: BLE001 – das Gerät startet neu und trennt dabei
            pass
    finally:
        try:
            await client.disconnect()
        except Exception:  # noqa: BLE001
            pass

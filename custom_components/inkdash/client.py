"""Eine Nachricht über Bluetooth zum Gerät schreiben (docs/ble.md)."""

from __future__ import annotations

import json
import logging
import zlib

from bleak.backends.device import BLEDevice
from bleak_retry_connector import BleakClientWithServiceCache, establish_connection

from .const import CMD_COMMIT, MSG_MAX, RES_TEXT, UUID_CTRL, UUID_DATA, UUID_STATUS

_LOGGER = logging.getLogger(__name__)


class InkdashError(Exception):
    """Das Gerät hat die Nachricht nicht angenommen."""


async def async_write_message(device: BLEDevice, payload: bytes) -> dict:
    """Nachricht in Stücken schreiben, bestätigen, STATUS zurückgeben."""
    if not payload or len(payload) > MSG_MAX:
        raise InkdashError(f"Nachricht hat {len(payload)} Byte, erlaubt sind 1–{MSG_MAX}")

    client = await establish_connection(
        BleakClientWithServiceCache, device, device.name or device.address, max_attempts=3
    )
    try:
        # Offset (2 Byte) und ATT-Kopf (3 Byte) gehen vom MTU ab
        mtu = getattr(client, "mtu_size", 23) or 23
        chunk = max(16, min(mtu, 247) - 5)
        for off in range(0, len(payload), chunk):
            part = off.to_bytes(2, "little") + payload[off : off + chunk]
            await client.write_gatt_char(UUID_DATA, part, response=True)

        crc = zlib.crc32(payload) & 0xFFFFFFFF
        commit = bytes([CMD_COMMIT]) + len(payload).to_bytes(2, "little") + crc.to_bytes(4, "little")
        await client.write_gatt_char(UUID_CTRL, commit, response=True)

        raw = await client.read_gatt_char(UUID_STATUS)
    finally:
        await client.disconnect()

    try:
        status = json.loads(bytes(raw).decode("utf-8"))
    except (UnicodeDecodeError, ValueError) as err:
        raise InkdashError(f"STATUS nicht lesbar: {raw!r}") from err

    res = status.get("res")
    if res != 0:
        raise InkdashError(f"Gerät meldet: {RES_TEXT.get(res, res)}")
    _LOGGER.debug("%s: %d Byte in Stücken zu %d gesendet, %s", device.address, len(payload), chunk, status)
    return status


async def async_read_status(device: BLEDevice) -> dict:
    """Nur STATUS lesen, z.B. die Firmware-Version nach einem Update."""
    client = await establish_connection(
        BleakClientWithServiceCache, device, device.name or device.address, max_attempts=3
    )
    try:
        raw = await client.read_gatt_char(UUID_STATUS)
    finally:
        await client.disconnect()
    try:
        return json.loads(bytes(raw).decode("utf-8"))
    except (UnicodeDecodeError, ValueError) as err:
        raise InkdashError(f"STATUS nicht lesbar: {raw!r}") from err

"""inkdash: ePaper-Dashboard, das Home Assistant über Bluetooth beschreibt.

Der Blueprint baut die Nachricht (docs/datenformat.md) und ruft den Dienst
inkdash.send auf. Die Integration schreibt sie über Bluetooth zum Gerät,
auch über ESPHome-Proxys, aber nur, wenn sich am Inhalt etwas geändert hat
oder das letzte Senden länger als die halbe Zeit von cfg.stale zurückliegt.
"""

from __future__ import annotations

import asyncio
from dataclasses import dataclass, field
import hashlib
import json
import logging
import time
from typing import Any

import voluptuous as vol

from homeassistant.components import bluetooth
from homeassistant.config_entries import ConfigEntry
from homeassistant.const import CONF_ADDRESS, Platform
from homeassistant.core import HomeAssistant, ServiceCall
from homeassistant.exceptions import HomeAssistantError, ServiceValidationError
from homeassistant.helpers import config_validation as cv, device_registry as dr
from homeassistant.helpers.aiohttp_client import async_get_clientsession
from homeassistant.helpers.typing import ConfigType

from .client import InkdashError, async_read_status, async_write_message
from .const import (
    ATTR_DEVICE_ID,
    ATTR_FORCE,
    ATTR_PAYLOAD,
    ATTR_URL,
    DOMAIN,
    HEARTBEAT_DEFAULT_S,
    SERVICE_SEND,
    SERVICE_UPDATE_FIRMWARE,
)
from .dfu import DfuError, async_dfu, read_package

PLATFORMS = [Platform.UPDATE]

_LOGGER = logging.getLogger(__name__)

CONFIG_SCHEMA = cv.config_entry_only_config_schema(DOMAIN)

SEND_SCHEMA = vol.Schema(
    {
        vol.Required(ATTR_DEVICE_ID): cv.string,
        vol.Required(ATTR_PAYLOAD): vol.Any(cv.string, dict),
        vol.Optional(ATTR_FORCE, default=False): cv.boolean,
    }
)

UPDATE_SCHEMA = vol.Schema(
    {
        vol.Required(ATTR_DEVICE_ID): cv.string,
        vol.Required(ATTR_URL): cv.url,
    }
)


@dataclass
class InkdashData:
    """Laufzeitdaten je Gerät."""

    address: str
    lock: asyncio.Lock = field(default_factory=asyncio.Lock)
    last_key: str | None = None
    last_sent: float = 0.0
    last_status: dict = field(default_factory=dict)
    dfu_progress: int | None = None
    listeners: list = field(default_factory=list)

    @property
    def firmware(self) -> str | None:
        return self.last_status.get("fw")

    def changed(self) -> None:
        for cb in list(self.listeners):
            cb()


type InkdashConfigEntry = ConfigEntry[InkdashData]


def _content_key(msg: dict) -> str:
    """Prüfsumme über den Inhalt ohne Zeitstempel: ts und hm ändern sich immer."""
    rest = {k: v for k, v in msg.items() if k not in ("ts", "hm")}
    return hashlib.sha1(json.dumps(rest, sort_keys=True, ensure_ascii=False).encode()).hexdigest()


def _entry_for_device(hass: HomeAssistant, device_id: str) -> InkdashConfigEntry:
    device = dr.async_get(hass).async_get(device_id)
    if device:
        for entry_id in device.config_entries:
            entry = hass.config_entries.async_get_entry(entry_id)
            if entry and entry.domain == DOMAIN and getattr(entry, "runtime_data", None):
                return entry
    raise ServiceValidationError(f"Kein eingerichtetes inkdash-Gerät mit der ID {device_id}")


async def _async_send(hass: HomeAssistant, call: ServiceCall) -> None:
    entry = _entry_for_device(hass, call.data[ATTR_DEVICE_ID])
    data: InkdashData = entry.runtime_data

    raw = call.data[ATTR_PAYLOAD]
    try:
        msg = raw if isinstance(raw, dict) else json.loads(raw)
    except ValueError as err:
        raise ServiceValidationError(f"payload ist kein JSON: {err}") from err
    if not isinstance(msg, dict):
        raise ServiceValidationError("payload muss ein JSON-Objekt sein")

    key = _content_key(msg)
    stale = (msg.get("cfg") or {}).get("stale")
    heartbeat = stale / 2 if isinstance(stale, (int, float)) and stale > 0 else HEARTBEAT_DEFAULT_S
    age = time.monotonic() - data.last_sent
    if not call.data[ATTR_FORCE] and key == data.last_key and age < heartbeat:
        _LOGGER.debug("%s: Inhalt unverändert, nicht gesendet (%.0f s seit dem letzten)", entry.title, age)
        return

    payload = json.dumps(msg, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    async with data.lock:
        device = bluetooth.async_ble_device_from_address(hass, data.address, connectable=True)
        if device is None:
            raise HomeAssistantError(f"{entry.title} ist nicht in Reichweite eines Bluetooth-Adapters oder Proxys")
        try:
            data.last_status = await async_write_message(device, payload)
        except (InkdashError, TimeoutError) as err:
            raise HomeAssistantError(f"{entry.title}: {err}") from err
        except Exception as err:  # Bleak-Fehler sind nicht einheitlich
            raise HomeAssistantError(f"{entry.title}: Senden fehlgeschlagen: {err}") from err
    data.last_key = key
    data.last_sent = time.monotonic()
    data.changed()
    _LOGGER.debug("%s: gesendet, %s", entry.title, data.last_status)


async def async_install_firmware(hass: HomeAssistant, entry: InkdashConfigEntry, url: str) -> None:
    """firmware.zip laden und über Bluetooth aufspielen (docs/ble.md)."""
    data: InkdashData = entry.runtime_data
    session = async_get_clientsession(hass)
    try:
        async with session.get(url, timeout=60) as resp:
            resp.raise_for_status()
            blob = await resp.read()
    except Exception as err:  # noqa: BLE001
        raise HomeAssistantError(f"Firmware nicht geladen: {err}") from err
    try:
        package = read_package(blob)
    except DfuError as err:
        raise HomeAssistantError(str(err)) from err

    def progress(pct: int) -> None:
        data.dfu_progress = pct
        data.changed()

    async with data.lock:
        data.dfu_progress = 0
        data.changed()
        try:
            await async_dfu(hass, data.address, package, progress)
        except DfuError as err:
            raise HomeAssistantError(f"{entry.title}: {err}") from err
        finally:
            data.dfu_progress = None
            data.changed()

        # Neue Firmware abwarten und ihre Version lesen
        for _ in range(12):
            await asyncio.sleep(5)
            device = bluetooth.async_ble_device_from_address(hass, data.address, connectable=True)
            if device is None:
                continue
            try:
                data.last_status = await async_read_status(device)
                break
            except Exception as err:  # noqa: BLE001
                _LOGGER.debug("%s: STATUS nach dem Update noch nicht lesbar: %s", entry.title, err)
        # Das Display braucht die Nachricht neu: es hat nach dem Start nichts
        data.last_key = None
        data.changed()
    _LOGGER.info("%s: Firmware %s läuft", entry.title, data.firmware)


async def _async_update_firmware(hass: HomeAssistant, call: ServiceCall) -> None:
    entry = _entry_for_device(hass, call.data[ATTR_DEVICE_ID])
    await async_install_firmware(hass, entry, call.data[ATTR_URL])


async def async_setup(hass: HomeAssistant, config: ConfigType) -> bool:
    """Dienst inkdash.send anmelden."""

    async def handle_send(call: ServiceCall) -> None:
        await _async_send(hass, call)

    async def handle_update(call: ServiceCall) -> None:
        await _async_update_firmware(hass, call)

    hass.services.async_register(DOMAIN, SERVICE_SEND, handle_send, schema=SEND_SCHEMA)
    hass.services.async_register(DOMAIN, SERVICE_UPDATE_FIRMWARE, handle_update, schema=UPDATE_SCHEMA)
    return True


async def async_setup_entry(hass: HomeAssistant, entry: InkdashConfigEntry) -> bool:
    """Ein Gerät einrichten."""
    address: str = entry.data[CONF_ADDRESS]
    entry.runtime_data = InkdashData(address=address)
    dr.async_get(hass).async_get_or_create(
        config_entry_id=entry.entry_id,
        connections={(dr.CONNECTION_BLUETOOTH, address)},
        identifiers={(DOMAIN, address)},
        name=entry.title,
        manufacturer="inkdash",
        model="inkdash 2",
    )
    await hass.config_entries.async_forward_entry_setups(entry, PLATFORMS)
    return True


async def async_unload_entry(hass: HomeAssistant, entry: InkdashConfigEntry) -> bool:
    """Ein Gerät entfernen."""
    return await hass.config_entries.async_unload_platforms(entry, PLATFORMS)

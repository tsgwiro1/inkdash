"""Firmware-Update des Displays: Version aus STATUS, neue aus den GitHub-Releases."""

from __future__ import annotations

from datetime import timedelta
import logging
from typing import Any

from homeassistant.components.update import UpdateEntity, UpdateEntityFeature
from homeassistant.core import HomeAssistant, callback
from homeassistant.helpers import device_registry as dr
from homeassistant.helpers.aiohttp_client import async_get_clientsession
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.entity_platform import AddEntitiesCallback

from . import InkdashConfigEntry, async_install_firmware
from .const import DOMAIN, RELEASE_ASSET_PREFIX, RELEASES_URL

_LOGGER = logging.getLogger(__name__)

SCAN_INTERVAL = timedelta(hours=6)


async def async_setup_entry(
    hass: HomeAssistant, entry: InkdashConfigEntry, async_add_entities: AddEntitiesCallback
) -> None:
    async_add_entities([InkdashUpdate(entry)], update_before_add=True)


class InkdashUpdate(UpdateEntity):
    """Firmware des Displays."""

    _attr_has_entity_name = True
    _attr_translation_key = "firmware"
    _attr_supported_features = UpdateEntityFeature.INSTALL | UpdateEntityFeature.PROGRESS
    _attr_title = "inkdash 2"

    def __init__(self, entry: InkdashConfigEntry) -> None:
        self._entry = entry
        self._data = entry.runtime_data
        self._attr_unique_id = f"{self._data.address}_firmware"
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, self._data.address)},
            connections={(dr.CONNECTION_BLUETOOTH, self._data.address)},
        )
        self._latest: str | None = None
        self._asset_url: str | None = None
        self._notes_url: str | None = None

    async def async_added_to_hass(self) -> None:
        self._data.listeners.append(self._on_change)
        self.async_on_remove(lambda: self._data.listeners.remove(self._on_change))

    @callback
    def _on_change(self) -> None:
        self.async_write_ha_state()

    @property
    def installed_version(self) -> str | None:
        return self._data.firmware

    @property
    def latest_version(self) -> str | None:
        # Ohne Release gilt die laufende Version als die neueste
        return self._latest or self._data.firmware

    @property
    def release_url(self) -> str | None:
        return self._notes_url

    @property
    def in_progress(self) -> bool:
        return self._data.dfu_progress is not None

    @property
    def update_percentage(self) -> int | None:
        return self._data.dfu_progress

    async def async_update(self) -> None:
        """Neuestes Release auf GitHub mit einer Datei inkdash2-<Version>.zip."""
        try:
            session = async_get_clientsession(self.hass)
            async with session.get(RELEASES_URL, timeout=20) as resp:
                if resp.status == 404:
                    self._latest = None
                    return
                resp.raise_for_status()
                release = await resp.json()
        except Exception as err:  # noqa: BLE001
            _LOGGER.debug("Releases nicht gelesen: %s", err)
            return
        asset = next(
            (a for a in release.get("assets", [])
             if a.get("name", "").startswith(RELEASE_ASSET_PREFIX) and a["name"].endswith(".zip")),
            None,
        )
        if asset is None:
            self._latest = None
            return
        self._latest = release.get("tag_name", "").removeprefix("v") or None
        self._asset_url = asset.get("browser_download_url")
        self._notes_url = release.get("html_url")

    async def async_install(self, version: str | None, backup: bool, **kwargs: Any) -> None:
        if not self._asset_url:
            raise ValueError("Kein Release mit Firmware gefunden")
        await async_install_firmware(self.hass, self._entry, self._asset_url)

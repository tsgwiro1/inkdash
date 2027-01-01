"""Konstanten der Integration inkdash (Protokoll: docs/ble.md)."""

DOMAIN = "inkdash"

UUID_SERVICE = "e3d80001-1252-4dae-9443-0ab78bccdddd"
UUID_DATA = "e3d80002-1252-4dae-9443-0ab78bccdddd"
UUID_CTRL = "e3d80003-1252-4dae-9443-0ab78bccdddd"
UUID_STATUS = "e3d80004-1252-4dae-9443-0ab78bccdddd"

CMD_COMMIT = 0x01
MSG_MAX = 4096

# STATUS.res
RES_TEXT = {
    0: "angenommen",
    1: "Länge falsch",
    2: "CRC falsch",
    3: "nichts empfangen",
    4: "Gerät beschäftigt",
}

# Ohne cfg.stale in der Nachricht: so oft mindestens senden (Sekunden)
HEARTBEAT_DEFAULT_S = 900

SERVICE_SEND = "send"
ATTR_DEVICE_ID = "device_id"
ATTR_PAYLOAD = "payload"
ATTR_FORCE = "force"

SERVICE_UPDATE_FIRMWARE = "update_firmware"
ATTR_URL = "url"

# Firmware-Updates aus den GitHub-Releases: Datei inkdash2-<Version>.zip
RELEASES_URL = "https://api.github.com/repos/tsgwiro1/inkdash/releases/latest"
RELEASE_ASSET_PREFIX = "inkdash2-"

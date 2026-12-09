"""Offline bundle validation and explicit fresh installation. No serial I/O on import."""
from __future__ import annotations
import contextlib
import hashlib
import io
import json
from pathlib import Path
import re

CHANNELS = {"stable"}
BOARD = "ES3C28P · ESP32-S3 · 16 MB Flash / 8 MB PSRAM"


def load_bundle(root: Path, channel: str) -> dict:
    if channel not in CHANNELS:
        raise ValueError("Unbekannte Firmware-Auswahl.")
    root = root.resolve()
    document = json.loads((root / "firmware" / "catalog.json").read_text(encoding="utf-8"))
    if document.get("schema_version") != 1 or document.get("chip") != "esp32s3" or document.get("flash_mb") != 16:
        raise ValueError("Das Paket passt nicht zum ES3C28P.")
    bundle = document["channels"][channel]
    seen = set()
    for item in bundle["files"]:
        relative = item["path"]
        path = (root / relative).resolve()
        base = (root / "firmware" / channel).resolve()
        if (not relative.startswith(f"firmware/{channel}/") or ".." in Path(relative).parts
                or "\\" in relative or not path.is_relative_to(base) or relative in seen):
            raise ValueError("Ungueltiger Firmware-Dateipfad.")
        seen.add(relative)
        content = path.read_bytes()
        if len(content) != item["size"] or hashlib.sha256(content).hexdigest() != item["sha256"]:
            raise ValueError("Firmware-Pruefsumme stimmt nicht. Bitte das komplette Paket erneut herunterladen.")
    image = bundle["factory_image"]
    if image not in seen:
        raise ValueError("Installationsdatei fehlt im geprueften Manifest.")
    data = (root / image).read_bytes()
    if not data or data[0] != 0xE9 or len(data) > 16 * 1024 * 1024:
        raise ValueError("Ungueltiges ESP32-Installationsimage.")
    return bundle


def installation_arguments(root: Path, channel: str, port: str, *, erase_confirmed: bool) -> tuple[list[str], list[str]]:
    bundle = load_bundle(root, channel)
    if not port or "\x00" in port or port.startswith("-"):
        raise ValueError("Bitte zuerst den USB-Anschluss auswaehlen.")
    if not erase_confirmed:
        raise ValueError("Neuinstallation und Loeschen der Einstellungen muessen bestaetigt werden.")
    common = ["--chip", "esp32s3", "--port", port, "--baud", "460800"]
    probe = common + ["--after", "no-reset", "flash-id"]
    write = common + ["--before", "no-reset", "--after", "hard-reset", "write-flash", "--erase-all",
                      "--flash-mode", "keep", "--flash-freq", "keep", "--flash-size", "keep",
                      "0x0", str((root / bundle["factory_image"]).resolve())]
    return probe, write


class _Output(io.TextIOBase):
    def __init__(self, emit):
        self.emit = emit
        self.parts = []

    def write(self, text):
        self.parts.append(text)
        self.emit(text)
        return len(text)

    def flush(self):
        pass


def install(root: Path, channel: str, port: str, *, erase_confirmed: bool, emit, esptool_main=None):
    """Called only after the user confirms. Wrong chip/flash size stops before erasing."""
    probe, write = installation_arguments(root, channel, port, erase_confirmed=erase_confirmed)
    if esptool_main is None:
        import esptool
        esptool_main = esptool.main
    capture = _Output(emit)
    with contextlib.redirect_stdout(capture), contextlib.redirect_stderr(capture):
        esptool_main(probe)
    match = re.search(r"(?:Detected\s+)?Flash size:\s*(\d+)\s*MB", "".join(capture.parts), re.I)
    if not match or int(match.group(1)) != 16:
        raise ValueError("Kein bestaetigter 16-MB-Flash erkannt. Es wurde nichts geloescht oder geschrieben.")
    # Revalidate immediately before the first destructive command as well.
    load_bundle(root, channel)
    with contextlib.redirect_stdout(_Output(emit)), contextlib.redirect_stderr(_Output(emit)):
        esptool_main(write)

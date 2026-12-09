"""Package an ES3C28P build using ESP-IDF's generated flash layout."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
build = root / 'firmware-source/.pio/build/es3c28p'
out = root / 'firmware/stable'
layout = json.loads((build / 'flasher_args.json').read_text())['flash_files']
expected = {0: 'bootloader.bin', 0x8000: 'partitions.bin', 0xf000: 'ota_data_initial.bin', 0x20000: 'firmware.bin'}
if set(map(lambda x: int(x, 0), layout)) != set(expected):
    raise ValueError('Unbekanntes Flash-Layout')
factory = bytearray()
files = []
for address, name in sorted(expected.items()):
    # PlatformIO renames IDF build outputs to these canonical names.
    data = (build / name).read_bytes()
    if address < len(factory) or not data:
        raise ValueError('Ungültiges Flashsegment')
    factory.extend(b'\xff' * (address - len(factory)))
    factory.extend(data)
    (out / name).write_bytes(data)
(out / 'factory.bin').write_bytes(factory)
for name in [*expected.values(), 'factory.bin']:
    path = out / name
    files.append(dict(path=path.relative_to(root).as_posix(), size=path.stat().st_size,
                      sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
catalog = dict(schema_version=1, chip='esp32s3', flash_mb=16, board='ES3C28P N16R8',
               channels={'stable': dict(version='1.0.0', board_tested=False,
                                        factory_image='firmware/stable/factory.bin', files=files)})
(root / 'firmware/catalog.json').write_text(json.dumps(catalog, indent=2) + '\n')

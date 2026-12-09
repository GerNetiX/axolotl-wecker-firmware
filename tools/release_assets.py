from pathlib import Path
import hashlib
import json
import zipfile
root = Path(__file__).resolve().parents[1]
out = root/'artifacts'
out.mkdir(exist_ok=True)
catalog = json.loads((root/'firmware/catalog.json').read_text(encoding='utf-8'))
for channel, bundle in catalog['channels'].items():
    name = f"Axolotl-Wecker-Firmware-{bundle['version']}.zip"
    with zipfile.ZipFile(out/name, 'w', zipfile.ZIP_DEFLATED) as z:
        for file in sorted((root/'firmware'/channel).glob('*')):
            z.write(file, file.name)
        z.write(root/'firmware/catalog.json', 'catalog.json')
        z.write(root/'README.md', 'LIESMICH.md')
        z.write(root/'THIRD_PARTY_NOTICES.md', 'THIRD_PARTY_NOTICES.md')
        for file in (root/'licenses').rglob('*'):
            if file.is_file():
                z.write(file, file.relative_to(root))
checks = [f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}' for p in sorted(out.glob('*.zip'))]
(out/'SHA256SUMS.txt').write_text('\n'.join(checks)+'\n')
print('\n'.join(checks))

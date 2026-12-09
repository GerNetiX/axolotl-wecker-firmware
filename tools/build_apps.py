from pathlib import Path
import hashlib
import json
import platform
import shutil
import subprocess
import sys
import zipfile
root = Path(__file__).resolve().parents[1]
name = 'Axolotl-Wecker-Flasher'
subprocess.run([sys.executable,str(root/'tools/collect_licenses.py')],check=True)
args = [sys.executable, '-m', 'PyInstaller', '--noconfirm', '--clean', '--windowed', '--onedir',
        '--name', name, '--distpath', str(root/'dist'), '--workpath', str(root/'build/pyinstaller'),
        '--specpath', str(root/'build/spec'), '--paths', str(root),
        '--hidden-import', 'flasher.core', '--collect-all', 'esptool', '--collect-all', 'esp_pylib', '--copy-metadata', 'esptool',
        '--add-data', f'{root / "firmware"}:firmware', '--add-data', f'{root / "licenses"}:licenses',
        str(root/'flasher/app.py')]
subprocess.run(args, cwd=root, check=True)
mac = sys.platform == 'darwin'
binary = root/'dist'/f'{name}.app/Contents/MacOS/{name}' if mac else root/'dist'/name/f'{name}.exe'
report = root/'build/native-self-test.json'
subprocess.run([str(binary), '--self-test', '--report', str(report)], check=True)
assert json.loads(report.read_text())['serial_opened'] is False
arch = 'arm64' if platform.machine().lower() in ('arm64', 'aarch64') else 'x64'
output = root/'dist'/f'{name}-{"macOS" if mac else "Windows"}-{arch}.zip'
if output.exists():
    output.unlink()
if mac:
    subprocess.run(['ditto', '-c', '-k', '--sequesterRsrc', '--keepParent', str(root/'dist'/f'{name}.app'), str(output)], check=True)
else:
    with zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED) as archive:
        for file in (root/'dist'/name).rglob('*'):
            if file.is_file():
                archive.write(file, file.relative_to(root/'dist'))
with zipfile.ZipFile(output, 'a', zipfile.ZIP_DEFLATED) as archive:
    archive.write(root/'README.md', 'LIESMICH.md')
    archive.write(root/'THIRD_PARTY_NOTICES.md', 'THIRD_PARTY_NOTICES.md')
print('Packaged native self-test passed:', output)
print('SHA256:', hashlib.sha256(output.read_bytes()).hexdigest())

#!/bin/sh
# Builds the DLL and packs an OpenKH Mod Manager archive: dist/KH1-Debug.zip
set -e
cd "$(dirname "$0")"
./build.sh
rm -rf dist && mkdir -p dist
python3 - <<'PY'
import zipfile
with zipfile.ZipFile('dist/KH1-Debug.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    for f in ('mod.yml', 'README.md', 'build.sh', 'src/kh1debug.c'):
        z.write(f, f)
    z.write('build/kh1debug.dll', 'dll/kh1debug.dll')
PY
echo packed dist/KH1-Debug.zip

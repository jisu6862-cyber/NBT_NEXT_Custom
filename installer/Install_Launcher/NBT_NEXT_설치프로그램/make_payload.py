"""Writes payload/manifest.json, the list the installer checks every file against: python make_payload.py VERSION
SPDX-License-Identifier: GPL-3.0-only"""
import hashlib
import json
import sys
from pathlib import Path

BASE = Path(__file__).resolve().parent / 'payload'


def mode(path):
    top, name = path.split('/')[0], path.split('/')[-1]
    if top == 'slot':
        return '755' if name.endswith('.so') else '644' if name.endswith(('.xml', '.zip', '.font')) or name == 'version' else \
            '600' if name.endswith('.pem') else '700'
    return '755' if name.endswith('.so') or name.startswith(('nbt_', 'hud264')) else '644'


(BASE / 'slot/version').write_bytes(sys.argv[1].encode('ascii') + b'\n')
files = []
for p in sorted(BASE.rglob('*')):
    name = p.relative_to(BASE).as_posix()
    if p.is_file() and name != 'manifest.json':
        data = p.read_bytes()
        files.append({'path': name, 'mode': mode(name), 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()})
(BASE / 'manifest.json').write_text(json.dumps({'version': sys.argv[1], 'files': files}, indent=1) + '\n', encoding='utf-8')
print(len(files), 'files')

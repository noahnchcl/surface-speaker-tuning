#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Copy the SurfaceAPO_*.json files out of a Surface driver package. Needs 7z. Nothing else is unpacked or run.

usage: unpack_msi.py PACKAGE.msi OUTPUT_DIR"""
import os, re, struct, subprocess, sys, tempfile

def seven(*args): subprocess.run(['7z', *args], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

def file_names(d):
    """MSI File table: internal id -> real file name"""
    pool, data = open(f'{d}/!_StringPool', 'rb').read(), open(f'{d}/!_StringData', 'rb').read()
    size, strings, pos, i = 3 if struct.unpack_from('<I', pool)[0] >> 31 else 2, [''], 0, 4
    while i + 4 <= len(pool):
        n, refs = struct.unpack_from('<HH', pool, i); i += 4
        if n == 0 and refs and i + 4 <= len(pool): n = struct.unpack_from('<I', pool, i)[0]; i += 4; n = (refs << 16) + (n & 0xffff) if n < 65536 else n
        strings.append(data[pos:pos + n].decode('cp1252', 'replace')); pos += n
    t = open(f'{d}/!File', 'rb').read()
    for row in (5 * size + 4 + 2 + 2, 5 * size + 4 + 2 + 4):   # columns are stored one after another
        if len(t) % row: continue
        n = len(t) // row; col = lambda k: [int.from_bytes(t[(k * n + j) * size:(k * n + j + 1) * size], 'little') for j in range(n)]
        try: ids, names = [strings[x] for x in col(0)], [strings[x].split('|')[-1] for x in col(2)]
        except IndexError: continue
        if len(set(ids)) == n and all(ids): return dict(zip(ids, names))
    sys.exit('error: could not read the file table of this package')

def main(msi, out):
    os.makedirs(out, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(out))) as d:
        seven('x', '-y', f'-o{d}', msi, '!File', '!_StringPool', '!_StringData')
        want = {k: v for k, v in file_names(d).items() if re.fullmatch(r'SurfaceAPO_[0-9A-Fa-f]{4}\.json', v)}
        if not want: sys.exit('error: this package contains no SurfaceAPO tuning, so this model is not supported')
        seven('x', '-y', f'-o{d}', msi, '*.cab')
        for cab in sorted(f for f in os.listdir(d) if f.lower().endswith('.cab')): seven('e', '-y', f'-o{d}/f', f'{d}/{cab}', *want)
        for k, v in want.items():
            if os.path.isfile(f'{d}/f/{k}'): os.replace(f'{d}/f/{k}', f'{out}/{v}'); print('found', v)

if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    try: main(*sys.argv[1:])
    except subprocess.CalledProcessError as e: sys.exit('error: 7z failed: ' + e.stderr.decode(errors='replace').strip()[-300:])

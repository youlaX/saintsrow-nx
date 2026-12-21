#!/usr/bin/env python3
"""saintsrow-nx: the records of the shader containers in Saints Row's own files, for the web installer's release
(renut_nx_ultimate_installer's tools/make_release.py --records). Saints Row keeps no shader in default.xex: they are
stored uncompressed in packfiles/shaders.vpp_xbox2 (and possibly others), so each record is a whole file ("raw") with
the offset, length and SHA-256 of every container of the port's shader dump found in it.

  python tools/saintsrow_shader_files.py <game folder> <out/records.json> [--dump out/renut_shader_dump] [file ...]

With no file named, packfiles/shaders.vpp_xbox2 first, then every other .vpp_xbox2 for what is still missing.
"""
import argparse, hashlib, json, os, re, struct, sys

import xxhash


def headers(data):
    # A container starts with 0x102A11xx-style magic; this game's (XDK of 2006) is 0x102A0E00 (pixel) / 0x102A0E01
    # (vertex), 4-byte aligned, followed by the virtual and physical sizes.
    for m in re.finditer(rb'\x10\x2a[\x0e-\x11][\x00\x01]', data):
        o = m.start()
        if o & 3 or o + 12 > len(data):
            continue
        virt, phys = struct.unpack_from('>II', data, o + 4)
        if 0 < virt < 0x100000 and phys < 0x100000 and o + virt + phys <= len(data):
            yield o, virt + phys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('game'); ap.add_argument('out')
    ap.add_argument('--dump', default=os.path.join(os.path.dirname(__file__), '..', 'out', 'renut_shader_dump'))
    ap.add_argument('files', nargs='*')
    a = ap.parse_args()
    wanted = {}
    for n in os.listdir(a.dump):
        if re.fullmatch(r'(vs|ps)_[0-9a-f]{16}\.bin', n):
            wanted[n[:-4]] = open(os.path.join(a.dump, n), 'rb').read()
    files = a.files or ['packfiles/shaders.vpp_xbox2'] + sorted(
        'packfiles/' + f for f in os.listdir(os.path.join(a.game, 'packfiles'))
        if f.endswith('.vpp_xbox2') and f != 'shaders.vpp_xbox2')
    found, records = set(), []
    for rel in files:
        if len(found) == len(wanted):
            break
        data = open(os.path.join(a.game, rel), 'rb').read()
        conts = []
        for o, n in headers(data):
            blob = data[o:o + n]
            kind = 'vs' if blob[3] & 1 else 'ps'
            name = f'{kind}_{xxhash.xxh3_64_hexdigest(blob)}'
            if name in found or wanted.get(name) != blob:
                continue
            found.add(name)
            conts.append({'at': o, 'length': n, 'sha256': hashlib.sha256(blob).hexdigest()})
        if conts:
            records.append({'file': rel, 'offset': 0, 'stored': len(data), 'size': len(data), 'codec': 'raw',
                            'containers': conts})
            print(f'{rel}: {len(conts)} containers', flush=True)
    missing = sorted(set(wanted) - found)
    json.dump({'records': records, 'nro_shaders': {'made at run time (in no game file)': missing} if missing else {}},
              open(a.out, 'w'), indent=1)
    print(f'{len(found)} of {len(wanted)} shaders in {len(records)} files; {len(missing)} in none')


if __name__ == '__main__':
    main()

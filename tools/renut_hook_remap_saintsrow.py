#!/usr/bin/env python3
"""saintsrow-nx (2026-12-20): moves Renut's hook table (app/src/renut_engine/gpu/d3d/hooks/*.cpp, written at Beautiful
Katamari's addresses, XDK 2.0.5632) to Saints Row's functions (XDK 2.0.3215). No signature table matches an XDK this
old (tools/xdk_sigmatch.py find: 0 of 323), so the places come from Saints Row's own data and from named maps:

  1. tools/renut_hook_map_saintsrow.txt, by hand: `<Katamari sub> <Saints Row address or -> <evidence>` (wins);
  2. the render state table of Saints Row's D3D_InitializeApiState ({getter, setter, default} records, index 0 at
     0x827AB9B8; tools/renut_state_tables.py's record form). Render states 10..--state-max (95): defaults and device
     fields checked state by state (docs/saintsrow-notes.md). Renut's 96..100 (HiZ enable / write, LastPixel, LineWidth,
     Buffer2Frames) are not in this XDK. Its sampler states 0..19 are slots 96..115 of the same table (each getter
     indexes the per-sampler fetch constant, r4 * 24 + 1024). A getter or setter shared by several states (the table's unused
     slots, 0x825CDAA0 / 0x826BA8E0) is not hooked;
  3. the D3D names of SaintsRow-XEXRecomp's config/game.toml (github.com/TGP482/SaintsRow-XEXRecomp, MIT, 4f6af9f;
     the same default.xex, SHA-1 C2646093FF3926141FCF4FD630E876873D1CAECE), given with --names.

Only hooks bound in Katamari are placed; a hook Katamari left unhooked stays so (its reason was about the function, not
the address). Every hook not placed becomes BANJO_RENUT_UNHOOKED_* (compiled, registered nowhere), so no Katamari
address can bind here. Two hooks may not take one address: the second is left unhooked and reported. Idempotent: the
Katamari address of each line is kept in its `saintsrow-nx: Katamari sub_X` note and read back from it.

  python tools/renut_hook_remap_saintsrow.py [--names <SaintsRow-XEXRecomp>/config/game.toml] [--dry-run]
"""
import argparse
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOKS = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu', 'd3d', 'hooks')
IMAGE = os.path.join(ROOT, 'out', 'renut_image.bin')
HAND = os.path.join(ROOT, 'tools', 'renut_hook_map_saintsrow.txt')
BASE = 0x82000000
RENDER_TABLE = 0x827AB9B8  # index 0; 116 records
RENDER_COUNT = 116
SHARED_STUBS = {0x825CDAA0, 0x826BA8E0}
SAMPLER_FIRST = 96  # this XDK keeps the 20 sampler states in the same table, slots 96..115 (per-sampler fields)

LINE = re.compile(r'^(\s*)BANJO_RENUT_(UNHOOKED_)?(HOOK|HOOK_SHARED|HOOK_RAW|HOOK_RAW_SHARED)\((sub_[0-9A-F]{8})([,)])(.*)$')
NOTE = re.compile(r'saintsrow-nx: Katamari (sub_[0-9A-F]{8})')
STATE = re.compile(r'(Get|Set)(Render|Sampler)StateHook<(\d+)>')
COMMENT_NAME = re.compile(r'//\s*((?:D3D|Direct3D_|XG)\w*)')
NAME = re.compile(r'\b((?:D3D|Direct3D_|XG)\w*?)(?:_hook)?\b')


def render_table():
    img = open(IMAGE, 'rb').read()
    rows = [struct.unpack_from('>III', img, RENDER_TABLE - BASE + 12 * i) for i in range(RENDER_COUNT)]
    uses = {}
    for g, s, _ in rows:
        uses[g] = uses.get(g, 0) + 1
        uses[s] = uses.get(s, 0) + 1
    return rows, uses


def names_map(path):
    out = {}
    if path:
        for m in re.finditer(r'^([A-Za-z_]\w*)\s*=\s*0x([0-9A-Fa-f]{8})', open(path, encoding='utf-8').read(), re.M):
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


def hand_map():
    out = {}
    if os.path.exists(HAND):
        for line in open(HAND, encoding='utf-8'):
            if line.strip() and not line.startswith('#'):
                k, a, why = line.split(None, 2)
                out[k] = (None if a == '-' else int(a, 16), why.strip())
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--names', default=None)
    ap.add_argument('--state-max', type=int, default=95)
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    rows, uses = render_table()
    names = names_map(a.names)
    hand = hand_map()
    taken = {}
    stats = {'hand': 0, 'state': 0, 'name': 0, 'unplaced': 0, 'was unhooked': 0, 'clash': 0}
    for fn in sorted(os.listdir(HOOKS)):
        if not fn.endswith('.cpp'):
            continue
        path = os.path.join(HOOKS, fn)
        src = open(path, encoding='utf-8').read().split('\n')
        out = []
        for line in src:
            m = LINE.match(line)
            if not m:
                out.append(line)
                continue
            ind, unhooked, form, sub, sep, rest = m.groups()
            n = NOTE.search(rest)
            kat = n.group(1) if n else sub
            rest = rest.split('  // saintsrow-nx: ')[0].rstrip()
            was_unhooked = bool(unhooked) and 'saintsrow-nx' not in line
            if was_unhooked:
                stats['was unhooked'] += 1
                out.append(line)
                continue
            place, why = None, None
            if kat in hand:
                place, why = hand[kat]
                why = 'hand map: ' + why
                stats['hand'] += place is not None
            else:
                st = STATE.search(rest)
                nm = COMMENT_NAME.search(rest) or NAME.search(rest)  # the comment's D3D name, else the handler's
                i = int(st.group(3)) if st else -1
                if st and st.group(2) == 'Sampler' and 0 <= i < 20:
                    slot, what = SAMPLER_FIRST + i, f'sampler state {i}'
                elif st and st.group(2) == 'Render' and 10 <= i <= a.state_max:
                    slot, what = i, f'render state {i}'
                else:
                    slot = None
                if slot is not None:
                    g, s, d = rows[slot]
                    cand = g if st.group(1) == 'Get' else s
                    if cand not in SHARED_STUBS and uses.get(cand) == 1:
                        place, why = cand, (f'{what} {st.group(1).lower()}ter (table 0x{RENDER_TABLE:08X} slot {slot}, '
                                            f'default 0x{d:08X})')
                        stats['state'] += 1
                elif nm and nm.group(1) in names and names[nm.group(1)]:
                    place, why = names[nm.group(1)], f'{nm.group(1)} in SaintsRow-XEXRecomp config/game.toml'
                    stats['name'] += 1
            if place is not None and place in taken:
                print(f'clash: {kat} and {taken[place]} both at sub_{place:08X}; {kat} left unhooked', file=sys.stderr)
                stats['clash'] += 1
                place = None
            if place is not None:
                taken[place] = kat
                out.append(f'{ind}BANJO_RENUT_{form}(sub_{place:08X}{sep}{rest}  // saintsrow-nx: Katamari {kat}; {why}')
            else:
                stats['unplaced'] += 1
                out.append(f'{ind}BANJO_RENUT_UNHOOKED_{form}({kat}{sep}{rest}  // saintsrow-nx: Katamari {kat}; not placed')
        if not a.dry_run:
            open(path, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    print(' '.join(f'{k} {v};' for k, v in stats.items()), f'placed {len(taken)}')


if __name__ == '__main__':
    main()

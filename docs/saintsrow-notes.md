# saintsrow-nx notes

Saints Row (Volition / THQ, 2006), Xbox 360, ported to the Nintendo Switch by static recompilation (ReXGlue) with
Renut's deko3d renderer, starting from [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)
(commit 4618885, 2026-12-19). No game data and no code generated from the game are in this repository.

## The game

| | |
|---|---|
| Release | Saints Row (World) (En,Fr,De,Es,It), Xbox 360 disc |
| Title ID | 545107D1 |
| Media ID | 24367742 |
| Version | 0.0.0.1 (base disc; no title update used) |
| Image | base 0x82000000, size 34,996,224, entry 0x827178B0 |
| XEX | 9,293,824 bytes, AES-encrypted, basic compression, 256 KB default stack |
| Disc | 375 files, 7.29 GB: `default.xex`, `packfiles/`, `videos/`, `data/audio/` |
| XDK | not yet read (docs/xdk-versions.md lists none of this age; it predates Hexic HD's 2.0.1884 by little) |

## Goals (the user, 2026-12-20)

- Run on the Switch at full graphics. First a steady 30 fps, then an unlocked mode optimised toward 60 (the Xbox 360
  release itself ran near 30 with drops; NieR, the nearest reference, holds 30 at stock clocks).
- Learn from katamari-nx, evil_within-nx, nier-nx, rePOP-Switch, fnxf_xiii-2 and renut-nx's web installer.
- A browser installer like renut-nx-webinstaller: the player brings only their own disc.
- Push to GitHub when the port is finished.

## Build machine (this PC)

No Visual Studio C++ install: `tools/pc_env.bat` uses LLVM 23.1.7 (official Windows release), the MSVC CRT and
Windows SDK 10.0.26100 fetched with xwin 0.10.0 (given to clang and lld-link through INCLUDE / LIB), CMake 4.5.2,
Ninja 1.13.2 and an embedded Python 3.14 with xxhash, Pillow and numpy, all under `SR_TOOLS` (default: the `tools`
folder next to the repository). `tools/cfg_host.bat` / `tools/build_host.bat` build the code generator into
`sdk/out/win-amd64`, where `tools/codegen.ps1` looks for it.

## Taken out of the base (Beautiful Katamari's)

2026-12-20: the hot and indirect lists (`app/config/hot_*.txt`, `app/src/cpu/hot/*.txt`, `app/indirect_*.txt`) are
emptied to their header comments; `app/renut_config.toml`, `app/overrides.toml`, `app/config/renut_funcs.toml` are
Saints Row's own, empty of addresses. Still to do: `app/src/katamari_keys.cpp` and the hook files, `pgo/` and
`pgo-inplace/`, the icon, the tomls and `tools/make_katamari_tomls.py`, `dist/switch/katamari-nx`, and the two data
addresses in `app/src/renut_engine/gpu/d3d/hooks/resource.cpp` (`kGameNoLargePagesVa`, `kHiZOwnerVa`), to be found
from Saints Row's XPhysicalAlloc and CreateSurface / D3DResource_Destroy.

## Code generation

The register diet keys (`non_volatile_as_local`, `elide_lr_stores`, `non_argument_as_local`) are off until their audit
on this game is written here, with Saints Row's setjmp / longjmp addresses.

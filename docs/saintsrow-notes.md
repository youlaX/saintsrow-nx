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

### First codegen (2026-12-20)

Two "target not in any function" (0x82608CC0, 0x826090D8), declared in config/renut_funcs.toml with their evidence;
the generator then wrote 237 files and tools/post_codegen.py ran all 115 steps.

Calling convention (docs/building.md): `tools/cc_entry_census.py` ends with "none" (no pointer-reached function reads
v0 or v32-v63 on entry). `tools/cc_exit_census.py` lists 6 reads of r0 after indirect calls (82163860, 825DDC60);
`tools/cc_exit_reads.py` shows all six are `twi 31,r0,22`, an unconditional trap whose effect does not depend on r0:
value-independent, so the base's register liveness holds for this game.

## Saints Reborn (the PC port of the same disc)

[Saints Reborn](https://github.com/whompay/SaintsReborn) (Apache-2.0) is a ReXGlue PC port of Saints Row, playable from
start to finish, made for this exact executable: its setup expects default.xex SHA-1
C2646093FF3926141FCF4FD630E876873D1CAECE, which is ours. Its two "unresolved branch targets" are the two our first
codegen found. Taken so far (credited in THIRD_PARTY_NOTICES.md and in each file):

- 19 functions reached only through vtables (without them the virtual calls return 0): config/renut_funcs.toml.
- The mid-function hooks: the audio voice loop's null slots (0x821061BC) and the streaming routine's 8-bit loop bounds
  (sub_8265F4F0): config/renut_hooks.toml, src/saintsrow_hooks.cpp.

Its ABI helper addresses (savegprlr_14 0x82702850 ...) are not keys of this SDK's config (it finds the helpers itself).

Still to read and take as each is needed (docs/HOW_IT_WORKS.md there lists them; project/src/stubs.cpp has the code):
predicated tiling (the game records commands once and replays them per screen tile through nested indirect buffers,
with interrupts and CPU-written fences), the XAudio worker-thread bound and the loader's wait on sounds that never
report completion, kernel object differences, occlusion queries read in "direct" mode, null-pointer guards in string
and lookup routines, sign-in and licence answers, native guest memset / memcpy, the low "null page" the game reads.
Its SDK patch (patches/rexglue-sdk.patch) fixes the PM4 path: nested indirect buffers that executed nothing (ring
buffer exactly as large as the data), waits on memory written by a guest interrupt, packets to skip. Renut draws from
the D3D calls instead, so each of those needs checking against this renderer before it is taken. Its 60 fps mod and
its hand-written natives (project/src/native_*.inc) are the first places to look for the frame-rate work.

[SaintsRow-XEXRecomp](https://github.com/TGP482/SaintsRow-XEXRecomp) (MIT) is another PC port, made with its own
recompiler (TGP482/Xbox360XEX-Recomp): a second reference for game fixes and the frame-rate cap.

### Saints Reborn's game overrides (project/src/stubs.cpp, 34 functions), by what they need here

- Renderer / PM4 path (predicated tiling, fences, command buffer submission, occlusion query results):
  sub_825E54A8 (frame flags), sub_825D4748, sub_825D3DA8, sub_825D3580, sub_825D3218, sub_825D2F70, sub_825DF0B8,
  sub_825DFBF8, sub_825DF708, sub_825DF548, sub_825DF2C0, sub_825DF608. Renut replaces the D3D calls, so each is
  checked against what Renut's hooks already do before it is taken.
- Kernel objects: KeInitializeSemaphore, KeInitializeEvent, ExCreateThread (differences between the SDK and the console).
- Audio, loader, Havok step and null-pointer guards: sub_8271C2E8, sub_8262FFE0, sub_82185498, sub_8234C1C0,
  sub_82604C10, sub_8260CC50, sub_827893D4, sub_82789084, sub_8265F4F0, sub_82105B18, sub_826FE350, sub_826FE160,
  sub_826FFD30, sub_82643170, sub_82106580, sub_82656CA8, sub_82716020.
- Hot C runtime: sub_82702DD0 (memset), sub_82702900 (memcpy), native. The base's natives library may already carry
  the same XDK functions: tools/natives_find.py decides.

## First PC build and boot (2026-12-20)

- Host tools the build needs, built or fetched once: `tools/build_glslang.bat` (glslangValidator for the EDRAM transfer
  shaders) and Microsoft's DirectX Shader Compiler v1.10.2611 in
  `app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/{bin,lib}/x64` (gitignored; dxc-bin/NOTICE.md).
- Shaders: Saints Row's executable holds no shader containers (`tools/renut_shader_dump.py`: 0 vertex, 0 pixel). They
  are in the packfiles (`packfiles/shaders.vpp_xbox2` is opened at boot; VPP v3, magic 0x51890ACE, directory format in
  Saints Reborn's tools/mapconv/src/vpp.cpp). `out/renut_shader_dump` is empty for now, so the build skips the dump.
  To do: a dump from the packfiles into the build before Renut draws.
- XDK: the import libraries say 2.0.3215 (min 2.0.2858), older than every Renut hook table here (5632, 6274, 6534).
  `xdk_sigmatch.py find` with each: 0 found, 8-11 leads. Renut's ~320 hooks have to be mapped to this XDK by hand
  (state tables, then the hook-by-hook evidence), so `KATAMARI_RENUT_HOOKS` is OFF (app/cmake/banjo_renut_gpu.cmake):
  the handlers compile and override no guest function.
- `src/cpu/katamari_wmv_ffmpeg.cpp` is out of the build: Katamari's WMV hooks. Saints Row's movies are Bink
  (`videos/*.bik`).
- Override inventory (llvm-nm of every non-generated object): no guest function defined outside app/generated.
- Boot: `powershell -File tools/run_pc.ps1 -Seconds 90 -Name boot2 -Visible -Extra "--banjo_renderer=emulated
  --gpu_plugin=xenos --gpu_backend=vulkan"` reaches the main menu with its live 3D city scene (30 s) and plays the
  attract video when idle (75 s). No error lines in the log. No Saints Reborn override was needed to get this far.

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

## Renut's renderer at Saints Row's addresses (started 2026-12-20)

`python tools/renut_hook_remap_saintsrow.py --names <SaintsRow-XEXRecomp>/config/game.toml` rewrites the hook table
(app/src/renut_engine/gpu/d3d/hooks/*.cpp) from Katamari's addresses; idempotent; each line keeps its Katamari
address in a `saintsrow-nx: Katamari sub_X; <evidence>` note. Hand entries: tools/renut_hook_map_saintsrow.txt.
State now: 233 of 323 placed (206 state accessors, 14 by SaintsRow-XEXRecomp's names, 13 by hand), 90 not placed
(BANJO_RENUT_UNHOOKED_*: registered nowhere), 0 clashes. `KATAMARI_RENUT_HOOKS` stays OFF until the work below is done.

- The state table. D3D_InitializeApiState (sub_825E1DB0) copies {getter, setter, default} records from 0x827AB9B8,
  116 of them. Slots 10..95 are render states in Renut's numbering: each default is the XDK's documented one
  (ZEnable 1, ZFunc LESSEQUAL 3, CullMode CCW 6, AlphaFunc / StencilFunc ALWAYS 7, PointSizeMax 64.0, ColorWriteEnable
  0xF, PrimitiveResetIndex 0xFFFF, the guard bands 2.0 and the discard bands 1.0, AlphaToMaskOffsets 0x87), and each
  getter reads its own device field. Slots 96..115 are the 20 sampler states in Renut's order: each getter indexes
  the per-sampler fetch constant (r4 * 24 + 1024); BorderColor reads its word 5, the three Z-filter states are bits
  of one byte, VGradientExpBias is read signed. Renut's render states 96..100 (HiZEnable, HiZWriteEnable, LastPixel,
  LineWidth, Buffer2Frames) do not exist in this XDK. Slots 0..9 and the Wrap10..15 getters are the shared stubs
  0x825CDAA0 / 0x826BA8E0 and are not hooked.
- The link order holds: the 220 hooks placed first kept Katamari's relative order but for 5 inversions, so a missing
  function lies between its placed neighbours.
- By hand (evidence in the map file): Direct3D_CreateDevice 825DAB58, D3D_XenonGpu_Initialize 825DEEE8 (first taken
  as 825E25B0, which is the hardware device init that calls it: 825DEEE8 does Renut's XenonGpuInitialize store for
  store, 0x80 lower),
  D3D_InitializeApiState 825E1DB0, D3D_InitializePresentationParameters 825E2018, D3DDevice_Present 825E5B30,
  D3DDevice_SetGammaRamp 825D0760 (three-argument form, r4 unread); then SetTexture 825CD488, SetStreamSource
  825CFF98, SetIndices 825D00C0, SetPixelShader 825D1090, SetVertexShader 825D1350, UnsetAll 825DAC68,
  CDevice_BlockOnFence 825D39A8, each from the device fields it writes. SetVertexDeclaration is inlined into the
  game here (only SetFVF 825D14A0 stores the declaration).
- tools/hook_arg_audit.py: Resolve never reads r8 (DestLevel) here, so its hook takes D3DDevice_Resolve_nolevel_hook
  (draw.cpp; level 0). Read and fine: DrawVerticesUP passes r4 on to BeginVertices; ClearF takes the stencil in r8
  after the float's slot, as SaintsRow-XEXRecomp's handler does; CreateDevice's handler ignores r3 / r5 as the guest
  does; XenonGpu_Initialize also gets the presentation parameters in r4, which Renut's handler does not need.

### The device layout (2026-12-20)

tools/renut_device_layout_saintsrow.txt: Katamari offset -> Saints Row offset for every field found, with the code that
shows it. The device moves by band: the header 8 bytes lower (no m_Predicated_PendingMask2), the call tables shorter
(96 render states), the constants and register packets 0x80 lower, the private header (owner thread, fence, flags)
0x84 lower, the private state 0xF8 lower up to the viewport and 0xFC lower from the scissor rect (PixelShader 0x3090,
VertexShader 0x3094, Predication 0x30A0). Presentation fields onwards are not mapped yet (PresentInterval is 0x14C
lower, so the shift grows again). The side buffer is not in this device: 825E25B0 allocates it (4800 bytes) and keeps
a pointer at +15176.

The dirty tags differ too, which is the bigger job. Saints Row's m_Pending words (from DrawVertices' flush):
word 0 vertex constants, word 1 pixel constants, word 2 the control packet in bits 0-11 (as Katamari), the fetch
constants in bits 12-43 (constant n at bit 43-n), the program packet in 44-48 and the surface work in 49-52; word 3
bool / loop constants in bit 1, the values packet in 2-22, the destination packet in 23-38 (DepthInfo 36, SurfaceInfo
38), the tessellator packet from 39; word 4 the misc packet in 0-37 and points in 38-45. Katamari keeps the destination
packet in word 2 (bits 55-60) and the fetch constants in word 3 (bit 31-n). Renut's native D3D (d3d_native_state.cpp)
marks Katamari's bits in about 134 places, and the game's own inline D3D code marks Saints Row's, so both have to
agree before the hooks go on.

Still to do before the hooks go on (KATAMARI_RENUT_HOOKS ON):
1. Move Renut's native D3D to this layout: the 163 offset sites ("katamari-nx: A->B" notes and the off:: table) by the
   layout file, the 134 Dirty() marks by the tag map above, the 96-entry call tables, the guest data addresses
   (kRenderStateTable, kFormatTable, kGlobalQwordVa 0x8283A4A0, kVdGlobalDeviceImportSlot, kGameNoLargePagesVa,
   kHiZOwnerVa) and the presentation fields still marked ? in the layout file.
2. The 90 hooks not placed: mostly the resource functions (Create* / Lock / Unlock / layout helpers, below 825CD000),
   the ring functions (KickOff, KickOffSegment, RingBufferDeviceAllocate, IsFencePending), Clear, SetPWLGamma,
   SetShaderGPRAllocation, SetScreenExtentQueryMode, BlockUntilIdle, InsertCallback. BeginTiling 825D9368, EndTiling
   825D9778 and BeginCommandBuffer 825D9C40 are known (SaintsRow-XEXRecomp) but their Renut lines carry N&B's
   addresses, so the remap tool does not see them.
3. ~~The shaders~~: done (below).

### The dirty tags in Renut (2026-12-20)

Renut's native D3D keeps marking Katamari's bits; d3d_native.h translates them as they are set (Device::Dirty ->
GameTagsFromKatamari) and back where they are read (TagChunks, the N18 census -> KatamariTagsFromGame). The map, from
pairing each of the game's 96 render-state setters (table at 0x827AB9B8, filled by InitializeApiState 825E1DB0; the
same order as Katamari's first 96, which adds HiZEnable, HiZWriteEnable, LastPixel, LineWidth and Buffer2Frames) and its
surface, viewport, clear and shader setters with Renut's for the same state:

| Katamari | Saints Row | what |
| --- | --- | --- |
| word 2 bits 0-11 | word 2 bits 0-11 | control packet |
| word 2 bits 12-20 | word 2 bits 44-52 | wrap words (both bit 45), clear, Z / alpha test surface work, declaration, pixel shader |
| word 2 bits 21-63 | word 3 bits 2-44 | viewport, values packet, colour mask, clip planes, destination (SurfaceInfo 57 -> 38) |
| word 3 bits 0-31 | word 2 bits 12-43 | fetch constant n (31-n -> 43-n) |
| word 3 bits 32-58 | word 3 bits 37-63 | tessellator (mode 49 -> 54), points (53/54 -> 58/59) |
| word 4 | word 4 | misc packet, the same bits |

The packet offsets the setters store to are all 0x80 lower, as the layout file says (BlendFactor 0x28E0 -> 0x2860,
AlphaRef 0x2904 -> 0x2884, the tessellation words 0x2978 -> 0x28F8, ...). The offsets themselves are not moved in the
code yet: that is the next part of the port (an offset map at the Device accessors, d3d::Device in the game's layout,
then the direct readers in render/draw.h, hooks/draw.cpp, hooks/device.cpp and queued.cpp).

## The shader dump (2026-12-20)

`python tools/renut_shader_dump.py --image out/renut_image.bin --out out/renut_shader_dump --scan
../game/packfiles/shaders.vpp_xbox2 ../game/packfiles/misc.vpp_xbox2 ../game/packfiles/misc2.vpp_xbox2`

default.xex holds no shader containers; every one is in the packfiles, stored uncompressed: shaders.vpp_xbox2 2614
(VPP v3, magic 0x51890ACE), misc.vpp_xbox2 and misc2.vpp_xbox2 10 each (the same 10); none in the other packfiles
(the music packfiles not scanned). 1233 unique containers (725 vertex, 508 pixel) in out/renut_shader_dump, named by
their XXH3 as Renut's renderer looks them up. The installer has to read them from the player's shaders.vpp_xbox2 and
misc.vpp_xbox2, as Katamari's does from its archives (tools/katamari_shader_files.py).

## Play test on the emulated GPU (2026-12-20)

Renderer: `--banjo_renderer=emulated --gpu_plugin=xenos` (Renut's native path waits for the work above). Input by the
SDK's script: `--input_script=12:A,16:A,20:A,24:A,36:Y,40:A,...,172:START,...,204:LSUP@6,...` (A through the menus,
Y "Begin game" on Player Creation, START for the tutorial boxes) with `--input_script_sticks=280`. The keyboard path
(mnk_controls) is N&B's and does nothing here.

- Main menu at about 15 s; New Game -> Player Creation (the face model renders and turns) -> the opening cutscene ->
  the player in Mission Beach with the HUD, the minimap and the mission prompt ("Go meet the Saints") -> walking,
  climbing, the camera, the pause menu's map. 330 s without a crash (runs play3, play4, play5 in out/pc_runs).
- The emulated GPU warns about an "invalid" texture fetch constant type about 50 times a second
  (0000D800 ... and 00000000 ... 0A280000: two samplers the game leaves unset). 16,000 lines in five minutes: the log
  rotates (play5.1.log). Harmless so far; quieten it or pass --gpu_allow_invalid_fetch_constants=true if it gets in
  the way.
- Frame rate not measured: the emulated GPU logs none.

## Frame rate setting (2026-12-20)

`saintsrow_frame_rate` ("30" the default, "60", any number, "Unlocked"; app/src/saintsrow_frame_rate.cpp): a hook on
Frame_Limit (sub_8262FFE0) sets the limiter's floor (FrameTimeMin 0x827AA6D8) before each frame. Above 30, in-game
cutscenes (CutsceneOn 0x8370D991) still step in whole 1/30 s ticks: frames between ticks step by 1e-6 s and their time
goes to the next tick, so cutscenes keep to their audio (SaintsRow-XEXRecomp's approach, without its interpolation).
Generated code called Frame_Limit as `__imp__sub_8262FFE0`; tools/direct_calls.py --redo routes it through the hook
once the address is in app/src. A log line every 10 s gives the game's frames a second.

PC test, emulated GPU, the same scripted route (menu, opening cutscene, Mission Beach), 260 s each (out/pc_runs/fps_*):

| setting | menus | cutscene and play | game time per 10 s |
| --- | --- | --- | --- |
| 30 | 64 (the game's own 1/120 s floor) | 22-30 | 10.0-10.1 s |
| 60 | 38 | 24-47, frames held between ticks counted | 10.0 s |
| Unlocked | 769 | 21-47 | 10.0 s |

The floor works and game time stays real time at every setting; the in-game rate is the emulated GPU's limit on this
PC, not the setting's. No crash in any run. Measuring 60 needs Renut's renderer (or the console). The emulated GPU is
not used for testing from here on.

`saintsrow_skip_cutscenes` (testing, off; app/src/saintsrow_skip_cutscenes.cpp): every Bink movie refused (Movie_Play
sub_821FB318) and every in-game cutscene ended 30 frames after it starts by the game's own Cutscene_End (sub_821F9700).
Built, not run yet.

Switch defaults (app/saintsrow_switch_defaults.toml): `banjo_renut_upscale_filter = 6` (MAKO Scaler) and
`renut_lsfg_mode = 1` (LSFG frame generation, 30 real frames and 60 shown, over the game's own 30 cap). LSFG needs the
shader cache the player prepares from their own Lossless.dll; without it, it says so and stays off. Both act only on
Renut's renderer.

## Renut on the game's device layout (2026-12-20)

Renut's native D3D was written for Beautiful Katamari's device (XDK 2.0.5632). Saints Row's (XDK 2.0.3215) is
0x80 shorter from m_Constants on, and its shifts change in steps further along. Renut's code keeps Katamari's numbers;
app/src/renut_engine/gpu/d3d/game_layout.h maps each one through GAME_OFF(), a band map evaluated as the code compiles.
An offset outside every band stops the build, so no field is read or written at a guessed place.
Each band is backed by the game's own code; tools/renut_device_layout_saintsrow.txt lists the fields with the functions.

Katamari state the game does not have stays out of the build (game_layout.h's RENUT_GAME_HAS_* switches, all 0):
m_Predicated_PendingMask2 (only HiZWriteEnable, state 97, and the one-pass Z pass set it), ConfigureForOnePassZPass,
the Swap's count and fence tag (the game keeps the present fence tag and the one before it), the gamma update flags (the
game writes the ramp into the ring at once), memexport. The device is 0x5080 bytes, 96 render states, 6 title -1 words.
The snapshot ends at the game's +0x30A8 (40-byte last chunk); the delta and chain chunk tables follow the struct.

Unknown and unused by Renut: Katamari 0x2AC0-0x2DF3 (the game reads nothing between +0x2BCC and +0x2D1F).
It builds; KATAMARI_RENUT_HOOKS is still off, so none of this runs yet. Behaviour differences found on the way, for
when the hooks go on: the game's BeginCommandBuffer (825D9C40) clears Flags1 0x40 (Renut 0x20) and has no flags & 4
or 0x40 paths; its SetShaderGPRAllocation keeps no earlier bits; its InitializePresentationParameters sets no gamma.

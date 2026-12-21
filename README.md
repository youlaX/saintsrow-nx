<h1 align=center>saintsrow-nx</h1>

<p align=center>Saints Row (Xbox 360, 2006) on the Nintendo Switch, by <b>youla</b>.</p>

A static recompilation of the Xbox 360 game (ReXGlue) with Renut's Direct3D-level renderer on deko3d, built on
[renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base).

> [!NOTE]
> This repository holds **no game files and no code generated from the game**. You need your own copy of Saints Row
> (the Xbox 360 disc, base version, no title update) to build or install anything.

## Status

Work in progress (version 0.1.0). The game boots, plays and renders on a Switch running homebrew, at the console's
stock clocks (the port never changes them). It is not yet at its 60 fps goal: the frame is held by the game's own job
threads, and the work under way is hand-written natives of their hottest functions (the first, the stencil shadow
volume builder, is in this version and still to be tested on the console).

- Settings menu: resolution, graphics options and the frame rate target.
- No overclocking, no frame generation and no lowered resolution: the goal is 60 fps with the original picture.

## Building

The build follows the base's [docs/building.md](docs/building.md): code generation from your own `default.xex`, then
`tools\build_switch.bat` for the Switch (`app/out/switch/renut.nro`) or `tools\build_pc.bat` for Windows. The port's own
notes are in [docs/saintsrow-notes.md](docs/saintsrow-notes.md).

## Installing

The web installer makes the Switch package from your own copy of the game, in your browser:
**https://youlax.github.io/saintsrow-nx/** (its files are in [installer/](installer/)).

## Credits

- **ChanseyIsTheBest** — [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base), the base this
  port starts from, and its web installer template.
- **[TGP482](https://github.com/TGP482/SaintsRow-XEXRecomp)** and **[whompay](https://github.com/whompay/SaintsReborn)** —
  SaintsRow-XEXRecomp and Saints Reborn, whose maps of Saints Row's functions this port used.
- **[Tom Clay](https://github.com/rexglue/rexglue-sdk)** — the ReXGlue SDK, built on the work of the
  **[Xenia](https://xenia.jp)** team.
- **reNut and [masterspike52](https://github.com/masterspike52/reNut)** — reNut's Direct3D-level renderer (reused with its
  author's permission); reNut's own contributors are credited in [app/README.md](app/README.md).
- **[StevensND](https://github.com/StevensND/nfsmw-nx)** — nfsmw-nx: the Switch layer of the SDK and much of the method.
- **[nebadasSwifty](https://github.com/nebadasSwifty/masseffect-nx)** — masseffect-nx.
- **[hedge-dev](https://github.com/hedge-dev/XenosRecomp)** — XenosRecomp, the Xenos shader translator.
- **[plume](https://github.com/renderbag/plume)** (from UnleashedRecomp), **[deko3d](https://github.com/devkitPro/deko3d)**
  and **[uam](https://github.com/devkitPro/uam)** by fincs, with SwitchWakerHD's uam patches.
- **[devkitPro](https://devkitpro.org) and [switchbrew](https://github.com/switchbrew/libnx)** — devkitA64 and libnx.
- **[KhronosGroup](https://github.com/KhronosGroup/SPIRV-Cross)** — SPIRV-Cross.
- The ports whose fixes are here: [renut-nx](https://github.com/ChanseyIsTheBest/renut-nx),
  [katamari-nx](https://github.com/ChanseyIsTheBest/katamari-nx), [kameo-nx](https://github.com/ChanseyIsTheBest/kameo-nx),
  [bangaio-nx](https://github.com/ChanseyIsTheBest/bangaio-nx), [pacman-nx](https://github.com/ChanseyIsTheBest/pacman-nx),
  [keflings-nx](https://github.com/ChanseyIsTheBest/keflings-nx), [sa2-nx](https://github.com/ChanseyIsTheBest/sa2-nx),
  [futari-nx](https://github.com/ChanseyIsTheBest/futari-nx),
  [feedingfrenzy-nx](https://github.com/ChanseyIsTheBest/feedingfrenzy-nx), the Halo 3, Viva Piñata, Ridge Racer 6, Sonic &
  All-Stars Racing Transformed, Blur and Feeding Frenzy 2 ports, [dishonored-nx](https://github.com/cznn999/dishonored-nx)
  (cznn999), mk9-nx (Thorhax), ds3-nx (VasilkovND) and LostOdysseyRecomp.
- The other libraries listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Legal

Saints Row is a trademark of its owners. No affiliation with Volition, THQ, Deep Silver, Microsoft or Nintendo. This repository contains no game files and no code
generated from a game. Users must provide their own legally obtained copy, and everything made from it (`app/generated/`,
the shaders) is made on their own computer. Running homebrew requires custom firmware, which violates Nintendo's ToS and can
get a console banned — your call.

Source code is provided under the GPL-3.0 License (see [LICENSE](LICENSE)), like the ports it builds on. The SDK keeps its
BSD-3-Clause license (see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).

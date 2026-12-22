# Terminal Redesign – Source (Alpha 0.17.2)

Copyright (C) 2026 LX6R. Licensed under the GNU General Public License v3.0 or later (see `LICENSE`).
This program is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

## What is in here
- `bridge/` – `TerminalBgBridge`, the SFSE plugin (C++23, xmake + CommonLibSF). `TerminalBgBridge.ini` = settings.
- `src_addon/scripts/HailComponent.as` – ActionScript 3 of `terminaladdon.swf` (window layer loaded into the menus at runtime).
- `src_cover/scripts/HailComponent.as` – ActionScript 3 of `terminalcover.swf` (cover that hides the black frames between menus).
- `src/kioskview_layer.as.txt`, `patch_kiosk.py` – the kiosk (terminal list) redesign, applied as a patch.
- `build_swf.py`, `tools/`, `release/` – build, release assembly, FOMOD.
- `docs/` – how the live world behind the terminal works. `mockup/` – HTML mockups of the kiosk layouts.

## What is NOT in here
No Bethesda files and no decompiled Bethesda code. The kiosk patch needs the game's own
`genesisterminalkiosk_assetlibrary.swf`, which you extract yourself.

## Build
Requirements: Starfield 1.16.244, SFSE, Address Library, FFDec (JPEXS), Python 3, xmake, CommonLibSF (`CommonLibSF-libxse`, path in `bridge/xmake.lua`).

1. Plugin: `cd bridge && xmake -y` -> `bridge/build/windows/x64/releasedbg/TerminalBgBridge.dll`.
2. SWFs: put your game's `genesisterminalkiosk_assetlibrary.swf` into `original/`, decompile its scripts with FFDec into
   `reference_kiosk/scripts`, run `py patch_kiosk.py`, then `py build_swf.py kiosk addon cover`
   (`addon` and `cover` need a copy of the game's `hailcomponent.swf` as their shell: place it at
   `original/terminalcover.swf` / `original/terminaladdon.swf`; FFDec cannot create new classes, so one existing class is replaced).
   Adjust the FFDec and game paths at the top of `build_swf.py`.
3. Package: `py tools/assemble_release.py` -> `release/stage` (`Base`, `TerminalMenus`, `fomod`); zip its contents.

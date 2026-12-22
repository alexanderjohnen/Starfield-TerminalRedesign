# The live world behind the terminal

Applies to Starfield 1.16.244. Code: "live world" in `bridge/src/main.cpp`.

## How it works
`MainSubmitFrame` (Address Library ID 99417) leaves the 3D world out of the frame while a menu is open that is
drawn, visible and modal (`IMenu` bytes `+0xCD` and `+0xCE`, flag bit 8). It ignores such menus if `Main+0x44B` is
set and the player's cell is loaded.

The plugin hooks the calls below and sets that byte for the duration of the call, if every menu that hides the world
is one of `sLiveWorldMenus`. One other modal menu on top, and the game behaves as usual.

| Call | When |
|---|---|
| ID 97717 `+0x37` | the frame's own job |
| ID 99398 `+0xC2` | the main thread, if that job did not run |
| ID 99406 `+0x42A`, `+0xA11` | extra frames while `Main::Update` waits |

Other callers (loading, main menu, IDs 1016711 and 62816) are not hooked.

The world terminals, `PowersMenu` and `AlmanacMenu` are not modal: there the world is drawn anyway.

## Rules for the SWFs
- Paint nothing outside the tablet frame. The only exception is the darkening (`iLiveDimAlpha`): the addon asks for it
  with `TerminalBridgeDim()`, the cover gets it with `TerminalCoverDim(percent)`.
- Vanilla artwork that reaches past the frame has to be cut or shrunk (`_wClipArt` in the addon).
- A menu stays at alpha 0 until the addon has put the window layer in place.

## Other menu mods
There is no world picture any more: no `TerminalBg*.dds` is written, and the export `TerminalBgCurrent` always
returns 0 ("no picture"). A menu that sits in the terminal frame should leave the area around it empty.

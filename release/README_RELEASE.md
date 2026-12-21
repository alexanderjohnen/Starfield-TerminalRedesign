# Release-Aufbau (Stand 17.11.2026, Addon-SWFs)

`py tools/assemble_release.py` setzt `release/stage` aus dem Build zusammen (keine Zip). Zip = Inhalt von
`release/stage` (Ordner `Base`, `TerminalMenus`, `fomod`). Vorher: `py build_swf.py <alle> ` und `xmake -y` in `bridge`.

## Teile
- **Base** (immer): Kiosk-Bibliothek, `terminaladdon.swf` (Terminal-Menue, Missionstafel, Forschung zur Laufzeit),
  `TerminalBgBridge.dll`, Bridge-INI mit ausgeschalteten Menue-Funktionen (`bDelayOpen=0`, `bCursorCover=0`,
  `[Keys]` alle 0, `sAddonMenus` nur Welt-Terminals). Keine Menue-SWF wird ersetzt.
- **Terminal Menus** (Option): `terminalcover.swf`, Bridge-INI mit eingeschalteten Menue-Funktionen und
  `sAddonMenus` inkl. Daten-/Missions-/Powers-Menue (ersetzt die Base-INI, `priority=1`).
- Inventar-/Skills-Mods: eigene Pakete; erkennen die Bridge selbst (`TerminalBgCurrent`) und zeigen dann die
  Terminalansicht, allein laufen sie im Vollbild.

## Offen vor dem Release
- Base-Test **ohne** die Option: Kiosk/Terminal-Menue/Missionstafel/Forschung ok, Vanilla-Datenmenue unberuehrt?
  (die Bridge haengt bei `bCursorCover=0` keinen `Unk0E`-Haken ein; pruefen).
- Vanilla-Inventar mit der Terminalansicht pruefen (Untermenue unter dem Terminal-Datenmenue).
- `researchmenu` gehoert zu Base (Forschungsterminal) – bestaetigen.
- Voraussetzungen im Mod-Text: SFSE, Address Library; Starfield 1.16.244.

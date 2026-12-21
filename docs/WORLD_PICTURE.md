# Weltbild hinter Menüs – gemeinsame Methode

Stand 18.10. Gilt für Inventar (F2), Datenmenü/Missionen/Powers (Terminal-Redesign), Skills (F4) und alles, was folgt.

## Warum eine Aufnahme nötig ist
Sobald ein Menü-Movie existiert, hört die Engine auf, die Welt zu rendern. Ein Bild der Welt
muss deshalb **auf den Tastendruck, bevor das Menü aufgeht**, aufgenommen werden. Das Menü
zeigt es dann als Bitmap (Rand um das Terminal-Fenster).

## Rollen
- **Anbieter (genau einer):** `TerminalBgBridge.dll` (Terminal-Redesign), sobald installiert.
- **Verbraucher:** Inventar-DLL, Skills-DLL, jedes weitere Menü. Prüfen
  `GetModuleHandleW(L"TerminalBgBridge.dll") != nullptr`:
  - **da:** keine eigene Aufnahme (Taste nicht abhören, Hud nicht verstecken, kein DXGI).
  - **nicht da:** wie bisher eigene Aufnahme (eigene Dateifamilie, eigener Filter im SWF).

## Ablauf des Anbieters
1. Flanke einer Taste aus `[Live] sPreKeys` (virtuelle Tastencodes, Komma-getrennt;
   `9` Tab, `113` F2, `115` F4 – für alle Menüs eintragen). Nur wenn: Spielfenster im Vordergrund,
   kein anderes Menü offen (außer HUDMenu, HUDMessagesMenu, CursorMenu, FaderMenu), seit dem
   Schließen eines Menüs ≥ 1200 ms (sonst öffnet die Taste kein Menü aus dem Spiel).
2. UI verstecken wie die Konsole (`ToggleMenus`, 1.16.244): `ui = [base+0x5fd9b80]`, Flag `ui+0x53a`,
   `base+0x253f810(ui, show)` für die Menüs, `base+0x2551240([base+0x61e2708], show)` für die 3D-Szenen.
   Nur zurückschalten, was wir selbst versteckt haben.
3. 40 ms warten (UI kommt auf dem Bildschirm an), dann DXGI-Desktop-Duplication des Spielfensters
   (mit Wiederholungsschleife), auf 1/4 verkleinern, als DDS schreiben, UI wieder zeigen.
4. Datei: `Data\textures\interface\TerminalBg0..3.dds`, rotierend (Mod-Nummer 4). **Bereits
   weichgezeichnet und abgedunkelt** (CPU) – der Verbraucher filtert nicht mehr.
5. Beim Start: neueste `TerminalBg*.dds` einer früheren Sitzung als Startbild, damit auch ein Menü
   ohne vorherigen Tastendruck eine Welt zeigt. Schlägt eine Aufnahme fehl, bleibt das letzte gute Bild.

## Ablauf des Verbrauchers (ohne Funktionsaufruf, nur Datei-Vertrag)
- **Neueste `TerminalBg*.dds` nach Änderungszeit** im Ordner `Data\textures\interface` ist das Bild.
  Kein Export, kein IPC.
- Inventar-DLL: `LiveBgName()` liefert diesen Namen, `LiveApply()` setzt
  `GridBridgeLiveBg` (Dateiname) und `GridBridgeTerminal = true` auf der Menü-Wurzel.
- SWF lädt `"../textures/interface/" + Name` per `Loader`. Beginnt der Name mit `TerminalBg`,
  **keine** `BlurFilter`/`ColorTransform` (schon bearbeitet). Eigene Dateien (`GridLiveBg*`,
  `SkillsStillBg*`) werden weiter im SWF gefiltert: `BlurFilter(7,7,3)`,
  `ColorTransform(0.58,0.62,0.62,1,11,10,15)`.

## Anzeigeregeln im SWF (damit nichts blitzt)
- Von der Konstruktion an eine **schwarze Fläche** ganz oben halten (jeden Frame nach vorn),
  bis das Bild geladen ist (Abbruch nach spätestens 45 Frames bzw. 3 Frames ohne Namen).
  Nie `PreviewSceneRect_mc.visible = false` (Puppe falsch groß) – `alpha` benutzen.
- Rahmen vor dem Bild, Bild + Marineblau in einer Deckschicht (`_gridTermCover`).
- Menü-Flag Bit 24 (`0x01000000`) am `IMenu` macht den Engine-Hintergrund schwarz statt blau.
- Schnelleinstieg: Hotkeys öffnen zuerst das (unsichtbare) Datenmenü (Label
  `CloseShortAnimFast`), dann das Zielmenü. Dieses Durchgangs-Datenmenü bekommt **keine**
  Fensterschicht, bis es sichtbar wird (`OpenShort`/`Open`).
- Hartes Schließen: Schließ-Animation überspringen (Datenmenü `gotoAndPlay(52)`).

## Menünamen
`InventoryMenu`, `DataMenu`, `PowersMenu`, `BSMissionMenu`, `SkillsMenu`,
`GalaxyStarMapMenu`, `SpaceshipEditorMenu`, `FaderMenu`.

## Umsetzung im Skills-Menü (Checkliste)
1. In der Skills-DLL `GetModuleHandleW(L"TerminalBgBridge.dll")` prüfen; bei Treffer die eigene
   Aufnahme (Tasten, Hud-Versteck, DXGI) abschalten.
2. Bildname = neueste `TerminalBg*.dds` (Änderungszeit); an das SWF als Wurzel-Member geben.
3. Im SWF Filter überspringen, wenn der Name mit `TerminalBg` beginnt.
4. Schwarz-Deckel und Ladeabbruch wie oben; Terminal-Rahmen nur, wenn die Terminal-Mod da ist.
5. `sPreKeys` in `TerminalBgBridge.ini` um die Skills-Taste erweitern (F4 = 115), falls nicht schon da.

## Grenzen / offen
- Aufnahme dauert wenige ms; öffnet das Menü schneller, kann kurz das Vorgängerbild stehen
  (bewusst: lieber das letzte gute Bild als Schwarz).
- Die Bridge muss `sPreKeys=9,113,115` haben, sonst gibt es für F2/F4 kein frisches Bild.
- Ungeklärt: Absturzursache bei F2 kurz nach einem Schließen (nicht bewiesen; Doppelaufnahme war
  Verdacht und entfällt mit dieser Methode).

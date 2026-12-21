"""Setzt die FOMOD-Ordner aus dem Build zusammen (release/stage). Baut KEINE Zip.

    py tools/assemble_release.py

Basis        : Terminals im Spiel (Terminal-Menue, Missionstafel, Forschung) ueber terminaladdon.swf, Kiosk-Bibliothek,
               Bridge + INI mit ausgeschalteten Menue-Funktionen (sAddonMenus nur die Welt-Terminals).
Terminal Menus: Datenmenue, Missionen, Powers ueber dasselbe Addon (+ Deckel terminalcover.swf), INI mit eingeschalteten
               Menue-Funktionen. Keine Vanilla-SWF wird ersetzt (ausser der Kiosk-Bibliothek).
Die Skripte in den Quellen (src*, bridge) sind unveraendert - gebaut wird mit build_swf.py / xmake.
"""
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'build'
DLL = ROOT / 'bridge' / 'build' / 'windows' / 'x64' / 'releasedbg' / 'TerminalBgBridge.dll'
LIVE_INI = ROOT / 'bridge' / 'TerminalBgBridge.ini'
STAGE = ROOT / 'release' / 'stage'

BASE_SWF = [
    'genesisterminalkiosk_assetlibrary.swf',
    'terminaladdon.swf',
]
MENU_SWF = [
    'terminalcover.swf',
]
# Menues mit Addon: Basis nur die Terminals in der Welt, die Option zusaetzlich die Datenmenue-Familie
BASE_ADDON = 'MissionBoard;ResearchMenu;GenesisTerminalMenu'
MENU_ADDON = 'PowersMenu;BSMissionMenu;DataMenu;MissionBoard;ResearchMenu;GenesisTerminalMenu'


def copy(src: Path, dst: Path) -> None:
    if not src.exists():
        sys.exit(f'fehlt: {src}')
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dst)
    print('  ', dst.relative_to(STAGE))


def set_ini(text: str, key: str, value: str) -> str:
    new, n = re.subn(rf'(?m)^{re.escape(key)}=.*$', f'{key}={value}', text)
    if n != 1:
        sys.exit(f'INI-Schluessel {key}: {n} Treffer')
    return new


def main() -> None:
    if STAGE.exists():
        shutil.rmtree(STAGE)
    print('Basis')
    for n in BASE_SWF:
        copy(BUILD / n, STAGE / 'Base' / 'Interface' / n)
    copy(DLL, STAGE / 'Base' / 'SFSE' / 'Plugins' / 'TerminalBgBridge.dll')

    raw = LIVE_INI.read_bytes().decode('utf-8')
    crlf = '\r\n' in raw
    text = raw.replace('\r\n', '\n')
    # Menue-Funktionen: an (Option) bzw. aus (Basis)
    text = set_ini(text, 'bTestMode', '0')   # no fake test pages in a release
    on = set_ini(text, 'sAddonMenus', MENU_ADDON)
    off = set_ini(text, 'sAddonMenus', BASE_ADDON)
    for key, val in (('bDelayOpen', '0'), ('bCursorCover', '0'), ('iMissions', '0'), ('iInventory', '0'),
                     ('iShip', '0'), ('iSkills', '0'), ('iPowers', '0')):
        off = set_ini(off, key, val)

    def write(path: Path, s: str) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes((s.replace('\n', '\r\n') if crlf else s).encode('utf-8'))
        print('  ', path.relative_to(STAGE))

    write(STAGE / 'Base' / 'SFSE' / 'Plugins' / 'TerminalBgBridge.ini', off)
    print('Terminal Menus')
    for n in MENU_SWF:
        copy(BUILD / n, STAGE / 'TerminalMenus' / 'Interface' / n)
    write(STAGE / 'TerminalMenus' / 'SFSE' / 'Plugins' / 'TerminalBgBridge.ini', on)
    # FOMOD-Option "no STARWARE label" (tools/build_nobrand.py): addon always, cover only together with the menus option
    print('NoBrand')
    copy(BUILD / 'nobrand' / 'terminaladdon.swf', STAGE / 'NoBrand' / 'Interface' / 'terminaladdon.swf')
    copy(BUILD / 'nobrand' / 'terminalcover.swf', STAGE / 'NoBrand' / 'InterfaceMenus' / 'terminalcover.swf')
    # fomod-Ordner daneben
    shutil.copytree(ROOT / 'release' / 'fomod', STAGE / 'fomod')
    print('fomod kopiert. Zip: Inhalt von release/stage (Base, TerminalMenus, fomod) packen - noch nicht gebaut.')


if __name__ == '__main__':
    main()

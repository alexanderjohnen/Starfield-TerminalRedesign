"""Baut die Kiosk-SWF aus original/ + den gepatchten Skripten in src/scripts.

    py build_swf.py [kiosk|menu|menu_lrg|mission[_lrg]|research[_lrg]]   (ohne Angabe: alle)
    py build_swf.py --deploy    -> zusaetzlich ins Spiel (Data\\Interface) kopieren
    py build_swf.py --restore   -> Spiel zurueck auf Original (loose Datei loeschen)

Vorher: py patch_kiosk.py (erzeugt src/scripts aus reference_kiosk).
"""
from __future__ import annotations

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
FFDEC = Path(r"C:\Program Files (x86)\FFDec\ffdec-cli.exe")
GAME_INTERFACE = Path(
    r"G:\Program Files (x86)\Steam\steamapps\common\Starfield\Data\Interface")
TARGETS = {
    "kiosk": ("genesisterminalkiosk_assetlibrary.swf", ROOT / "src" / "scripts"),
    "menu": ("genesisterminalmenu.swf", ROOT / "src_menu" / "scripts"),
    "menu_lrg": ("genesisterminalmenu_lrg.swf", ROOT / "src_menu_lrg" / "scripts"),
    "mission": ("missionboard.swf", ROOT / "src_missionboard" / "scripts"),
    "mission_lrg": ("missionboard_lrg.swf", ROOT / "src_missionboard_lrg" / "scripts"),
    "data": ("datamenu.swf", ROOT / "src_datamenu" / "scripts"),
    "data_lrg": ("datamenu_lrg.swf", ROOT / "src_datamenu_lrg" / "scripts"),
    # own file, overrides nothing: the terminal cover the bridge loads into HUDMessagesMenu and
    # CursorMenu at runtime (shell: a copy of cursormenu.swf, its one class replaced)
    "cover": ("terminalcover.swf", ROOT / "src_cover" / "scripts"),
    # own file, overrides nothing: the window layer of the menus the bridge loads it into (replaces the carrier
    # classes that used to sit in the vanilla SWFs); shell: a copy of terminalcover.swf, its one class replaced
    "addon": ("terminaladdon.swf", ROOT / "src_addon" / "scripts"),
    "missionmenu": ("missionmenu.swf", ROOT / "src_missionmenu" / "scripts"),
    "missionmenu_lrg": ("missionmenu_lrg.swf", ROOT / "src_missionmenu_lrg" / "scripts"),
    "powers": ("powersmenu.swf", ROOT / "src_powersmenu" / "scripts"),
    "powers_lrg": ("powersmenu_lrg.swf", ROOT / "src_powersmenu_lrg" / "scripts"),
    "research": ("researchmenu.swf", ROOT / "src_researchmenu" / "scripts"),
    "research_lrg": ("researchmenu_lrg.swf", ROOT / "src_researchmenu_lrg" / "scripts"),
}


def build(key: str, argv: list[str]) -> int:
    NAME, EDITED = TARGETS[key]
    ORIGINAL = ROOT / "original" / NAME
    BUILT = ROOT / "build" / NAME
    if "--restore" in argv:
        dest = GAME_INTERFACE / NAME
        if dest.is_file():
            dest.unlink()
        print(f"{NAME} aus dem Spiel entfernt (Original aus dem Archiv gilt)")
        return 0
    if not FFDEC.is_file():
        print(f"FFDec fehlt: {FFDEC}")
        return 1
    # FFDec kompiliert jedes Skript im Importordner neu; also nur die
    # gepflegten Dateien hineinlegen, der Rest der SWF bleibt unangetastet.
    with tempfile.TemporaryDirectory() as raw:
        work = Path(raw)
        staged = work / "scripts"
        replaced = []
        for source in sorted(EDITED.rglob("*.as")):
            rel = source.relative_to(EDITED)
            dest = staged / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, dest)
            replaced.append(str(rel))
        if not replaced:
            print(f"{EDITED} ist leer - erst patch_kiosk.py laufen lassen")
            return 1
        built = work / "built.swf"
        result = subprocess.run(
            [str(FFDEC), "-importScript", str(ORIGINAL), str(built), str(staged)],
            capture_output=True, text=True)
        out = result.stdout + result.stderr
        errors = [l for l in out.splitlines() if "SEVERE" in l or "rror" in l]
        if result.returncode != 0 or errors or not built.is_file():
            print("FFDec-Import fehlgeschlagen:")
            print("\n".join(errors) or out[-2000:])
            return 1
        BUILT.parent.mkdir(exist_ok=True)
        shutil.copyfile(built, BUILT)
    print(f"gebaut: {BUILT.relative_to(ROOT)}  ({BUILT.stat().st_size} Bytes)")
    print(f"ersetzt: {', '.join(replaced)}")
    if "--deploy" in argv:
        dest = GAME_INTERFACE / NAME
        try:
            shutil.copyfile(BUILT, dest)
        except PermissionError:
            print("Deploy fehlgeschlagen - laeuft Starfield noch?")
            return 1
        print(f"deployed: {dest}")
    return 0


def main(argv: list[str]) -> int:
    keys = [a for a in argv if a in TARGETS] or list(TARGETS)
    for key in keys:
        code = build(key, argv)
        if code:
            return code
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

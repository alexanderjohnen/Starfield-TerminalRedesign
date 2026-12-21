"""Packs release/stage (mod) and the source tree into release/dist. Run assemble_release.py first.

    py tools/make_zips.py
"""
import subprocess
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIST = ROOT / 'release' / 'dist'
STAGE = ROOT / 'release' / 'stage'
VERSION = '0.17.2'
# legacy patched-vanilla scripts (derived from Bethesda code) and internal notes stay out of the source zip
EXCLUDE = ('src/scripts/', 'src_cursor/', 'src_datactl', 'src_datamenu', 'src_menu/', 'src_menu_lrg/',
           'src_missionboard', 'src_missionmenu', 'src_powersmenu', 'src_researchmenu', 'BA2.py', 'HANDOFF.md',
           'patch_childhook.py', 'patch_menu.py', 'patch_menus2.py', 'docs/ABGLEICH')


def pack(name, files):
    DIST.mkdir(parents=True, exist_ok=True)
    path = DIST / name
    path.unlink(missing_ok=True)
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for src, arc in files:
            z.write(src, arc)
    print(name, len(files), 'files', path.stat().st_size, 'bytes')


def main():
    (STAGE / 'LICENSE.txt').write_bytes((ROOT / 'LICENSE').read_bytes())
    pack(f'Terminal Redesign - Alpha {VERSION}.zip',
         [(f, f.relative_to(STAGE).as_posix()) for f in sorted(STAGE.rglob('*')) if f.is_file()])
    tracked = subprocess.check_output(['git', 'ls-files'], text=True, cwd=ROOT).splitlines()
    files = {f for f in tracked if f and not f.startswith(EXCLUDE)}
    files |= {'LICENSE', 'release/README_SOURCE.md', 'tools/make_zips.py', 'tools/build_nobrand.py'}
    for f in sorted(files):
        print('  ', f)
    pack(f'Terminal Redesign - Source {VERSION}.zip',
         [(ROOT / f, f'TerminalRedesign-Source-{VERSION}/{f}') for f in sorted(files)])


if __name__ == '__main__':
    main()

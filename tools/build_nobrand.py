"""Builds the "no STARWARE label" variants of terminaladdon.swf and terminalcover.swf (FOMOD option) into build/nobrand.

    py tools/build_nobrand.py

The sources stay as they are: the build copies HailComponent.as, empties the label word and centers the blue button
(frame centre x = 960, button 52 px wide -> x = 934), then imports it with FFDec like build_swf.py.
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FFDEC = Path(r"C:\Program Files (x86)\FFDec\ffdec-cli.exe")
TARGETS = {
    "terminaladdon.swf": ROOT / "src_addon" / "scripts",
    "terminalcover.swf": ROOT / "src_cover" / "scripts",
}
WORD = 'var word:String = "STARWARE";'
BUTTON = "param1.drawRoundRect(1030,956,52,18,18,18);"


def main() -> int:
    out_dir = ROOT / "build" / "nobrand"
    out_dir.mkdir(parents=True, exist_ok=True)
    for name, src in TARGETS.items():
        with tempfile.TemporaryDirectory() as raw:
            staged = Path(raw) / "scripts"
            for f in src.rglob("*.as"):
                dest = staged / f.relative_to(src)
                dest.parent.mkdir(parents=True, exist_ok=True)
                text = f.read_bytes().decode("utf-8")
                if f.name == "HailComponent.as":
                    if text.count(WORD) != 1 or text.count(BUTTON) != 1:
                        sys.exit(f"{f}: label/button line not found exactly once")
                    text = text.replace(WORD, 'var word:String = "";').replace(
                        BUTTON, "param1.drawRoundRect(934,956,52,18,18,18);")
                dest.write_bytes(text.encode("utf-8"))
            built = Path(raw) / "built.swf"
            r = subprocess.run([str(FFDEC), "-importScript", str(ROOT / "original" / name), str(built), str(staged)],
                               capture_output=True, text=True)
            log = r.stdout + r.stderr
            if r.returncode != 0 or not built.is_file() or any("SEVERE" in l or "rror" in l for l in log.splitlines()):
                sys.exit(f"FFDec failed for {name}:\n{log[-1500:]}")
            shutil.copyfile(built, out_dir / name)
            print("built", (out_dir / name).relative_to(ROOT), built.stat().st_size, "bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())

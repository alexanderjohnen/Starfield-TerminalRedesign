"""Zeigt, welche Klasse hinter einem Instanznamen der Hauptzeitleiste steckt.

  py tools/symclass.py <swf> <instanzname> [<instanzname> ...]

Nutzt `ffdec -swf2xml`: SymbolClass (id -> Klasse) und die PlaceObject-Tags der
Hauptzeitleiste (Instanzname -> id).
"""
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

FFDEC = r"C:\Program Files (x86)\FFDec\ffdec-cli.exe"


def main() -> int:
    swf = sys.argv[1]
    names = sys.argv[2:]
    with tempfile.TemporaryDirectory() as raw:
        xml = Path(raw) / "x.xml"
        subprocess.run([FFDEC, "-swf2xml", swf, str(xml)], capture_output=True)
        root = ET.parse(xml).getroot()
    classes = {}
    for it in root.iter("item"):
        if it.get("type") == "SymbolClassTag":
            ids = it.find("tags")
            nm = it.find("names")
            if ids is not None and nm is not None:
                for i, n in zip(ids, nm):
                    classes[i.text] = n.text
    found = {}
    for it in root.iter("item"):
        if it.get("type", "").startswith("PlaceObject") and it.get("name") in names:
            cid = it.get("characterId")
            found.setdefault(it.get("name"), set()).add((cid, classes.get(cid, "?")))
    for n in names:
        print(n, sorted(found.get(n, [])))
    return 0


if __name__ == "__main__":
    sys.exit(main())

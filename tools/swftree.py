"""Zeigt den Anzeigebaum eines Symbols aus einer SWF (per ffdec -swf2xml).

  py tools/swftree.py <datei.xml> <symbolId> [tiefe]

Pro Frame: Kinder mit Tiefe, Instanzname, Figur, Position und Groesse in
Pixeln (twips / 20).
"""
import sys
import xml.etree.ElementTree as ET


def px(v):
    return float(v) / 20.0


def load(path):
    root = ET.parse(path).getroot()
    bounds, sprites, kinds = {}, {}, {}
    for it in root.iter("item"):
        t = it.get("type", "")
        if t.startswith("DefineShape"):
            b = it.find("shapeBounds")
            bounds[int(it.get("shapeId"))] = b
            kinds[int(it.get("shapeId"))] = "shape"
        elif t.startswith("DefineEditText"):
            b = it.find("bounds")
            cid = int(it.get("characterID", it.get("characterId", "-1")))
            bounds[cid] = b
            kinds[cid] = "text"
        elif t == "DefineSpriteTag":
            sid = int(it.get("spriteId"))
            frames, cur, label = [], {}, {}
            names = {}
            fl = []
            for st in it.find("subTags"):
                tt = st.get("type", "")
                if tt.startswith("PlaceObject"):
                    d = int(st.get("depth"))
                    m = st.find("matrix")
                    info = cur.get(d, {}).copy()
                    if st.get("characterId") is not None and st.get("placeFlagHasCharacter") == "true":
                        info["char"] = int(st.get("characterId"))
                    if st.get("name"):
                        info["name"] = st.get("name")
                    if m is not None:
                        info["x"] = px(m.get("translateX", 0))
                        info["y"] = px(m.get("translateY", 0))
                        if m.get("hasScale") == "true":
                            info["sx"] = float(m.get("scaleX", 1))
                            info["sy"] = float(m.get("scaleY", 1))
                    cur[d] = info
                elif tt.startswith("RemoveObject"):
                    cur.pop(int(st.get("depth")), None)
                elif tt == "FrameLabelTag":
                    fl.append(st.get("name"))
                elif tt == "ShowFrameTag":
                    frames.append(({d: v.copy() for d, v in cur.items()}, fl))
                    fl = []
            sprites[sid] = frames
            kinds[sid] = "sprite"
    return bounds, sprites, kinds


def size(bounds, cid):
    b = bounds.get(cid)
    if b is None:
        return None
    return (px(b.get("Xmin")), px(b.get("Ymin")), px(b.get("Xmax")) - px(b.get("Xmin")),
            px(b.get("Ymax")) - px(b.get("Ymin")))


def dump(bounds, sprites, kinds, sid, depth, indent=0, maxframes=6):
    frames = sprites.get(sid, [])
    pad = "  " * indent
    for fi, (state, labels) in enumerate(frames[:maxframes]):
        print(f"{pad}[frame {fi + 1}] {','.join(labels)}")
        for d in sorted(state):
            v = state[d]
            c = v.get("char")
            sz = size(bounds, c)
            sc = f" scale=({v.get('sx', 1):.2f},{v.get('sy', 1):.2f})" if "sx" in v else ""
            szs = f" bounds=x{sz[0]:.0f},y{sz[1]:.0f} {sz[2]:.0f}x{sz[3]:.0f}" if sz else ""
            print(f"{pad}  d{d} {v.get('name', '-')} #{c} {kinds.get(c, '?')} at ({v.get('x', 0):.0f},{v.get('y', 0):.0f}){sc}{szs}")
            if kinds.get(c) == "sprite" and indent < depth - 1 and fi == 0:
                dump(bounds, sprites, kinds, c, depth, indent + 2, 1)
    if len(frames) > maxframes:
        print(f"{pad}... {len(frames)} frames")


if __name__ == "__main__":
    b, s, k = load(sys.argv[1])
    dump(b, s, k, int(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) > 3 else 1)

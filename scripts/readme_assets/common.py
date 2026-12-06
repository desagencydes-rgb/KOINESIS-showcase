"""Shared helpers for the README figure generator.

Text is converted to vector outlines (no web fonts), so the SVGs render the
same on GitHub, whose image CSP blocks font loading. Motion is SMIL only.
"""
import math
import os
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "assets" / "readme"
CACHE = ROOT / "build" / "fonts"

# ---------------------------------------------------------------- palette
BG = "#07080D"
PANEL = "#0D1019"
PANEL2 = "#121625"
LINE = "#1E2336"
LINE2 = "#2A3150"
INK = "#EEF0F7"
MUTED = "#9097AE"
DIM = "#5A6180"
TEAL = "#5EEAD4"
VIOLET = "#A78BFA"
AMBER = "#FBBF24"
CORAL = "#FB7185"
SKY = "#7DD3FC"
COND = {"RC": TEAL, "RN": SKY, "MC": VIOLET, "MN": CORAL}
CONCEPT = {"red": "#F87171", "green": "#4ADE80", "blue": "#60A5FA"}

# ---------------------------------------------------------------- fonts
GF = "https://raw.githubusercontent.com/google/fonts/main/"
FONT_FILES = {
    "serif": ("ofl/instrumentserif/InstrumentSerif-Regular.ttf", None),
    "serif-i": ("ofl/instrumentserif/InstrumentSerif-Italic.ttf", None),
    "mono": ("ofl/jetbrainsmono/JetBrainsMono%5Bwght%5D.ttf", {"wght": 400}),
    "mono-b": ("ofl/jetbrainsmono/JetBrainsMono%5Bwght%5D.ttf", {"wght": 650}),
    "sans": ("ofl/inter/Inter%5Bopsz,wght%5D.ttf", {"wght": 400, "opsz": 14}),
    "sans-b": ("ofl/inter/Inter%5Bopsz,wght%5D.ttf", {"wght": 600, "opsz": 14}),
}
ABBR = {"serif": "s", "serif-i": "i", "mono": "m", "mono-b": "b", "sans": "n", "sans-b": "N"}


def n(v):
    """Compact number formatting (1 decimal)."""
    s = f"{v:.1f}"
    if s.endswith(".0"):
        s = s[:-2]
    if s == "-0":
        s = "0"
    return s


def n2(v):
    s = f"{v:.2f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


class Font:
    def __init__(self, key):
        from fontTools.ttLib import TTFont

        rel, axes = FONT_FILES[key]
        CACHE.mkdir(parents=True, exist_ok=True)
        raw = CACHE / os.path.basename(rel).replace("%5B", "[").replace("%5D", "]")
        if not raw.exists():
            print(f"  fetching {rel}")
            urllib.request.urlretrieve(GF + rel, raw)
        if axes:
            from fontTools.varLib import instancer

            inst = CACHE / f"{key}.ttf"
            if not inst.exists():
                instancer.instantiateVariableFont(TTFont(raw), axes).save(inst)
            raw = inst
        self.tt = TTFont(raw)
        self.gs = self.tt.getGlyphSet()
        self.cmap = self.tt.getBestCmap()
        self.upm = self.tt["head"].unitsPerEm
        self.hmtx = self.tt["hmtx"]
        self.paths = {}

    def glyph(self, ch):
        g = self.cmap.get(ord(ch)) or self.cmap.get(ord("?"))
        return g, self.hmtx[g][0]

    def path(self, g):
        if g not in self.paths:
            from fontTools.pens.svgPathPen import SVGPathPen

            pen = SVGPathPen(self.gs, ntos=lambda v: n(v))
            self.gs[g].draw(pen)
            self.paths[g] = pen.getCommands()
        return self.paths[g]


_FONTS = {}


def font(key):
    if key not in _FONTS:
        _FONTS[key] = Font(key)
    return _FONTS[key]


# ---------------------------------------------------------------- document
class Doc:
    def __init__(self, w, h, title, desc):
        self.w, self.h, self.title, self.desc = w, h, title, desc
        self.defs = []
        self.gdefs = []
        self.gid_map = {}
        self.body = []

    def add(self, *parts):
        self.body.extend(parts)

    def gid(self, fk, g):
        key = (fk, g)
        if key not in self.gid_map:
            d = font(fk).path(g)
            if not d:
                self.gid_map[key] = None
            else:
                i = f"{ABBR[fk]}{len(self.gid_map)}"
                self.gid_map[key] = i
                self.gdefs.append(f'<path id="{i}" d="{d}"/>')
        return self.gid_map[key]

    @staticmethod
    def pick(ch, fk):
        """Font that actually has ch: the requested one, else a fallback."""
        for k in (fk, "sans" if not fk.startswith("mono") else "mono", "mono", "sans"):
            if ord(ch) in font(k).cmap:
                return k
        print(f"  WARNING: no glyph for {ch!r}")
        return fk

    def measure(self, s, fk, size, ls=0):
        tot = 0
        for c in s:
            f = font(self.pick(c, fk))
            tot += f.glyph(c)[1] * size / f.upm + ls
        return tot - (ls if s else 0)

    def glyphs(self, s, fk, size, x, y, anchor="start", ls=0):
        """Return [(use_markup, x, advance, char)] for each visible glyph."""
        w = self.measure(s, fk, size, ls)
        cx = x - w * {"start": 0, "middle": 0.5, "end": 1}[anchor]
        out = []
        for ch in s:
            ck = self.pick(ch, fk)
            f = font(ck)
            k = size / f.upm
            g, adv = f.glyph(ch)
            a = adv * k
            if not ch.isspace():
                i = self.gid(ck, g)
                if i:
                    out.append(
                        (f'<use href="#{i}" transform="translate({n2(cx)} {n2(y)}) scale({k:.5f} {-k:.5f})"/>', cx, a, ch)
                    )
            cx += a + ls
        return out

    def text(self, s, fk, size, x, y, fill=INK, anchor="start", ls=0, extra="", inner=""):
        gl = self.glyphs(s, fk, size, x, y, anchor, ls)
        return f'<g fill="{fill}"{extra}>{inner}' + "".join(u for u, *_ in gl) + "</g>"

    def svg(self):
        head = (
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" '
            f'width="{self.w}" height="{self.h}" role="img" aria-labelledby="t d">'
            f'<title id="t">{self.title}</title><desc id="d">{self.desc}</desc>'
        )
        return head + "<defs>" + "".join(self.defs) + "".join(self.gdefs) + "</defs>" + "".join(self.body) + "</svg>"

    def save(self, name):
        OUT.mkdir(parents=True, exist_ok=True)
        p = OUT / name
        p.write_text(self.svg())
        print(f"  {name:22s} {p.stat().st_size/1024:7.1f} KB")


# ---------------------------------------------------------------- animation
def kt(T, pts):
    """Timeline points [(t, value)] -> (values, keyTimes), padded to 0..T."""
    pts = sorted(pts, key=lambda p: p[0])
    if pts[0][0] > 0:
        pts = [(0, pts[0][1])] + pts
    if pts[-1][0] < T:
        pts = pts + [(T, pts[-1][1])]
    vals = ";".join(str(v) for _, v in pts)
    kts = ";".join(f"{min(max(t / T, 0), 1):.4f}" for t, _ in pts)
    return vals, kts


def tl(attr, T, pts, extra=""):
    v, k = kt(T, pts)
    return f'<animate attributeName="{attr}" dur="{T}s" repeatCount="indefinite" values="{v}" keyTimes="{k}"{extra}/>'


def tlt(kind, T, pts, extra=""):
    v, k = kt(T, pts)
    return (
        f'<animateTransform attributeName="transform" type="{kind}" dur="{T}s" '
        f'repeatCount="indefinite" values="{v}" keyTimes="{k}"{extra}/>'
    )


def fade(T, t_in, t_out, f=0.35, lo=0, hi=1, attr="opacity"):
    pts = [(t_in, lo), (t_in + f, hi), (t_out, hi), (t_out + f, lo)]
    return tl(attr, T, pts)


def once(attr, frm, to, begin, dur, spline="0.16 1 0.3 1"):
    return (
        f'<animate attributeName="{attr}" from="{frm}" to="{to}" begin="{begin}s" dur="{dur}s" '
        f'fill="freeze" calcMode="spline" keyTimes="0;1" keySplines="{spline}"/>'
    )


def loop(attr, values, dur, begin=0, extra=""):
    return (
        f'<animate attributeName="{attr}" values="{values}" dur="{dur}s" begin="{begin}s" '
        f'repeatCount="indefinite"{extra}/>'
    )


def card(d, x=0, y=0, w=None, h=None, rx=22):
    w = w or d.w
    h = h or d.h
    return (
        f'<rect x="{x+0.5}" y="{y+0.5}" width="{w-1}" height="{h-1}" rx="{rx}" fill="{BG}" stroke="{LINE}"/>'
    )


def radial(id_, color, stops=((0, 0.55), (0.45, 0.18), (1, 0))):
    s = "".join(f'<stop offset="{o}" stop-color="{color}" stop-opacity="{a}"/>' for o, a in stops)
    return f'<radialGradient id="{id_}">{s}</radialGradient>'


def kicker(d, label, x=40, y=48, color=MUTED, num=None):
    out = []
    if num:
        out.append(d.text(num, "mono-b", 12, x, y, fill=TEAL, ls=1.5))
        x += d.measure(num, "mono-b", 12, 1.5) + 14
        out.append(f'<rect x="{n(x)}" y="{y-5}" width="18" height="1" fill="{LINE2}"/>')
        x += 32
    out.append(d.text(label.upper(), "mono", 12, x, y, fill=color, ls=1.5))
    return "".join(out)


# ---------------------------------------------------------------- 3D
def rot_x(p, a):
    x, y, z = p
    c, s = math.cos(a), math.sin(a)
    return (x, y * c - z * s, y * s + z * c)


def rot_y(p, a):
    x, y, z = p
    c, s = math.cos(a), math.sin(a)
    return (x * c + z * s, y, -x * s + z * c)


def project(p, cx, cy, f=900, D=900):
    x, y, z = p
    s = f / (D + z)
    return cx + x * s, cy + y * s, s


def shape_pts(kind, r, k=24):
    """2D outline of a concept shape, centred at origin."""
    if kind == "circle":
        return [(r * math.cos(2 * math.pi * i / k), r * math.sin(2 * math.pi * i / k)) for i in range(k)]
    if kind == "square":
        q = r * 0.86
        return [(-q, -q), (q, -q), (q, q), (-q, q)]
    h = r * 1.05
    return [(0, -h), (h * 0.92, h * 0.62), (-h * 0.92, h * 0.62)]


def shape_svg(kind, cx, cy, r, attrs):
    pts = shape_pts(kind, r)
    if kind == "circle":
        return f'<circle cx="{n(cx)}" cy="{n(cy)}" r="{n(r)}" {attrs}/>'
    return '<path d="M' + " L".join(f"{n(cx+x)} {n(cy+y)}" for x, y in pts) + f'Z" {attrs}/>'

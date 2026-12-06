"""README figures other than the hero banner."""
import math
import random

from common import *  # noqa: F401,F403


# =================================================================== stats
def stats(res):
    W, H = 1280, 196
    d = Doc(W, H, "KOINESIS in numbers", "8 agents, 9 concepts, 381 floats per genome, 20,000 generations, "
            "20 runs, 840 of 840 metric rows reproduced bit-identically.")
    items = [
        ("8", "agents", "two groups of four"),
        ("9", "concepts", "3 colours × 3 shapes"),
        ("381", "floats / genome", "sender + receiver MLPs"),
        ("20,000", "generations", "per run, (1+2)-ES"),
        ("20", "runs", "4 conditions × 5 seeds"),
        ("840/840", "rows reproduced", "bit-identical re-run"),
    ]
    d.add(card(d))
    cw = W / len(items)
    size, base = 54, 94
    h = size * 1.0
    d.defs.append(f'<clipPath id="odo"><rect x="0" y="{base - size*0.78}" width="{W}" height="{size*0.95}"/></clipPath>')
    for k, (num, label, sub) in enumerate(items):
        x0 = k * cw + 34
        if k:
            d.add(f'<rect x="{n(k*cw)}" y="34" width="1" height="{H-68}" fill="{LINE}"/>')
        cx = x0
        digits = []
        di = 0
        for ch in num:
            adv = d.measure(ch, "serif", size)
            if ch.isdigit():
                dv = int(ch)
                seq = list(range(10)) + list(range(dv + 1))
                strip = []
                for j, v in enumerate(seq):
                    strip.append("".join(u for u, *_ in d.glyphs(str(v), "serif", size, cx, base - j * h)))
                b = 0.3 + k * 0.18 + di * 0.08
                dur = 1.6 + di * 0.25
                digits.append(
                    f'<g><animateTransform attributeName="transform" type="translate" from="0 0" to="0 {n((len(seq)-1)*h)}" '
                    f'begin="{b:.2f}s" dur="{dur:.2f}s" fill="freeze" calcMode="spline" keyTimes="0;1" '
                    f'keySplines="0.2 0.7 0.1 1"/>{"".join(strip)}</g>')
                di += 1
            else:
                digits.append("".join(u for u, *_ in d.glyphs(ch, "serif", size, cx, base)))
            cx += adv
        d.add(f'<g fill="{INK}" clip-path="url(#odo)">' + "".join(digits) + "</g>")
        d.add('<g opacity="0">' + once("opacity", 0, 1, 0.6 + k * 0.18, 0.8)
              + d.text(label.upper(), "mono-b", 11, x0, 134, fill=TEAL if k % 2 == 0 else VIOLET, ls=1.4)
              + d.text(sub, "sans", 13, x0, 158, fill=MUTED) + "</g>")
    return d


# =================================================================== game
def game(demo):
    W, H = 1280, 600
    g1 = demo["games"][0]
    g2 = next(g for g in demo["games"] if g["noise"] and g["held_out"])

    def tell(g):
        picked = next(f"{c} {s}" for c, s, _, ch in g["cands"] if ch)
        return (f"agent {g['sender']} sees the {'held-out ' if g['held_out'] else ''}{g['colour']} {g['shape']}, "
                f"says {g['says']}, " + (f"channel noise turns it into {g['hears']}, " if g["noise"] else "")
                + f"agent {g['receiver']} picks {picked}: {'correct' if g.get('correct') else 'wrong'}")

    d = Doc(W, H, "One round of the referential game",
            f"Two real rounds from the recorded demo. Round 1: {tell(g1)}. Round 2: {tell(g2)}.")
    T, RT = 24, 12
    rnd = random.Random(3)
    d.defs += [radial("gT", TEAL), radial("gC", CORAL), radial("gA", AMBER),
               f'<linearGradient id="tube" x1="0" x2="1"><stop offset="0" stop-color="{TEAL}" stop-opacity="0.5"/>'
               f'<stop offset="0.5" stop-color="{AMBER}" stop-opacity="0.6"/><stop offset="1" stop-color="{VIOLET}" stop-opacity="0.5"/></linearGradient>']
    d.add(card(d))
    d.add(kicker(d, "one round of the game · replayed from results/logs/demo_transcript.txt", 40, 50, num="FIG. 02"))

    # ---------------------------------------------------------- static scaffolding
    def col(x, k, cy, sp):
        return [(x, cy + (i - (k - 1) / 2) * sp) for i in range(k)]

    CY = 300
    S_in, S_hid, S_out = col(300, 6, CY, 34), col(385, 12, CY, 22), col(470, 8, CY, 28)
    R_in, R_hid, R_out = col(845, 14, CY, 19), col(930, 12, CY, 22), col(1005, 1, CY, 0)

    def edges(a, b, stroke=LINE, op=0.6, w=0.6):
        return "".join(f'<line x1="{n(x1)}" y1="{n(y1)}" x2="{n(x2)}" y2="{n(y2)}"/>' for x1, y1 in a for x2, y2 in b)

    d.add(f'<g stroke="{LINE2}" stroke-width="0.6" opacity="0.55">' + edges(S_in, S_hid) + edges(S_hid, S_out)
          + edges(R_in, R_hid) + edges(R_hid, R_out) + "</g>")
    for layer in (S_in, S_hid, S_out, R_in, R_hid, R_out):
        for x, y in layer:
            d.add(f'<circle cx="{n(x)}" cy="{n(y)}" r="5" fill="{PANEL2}" stroke="{LINE2}"/>')
    # sender input legend: colours then shapes
    for i, (x, y) in enumerate(S_in):
        if i < 3:
            d.add(f'<circle cx="{x-22}" cy="{n(y)}" r="4.5" fill="{list(CONCEPT.values())[i]}"/>')
        else:
            d.add(shape_svg(["circle", "square", "triangle"][i - 3], x - 22, y, 5, f'fill="none" stroke="{MUTED}" stroke-width="1.2"'))
    # sender output letters
    for i, (x, y) in enumerate(S_out):
        d.add(d.text("ABCD"[i % 4], "mono", 11, x + 13, y + 4, fill=DIM))
    d.add(d.text("1st", "mono", 9, 512, S_out[1][1] + 4, fill=DIM) + d.text("2nd", "mono", 9, 512, S_out[5][1] + 4, fill=DIM))
    d.add(f'<path d="M505 {n(S_out[0][1]-6)} v{n(S_out[3][1]-S_out[0][1]+12)}" stroke="{LINE2}"/>'
          f'<path d="M505 {n(S_out[4][1]-6)} v{n(S_out[7][1]-S_out[4][1]+12)}" stroke="{LINE2}"/>')
    # receiver input legend
    for i, (x, y) in enumerate(R_in[:8]):
        d.add(d.text("ABCD"[i % 4], "mono", 10, x - 20, y + 3.5, fill=DIM))
    d.add(f'<path d="M808 {n(R_in[0][1]-6)} v{n(R_in[7][1]-R_in[0][1]+12)}" stroke="{LINE2}"/>'
          f'<path d="M808 {n(R_in[8][1]-6)} v{n(R_in[13][1]-R_in[8][1]+12)}" stroke="{LINE2}"/>')
    d.add(d.text("msg", "mono", 9, 800, R_in[3][1] + 12, fill=DIM, anchor="end")
          + d.text("cand", "mono", 9, 800, R_in[10][1] + 12, fill=DIM, anchor="end"))
    # channel tube
    d.add(f'<rect x="548" y="{CY-26}" width="224" height="52" rx="26" fill="{PANEL}" stroke="url(#tube)" stroke-width="1.2"/>')
    for _ in range(26):  # static noise sparks
        x, y = rnd.uniform(565, 755), rnd.uniform(CY - 18, CY + 18)
        xs = ";".join(n(x + rnd.uniform(-6, 6)) for _ in range(6)) + f";{n(x)}"
        d.add(f'<circle cx="{n(x)}" cy="{n(y)}" r="1.1" fill="{AMBER}" opacity="0.5">'
              f'{loop("cx", xs, round(rnd.uniform(0.6, 1.4), 2))}{loop("opacity", "0.6;0.05;0.4;0.6", round(rnd.uniform(0.5, 1.2), 2))}</circle>')
    d.add(d.text("each symbol flips with p = 0.10", "mono", 10, 660, CY + 48, fill=DIM, anchor="middle"))

    labels = [(135, "CONCEPT", ""), (385, "SENDER", "6 → 12 → 8"), (660, "NOISY CHANNEL", "2 symbols"),
              (925, "RECEIVER", "14 → 12 → 1"), (1150, "CANDIDATES", "pick 1 of 3")]
    for x, a, b in labels:
        d.add(d.text(a, "mono-b", 11, x, 520, fill=MUTED, anchor="middle", ls=1.6)
              + d.text(b, "mono", 11, x, 540, fill=DIM, anchor="middle"))
        d.add(f'<rect x="{x-14}" y="500" width="28" height="1" fill="{LINE2}"/>')

    # ---------------------------------------------------------- one round
    def rnd_round(g, t0, seed):
        rr = random.Random(seed)
        A = lambda t: t0 + t  # noqa: E731
        win = lambda a, b, f=0.25, hi=1: fade(T, A(a), A(b), f, 0, hi)  # noqa: E731
        good = g.get("correct")
        accent = TEAL if good else CORAL
        out = []
        # round badge
        title = f"ROUND {1 if t0 == 0 else 2} · " + ("TRAINING CONCEPT" if not g["held_out"] else "HELD-OUT CONCEPT")
        out.append(f'<g opacity="0">{win(0, RT - 0.4)}'
                   + d.text(title, "mono-b", 11, W - 40, 50, fill=AMBER if g["held_out"] else TEAL, anchor="end", ls=1.5)
                   + d.text(f"agent {g['sender']} → agent {g['receiver']}", "mono", 11, W - 40, 70, fill=DIM, anchor="end")
                   + "</g>")
        # concept card
        c = CONCEPT[g["colour"]]
        held = g["held_out"]
        dash55 = ' stroke-dasharray="5 5"' if held else ""
        out.append(f'<g opacity="0">{win(0.1, RT - 0.4)}'
                   f'<rect x="50" y="180" width="170" height="236" rx="18" fill="{PANEL}" stroke="{AMBER if held else LINE2}"{dash55}/>'
                   + d.text(f"agent {g['sender']} sees", "mono", 10, 135, 210, fill=DIM, anchor="middle", ls=0.6)
                   + f'<circle cx="135" cy="290" r="62" fill="url(#gT)" opacity="0.35"/>'
                   + shape_svg(g["shape"], 135, 292, 42, f'fill="{c}"')
                   + d.text(g["colour"], "serif-i", 24, 135, 376, fill=INK, anchor="middle")
                   + d.text(g["shape"], "serif-i", 24, 135, 400, fill=MUTED, anchor="middle")
                   + (d.text("HELD OUT", "mono-b", 9, 135, 432, fill=AMBER, anchor="middle", ls=1.5) if held else "")
                   + "</g>")
        # sender forward pass
        ci = ["red", "green", "blue"].index(g["colour"])
        si = 3 + ["circle", "square", "triangle"].index(g["shape"])
        hot_in = [S_in[ci], S_in[si]]
        hid = rr.sample(range(12), 5)
        w1, w2 = "ABCD".index(g["says"][0]), 4 + "ABCD".index(g["says"][1])
        out.append(f'<g opacity="0" stroke="{TEAL}" stroke-width="1">{win(0.8, 2.6, 0.2, 0.8)}' + edges(hot_in, S_hid) + "</g>")
        out.append(f'<g opacity="0" stroke="{TEAL}" stroke-width="1">{win(1.6, 3.2, 0.2, 0.8)}'
                   + edges([S_hid[h] for h in hid], [S_out[w1], S_out[w2]]) + "</g>")
        for x, y in hot_in:
            out.append(f'<circle cx="{n(x)}" cy="{n(y)}" r="5" fill="{TEAL}" opacity="0">{win(0.8, 3.4)}</circle>')
        for k, h in enumerate(hid):
            x, y = S_hid[h]
            out.append(f'<circle cx="{n(x)}" cy="{n(y)}" r="5" fill="{TEAL}" opacity="0">{win(1.4 + k*0.05, 3.4, 0.2, 0.4 + 0.12*k)}</circle>')
        for w in (w1, w2):
            x, y = S_out[w]
            out.append(f'<circle cx="{n(x)}" cy="{n(y)}" r="14" fill="url(#gT)" opacity="0">{win(2.3, 3.6)}</circle>'
                       f'<circle cx="{n(x)}" cy="{n(y)}" r="5" fill="{TEAL}" opacity="0">{win(2.3, 3.6)}</circle>')
        # message chips travel through the channel
        heard = g["hears"]
        for k in range(2):
            ox = -19 + k * 38
            flipped = g["says"][k] != heard[k]
            path = [(A(3.0), f"{560+ox} {CY}"), (A(3.3), f"{585+ox} {CY}"), (A(5.4), f"{735+ox} {CY}"), (A(5.9), f"{745+ox} {CY}")]
            chip_stroke = accent if not flipped else CORAL
            body = (f'<rect x="-15" y="-15" width="30" height="30" rx="8" fill="{BG}" stroke="{TEAL}" stroke-width="1.3">'
                    + (tl("stroke", T, [(A(4.25), TEAL), (A(4.3), CORAL)]) if flipped else "") + "</rect>")
            said = d.glyphs(g["says"][k], "mono-b", 16, 0, 6, "middle")
            body += f'<g fill="{INK}">' + "".join(u for u, *_ in said)
            if flipped:
                body += tl("opacity", T, [(A(4.0), 1), (A(4.05), 0), (A(4.1), 1), (A(4.15), 0), (A(4.2), 1), (A(4.25), 0), (A(RT), 0), (A(RT) + 0.01 if t0 else T, 1)])
            body += "</g>"
            if flipped:
                for j, L in enumerate("DCA"):
                    gl = d.glyphs(L if L != heard[k] else "D", "mono-b", 16, 0, 6, "middle")
                    tt = 4.02 + j * 0.06
                    body += (f'<g fill="{AMBER}" opacity="0">{tl("opacity", T, [(A(tt), 0), (A(tt+0.01), 1), (A(tt+0.05), 1), (A(tt+0.06), 0)])}'
                             + "".join(u for u, *_ in gl) + "</g>")
                gl = d.glyphs(heard[k], "mono-b", 16, 0, 6, "middle")
                body += (f'<g fill="{CORAL}" opacity="0">{tl("opacity", T, [(A(4.24), 0), (A(4.26), 1), (A(RT - 0.4), 1), (A(RT - 0.1), 0)])}'
                         + "".join(u for u, *_ in gl) + "</g>")
                body += (f'<g opacity="0">{tl("opacity", T, [(A(4.3), 0), (A(4.5), 1), (A(5.6), 1), (A(5.9), 0)])}'
                         f'<circle r="26" fill="url(#gC)"/></g>')
            out.append(f'<g opacity="0" transform="translate({510+ox} {CY})">{tlt("translate", T, path)}{win(3.0, RT - 0.5)}{body}</g>')
        # noise callout
        if g["noise"]:
            out.append(f'<g opacity="0">{win(4.3, 7.5)}'
                       + d.text(f"noise: {g['says']} → {heard}", "mono-b", 11, 660, CY - 40, fill=CORAL, anchor="middle", ls=0.5)
                       + "</g>")
        else:
            out.append(f'<g opacity="0">{win(5.2, 7.5)}'
                       + d.text(f"arrived intact: {heard}", "mono", 11, 660, CY - 40, fill=TEAL, anchor="middle", ls=0.5)
                       + "</g>")
        # receiver: message inputs
        h1, h2 = "ABCD".index(heard[0]), 4 + "ABCD".index(heard[1])
        for idx in (h1, h2):
            x, y = R_in[idx]
            out.append(f'<circle cx="{n(x)}" cy="{n(y)}" r="5" fill="{TEAL}" opacity="0">{win(5.8, RT - 1.2)}</circle>')
        # three scoring passes
        cy0 = [190, 300, 410]
        best = max(range(3), key=lambda i: g["cands"][i][2])
        for i, (cc, cs, score, chosen) in enumerate(g["cands"]):
            p0 = 6.2 + i * 1.0
            feats = [8 + ["red", "green", "blue"].index(cc), 11 + ["circle", "square", "triangle"].index(cs)]
            feats = [min(f, 13) for f in feats]
            out.append(f'<g opacity="0" stroke="{VIOLET}" stroke-width="1">{win(p0, p0 + 0.8, 0.15, 0.7)}'
                       + edges([R_in[h1], R_in[h2]] + [R_in[f] for f in feats], R_hid) + edges(R_hid, R_out) + "</g>")
            for f in feats:
                x, y = R_in[f]
                out.append(f'<circle cx="{n(x)}" cy="{n(y)}" r="5" fill="{VIOLET}" opacity="0">{win(p0, p0 + 0.8, 0.15)}</circle>')
            x, y = R_out[0]
            out.append(f'<circle cx="{n(x)}" cy="{n(y)}" r="16" fill="url(#gT)" opacity="0">{win(p0 + 0.4, p0 + 0.8, 0.12)}</circle>')
            # candidate card
            yy = cy0[i]
            is_target = (cc, cs) == (g["colour"], g["shape"])
            col_c = CONCEPT[cc]
            card_m = (f'<rect x="1050" y="{yy-44}" width="200" height="88" rx="14" fill="{PANEL}" stroke="{LINE2}"/>'
                      + shape_svg(cs, 1078, yy - 14, 13, f'fill="{col_c}"')
                      + d.text(f"{cc} {cs}", "sans", 13, 1100, yy - 9, fill=INK)
                      + f'<rect x="1066" y="{yy+16}" width="168" height="2" rx="1" fill="{LINE}"/>'
                      + f'<rect x="1149.5" y="{yy+8}" width="1" height="18" fill="{LINE2}"/>')
            if is_target:
                card_m += d.text("TARGET", "mono-b", 8.5, 1234, yy - 26, fill=AMBER, anchor="end", ls=1.2)
            out.append(f'<g opacity="0">{win(5.9 + i*0.12, RT - 0.4)}{card_m}</g>')
            # score bar centred on 0
            wv = max(min(score * 16, 80), -80)
            bx = 1150 if wv >= 0 else 1150 + wv
            bar_c = VIOLET
            out.append(f'<rect x="{n(bx)}" y="{yy+12}" height="10" rx="3" fill="{bar_c}" width="0" opacity="0">'
                       + tl("width", T, [(A(p0 + 0.4), 0), (A(p0 + 0.9), n(abs(wv))), (A(RT - 0.4), n(abs(wv))), (A(RT - 0.1), 0)])
                       + (tl("x", T, [(A(p0 + 0.4), 1150), (A(p0 + 0.9), n(bx))]) if wv < 0 else "")
                       + win(p0 + 0.4, RT - 0.4, 0.1) + "</rect>")
            out.append(f'<g opacity="0">{win(p0 + 0.7, RT - 0.4)}'
                       + d.text(f"{score:+.3f}", "mono", 11, 1236, yy + 40, fill=MUTED, anchor="end") + "</g>")
            if chosen:
                out.append(f'<rect x="1046" y="{yy-48}" width="208" height="96" rx="17" fill="none" stroke="{accent}" stroke-width="2" opacity="0">'
                           f'{win(9.4, RT - 0.4)}</rect>')
                out.append(f'<g opacity="0">{win(9.5, RT - 0.4)}'
                           + d.text("chosen", "mono-b", 9, 1066, yy + 40, fill=accent, ls=1.2) + "</g>")
        verdict = "CORRECT" if good else "WRONG"
        vw = d.measure(verdict, "mono-b", 13, 2) + 36
        out.append(f'<g opacity="0">{win(9.8, RT - 0.4)}'
                   f'<rect x="{n(1150 - vw/2)}" y="460" width="{n(vw)}" height="30" rx="15" fill="{accent}" fill-opacity="0.12" stroke="{accent}"/>'
                   + d.text(verdict, "mono-b", 13, 1150, 480, fill=accent, anchor="middle", ls=2) + "</g>")
        return out

    d.add(*rnd_round(g1, 0, 11))
    d.add(*rnd_round(g2, RT, 12))
    # progress bar of the two rounds
    d.add(f'<rect x="40" y="568" width="{W-80}" height="2" rx="1" fill="{LINE}"/>'
          f'<rect x="40" y="568" width="0" height="2" rx="1" fill="{TEAL}">{loop("width", f"0;{W-80}", T)}</rect>')
    return d


# =================================================================== world
def world():
    W, H = 640, 480
    d = Doc(W, H, "The world: 9 concepts", "A 3x3 board of colour x shape concepts rotates in 3D. The three diagonal "
            "concepts (red circle, green square, blue triangle) are held out: never seen during training.")
    d.defs += [radial("gA", AMBER, ((0, 0.6), (0.5, 0.15), (1, 0))), radial("sh", "#000", ((0, 0.6), (1, 0)))]
    d.add(card(d))
    d.add(kicker(d, "the world · colour × shape", 32, 44, num="FIG. 03"))
    S, half, CX, CY = 100, 44, 320, 238
    F, T = 60, 16
    colours, shapes = ["red", "green", "blue"], ["circle", "square", "triangle"]
    pitch = 0.62

    def P(x, y, z, fr):
        yaw = 0.55 * math.sin(2 * math.pi * fr / F)
        return project(rot_x(rot_y((x, y, z), yaw), pitch), CX, CY, 1000, 1000)

    tiles, sprites = [], []
    order = sorted(((r, c) for r in range(3) for c in range(3)), key=lambda rc: rc[0])
    for r, c in order:
        X, Z = (c - 1) * S, (1 - r) * S
        held = r == c
        ds, tr, sc, shx, shy = [], [], [], [], []
        for fr in range(F + 1):
            pts = [P(X + dx, 0, Z + dz, fr) for dx, dz in ((-half, -half), (half, -half), (half, half), (-half, half))]
            ds.append("M" + " L".join(f"{n(x)} {n(y)}" for x, y, _ in pts) + "Z")
            x, y, s = P(X, -30, Z, fr)
            tr.append(f"{n(x)} {n(y)}")
            sc.append(n2(s))
            x0, y0, s0 = P(X, 0, Z, fr)
            shx.append(f"{n(x0)} {n(y0)}")
        dur = f'dur="{T}s" repeatCount="indefinite"'
        stroke = f'stroke="{AMBER}" stroke-dasharray="5 4"' if held else f'stroke="{LINE2}"'
        tiles.append(f'<path d="{ds[0]}" fill="{PANEL2 if not held else "#1A1608"}" {stroke} stroke-width="1.2">'
                     f'<animate attributeName="d" values="{";".join(ds)}" {dur}/>'
                     + (f'<animate attributeName="stroke-dashoffset" values="0;-18" dur="1.2s" repeatCount="indefinite"/>' if held else "")
                     + "</path>")
        colr = CONCEPT[colours[r]]
        bob = (f'<animateTransform attributeName="transform" type="translate" values="0 0;0 -7;0 0" dur="2.6s" '
               f'begin="{r*0.4}s" repeatCount="indefinite"/>') if held else ""
        body = (f'<ellipse cx="0" cy="30" rx="22" ry="7" fill="url(#sh)"/>'
                + (f'<circle r="34" fill="url(#gA)"/>' if held else "")
                + f'<g>{bob}'
                + (shape_svg(shapes[c], 0, 0, 20, f'fill="{colr}" fill-opacity="0.12" stroke="{colr}" stroke-width="2" stroke-dasharray="4 3"')
                   if held else shape_svg(shapes[c], 0, 0, 20, f'fill="{colr}"'))
                + "</g>")
        sprites.append(f'<g transform="translate({tr[0]})"><animateTransform attributeName="transform" type="translate" '
                       f'values="{";".join(tr)}" {dur}/><g><animateTransform attributeName="transform" type="scale" '
                       f'values="{";".join(sc)}" {dur}/>{body}</g></g>')
    # labels that ride with the board
    lab = []
    for c in range(3):
        tr = []
        for fr in range(F + 1):
            x, y, _ = P((c - 1) * S, 0, -1.72 * S, fr)
            tr.append(f"{n(x)} {n(y)}")
        lab.append(f'<g transform="translate({tr[0]})"><animateTransform attributeName="transform" type="translate" '
                   f'values="{";".join(tr)}" dur="{T}s" repeatCount="indefinite"/>'
                   + d.text(shapes[c], "mono", 11, 0, 4, fill=MUTED, anchor="middle", ls=0.6) + "</g>")
    for r in range(3):
        tr = []
        for fr in range(F + 1):
            x, y, _ = P(-1.62 * S, 0, (1 - r) * S, fr)
            tr.append(f"{n(x)} {n(y)}")
        lab.append(f'<g transform="translate({tr[0]})"><animateTransform attributeName="transform" type="translate" '
                   f'values="{";".join(tr)}" dur="{T}s" repeatCount="indefinite"/>'
                   + d.text(colours[r], "mono", 11, 0, 4, fill=CONCEPT[colours[r]], anchor="end", ls=0.6) + "</g>")
    d.add(*tiles, *lab, *sprites)
    d.add(f'<rect x="32" y="424" width="12" height="12" rx="3" fill="{PANEL2}" stroke="{LINE2}"/>'
          + d.text("6 training concepts", "sans", 13, 52, 435, fill=MUTED)
          + f'<rect x="212" y="424" width="12" height="12" rx="3" fill="#1A1608" stroke="{AMBER}" stroke-dasharray="3 2"/>'
          + d.text("3 held out: never a target or candidate in training", "sans", 13, 232, 435, fill=MUTED))
    return d


# =================================================================== conditions
def conditions(res=None):
    W, H = 640, 480
    d = Doc(W, H, "The 2x2 design", "Four conditions cross partner topology (restricted to fixed groups, or mixed) "
            "with training noise (0.00 or 0.10). Each card animates which pairs of agents play.")
    d.add(card(d))
    d.add(kicker(d, "the 2 × 2 design", 32, 44, num="FIG. 04"))
    rnd = random.Random(5)
    x0, y0, cw, chh, gap = 86, 104, 262, 148, 14
    d.add(d.text("TRAINING NOISE  0.00", "mono", 10, x0 + cw / 2, 88, fill=DIM, anchor="middle", ls=1.2)
          + d.text("TRAINING NOISE  0.10", "mono", 10, x0 + cw * 1.5 + gap, 88, fill=AMBER, anchor="middle", ls=1.2))
    for k, lab in enumerate(["RESTRICTED", "MIXED"]):
        cy = y0 + chh / 2 + k * (chh + gap)
        d.add(f'<g transform="translate(60 {n(cy)}) rotate(-90)">'
              + d.text(lab + " PARTNERS", "mono", 10, 0, 0, fill=DIM, anchor="middle", ls=1.2) + "</g>")
    agree = {"RC": 0.1357, "RN": 0.1627, "MC": 0.2675, "MN": 0.2286}
    if res:
        agree = {c: res["cond"][c]["agree_all"][0] for c in agree}
    T = 7.2
    for row, topo in enumerate(["restricted", "mixed"]):
        for colm, noise in enumerate([0.0, 0.1]):
            code = ("R" if topo == "restricted" else "M") + ("C" if noise == 0 else "N")
            x, y = x0 + colm * (cw + gap), y0 + row * (chh + gap)
            cc = COND[code]
            d.add(f'<rect x="{x}" y="{y}" width="{cw}" height="{chh}" rx="16" fill="{PANEL}" stroke="{LINE2}"/>')
            d.add(d.text(code, "serif", 52, x + 20, y + 62, fill=cc))
            d.add(d.text(f"{topo} · {'clean' if noise == 0 else 'noisy'}", "mono", 10, x + 22, y + 84, fill=MUTED, ls=0.5))
            a = agree[code]
            d.add(d.text("agreement", "mono", 9, x + 22, y + 116, fill=DIM, ls=0.8)
                  + d.text(f"{a:.3f}", "mono-b", 11, x + 118, y + 116, fill=INK, anchor="end")
                  + f'<rect x="{x+22}" y="{y+124}" width="96" height="3" rx="1.5" fill="{LINE}"/>'
                  + f'<rect x="{x+22}" y="{y+124}" width="0" height="3" rx="1.5" fill="{cc}">'
                  + once("width", 0, n(96 * a / 0.3), 0.6 + row * 0.3 + colm * 0.15, 1.6) + "</rect>")
            # mini network
            ncx, ncy, rad = x + 190, y + 76, 46
            pos = []
            for i in range(8):
                ang = math.pi / 2 + (i + 0.5) * (2 * math.pi / 8) if i < 4 else math.pi / 2 + (i + 0.5) * (2 * math.pi / 8)
                pos.append((ncx + rad * math.cos(ang), ncy + rad * math.sin(ang)))
            pairs = []
            for k in range(14):
                if topo == "restricted":
                    g = rnd.choice([0, 4])
                    a_, b_ = rnd.sample(range(g, g + 4), 2)
                else:
                    a_, b_ = rnd.sample(range(8), 2)
                    if k % 2 == 0:
                        a_, b_ = rnd.randrange(4), rnd.randrange(4, 8)
                pairs.append((a_, b_))
            noisy_k = {3, 10} if noise else set()
            for k, (a_, b_) in enumerate(pairs):
                t0 = k * T / 14
                (ax, ay), (bx, by) = pos[a_], pos[b_]
                ecol = CORAL if k in noisy_k else cc
                dash = ' stroke-dasharray="2 3"' if k in noisy_k else ""
                d.add(f'<line x1="{n(ax)}" y1="{n(ay)}" x2="{n(bx)}" y2="{n(by)}" stroke="{ecol}" stroke-width="1.5"{dash} opacity="0">'
                      + tl("opacity", T, [(t0, 0), (t0 + 0.1, 0.9), (t0 + 0.7, 0.9), (t0 + 1.1, 0)]) + "</line>")
                d.add(f'<circle r="2.6" fill="{ecol}" opacity="0" cx="{n(ax)}" cy="{n(ay)}">'
                      + tl("cx", T, [(t0, n(ax)), (t0 + 0.7, n(bx))]) + tl("cy", T, [(t0, n(ay)), (t0 + 0.7, n(by))])
                      + tl("opacity", T, [(t0, 0), (t0 + 0.05, 1), (t0 + 0.7, 1), (t0 + 0.8, 0)]) + "</circle>")
            if topo == "restricted":
                d.add(f'<path d="M{n(ncx)} {n(ncy-rad-12)} V{n(ncy+rad+12)}" stroke="{LINE2}" stroke-dasharray="2 4"/>')
            for i, (px, py) in enumerate(pos):
                gc = TEAL if i < 4 else VIOLET
                d.add(f'<circle cx="{n(px)}" cy="{n(py)}" r="5" fill="{PANEL}" stroke="{gc}" stroke-width="1.5"/>')
            if noise:
                d.add(f'<rect x="{x+1}" y="{y+1}" width="{cw-2}" height="2" fill="{AMBER}" opacity="0.18">'
                      + loop("y", f"{y+2};{y+chh-4};{y+2}", 3.6, colm * 0.5) + "</rect>")
    d.add(d.text("agreement = share of agent pairs that send the same message for a concept (all pairs, clean test).",
                 "sans", 11.5, 32, 446, fill=DIM))
    return d


# =================================================================== results
def smooth(pts):
    """Catmull-Rom through pts -> cubic Bezier path."""
    out = f"M{n(pts[0][0])} {n(pts[0][1])}"
    for i in range(len(pts) - 1):
        p0 = pts[i - 1] if i else pts[i]
        p1, p2 = pts[i], pts[i + 1]
        p3 = pts[i + 2] if i + 2 < len(pts) else p2
        c1 = (p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6)
        out += f" C{n(c1[0])} {n(c1[1])} {n(c2[0])} {n(c2[1])} {n(p2[0])} {n(p2[1])}"
    return out


def results(res):
    W, H = 1280, 640
    cur, cond, inter = res["curves"], res["cond"], res["inter"]
    d = Doc(W, H, "Results: familiar concepts learned, held-out concepts at chance",
            "Mean within-group accuracy over 5 seeds per condition across 20,000 generations, clean channel. "
            "Training accuracy rises to 0.79 to 0.90. Held-out accuracy stays near chance (one third) in every condition.")
    d.defs.append('<clipPath id="reveal"><rect x="0" y="0" width="0" height="640">'
                  + tl("width", 14, [(0.6, 96), (6.6, 900), (13.2, 900), (13.21, 96)]) + "</rect></clipPath>")
    d.defs.append(f'<linearGradient id="scan" x1="0" x2="1"><stop offset="0" stop-color="{TEAL}" stop-opacity="0"/>'
                  f'<stop offset="1" stop-color="{TEAL}" stop-opacity="0.25"/></linearGradient>')
    d.add(card(d))
    d.add(kicker(d, "what happened · results/main_g20000, 20 runs, clean test channel", 40, 50, num="FIG. 05"))
    X0, X1, Y0, Y1 = 96, 860, 560, 110
    lo, hi = 0.2, 1.0
    X = lambda g: X0 + (X1 - X0) * g / 20000  # noqa: E731
    Y = lambda v: Y0 - (Y0 - Y1) * (v - lo) / (hi - lo)  # noqa: E731
    for v in (0.2, 0.4, 0.6, 0.8, 1.0):
        d.add(f'<line x1="{X0}" x2="{X1}" y1="{n(Y(v))}" y2="{n(Y(v))}" stroke="{LINE}"/>'
              + d.text(f"{v:.1f}", "mono", 11, X0 - 14, Y(v) + 4, fill=DIM, anchor="end"))
    for g in range(0, 20001, 5000):
        d.add(d.text(f"{g:,}" if g else "0", "mono", 11, X(g), Y0 + 26, fill=DIM, anchor="middle"))
    d.add(d.text("generation", "mono", 11, X1, Y0 + 48, fill=DIM, anchor="end", ls=0.8)
          + d.text("accuracy (within-group pairs)", "mono", 11, X0 - 40, Y1 - 24, fill=DIM, ls=0.8))
    # chance line
    yc = Y(1 / 3)
    d.add(f'<line x1="{X0}" x2="{X1}" y1="{n(yc)}" y2="{n(yc)}" stroke="{AMBER}" stroke-dasharray="6 5" stroke-opacity="0.8">'
          f'<animate attributeName="stroke-dashoffset" values="0;-22" dur="1.4s" repeatCount="indefinite"/></line>'
          + d.text("chance = 1/3", "mono-b", 11, X1 - 4, yc + 20, fill=AMBER, anchor="end", ls=0.6))
    plot = ['<g clip-path="url(#reveal)">']
    # held-out band across all 20 runs
    gs = cur["RC"]["gen"]
    lo_b = [min(cur[c]["unseen_min"][i] for c in cur) for i in range(len(gs))]
    hi_b = [max(cur[c]["unseen_max"][i] for c in cur) for i in range(len(gs))]
    band = "M" + " L".join(f"{n(X(g))} {n(Y(v))}" for g, v in zip(gs, hi_b)) + " L" + \
           " L".join(f"{n(X(g))} {n(Y(v))}" for g, v in reversed(list(zip(gs, lo_b)))) + "Z"
    plot.append(f'<path d="{band}" fill="{CORAL}" fill-opacity="0.07" stroke="{CORAL}" stroke-opacity="0.18"/>')
    for c in ("RC", "RN", "MC", "MN"):
        col = COND[c]
        tr = [(X(g), Y(v)) for g, v in zip(gs, cur[c]["train"])]
        un = [(X(g), Y(v)) for g, v in zip(gs, cur[c]["unseen"])]
        plot.append(f'<path d="{smooth(tr)}" fill="none" stroke="{col}" stroke-width="2.6" stroke-linecap="round"/>')
        plot.append(f'<path d="{smooth(un)}" fill="none" stroke="{col}" stroke-width="1.6" stroke-dasharray="4 4" stroke-opacity="0.85"/>')
    plot.append("</g>")
    d.add(*plot)
    # scanner
    d.add(f'<g opacity="0">{fade(14, 0.6, 6.4, 0.2)}<rect x="0" y="{Y1}" width="60" height="{Y0-Y1}" fill="url(#scan)">'
          + tl("x", 14, [(0.6, 36), (6.6, 840)]) + "</rect></g>")
    # end labels
    ends = sorted(((cur[c]["train"][-1], c) for c in cur), reverse=True)
    ly = [Y(v) for v, _ in ends]
    for i in range(1, len(ly)):
        ly[i] = max(ly[i], ly[i - 1] + 17)
    for (v, c), yy in zip(ends, ly):
        d.add(f'<g opacity="0">{fade(14, 6.2 + 0.1 * "RC RN MC MN".split().index(c), 13.2, 0.3)}'
              f'<circle cx="{X1}" cy="{n(Y(v))}" r="4" fill="{COND[c]}"/>'
              + d.text(f"{c} {v:.2f}", "mono-b", 11, X1 + 12, yy + 4, fill=COND[c]) + "</g>")
    d.add(f'<g opacity="0">{fade(14, 6.8, 13.2, 0.4)}'
          + d.text("training concepts", "serif-i", 24, X(11800), Y(0.655), fill=INK)
          + d.text("mean of 5 seeds per condition", "mono", 10, X(11800), Y(0.655) + 18, fill=DIM)
          + d.text("held-out concepts, never seen", "serif-i", 24, X(11800), Y(0.545), fill=CORAL)
          + d.text("band = min–max of all 20 runs", "mono", 10, X(11800), Y(0.545) + 18, fill=DIM)
          + "</g>")
    # ---- right panel
    PX = 952
    d.add(f'<rect x="{PX-24}" y="96" width="{W-PX-16}" height="480" rx="18" fill="{PANEL}" stroke="{LINE}"/>')
    d.add(d.text("FINAL GENERATION", "mono-b", 11, PX, 128, fill=MUTED, ls=1.5)
          + d.text("train", "mono", 10, PX + 168, 152, fill=DIM, anchor="end")
          + d.text("held-out", "mono", 10, PX + 268, 152, fill=DIM, anchor="end"))
    for i, c in enumerate(("RC", "RN", "MC", "MN")):
        y = 182 + i * 32
        tw, uw = cond[c]["train_within"][0], cond[c]["unseen_within"][0]
        d.add(f'<g opacity="0">{once("opacity", 0, 1, 0.4 + 0.15 * i, 0.6)}'
              f'<rect x="{PX}" y="{y-10}" width="10" height="10" rx="3" fill="{COND[c]}"/>'
              + d.text(c, "mono-b", 13, PX + 20, y, fill=INK)
              + d.text(f"{tw:.3f}", "mono", 13, PX + 168, y, fill=INK, anchor="end")
              + d.text(f"{uw:.3f}", "mono", 13, PX + 268, y, fill=CORAL, anchor="end") + "</g>")
    iu = inter["unseen_within"]
    delta, sd, pos, nn = float(iu["delta_of_means"]), float(iu["paired_sd"]), iu["n_positive"], iu["n"]
    d.add(f'<rect x="{PX}" y="318" width="{W-PX-40}" height="1" fill="{LINE}"/>')
    d.add(d.text("MIXING × NOISE INTERACTION", "mono-b", 11, PX, 346, fill=MUTED, ls=1.5)
          + d.text(f"Δ = {delta:+.2f}", "serif", 52, PX, 402, fill=INK)
          + d.text(f"± {sd:.2f}", "serif-i", 30, PX + d.measure(f"Δ = {delta:+.2f}", "serif", 52) + 10, 402, fill=MUTED)
          + d.text(f"(MN−RN) − (MC−RC), held-out · {pos}/{nn} seeds > 0", "mono", 10, PX, 426, fill=DIM))
    d.add(d.text("Familiar concepts: learned.", "serif-i", 22, PX, 476, fill=TEAL)
          + d.text("Unseen concepts: still at chance.", "serif-i", 22, PX, 502, fill=CORAL)
          + d.text("No interaction detectable. A null result,", "sans", 12, PX, 534, fill=MUTED)
          + d.text("reported as one.", "sans", 12, PX, 552, fill=MUTED))
    main = [r for r in res["summary"] if float(r["test_noise"]) == 0]
    pre = [r for r in res["summary_g120"] if float(r["test_noise"]) == 0]
    gm = sum(r["gate_train_ge_0_80"] == "1" for r in main)
    gp = sum(r["gate_train_ge_0_80"] == "1" for r in pre)
    d.add(d.text(f"{gm} / {len(main)} runs passed the 0.80 learning gate at 20,000 generations · "
                 f"{gp} / {len(pre)} at the preregistered 120",
                 "mono", 11, X0 - 56, 616, fill=DIM))
    return d


# =================================================================== terminal
def terminal(demo):
    lines = demo["lines"]
    W = 1280
    i5 = next(k for k, l in enumerate(lines) if l.startswith("5) Evolution"))
    show = lines[0:2] + lines[2:7] + [""] + lines[i5:i5 + 22]
    LH, FS, TOP = 19.5, 13.5, 92
    H = int(TOP + LH * (len(show) + 1) + 40)
    d = Doc(W, H, "Terminal replay of ./koinesis --demo",
            "The recorded demo run: within-group training accuracy climbs from 0.344 to 0.856 over 20,000 generations "
            "while held-out accuracy stays near chance, ending at 0.323.")
    T = 18
    d.add(card(d))
    d.add(f'<rect x="0.5" y="0.5" width="{W-1}" height="44" rx="22" fill="{PANEL}"/>'
          f'<rect x="0.5" y="24" width="{W-1}" height="21" fill="{PANEL}"/><rect x="0" y="44" width="{W}" height="1" fill="{LINE}"/>')
    for k, c in enumerate(("#FF5F57", "#FEBC2E", "#28C840")):
        d.add(f'<circle cx="{28+k*20}" cy="22" r="6" fill="{c}" opacity="0.85"/>')
    d.add(d.text("koinesis — results/logs/demo_transcript.txt", "mono", 11.5, W / 2, 26, fill=DIM, anchor="middle"))
    X0 = 40
    cw = d.measure("0", "mono", FS)

    def segs(line):
        import re
        m = re.match(r"(\s+gen\s+)(\d+)(\s+train \[)(#+)(\.*)(\] )([\d.]+)(\s+held-out \[)(#+)(\.*)(\] )([\d.]+)(.*)", line)
        if m:
            g = m.groups()
            cols = [MUTED, INK, MUTED, TEAL, DIM, MUTED, TEAL, MUTED, CORAL, DIM, MUTED, CORAL, DIM]
            return list(zip(g, cols))
        if line.startswith("$"):
            return [("$ ", TEAL), (line[2:], INK)]
        if line.startswith("#"):
            return [(line, DIM)]
        if line.startswith("5)"):
            return [(line, AMBER)]
        if line.startswith("="):
            return [(line, LINE2)]
        return [(line, MUTED)]

    # command typing
    cmd = show[0]
    y = TOP
    gl = []
    col_i = 0
    for text, col in segs(cmd):
        for ch in text:
            if not ch.isspace():
                u = d.glyphs(ch, "mono", FS, X0 + col_i * cw, y)[0][0]
                gl.append((u, col_i, col))
            col_i += 1
    ncmd = col_i
    t_type0, t_type1 = 0.4, 2.2
    for u, ci, col in gl:
        t = t_type0 + (t_type1 - t_type0) * ci / ncmd
        d.add(f'<g fill="{col}" opacity="0">{tl("opacity", T, [(t, 0), (t + 0.01, 1), (T - 0.6, 1), (T - 0.2, 0)])}{u}</g>')
    # cursor
    cur_x = [(t_type0 + (t_type1 - t_type0) * k / ncmd, n(X0 + k * cw)) for k in range(0, ncmd + 1, 4)]
    d.add(f'<rect x="{X0}" y="{y-FS+2}" width="{n(cw)}" height="{FS+3}" fill="{TEAL}" opacity="0.8">'
          + tl("x", T, cur_x) + tl("opacity", T, [(0, 0.8), (t_type1 + 0.3, 0.8), (t_type1 + 0.31, 0)]) + "</rect>")
    # output lines
    t_line = t_type1 + 0.5
    for li, line in enumerate(show[1:], start=1):
        y = TOP + li * LH
        if li >= 9:
            t = t_line + 0.6 + (li - 9) * 0.33
        else:
            t = t_line + li * 0.05
        parts = []
        col_i = 0
        for text, col in segs(line):
            chars = []
            for ch in text:
                if not ch.isspace():
                    chars.append(d.glyphs(ch, "mono", FS, X0 + col_i * cw, y)[0][0])
                col_i += 1
            if chars:
                parts.append(f'<g fill="{col}">' + "".join(chars) + "</g>")
        if parts:
            d.add(f'<g opacity="0">{tl("opacity", T, [(t, 0), (t + 0.12, 1), (T - 0.6, 1), (T - 0.2, 0)])}{"".join(parts)}</g>')
        last_t, last_y = t, y
    # annotations on the final generation row
    ax = X0 + cw * 104
    fin = show[-1]
    import re
    m = re.search(r"train \[[#.]+\] ([\d.]+)\s+held-out \[[#.]+\] ([\d.]+)", fin)
    tr_v, ho_v = m.group(1), m.group(2)
    for k, (txt, col) in enumerate(((f"familiar concepts → {tr_v}", TEAL), (f"held-out → {ho_v} ≈ chance", CORAL))):
        yy = last_y - 52 + k * 34
        w = d.measure(txt, "mono-b", 12, 0.4) + 28
        d.add(f'<g opacity="0">{tl("opacity", T, [(last_t + 0.4 + k*0.3, 0), (last_t + 0.8 + k*0.3, 1), (T - 0.6, 1), (T - 0.2, 0)])}'
              f'<rect x="{n(ax)}" y="{n(yy-17)}" width="{n(w)}" height="26" rx="13" fill="{col}" fill-opacity="0.1" stroke="{col}" stroke-opacity="0.6"/>'
              + d.text(txt, "mono-b", 12, ax + 14, yy + 1, fill=col, ls=0.4) + "</g>")
    # trailing prompt + blinking cursor
    y = TOP + len(show) * LH
    d.add(f'<g opacity="0">{tl("opacity", T, [(last_t + 0.3, 0), (last_t + 0.31, 1), (T - 0.6, 1), (T - 0.2, 0)])}'
          + d.text("$", "mono", FS, X0, y, fill=TEAL)
          + f'<rect x="{n(X0 + 2*cw)}" y="{n(y-FS+2)}" width="{n(cw)}" height="{FS+3}" fill="{TEAL}">'
          + loop("opacity", "1;1;0;0", 1.0) + "</rect></g>")
    return d


# =================================================================== footer
def footer():
    W, H = 1280, 300
    d = Doc(W, H, "No backprop. No libraries. Just mutation, selection and eight agents trying to be understood.",
            "Closing banner for the KOINESIS README.")
    rnd = random.Random(21)
    d.defs.append(radial("fV", VIOLET, ((0, 0.18), (0.6, 0.04), (1, 0))))
    d.defs.append(f'<clipPath id="fc"><rect width="{W}" height="{H}" rx="22"/></clipPath>')
    d.add(card(d), '<g clip-path="url(#fc)">', f'<ellipse cx="640" cy="320" rx="620" ry="220" fill="url(#fV)"/>')
    # drifting message chips
    for k in range(26):
        msg = rnd.choice("ABCD") + rnd.choice("ABCD")
        y = rnd.uniform(30, H - 30)
        dur = rnd.uniform(26, 44)
        x0 = rnd.uniform(-80, W)
        col = rnd.choice([TEAL, VIOLET, LINE2, LINE2])
        op = rnd.uniform(0.15, 0.4)
        body = (f'<rect x="-15" y="-10" width="30" height="20" rx="5" fill="none" stroke="{col}"/>'
                + d.text(msg, "mono", 10, 0, 3.5, fill=col, anchor="middle"))
        d.add(f'<g opacity="{n2(op)}"><g>'
              f'<animateTransform attributeName="transform" type="translate" values="{n(x0)} {n(y)};{n(W+60)} {n(y)}" '
              f'dur="{(W+60-x0)/(W+140)*dur:.1f}s" fill="freeze"/>'
              f'<animateTransform attributeName="transform" type="translate" values="-80 {n(y)};{n(W+60)} {n(y)}" '
              f'dur="{dur:.1f}s" begin="{(W+60-x0)/(W+140)*dur:.1f}s" repeatCount="indefinite"/>{body}</g></g>')
    d.add(d.text("No backprop. No libraries.", "serif", 54, W / 2, 128, fill=INK, anchor="middle"))
    d.add(d.text("Just mutation, selection, and eight agents trying to be understood.", "serif-i", 30, W / 2, 174,
                 fill=MUTED, anchor="middle"))
    d.add(d.text("RAYANE  ·  AYA  ·  HIBA", "mono-b", 12, W / 2, 230, fill=TEAL, anchor="middle", ls=3))
    d.add(d.text("C11 · libm · every number in this README comes from committed output in results/", "mono", 11,
                 W / 2, 256, fill=DIM, anchor="middle", ls=0.5))
    d.add("</g>")
    return d

"""Hero banner: eight agents orbit a rotating 'convention space' and trade
two-symbol messages taken from the final generation of the recorded demo."""
import math
import random

from common import *  # noqa: F401,F403


def hero(demo):
    W, H = 1280, 640
    d = Doc(W, H, "KOINESIS", "Eight neural agents orbit a rotating sphere and exchange two-symbol messages. "
            "Title: KOINESIS, a C11 research simulation of emergent communication.")
    rnd = random.Random(7)
    d.defs += [
        radial("gT", TEAL), radial("gV", VIOLET), radial("gA", AMBER, ((0, 0.9), (0.4, 0.3), (1, 0))),
        radial("bgV", VIOLET, ((0, 0.16), (0.5, 0.05), (1, 0))),
        radial("bgT", TEAL, ((0, 0.10), (0.5, 0.03), (1, 0))),
        radial("core", "#1B1440", ((0, 0.9), (0.7, 0.35), (1, 0))),
        '<linearGradient id="title" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="700" y2="0">'
        f'<stop offset="0" stop-color="{INK}"/><stop offset="0.42" stop-color="{INK}"/>'
        f'<stop offset="0.5" stop-color="{TEAL}"/><stop offset="0.58" stop-color="{INK}"/>'
        f'<stop offset="1" stop-color="{INK}"/>'
        '<animateTransform attributeName="gradientTransform" type="translate" values="-900 0;900 0" '
        'dur="7s" begin="2s" repeatCount="indefinite"/></linearGradient>',
        '<linearGradient id="floorFade" x1="0" y1="0" x2="0" y2="1">'
        '<stop offset="0" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#fff" stop-opacity="1"/>'
        '</linearGradient>',
        '<mask id="floorMask"><rect x="0" y="470" width="1280" height="170" fill="url(#floorFade)"/></mask>',
        f'<clipPath id="cardClip"><rect x="0" y="0" width="{W}" height="{H}" rx="22"/></clipPath>',
    ]
    d.add(card(d), '<g clip-path="url(#cardClip)">')

    # ---- ambient glows
    d.add(f'<circle cx="960" cy="300" r="440" fill="url(#bgV)">{loop("r", "420;470;420", 14)}</circle>',
          f'<circle cx="160" cy="600" r="420" fill="url(#bgT)">{loop("r", "380;440;380", 11)}</circle>')

    # ---- dust
    for _ in range(90):
        x, y = rnd.uniform(10, W - 10), rnd.uniform(10, H - 10)
        r = rnd.choice([0.6, 0.8, 1.0, 1.3])
        a = rnd.uniform(0.15, 0.6)
        d.add(f'<circle cx="{n(x)}" cy="{n(y)}" r="{r}" fill="{INK}" opacity="{n2(a)}">'
              f'{loop("opacity", f"{n2(a)};{n2(a*0.2)};{n2(a)}", round(rnd.uniform(3, 9), 1), round(rnd.uniform(0, 5), 1))}</circle>')

    # ---- perspective floor (scrolls toward the viewer)
    hy, ey, f = 470, 150, 700  # horizon, eye height above floor, focal
    g = ['<g mask="url(#floorMask)" stroke="#2C3456" stroke-width="1" fill="none" opacity="0.7">']
    for kx in range(-24, 25):
        X = kx * 120
        x1, y1 = 640 + X * f / 6000, hy + ey * f / 6000
        x2, y2 = 640 + X * f / 160, hy + ey * f / 160
        g.append(f'<line x1="{n(x1)}" y1="{n(y1)}" x2="{n(x2)}" y2="{n(y2)}"/>')
    dz, frames = 260, 10
    for i in range(22):
        ys = []
        for fr in range(frames + 1):
            Z = 180 + i * dz - dz * fr / frames
            ys.append(n(hy + ey * f / max(Z, 60)))
        vals = ";".join(ys)
        g.append(f'<line x1="0" x2="1280" y1="{ys[0]}" y2="{ys[0]}">'
                 f'<animate attributeName="y1" values="{vals}" dur="2.4s" repeatCount="indefinite"/>'
                 f'<animate attributeName="y2" values="{vals}" dur="2.4s" repeatCount="indefinite"/></line>')
    g.append("</g>")
    d.add(*g)

    # ---- sphere: tilted wireframe, rotation baked into 24 frames over a 30-degree period
    CX, CY, R = 960, 292, 138
    tilt = -0.42
    d.add(f'<circle cx="{CX}" cy="{CY}" r="{R*1.15}" fill="url(#core)"/>')

    def sp(lat, lon, rot):
        p = (R * math.cos(lat) * math.sin(lon + rot), -R * math.sin(lat), R * math.cos(lat) * math.cos(lon + rot))
        return project(rot_x(p, tilt), CX, CY)

    # latitudes (static under rotation): split into back / front halves
    for lat_deg in (-60, -30, 0, 30, 60):
        lat = math.radians(lat_deg)
        back, front = [], []
        for j in range(73):
            lon = 2 * math.pi * j / 72
            x, y, s = sp(lat, lon, 0)
            z = rot_x((0, -R * math.sin(lat), R * math.cos(lat) * math.cos(lon)), tilt)[2]
            (back if z > 0 else front).append((x, y, j))
        for pts, op in ((back, 0.16), (front, 0.42)):
            if not pts:
                continue
            pts.sort(key=lambda t: t[2])
            # break at index jumps
            segs, cur = [], [pts[0]]
            for a, b in zip(pts, pts[1:]):
                if b[2] - a[2] > 1:
                    segs.append(cur)
                    cur = []
                cur.append(b)
            segs.append(cur)
            for sg in segs:
                if len(sg) > 1:
                    d.add(f'<path d="M' + " L".join(f"{n(x)} {n(y)}" for x, y, _ in sg) +
                          f'" fill="none" stroke="{VIOLET}" stroke-opacity="{op}" stroke-width="1"/>')

    FR, PER, DUR = 16, math.radians(30), 4.0
    for m in range(24):  # half-meridians every 15 degrees
        lon = math.radians(15 * m)
        ds, ops = [], []
        for fr in range(FR + 1):
            rot = PER * fr / FR
            pts = [sp(math.radians(-90 + 11.25 * k), lon, rot) for k in range(17)]
            ds.append("M" + " L".join(f"{round(x)} {round(y)}" for x, y, _ in pts))
            z = rot_x((R * math.sin(lon + rot), 0, R * math.cos(lon + rot)), tilt)[2]
            ops.append(n2(0.12 + 0.3 * (1 - (z / R + 1) / 2)))
        d.add(f'<path fill="none" stroke="{VIOLET}" stroke-width="1" d="{ds[0]}">'
              f'<animate attributeName="d" values="{";".join(ds)}" dur="{DUR}s" repeatCount="indefinite"/>'
              f'<animate attributeName="stroke-opacity" values="{";".join(ops)}" dur="{DUR}s" repeatCount="indefinite"/></path>')
    # nodes at lat x lon(30deg) intersections — invariant under a 30-degree turn
    for lat_deg in (-60, -30, 0, 30, 60):
        for j in range(12):
            lat, lon = math.radians(lat_deg), math.radians(30 * j)
            cx, cy, rr, op = [], [], [], []
            for fr in range(FR + 1):
                x, y, s = sp(lat, lon, PER * fr / FR)
                z = rot_x((R * math.cos(lat) * math.sin(lon + PER * fr / FR), -R * math.sin(lat),
                           R * math.cos(lat) * math.cos(lon + PER * fr / FR)), tilt)[2]
                depth = 1 - (z / R + 1) / 2
                cx.append(n(x)); cy.append(n(y)); rr.append(n2(1.0 + 1.8 * depth)); op.append(n2(0.2 + 0.8 * depth))
            d.add(f'<circle fill="{INK}" cx="{cx[0]}" cy="{cy[0]}" r="{rr[0]}">'
                  + "".join(f'<animate attributeName="{a}" values="{";".join(v)}" dur="{DUR}s" repeatCount="indefinite"/>'
                            for a, v in (("cx", cx), ("cy", cy), ("r", rr), ("opacity", op))) + "</circle>")
    # radar pulse from the core
    for k in range(3):
        d.add(f'<ellipse cx="{CX}" cy="{CY}" rx="10" ry="5" fill="none" stroke="{TEAL}" stroke-width="1.2" opacity="0">'
              f'<animate attributeName="rx" values="20;330" dur="6s" begin="{2*k}s" repeatCount="indefinite"/>'
              f'<animate attributeName="ry" values="8;132" dur="6s" begin="{2*k}s" repeatCount="indefinite"/>'
              f'<animate attributeName="opacity" values="0.55;0" dur="6s" begin="{2*k}s" repeatCount="indefinite"/></ellipse>')

    # ---- orbit of agents
    T, AF = 40, 200
    OR, otilt = 262, -0.36

    def agent_at(i, t):
        th = 2 * math.pi * t / T + i * 2 * math.pi / 8
        p = rot_x((OR * math.cos(th), 0, OR * math.sin(th)), otilt)
        x, y, s = project(p, CX, CY + 6)
        depth = 1 - (p[2] / OR + 1) / 2
        return x, y, s, depth

    orbit = [agent_at(0, T * k / 120) for k in range(121)]
    d.add('<path d="M' + " L".join(f"{n(x)} {n(y)}" for x, y, *_ in orbit) +
          f'Z" fill="none" stroke="{LINE2}" stroke-width="1" stroke-dasharray="2 6"/>')

    # messages first (drawn under agents)
    final = demo["final_messages"]  # agent -> list of 9 messages
    concepts = demo["concept_codes"]
    pairs = [(0, 2), (5, 1), (3, 6), (7, 4), (1, 3), (6, 0), (2, 5), (4, 7), (0, 5), (3, 1), (6, 2), (5, 7), (1, 4)]
    STEP, TRAVEL = T / len(pairs), 2.6
    for e, (a, b) in enumerate(pairs):
        t0 = 0.6 + e * STEP
        c = (e * 4) % 9
        msg = final[a][c]
        col = TEAL if a < 4 else VIOLET
        samples = [t0 + TRAVEL * k / 12 for k in range(13)]
        dpath, px, py, op, lop = [], [], [], [], []
        for k, t in enumerate(samples):
            ax, ay, *_ = agent_at(a, t)
            bx, by, *_ = agent_at(b, t)
            mx, my = (ax + bx) / 2, min(ay, by) - 70
            u = k / 12
            ue = u * u * (3 - 2 * u)
            qx = (1 - ue) ** 2 * ax + 2 * (1 - ue) * ue * mx + ue ** 2 * bx
            qy = (1 - ue) ** 2 * ay + 2 * (1 - ue) * ue * my + ue ** 2 * by
            dpath.append(f"M{n(ax)} {n(ay)} Q{n(mx)} {n(my)} {n(bx)} {n(by)}")
            px.append(f"{n(qx)} {n(qy)}")
            lop.append(n2(math.sin(math.pi * u) ** 0.6))
        pts_d = [(t, v) for t, v in zip(samples, dpath)]
        d.add(f'<path fill="none" stroke="{col}" stroke-width="1.2" stroke-dasharray="3 4" opacity="0" d="{dpath[0]}">'
              + tl("d", T, pts_d) + tl("opacity", T, [(t0 - 0.01, 0)] + [(t, n2(0.55 * float(v))) for t, v in zip(samples, lop)]
                                    + [(samples[-1] + 0.01, 0)]) + "</path>")
        lab = d.glyphs(msg, "mono-b", 13, 0, 4.5, "middle", 1)
        chip_w = 34
        d.add('<g opacity="0">'
              + tlt("translate", T, [(t, v) for t, v in zip(samples, px)])
              + tl("opacity", T, [(t0 - 0.01, 0)] + [(t, v) for t, v in zip(samples, lop)] + [(samples[-1] + 0.01, 0)])
              + f'<circle r="22" fill="url(#{"gT" if a < 4 else "gV"})"/>'
              + f'<rect x="{-chip_w/2}" y="-11" width="{chip_w}" height="22" rx="6" fill="{BG}" stroke="{col}"/>'
              + f'<g fill="{INK}">' + "".join(u for u, *_ in lab) + "</g>"
              + d.text(concepts[c], "mono", 9, 0, -17, fill=MUTED, anchor="middle", ls=0.5)
              + "</g>")
        # arrival ping at the receiver
        tb = samples[-1]
        bx, by, *_ = agent_at(b, tb)
        bx2, by2, *_ = agent_at(b, tb + 1.2)
        d.add(f'<circle fill="none" stroke="{col}" stroke-width="1.5" r="0" opacity="0" cx="{n(bx)}" cy="{n(by)}">'
              + tl("cx", T, [(tb, n(bx)), (tb + 1.2, n(bx2))]) + tl("cy", T, [(tb, n(by)), (tb + 1.2, n(by2))])
              + tl("r", T, [(tb - 0.01, 0), (tb, 6), (tb + 1.2, 34)])
              + tl("opacity", T, [(tb - 0.01, 0), (tb, 0.9), (tb + 1.2, 0)]) + "</circle>")

    for i in range(8):
        col, glow = (TEAL, "gT") if i < 4 else (VIOLET, "gV")
        tr, sc, op = [], [], []
        for k in range(AF + 1):
            x, y, s, depth = agent_at(i, T * k / AF)
            tr.append(f"{n(x)} {n(y)}")
            sc.append(n2(0.55 + 0.75 * depth))
            op.append(n2(0.35 + 0.65 * depth))
        lab = d.text(str(i), "mono-b", 10, 13, -10, fill=MUTED)
        d.add(f'<g transform="translate({tr[0]})">'
              f'<animateTransform attributeName="transform" type="translate" values="{";".join(tr)}" dur="{T}s" repeatCount="indefinite"/>'
              f'<g opacity="{op[0]}"><animate attributeName="opacity" values="{";".join(op)}" dur="{T}s" repeatCount="indefinite"/>'
              f'<g><animateTransform attributeName="transform" type="scale" values="{";".join(sc)}" dur="{T}s" repeatCount="indefinite"/>'
              f'<circle r="30" fill="url(#{glow})"/>'
              f'<circle r="11" fill="none" stroke="{col}" stroke-opacity="0.5"/>'
              f'<circle r="5.5" fill="{col}"/>{lab}</g></g></g>')

    # ---- text block
    kx = 72
    d.add('<g opacity="0">' + once("opacity", 0, 1, 0.2, 1.0) +
          kicker(d, "C11 research simulation  ·  emergent communication", kx, 168, num="KOINESIS/1.0") + "</g>")
    gl = d.glyphs("KOINESIS", "serif", 148, kx - 6, 318, ls=1)
    title = []
    for idx, (u, x, a, ch) in enumerate(gl):
        b = 0.35 + idx * 0.07
        title.append(f'<g opacity="0" transform="translate(0 40)">{once("opacity", 0, 1, b, 0.9)}'
                     f'<animateTransform attributeName="transform" type="translate" from="0 40" to="0 0" begin="{b}s" '
                     f'dur="1.1s" fill="freeze" calcMode="spline" keyTimes="0;1" keySplines="0.16 1 0.3 1"/>{u}</g>')
    d.add('<g fill="url(#title)">' + "".join(title) + "</g>")
    d.add('<g opacity="0">' + once("opacity", 0, 1, 1.1, 1.0)
          + d.text("Eight evolving minds. Four symbols. No backprop.", "serif-i", 33, kx, 372, fill=INK)
          + d.text("Does a shared language emerge — and does it generalise?", "serif-i", 33, kx, 410, fill=MUTED)
          + "</g>")
    pills = ["C11 + libm, nothing else", "mutation & selection only", "840 / 840 rows re-run bit-identical"]
    px = kx
    out = []
    for p in pills:
        w = d.measure(p, "mono", 12, 0.6) + 28
        out.append(f'<rect x="{n(px)}" y="452" width="{n(w)}" height="30" rx="15" fill="{PANEL}" stroke="{LINE2}"/>'
                   f'<circle cx="{n(px+14)}" cy="467" r="3" fill="{TEAL}">{loop("opacity", "1;0.3;1", 2.4, round(px/400, 2))}</circle>'
                   + d.text(p, "mono", 12, px + 24, 471.5, fill=MUTED, ls=0.6))
        px += w + 10
    d.add('<g opacity="0">' + once("opacity", 0, 1, 1.5, 1.0) + "".join(out) + "</g>")

    # legend bottom-left
    d.add('<g opacity="0">' + once("opacity", 0, 1, 2.0, 1.0)
          + f'<circle cx="{kx+5}" cy="560" r="5" fill="{TEAL}"/>' + d.text("group 0 · agents 0–3", "mono", 11, kx + 18, 564, fill=DIM, ls=0.5)
          + f'<circle cx="{kx+205}" cy="560" r="5" fill="{VIOLET}"/>' + d.text("group 1 · agents 4–7", "mono", 11, kx + 218, 564, fill=DIM, ls=0.5)
          + d.text("messages shown are real: final generation of the recorded demo (MN, seed 42)", "mono", 11, kx, 588, fill=DIM, ls=0.5)
          + "</g>")
    d.add("</g>")
    return d

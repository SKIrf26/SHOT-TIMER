#!/usr/bin/env python3
"""Draws the drill lesson pictures and writes them as LVGL images.

Each picture is simple flat SVG art in two colours: ink (dark parts) and accent (orange highlights).
Both are stored as 4-bit alpha masks, so the app tints them with the theme colours.
Usage: python3 tools/drill_art.py [--preview out.png]     (writes src/drill_art.c and src/drill_art.h)
"""
import io, math, os, sys
import cairosvg
from PIL import Image

W, H = 264, 132
I, A, K = "{I}", "{A}", "{K}"   # ink, accent, knock-out (erases what is below it)


def g(body, x=0, y=0, s=1.0, rot=0, flip=False):
    sx = -s if flip else s
    return f'<g transform="translate({x},{y}) rotate({rot}) scale({sx},{s})">{body}</g>'


def line(x1, y1, x2, y2, w=4, c=I, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{c}" stroke-width="{w}" stroke-linecap="round"{d}/>'


def poly(pts, c=I, stroke=None, w=0):
    p = " ".join(f"{x},{y}" for x, y in pts)
    s = f' stroke="{stroke}" stroke-width="{w}" stroke-linejoin="round"' if stroke else ""
    return f'<polygon points="{p}" fill="{c}"{s}/>'


def pl(pts, w=8, c=I):
    p = " ".join(f"{x},{y}" for x, y in pts)
    return f'<polyline points="{p}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/>'


def rect(x, y, w, h, c=I, rx=0, stroke=None, sw=0):
    s = f' stroke="{stroke}" stroke-width="{sw}"' if stroke else ""
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{c}"{s}/>'


def circ(x, y, r, c=I, stroke=None, sw=0):
    s = f' stroke="{stroke}" stroke-width="{sw}"' if stroke else ""
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}"{s}/>'


def path(d, c=I, w=None, fill="none"):
    if w:
        return f'<path d="{d}" fill="{fill}" stroke="{c}" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/>'
    return f'<path d="{d}" fill="{c}"/>'


def arrow(x1, y1, x2, y2, c=A, w=4, dash=None, head=9):
    ang = math.atan2(y2 - y1, x2 - x1)
    bx, by = x2 - head * math.cos(ang), y2 - head * math.sin(ang)
    p1 = (bx + head * 0.6 * math.sin(ang), by - head * 0.6 * math.cos(ang))
    p2 = (bx - head * 0.6 * math.sin(ang), by + head * 0.6 * math.cos(ang))
    return line(x1, y1, bx, by, w, c, dash) + poly([(x2, y2), p1, p2], c)


def carrow(d, end, ang_deg, c=A, w=4, head=10, dash=None):
    """Curved arrow: path d, arrow head at end pointing along ang_deg."""
    a = math.radians(ang_deg)
    x2, y2 = end
    bx, by = x2 - head * math.cos(a), y2 - head * math.sin(a)
    p1 = (bx + head * 0.6 * math.sin(a), by - head * 0.6 * math.cos(a))
    p2 = (bx - head * 0.6 * math.sin(a), by + head * 0.6 * math.cos(a))
    dd = f' stroke-dasharray="{dash}"' if dash else ""
    return (f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linecap="round"{dd}/>' +
            poly([(x2, y2), p1, p2], c))


def hitx(x, y, r=5, c=A):
    return line(x - r, y - r, x + r, y + r, 3.2, c) + line(x - r, y + r, x + r, y - r, 3.2, c)


def text(x, y, t, size=16, c=A, anchor="middle", weight=700):
    return (f'<text x="{x}" y="{y}" font-family="Inter, DejaVu Sans, sans-serif" font-size="{size}" '
            f'font-weight="{weight}" fill="{c}" text-anchor="{anchor}">{t}</text>')


# ------------------------------------------------------------------ parts

def pistol(locked=False, mag=True):
    """Side view, muzzle to the right. About 100 x 64, origin top-left of the slide."""
    s = ""
    sx = -10 if locked else 0
    if locked:
        s += rect(80, 4, 20, 9, I, 1)                      # exposed barrel
    s += rect(8 + sx, 0, 92, 17, I, 3)                     # slide
    s += rect(93 + sx, -5, 4, 6, I, 1) + rect(12 + sx, -5, 8, 6, I, 1)  # sights
    for i in range(5):
        s += line(18 + sx + i * 3.2, 3, 18 + sx + i * 3.2, 13, 1.5, K)  # serrations
    s += rect(30, 15, 68, 10, I, 2)                        # frame
    s += poly([(10, 14), (42, 14), (36, 64), (8, 64)], I, I, 4)  # grip
    s += path("M4 12 Q2 20 12 22", I, 4)                    # beavertail
    s += path("M40 23 L41 36 Q42 41 48 41 L60 41 Q66 41 63 33 L59 24", I, 4.5)  # trigger guard
    s += path("M49 24 Q54 30 50 35", I, 3.5)                # trigger
    s += rect(16, 30, 14, 26, K, 4)                        # grip panel
    s += rect(17.5, 31.5, 11, 23, I, 3)
    if mag:
        s += rect(6, 62, 30, 5, I, 2)                      # mag base plate
    return s


def magazine(c=I):
    return rect(0, 0, 20, 56, c, 3) + rect(-2, 54, 24, 7, c, 2) + rect(4, 4, 12, 3, K, 1)


def rifle(mag=True):
    """Side view carbine, muzzle right, about 170 x 50, origin at stock top-left."""
    s = ""
    s += poly([(0, 6), (28, 10), (28, 26), (0, 34)], I, I, 3)       # stock
    s += rect(26, 10, 20, 8, I, 2)                                  # buffer tube
    s += rect(44, 6, 50, 20, I, 3)                                  # receiver
    s += poly([(50, 24), (64, 24), (58, 46), (46, 46)], I, I, 3)    # pistol grip
    s += path("M66 25 Q68 34 76 34 L88 34", I, 4)                   # trigger guard
    if mag:
        s += poly([(74, 24), (90, 24), (94, 54), (80, 56)], I, I, 3)   # curved magazine
    s += rect(92, 8, 50, 14, I, 3)                                  # handguard
    for i in range(4):
        s += rect(98 + i * 11, 12, 6, 6, K, 1)
    s += rect(140, 12, 30, 5, I, 2)                                 # barrel
    s += rect(166, 10, 6, 9, I, 1)                                  # muzzle device
    s += rect(56, -6, 26, 10, I, 3) + rect(62, 2, 6, 6, I, 1)       # optic
    s += rect(57, -3, 4, 4, K, 1)
    return s


def target(fill=I, zones=True):
    """IPSC-style silhouette, about 56 x 80, origin at bottom centre."""
    s = rect(-9, -80, 18, 16, fill, 4)
    s += poly([(-14, -64), (14, -64), (28, -54), (28, 0), (-28, 0), (-28, -54)], fill, fill, 4)
    if zones:
        s += rect(-10, -48, 20, 28, "none", 5, K, 1.6)
        s += rect(-5, -77, 10, 9, "none", 2, K, 1.4)
    return s


def person(pose="stand", gun=None):
    """Signage-style figure, feet at (0,0), about 76 tall. Side poses face right."""
    s = ""
    if pose == "prone":
        s += circ(58, -14, 8)
        s += line(46, -10, 8, -8, 13)
        s += line(8, -8, -30, -5, 10)
        s += line(-10, -7, -34, -2, 10)
        s += pl([(44, -12), (56, -4), (72, -14)], 7)
        return s
    head = {"kneel": (2, -58), "side": (4, -66)}.get(pose, (0, -66))
    s += circ(head[0], head[1], 9)
    if pose == "kneel":
        s += line(0, -46, 0, -22, 14)
        s += pl([(0, -22), (16, -22), (16, 0)], 10) + pl([(0, -22), (-6, -2), (-22, -2)], 10)
    else:
        s += line(head[0] * 0.5, -52, 0, -26, 14)
        if pose in ("side", "kneel"):
            s += pl([(0, -26), (8, -13), (10, 0)], 10) + pl([(0, -26), (-6, -12), (-10, 0)], 10)
        else:
            s += line(0, -26, -8, 0, 10) + line(0, -26, 8, 0, 10)
    return s


def arms(kind):
    """Arms for a right-facing side figure (shoulder at about (2,-48))."""
    return {
        "aim": pl([(2, -48), (34, -46)], 7),
        "low": pl([(2, -48), (24, -32)], 7),
        "rifle": pl([(2, -48), (18, -38), (36, -44)], 7) + pl([(2, -48), (6, -38), (14, -42)], 7),
        "rifle_low": pl([(2, -48), (16, -34), (30, -30)], 7),
    }[kind]


def footprint(c=I):
    return (f'<ellipse cx="0" cy="0" rx="6" ry="10" fill="{c}"/>' + f'<ellipse cx="0" cy="15" rx="5" ry="5" fill="{c}"/>')


def timer_box():
    s = rect(0, 0, 46, 70, I, 8) + rect(6, 8, 34, 22, K, 3) + rect(8, 10, 30, 18, I, 2)
    s += text(23, 24, "0.00", 11, K, weight=700)
    s += circ(23, 50, 10, K) + circ(23, 50, 7, I)
    return s


def stopwatch(c=I):
    return circ(0, 0, 30, "none", c, 6) + rect(-6, -42, 12, 8, c, 2) + rect(-2, -36, 4, 6, c)


# ------------------------------------------------------------------ scenes (264 x 132)

S = {}

S["holster"] = (rect(10, 56, 244, 10, I, 3) +
                rect(126, 14, 22, 44, I, 3) + rect(144, 10, 4, 6, I, 1) +           # slide, muzzle down
                poly([(128, 18), (128, 40), (80, 34), (76, 14)], I, I, 5) +        # grip, pointing back
                rect(70, 10, 8, 28, I, 2) +                                         # magazine base
                path("M126 40 Q118 52 108 46", I, 4) +                              # trigger guard
                path("M112 50 L154 50 L150 124 Q150 128 144 128 L120 128 Q114 128 114 122 Z", K) +
                path("M112 50 L154 50 L150 124 Q150 128 144 128 L120 128 Q114 128 114 122 Z", I, 5) +
                circ(133, 98, 4, I) + text(206, 104, "HOLSTERED", 15, A))

S["draw"] = (rect(10, 80, 120, 10, I, 3) +
             path("M44 74 L80 74 L80 126 L44 126 Z", I, 5, K) +
             g(pistol(), 120, 26, 0.7) +
             carrow("M62 66 Q66 30 112 36", (118, 38), 10, A, 5) +
             line(196, 34, 206, 34, 2.5, A) + g(target(), 236, 116, 0.8))

S["aim"] = (g(person("side") + arms("aim"), 46, 122) + g(pistol(), 78, 66, 0.32) +
            line(112, 70, 198, 70, 3, A, "6 6") + g(target(), 226, 122, 0.95) + hitx(226, 84))

S["low_ready"] = (g(person("side") + arms("low"), 60, 122) + g(pistol(), 84, 86, 0.32, 40) +
                  carrow("M118 100 Q150 92 150 66", (150, 60), -90, A, 4) +
                  g(target(), 220, 122, 0.95))

S["target"] = (g(target(), 132, 126, 1.45) + hitx(124, 72) + hitx(138, 64) + hitx(130, 84) + hitx(140, 78))

S["target_head"] = (g(target(), 132, 126, 1.45) + hitx(126, 74) + hitx(138, 82) + hitx(132, 23) +
                    text(196, 30, "1 head", 14, A, "start") + text(196, 80, "2 body", 14, A, "start"))

S["three"] = "".join(g(target(), x, 112, 0.85) for x in (52, 132, 212)) + \
             arrow(76, 22, 104, 22) + arrow(156, 22, 184, 22) + \
             "".join(hitx(x + dx, 68 + dy) for x in (52, 132, 212) for dx, dy in ((-4, 0), (4, 6))) + \
             text(52, 130, "1", 13, A) + text(132, 130, "2", 13, A) + text(212, 130, "3", 13, A)

S["transition"] = (g(target(), 70, 120, 1.0) + g(target(), 194, 120, 1.0) +
                   carrow("M96 40 Q132 18 168 40", (172, 44), 40, A, 4) +
                   carrow("M168 62 Q132 84 96 62", (92, 58), 220, A, 4) +
                   hitx(70, 78) + hitx(194, 78))

S["dots"] = (rect(66, 4, 132, 124, K, 4) + rect(66, 4, 132, 124, "none", 4, I, 4) +
             "".join(circ(88 + c * 22, 30 + r * 36, 8, "none", I, 3.5) for r in range(3) for c in range(5) if r * 5 + c < 10) +
             "".join(circ(88 + c * 22 + (1 if c % 2 else -1), 30 + r * 36 + 1, 3, A) for r in range(2) for c in range(5)) +
             text(132, 124, "1 TO 10", 12, I))

S["circle"] = (circ(132, 66, 52, "none", I, 6) + circ(132, 66, 4, I) +
               "".join(circ(132 + dx, 66 + dy, 5, A) for dx, dy in ((-14, -8), (8, -16), (16, 6), (-6, 14), (2, 0))) +
               text(214, 70, "5 in", 16, I, "start"))

S["headbox"] = (rect(108, 6, 48, 30, "none", 3, I, 5) + circ(132, 92, 34, "none", I, 5) +
                hitx(126, 20) + hitx(138, 22) + "".join(circ(132 + dx, 92 + dy, 4.5, A) for dx, dy in ((-10, -6), (6, -10), (10, 8), (-4, 10))) +
                text(170, 26, "3x5", 13, I, "start") + text(172, 96, "8 in", 13, I, "start"))

S["reload"] = (g(pistol(locked=True, mag=False), 52, 22, 1.25) + g(magazine(), 72, 98, 0.62, 8) +
               arrow(92, 118, 88, 92, A, 5) + text(194, 120, "SLIDE LOCK", 13, A))

S["timer"] = (g(timer_box(), 108, 30) + carrow("M164 46 Q172 64 164 82", (164, 82), 110, A, 4, 0) +
              carrow("M176 38 Q190 64 176 90", (176, 90), 110, A, 4, 0) +
              carrow("M188 30 Q208 64 188 98", (188, 98), 110, A, 4, 0) +
              text(200, 22, "BEEP", 16, A, "start"))

S["par"] = (g(stopwatch(), 100, 74) + line(100, 74, 100, 54, 5, A) + line(100, 74, 114, 82, 5, A) + circ(100, 74, 5, A) +
            text(150, 70, "PAR", 22, I, "start") + text(150, 96, "beep = time up", 13, A, "start"))

S["splits"] = (line(16, 72, 248, 72, 4, I) + "".join(line(x, 58, x, 86, 4, A) for x in (60, 128, 160, 192, 224)) +
               line(16, 60, 16, 84, 4, I) + text(16, 52, "beep", 12, I) +
               path("M18 100 L18 106 L58 106 L58 100", I, 2.5) + text(38, 124, "first", 12, I) +
               path("M130 100 L130 106 L158 106 L158 100", A, 2.5) + text(144, 124, "split", 12, A))

S["check"] = (g(target(), 110, 124, 1.3) + hitx(104, 70) + hitx(116, 80) +
              circ(170, 70, 26, "none", I, 7) + line(190, 90, 214, 114, 11, I))

S["repeat"] = (carrow("M100 40 A40 40 0 1 1 92 92", (88, 86), 220, A, 6, 14) + text(132, 76, "x10", 22, I) +
               text(206, 76, "reps", 14, I, "start"))

S["hands_up"] = (g(person() + pl([(-6, -50), (-20, -60), (-20, -80)], 7) + pl([(6, -50), (20, -60), (20, -80)], 7), 132, 128, 1.0) +
                 rect(140, 86, 10, 14, A, 2) + arrow(64, 60, 92, 46, A) + arrow(200, 60, 172, 46, A))

S["hands_sides"] = (g(person() + pl([(-6, -50), (-14, -28)], 7) + pl([(6, -50), (14, -28)], 7), 132, 128, 1.0) +
                    rect(146, 82, 10, 16, A, 2) + text(176, 94, "holstered", 13, A, "start"))

S["turn"] = (g(person() + pl([(-6, -50), (-14, -28)], 7) + pl([(6, -50), (14, -28)], 7), 112, 128, 1.0) +
             carrow("M70 112 Q112 140 154 112", (158, 106), -60, A, 5) + g(target(), 222, 118, 0.85) +
             text(112, 30, "180°", 14, A, "middle"))

S["step"] = (g(person("side") + arms("aim"), 70, 126, 0.95) + g(pistol(), 100, 72, 0.3) +
             g(footprint(A), 150, 104, 0.8, 90) + g(footprint(A), 190, 104, 0.8, 90) +
             arrow(140, 124, 222, 124, A, 4, "6 5") + text(186, 40, "STEP", 15, A))

S["distance"] = (g(person("side") + arms("aim"), 24, 122, 0.8) + g(target(), 92, 118, 0.6) + g(target(), 160, 108, 0.45) +
                 g(target(), 226, 98, 0.32) + line(36, 128, 244, 128, 2.5, I) +
                 "".join(line(x, 122, x, 132, 2.5, I) for x in (92, 160, 226)) +
                 text(92, 20, "3", 13, A) + text(160, 40, "7", 13, A) + text(226, 56, "15+", 13, A))

S["one_hand"] = (g(person("side") + pl([(2, -48), (34, -46)], 7), 60, 122) + g(pistol(), 92, 66, 0.32) +
                 line(126, 70, 202, 70, 3, A, "6 6") + g(target(), 228, 122, 0.9) + text(56, 30, "ONE HAND", 14, A))

S["weak_hand"] = (g(g(person("side") + pl([(2, -48), (34, -46)], 7), 0, 0, 1, 0, True), 204, 122) +
                  g(pistol(), 172, 66, 0.32, 0, True) + line(138, 70, 62, 70, 3, A, "6 6") +
                  g(target(), 36, 122, 0.9) + text(204, 30, "SUPPORT", 14, A))

S["unload"] = (g(pistol(locked=True, mag=False), 20, 26, 1.0) +
               "".join(g(rect(0, 0, 9, 22, I, 3) + rect(0, 16, 9, 6, I, 1), 170 + i * 16, 52) for i in range(4)) +
               circ(194, 64, 36, "none", A, 6) + line(170, 88, 218, 40, 6, A) + text(64, 118, "EMPTY", 15, A))

S["rifle_unload"] = (g(rifle(mag=False), 6, 40, 0.85) +
                     "".join(g(rect(0, 0, 8, 24, I, 3) + rect(0, 18, 8, 6, I, 1), 184 + i * 14, 52) for i in range(4)) +
                     circ(206, 64, 34, "none", A, 6) + line(184, 88, 228, 40, 6, A) + text(80, 118, "EMPTY", 15, A))

S["dry_dot"] = (rect(196, 10, 50, 112, "none", 3, I, 4) + circ(221, 60, 6, A) +
                g(pistol(), 40, 44, 0.9) + line(130, 50, 214, 60, 2.5, A, "5 5") + text(100, 120, "NO AMMO", 14, A))

S["near_far"] = (g(person("side") + arms("aim"), 26, 122, 0.8) + g(target(), 92, 120, 0.95) + g(target(), 220, 92, 0.42) +
                 text(92, 22, "FAST", 13, A) + text(220, 40, "SLOW", 13, A))

S["tip"] = (circ(132, 54, 30, "none", I, 6) + rect(118, 84, 28, 8, I, 2) + rect(120, 96, 24, 7, I, 2) + rect(124, 107, 16, 6, I, 3) +
            path("M124 66 L132 52 L140 66", A, 4) + "".join(
                line(132 + 44 * math.cos(math.radians(a)), 54 + 44 * math.sin(math.radians(a)),
                     132 + 56 * math.cos(math.radians(a)), 54 + 56 * math.sin(math.radians(a)), 5, A)
                for a in (-90, -45, -135, 0, 180)))

S["safety"] = (path("M40 60 Q40 40 66 40 L94 40 Q110 40 112 56 L120 56 Q122 40 138 40 L166 40 Q190 40 190 60 Q190 84 164 84 Q140 84 132 64 L100 64 Q92 84 68 84 Q40 84 40 60 Z", I) +
               path("M52 60 Q52 50 68 50 L92 50 Q102 50 100 62 Q96 74 70 74 Q52 74 52 60 Z", A) +
               path("M130 62 Q128 50 140 50 L164 50 Q178 50 178 60 Q178 74 162 74 Q136 74 130 62 Z", A) +
               path("M206 92 Q206 30 232 30", I, 8) + rect(196, 82, 20, 38, I, 8) + text(80, 120, "EYES + EARS", 14, I))

# ---- rifle

S["rifle_aim"] = (g(person("side") + arms("rifle"), 44, 124) + g(rifle(), 30, 70, 0.55) +
                  line(128, 76, 198, 76, 3, A, "6 6") + g(target(), 228, 124, 0.9) + hitx(228, 88))

S["rifle_low"] = (g(person("side") + arms("rifle_low"), 60, 124) + g(rifle(), 46, 84, 0.55, 22) +
                  carrow("M150 112 Q176 96 176 66", (176, 60), -90, A, 4) + g(target(), 226, 124, 0.9))

S["prone"] = (g(person("prone"), 60, 118, 1.0) + g(rifle(), 98, 94, 0.55) + line(18, 122, 246, 122, 3, I) +
              arrow(40, 30, 40, 70, A, 5) + text(60, 36, "PRONE", 14, A, "start") + g(target(), 238, 112, 0.35))

S["kneel"] = (g(person("kneel") + arms("rifle"), 70, 124) + g(rifle(), 56, 76, 0.55) + line(30, 126, 246, 126, 3, I) +
              arrow(30, 34, 30, 70, A, 5) + text(200, 40, "KNEEL", 14, A) + g(target(), 234, 118, 0.35))

S["barricade"] = (rect(114, 10, 36, 118, I, 3) + "".join(line(118, y, 146, y, 2, K) for y in (32, 58, 84, 110)) +
                  g(rifle(), 30, 46, 0.5) + g(rifle(), 234, 92, 0.5, 0, True) +
                  text(60, 112, "RIGHT", 13, A) + text(206, 30, "LEFT", 13, A))

S["rifle_reload"] = (g(rifle(mag=False), 20, 34, 1.3) + g(poly([(0, 0), (16, 0), (20, 30), (6, 32)], I, I, 3), 116, 92) +
                     arrow(146, 128, 136, 104, A, 5) + text(220, 120, "BOLT LOCKED", 12, A))

S["rifle_pistol"] = (path("M30 10 Q20 70 60 126", I, 3) + g(rifle(), 30, 18, 0.55, 72) +
                     g(pistol(), 120, 46, 0.7) + carrow("M84 112 Q96 64 116 56", (122, 54), -10, A, 4) +
                     g(target(), 232, 120, 0.8))

S["shoulder"] = (g(person() + pl([(-6, -50), (-12, -30)], 7) + pl([(6, -50), (12, -30)], 7), 132, 128, 1.0) +
                 carrow("M96 40 Q132 10 168 40", (172, 44), 40, A, 5) + carrow("M168 40 Q132 70 96 40", (92, 36), 220, A, 5) +
                 text(70, 30, "R", 18, A) + text(194, 30, "L", 18, A))

S["bench"] = (rect(10, 92, 140, 10, I, 2) + rect(20, 100, 10, 28, I) + rect(130, 100, 10, 28, I) +
              g(rifle(), 18, 64, 0.72) + pl([(120, 80), (112, 92)], 4) + pl([(120, 80), (128, 92)], 4) +
              line(150, 70, 214, 70, 2.5, A, "5 5") + g(target(), 236, 96, 0.4))

S["group"] = (circ(132, 66, 52, "none", I, 4) + circ(132, 66, 30, "none", I, 4) + circ(132, 66, 10, I) +
              line(132, 6, 132, 126, 2, I) + line(72, 66, 192, 66, 2, I) +
              "".join(circ(132 + dx, 66 + dy, 4, A) for dx, dy in ((-4, -3), (3, -5), (5, 2), (-2, 4), (1, 0))) +
              circ(132, 66, 13, "none", A, 2))

S["bullseye"] = (circ(132, 66, 58, "none", I, 3) + circ(132, 66, 42, "none", I, 3) + circ(132, 66, 26, I) +
                 "".join(circ(132 + dx, 66 + dy, 4.5, A) for dx, dy in ((-30, 10), (18, -34), (8, 4), (-6, -10), (24, 20))))

S["malfunction"] = (g(rifle(), 30, 40, 1.15) + arrow(124, 128, 124, 104, A, 6) + text(156, 124, "TAP", 14, A, "start") +
                    arrow(100, 18, 60, 18, A, 6) + text(110, 24, "RACK", 14, A, "start"))

S["far"] = (g(person("side") + arms("rifle"), 26, 124, 0.7) + g(rifle(), 16, 86, 0.38) +
            line(80, 90, 230, 72, 2.5, A, "5 6") + circ(238, 72, 7, I) + rect(236, 79, 4, 18, I) +
            text(160, 46, "100+ yd", 14, A))


# ---- intro animation pieces (no hits; the app animates the aim line, shot and hit)

S["intro_shooter"] = g(g(person("side") + arms("rifle"), 44, 124) + g(rifle(), 30, 70, 0.55), 0, -62, 1.5)

S["intro_target"] = (g(target(), 200, 124, 1.45) + rect(186, 122, 4, 10, I) + rect(210, 122, 4, 10, I) +
                     rect(170, 128, 60, 4, I, 2))

ORDER = list(S.keys())


def render(svg_body, layer):
    cols = {"ink": ("#000", "#fff", "#fff"), "acc": ("#fff", "#000", "#fff")}[layer]
    body = svg_body.replace(I, cols[0]).replace(A, cols[1]).replace(K, cols[2])
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}"><rect width="{W}" height="{H}" fill="#fff"/>{body}</svg>'
    png = cairosvg.svg2png(bytestring=svg.encode(), output_width=W, output_height=H)
    im = Image.open(io.BytesIO(png)).convert("L")
    return im.point(lambda v: 255 - v)  # alpha


def a4(im):
    px = im.load()
    out = bytearray()
    for y in range(im.height):
        for x in range(0, im.width, 2):
            hi = (px[x, y] + 8) * 15 // 255 if x < im.width else 0
            lo = (px[x + 1, y] + 8) * 15 // 255 if x + 1 < im.width else 0
            out.append((min(hi, 15) << 4) | min(lo, 15))
    return out


def main():
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
    if "--preview" in sys.argv:
        out = sys.argv[sys.argv.index("--preview") + 1]
        cols = 4
        rows = (len(ORDER) + cols - 1) // cols
        sheet = Image.new("RGB", (cols * (W + 10) + 10, rows * (H + 26) + 10), (235, 235, 235))
        from PIL import ImageDraw
        d = ImageDraw.Draw(sheet)
        for i, name in enumerate(ORDER):
            ink, acc = render(S[name], "ink"), render(S[name], "acc")
            tile = Image.new("RGB", (W, H), (245, 243, 246))
            tile.paste(Image.new("RGB", (W, H), (40, 44, 52)), (0, 0), ink)
            tile.paste(Image.new("RGB", (W, H), (191, 54, 12)), (0, 0), acc)
            x, y = 10 + (i % cols) * (W + 10), 10 + (i // cols) * (H + 26)
            sheet.paste(tile, (x, y + 16))
            d.text((x, y), name, fill=(0, 0, 0))
        sheet.save(out)
        return
    c = ['// Generated by tools/drill_art.py. Do not edit.', '#include "drill_art.h"', ""]
    total = raw = 0
    entries = []
    for name in ORDER:
        names = []
        for layer in ("ink", "acc"):
            data = a4(render(S[name], layer))
            if layer == "acc" and not any(data):
                names.append("nullptr")
                continue
            packed = packbits(data)
            assert unpack(packed) == bytes(data)
            raw += len(data)
            total += len(packed)
            c.append(f"static const uint8_t {name}_{layer}[] = {{")
            for i in range(0, len(packed), 32):
                c.append("    " + ",".join(f"0x{b:02x}" for b in packed[i:i + 32]) + ",")
            c.append("};")
            names.append(f"{name}_{layer}")
        entries.append(names)
    c.append("")
    c.append("const DrillArt DRILL_ART[ART_COUNT] = {")
    for (ink, acc) in entries:
        ib = "sizeof(" + ink + ")"
        ab = "sizeof(" + acc + ")" if acc != "nullptr" else "0"
        c.append(f"    {{{ink}, {ib}, {acc}, {ab}}},")
    c.append("};")
    open(os.path.join(root, "src", "drill_art.cpp"), "w").write("\n".join(c) + "\n")
    h = ['// Generated by tools/drill_art.py. Do not edit.', "#pragma once", "", "#include <stddef.h>", "#include <stdint.h>", "",
         f"// Lesson pictures, {W} x {H}: an ink layer and an optional accent layer, each a 4-bit alpha mask",
         "// (two pixels per byte, first pixel in the high nibble), PackBits-compressed.",
         f"constexpr int ART_W = {W}, ART_H = {H};",
         "struct DrillArt {", "    const uint8_t *ink;", "    size_t inkLen;", "    const uint8_t *accent;", "    size_t accentLen;", "};", "",
         "enum Art : uint8_t {", "    ART_NONE = 0,"]
    for name in ORDER:
        h.append(f"    ART_{name.upper()},")
    h += ["    ART_END,", "};", "constexpr int ART_COUNT = ART_END - 1;", "",
          "extern const DrillArt DRILL_ART[ART_COUNT];  // index with art - 1", ""]
    open(os.path.join(root, "src", "drill_art.h"), "w").write("\n".join(h))
    print(f"{len(ORDER)} pictures, {raw // 1024} KB raw, {total // 1024} KB packed")


def packbits(data):
    out = bytearray()
    i, n = 0, len(data)
    while i < n:
        j = i
        while j < n and j - i < 128 and data[j] == data[i]:
            j += 1
        if j - i >= 3:
            out += bytes([257 - (j - i), data[i]])
            i = j
            continue
        j = i
        while j < n and j - i < 128 and not (j + 2 < n and data[j] == data[j + 1] == data[j + 2]):
            j += 1
        out.append(j - i - 1)
        out += bytes(data[i:j])
        i = j
    return bytes(out)


def unpack(p):
    out = bytearray()
    i = 0
    while i < len(p):
        h = p[i]
        i += 1
        if h < 128:
            out += p[i:i + h + 1]
            i += h + 1
        else:
            out += bytes([p[i]]) * (257 - h)
            i += 1
    return bytes(out)


if __name__ == "__main__":
    main()

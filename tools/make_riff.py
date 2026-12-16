"""Draws Riff, Jazz's flying-squirrel sidekick (an original character, drawn
from scratch here), as paletted sprites for the game.

Writes scripts/sprites/riff.raw (every frame side by side, one palette index
a pixel, 254 transparent), scripts/sprites/riff.lua (each frame's place in
it and its anchor) and assets/riff_preview.png (a zoomed sheet to look at).

Riff uses only the palette colours Jazz's own sprites use, which are the same
in every world: the browns (88..95), the greys and white (0..15), the
purples 80..86 (his bandana) and 23..29 (his blaster's tip). Shapes are drawn at 4x without antialiasing,
each with a shadow on its lower back side and a highlight towards the light
(up and in front), as Jazz is shaded; then reduced to single pixels by
majority and given a dark edge.

    python3 tools/make_riff.py
"""
import math
import os

import cairocffi as cairo
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
KEY = 254
SS = 4                 # supersampling
CW, CH = 40, 36        # a frame's cell, in pixels
AX, AY = 20, 34        # the anchor (between the feet) in the cell

# Palette indices (shared by every world's palette).
FUR, FUR_LIGHT, FUR_DARK, FUR_EDGE = 90, 88, 93, 95
TAIL, TAIL_LIGHT = 90, 88
BELLY, BELLY_SHADE = 1, 5
BAND, BAND_LIGHT, BAND_DARK = 82, 80, 85

# Each colour's shadow and highlight (two steps down and up its ramp).
RAMPS = ((88, 95), (80, 86), (23, 29), (0, 15))


def shade(idx, steps):
    for lo, hi in RAMPS:
        if lo <= idx <= hi:
            return max(lo, min(hi, idx + steps))
    return idx
EYE, PUPIL = 0, 15
BLUSH = 81                       # a soft magenta (purple in every world)
NOSE = 29
GUN, GUN_LIGHT, GUN_DARK, GUN_TIP = 9, 6, 12, 24
MEMBRANE, MEMBRANE_EDGE = 92, 94

# Each ramp's darkest colour, for the outline.
EDGE = {}
for lo, hi in ((88, 95), (80, 86), (0, 15), (23, 29)):
    for i in range(lo, hi + 1):
        EDGE[i] = hi if lo != 0 else 15
EDGE[BELLY] = 6
EDGE[BELLY_SHADE] = 7
EDGE[EYE] = 13

# For the preview only: BLOCKS.000's colours at those indices.
PREVIEW = {0: (255, 255, 255), 1: (239, 239, 239), 2: (223, 223, 223), 3: (211, 211, 211), 4: (195, 195, 195),
           5: (182, 182, 182), 6: (170, 170, 170), 7: (154, 154, 154), 8: (142, 142, 142), 9: (125, 125, 125),
           10: (113, 113, 113), 11: (101, 101, 101), 12: (85, 85, 85), 13: (73, 73, 73), 14: (56, 56, 56),
           15: (44, 44, 44), 23: (93, 0, 255), 24: (77, 0, 219), 25: (65, 0, 186), 26: (52, 0, 154),
           27: (40, 0, 117), 28: (28, 0, 85), 29: (16, 0, 52), 32: (255, 56, 0), 33: (239, 44, 0),
           34: (227, 36, 0), 35: (215, 28, 0), 36: (203, 20, 0), 37: (190, 12, 0), 38: (178, 4, 0),
           39: (166, 0, 0), 40: (150, 0, 0), 41: (134, 0, 0), 42: (117, 0, 0), 43: (105, 0, 0), 44: (89, 0, 0),
           80: (211, 0, 211), 81: (186, 32, 186), 82: (162, 20, 162), 83: (142, 12, 142), 84: (117, 8, 117),
           85: (97, 4, 97), 86: (73, 0, 73),
           88: (255, 125, 0), 89: (227, 109, 0), 90: (199, 93, 0), 91: (170, 81, 0), 92: (146, 69, 0),
           93: (117, 52, 0), 94: (89, 40, 0), 95: (65, 28, 0)}


class Pose:
    """Everything that moves, in pixels and degrees, facing right."""

    def __init__(self, **kw):
        self.bob = 0.0          # body up (+) / down
        self.lean = 0.0         # body tilt, degrees forward
        self.legs = (0.0, 0.0)  # leg swing angles (front, back), degrees
        self.knees = (0.0, 0.0)  # how far each foot is lifted
        self.arm = 0.0          # gun arm angle, degrees (0 = level forward)
        self.tail = 0.0         # tail swing, degrees
        self.ears = 0.0         # ears back
        self.band = 0.0         # bandana tails' flutter
        self.glide = 0.0        # 0..1 membrane spread
        self.crouch = 0.0       # 0..1
        self.look = 0.0         # eye: -1 down .. 1 up
        self.hurt = False
        self.spin = None        # degrees: the whole body rolled (thrown)
        self.gun = True
        self.swim = 0.0
        self.head = None
        self.__dict__.update(kw)


def label(ctx, idx):
    ctx.set_source_rgba(idx / 255.0, 0, 0, 1)


def ellipse(ctx, x, y, rx, ry, idx, rot=0.0):
    ctx.save()
    ctx.translate(x, y)
    ctx.rotate(math.radians(rot))
    ctx.scale(rx, ry)
    ctx.arc(0, 0, 1, 0, 2 * math.pi)
    ctx.restore()
    label(ctx, idx)
    ctx.fill()


def shaded_ellipse(ctx, x, y, rx, ry, idx, rot=0.0, light=True):
    """An ellipse with a shadow crescent on its lower back side and, if
    `light`, a highlight crescent at its upper front."""
    def path(ox, oy, sx=1.0, sy=1.0):
        ctx.save()
        ctx.translate(x + ox, y + oy)
        ctx.rotate(math.radians(rot))
        ctx.scale(rx * sx, ry * sy)
        ctx.arc(0, 0, 1, 0, 2 * math.pi)
        ctx.restore()
    path(0, 0)
    label(ctx, shade(idx, 2))
    ctx.fill()
    # The lit part: the ellipse moved towards the light, inside the original.
    ctx.save()
    path(0, 0)
    ctx.clip()
    path(rx * 0.22, -ry * 0.24)
    label(ctx, idx)
    ctx.fill()
    if light:
        path(rx * 0.42, -ry * 0.5, 0.55, 0.45)
        label(ctx, shade(idx, -2))
        ctx.fill()
    ctx.restore()


def capsule(ctx, x0, y0, x1, y1, r, idx):
    ctx.set_line_width(2 * r)
    ctx.set_line_cap(cairo.LINE_CAP_ROUND)
    label(ctx, idx)
    ctx.move_to(x0, y0)
    ctx.line_to(x1, y1)
    ctx.stroke()


def poly(ctx, pts, idx):
    ctx.move_to(*pts[0])
    for p in pts[1:]:
        ctx.line_to(*p)
    ctx.close_path()
    label(ctx, idx)
    ctx.fill()


def draw(ctx, p):
    """Riff in native pixel units, anchor at (AX, AY)."""
    ctx.translate(AX, AY)
    if p.spin is not None:
        ctx.translate(0, -12)
        ctx.rotate(math.radians(p.spin))
        ctx.translate(0, 12)
    crouch = p.crouch * 2.5
    hip = (-1.0, -5.5 + p.bob + crouch)

    def leg(angle, lift, idx, foot_idx):
        # Short legs (he's a kid): half Jazz's proportion.
        a = math.radians(angle)
        length = 3.5 - crouch * 0.2
        kx = hip[0] + math.sin(a) * length
        ky = hip[1] + math.cos(a) * length - lift * 0.6
        capsule(ctx, hip[0], hip[1], kx, ky, 2.1, shade(idx, 2))
        capsule(ctx, hip[0] + 0.4, hip[1] - 0.4, kx + 0.4, ky - 0.4, 1.3, idx)
        shaded_ellipse(ctx, kx + 1.6, ky + 0.6, 2.8, 1.5, foot_idx, light=False)

    # The far leg and arm first, darker.
    leg(p.legs[1], p.knees[1], FUR_DARK, FUR_DARK)

    # The tail: a big S-curve plume behind, its tip lighter.
    ctx.save()
    ctx.translate(hip[0] - 3, hip[1] - 1)
    ctx.rotate(math.radians(-p.tail))

    def tail_path():
        ctx.move_to(0, 0)
        ctx.curve_to(-9, 2, -13, -8, -9, -16)
        ctx.curve_to(-6, -22, 2, -21, 1, -15)
        ctx.curve_to(-4, -16, -5, -9, -1, -5)
        ctx.close_path()
    tail_path()
    label(ctx, shade(TAIL, 3))
    ctx.fill()
    ctx.save()
    tail_path()
    ctx.clip()
    ctx.translate(1.3, -1.2)
    tail_path()
    label(ctx, TAIL)
    ctx.fill()
    ctx.restore()
    ctx.move_to(-9, -16)
    ctx.curve_to(-6, -22, 2, -21, 1, -15)
    ctx.curve_to(-3, -17, -6, -15, -9, -16)
    label(ctx, TAIL_LIGHT)
    ctx.fill()
    ctx.restore()

    # The gliding membrane, between the arm and the leg.
    if p.glide > 0:
        s = p.glide
        poly(ctx, [(hip[0] - 6, hip[1] + 2), (hip[0] - 12 * s, hip[1] - 4), (hip[0] - 9 * s - 2, hip[1] - 12),
                   (hip[0] + 9 * s + 3, hip[1] - 13), (hip[0] + 12 * s + 2, hip[1] - 5), (hip[0] + 6, hip[1] + 2)],
             MEMBRANE)
        poly(ctx, [(hip[0] - 6, hip[1] + 2), (hip[0] - 12 * s, hip[1] - 4), (hip[0] + 12 * s + 2, hip[1] - 5), (hip[0] + 6, hip[1] + 2)],
             shade(MEMBRANE, 2))

    # The body, leaning, with a white belly.
    ctx.save()
    ctx.translate(hip[0], hip[1])
    ctx.rotate(math.radians(p.lean))
    shaded_ellipse(ctx, 0.5, -5.5, 5.2, 6.5, FUR)
    shaded_ellipse(ctx, 2.2, -4.5, 3.0, 5.0, BELLY, light=False)
    ellipse(ctx, 2.6, -1.8, 2.4, 1.8, BELLY_SHADE)
    neck = (1.0, -11.0)
    ctx.restore()
    lr = math.radians(p.lean)
    hx = hip[0] + neck[0] * math.cos(lr) - neck[1] * math.sin(lr)
    hy = hip[1] + neck[0] * math.sin(lr) + neck[1] * math.cos(lr)

    # The head: big and round (he's a kid), round ears, big shiny eyes (the
    # far one peeking past his snout), a button nose, a blush, and a purple
    # bandana like his hero's with its tails flying back.
    hx += 1.5
    hy -= 3.4
    for ex, ey in ((-3.4, -6.6), (1.2, -7.6)):
        shaded_ellipse(ctx, hx + ex - p.ears, hy + ey + abs(p.ears) * 0.3, 2.7, 3.2, FUR_DARK if ex < 0 else FUR, -10, light=False)
        ellipse(ctx, hx + ex - p.ears + 0.3, hy + ey + 0.5, 1.3, 1.9, BLUSH if ex > 0 else BELLY_SHADE, -10)
    shaded_ellipse(ctx, hx, hy, 6.9, 6.4, FUR)
    # Big puffy cheeks, his face turned three-quarters to the player (as
    # Jazz's is): the near cheek low in front, the far one bulging past the
    # head's outline.
    shaded_ellipse(ctx, hx + 6.0, hy + 2.6, 2.6, 2.4, BELLY, light=False)
    shaded_ellipse(ctx, hx + 2.6, hy + 3.2, 3.3, 2.6, BELLY, light=False)
    stamped = p.spin is None and not p.hurt
    if not stamped:
        shaded_ellipse(ctx, hx + 3.9, hy + 2.9, 2.9, 2.0, BELLY, light=False)   # snout
        ellipse(ctx, hx + 6.3, hy + 2.1, 1.1, 0.9, NOSE)                         # button nose
    # bandana
    ctx.save()
    ctx.rectangle(hx - 8, hy - 6.2, 16, 2.4)
    ctx.clip()
    ellipse(ctx, hx, hy, 7.1, 6.6, BAND)
    ctx.restore()
    ctx.save()
    ctx.rectangle(hx - 8, hy - 6.2, 16, 0.9)
    ctx.clip()
    ellipse(ctx, hx, hy, 7.1, 6.6, BAND_LIGHT)
    ctx.restore()
    f = p.band
    poly(ctx, [(hx - 5.6, hy - 5.3), (hx - 11.5, hy - 7.5 - f), (hx - 12.5, hy - 4.5 - f), (hx - 6.1, hy - 3.8)], BAND)
    poly(ctx, [(hx - 5.6, hy - 4.5), (hx - 10.5, hy - 2.0 + f), (hx - 12.0, hy + 0.0 + f), (hx - 6.1, hy - 3.2)], BAND_DARK)
    # eyes
    if p.hurt:
        capsule(ctx, hx + 1.2, hy - 1.4, hx + 4.0, hy + 1.0, 0.55, PUPIL)
        capsule(ctx, hx + 1.2, hy + 1.0, hx + 4.0, hy - 1.4, 0.55, PUPIL)
    elif not stamped:
        lk = p.look * 0.8
        ellipse(ctx, hx + 5.5, hy - 0.4, 1.0, 2.0, EYE)                      # far eye, peeking
        ellipse(ctx, hx + 5.8, hy - 0.2 - lk, 0.7, 1.4, PUPIL)
        ellipse(ctx, hx + 2.4, hy - 0.2, 2.3, 2.9, EYE)                      # near eye
        ellipse(ctx, hx + 3.0, hy + 0.1 - lk, 1.6, 2.2, PUPIL)
        ellipse(ctx, hx + 3.5, hy - 0.9 - lk, 0.65, 0.75, EYE)               # glint
    p.head = (AX + hx, AY + hy) if stamped else None

    # Near leg.
    leg(p.legs[0], p.knees[0], FUR, FUR_DARK)

    # Near arm with his little blaster.
    sx, sy = hx - 1.5, hy + 6.5
    a = math.radians(p.arm)
    ex, ey = sx + math.cos(a) * 5.0, sy - math.sin(a) * 5.0
    if p.swim:
        ex, ey = sx + 4.0, sy - 2.0 + p.swim
    capsule(ctx, sx, sy, ex, ey, 1.6, FUR_DARK)
    if not p.glide:
        capsule(ctx, sx + 0.3, sy - 0.4, ex + 0.3, ey - 0.4, 0.9, FUR)
    if p.gun and not p.glide:
        ctx.save()
        ctx.translate(ex, ey)
        ctx.rotate(-a)
        ctx.rectangle(-0.5, -2.2, 6.5, 2.6)
        label(ctx, GUN)
        ctx.fill()
        ctx.rectangle(0.0, -2.2, 5.5, 0.9)
        label(ctx, GUN_LIGHT)
        ctx.fill()
        ctx.rectangle(5.5, -2.0, 1.6, 2.0)
        label(ctx, GUN_TIP)
        ctx.fill()
        ctx.rectangle(0.2, 0.2, 1.8, 2.4)
        label(ctx, GUN_DARK)
        ctx.fill()
        ctx.restore()
    shaded_ellipse(ctx, ex, ey, 1.6, 1.5, FUR_LIGHT, light=False)   # hand


FUR_TEXTURE = True          # hair strands on his fur (fur_texture)

# Riff's face, pixel by pixel (a drawn face this small comes out muddled).
# Facing right; the column marked by the origin (row 4, col 2 here) sits on
# the head's centre. W eye white, K pupil, G glint, M snout, N nose,
# F fur framing the eyes (so they don't run into the white cheeks), B
# blush, S his little "w" smile (D open mouth, T tongue and L lids for other
# faces), . leave as drawn. The face is three-quarters to the player, as
# Jazz's is: both big round eyes show, looking the same way. `look` moves the pupils up or down.
FACE = [
    "....WW..W..",
    "...WKGW.WK.",
    "...WKKW.WK.",
    "...WKKW.WK.",
    "...FWWF.WF.",
    "..B.FS.SFB.",
    "......S....",
]
FACE_ORIGIN = (3, 3)        # the head centre's place in FACE (col, row)
FACE_COLOURS = {"W": EYE, "K": PUPIL, "G": EYE, "M": BELLY, "N": NOSE, "B": BLUSH, "S": FUR_EDGE,
                "D": FUR_EDGE, "T": BLUSH, "L": FUR_DARK, "F": FUR}


def stamp_face(px, p):
    if not p.head:
        return
    cx, cy = int(round(p.head[0])), int(round(p.head[1]))
    shift = -1 if p.look > 0.5 else (1 if p.look < -0.5 else 0)
    for r, row in enumerate(FACE):
        for c, ch in enumerate(row):
            if ch == ".":
                continue
            x, y = cx + c - FACE_ORIGIN[0], cy + r - FACE_ORIGIN[1]
            if ch in "KG" and shift:
                # Pupils look up or down within the eye.
                y += shift
                if not (0 <= y < CH) or not FACE[r + shift][c] in "WKG" if 0 <= r + shift < len(FACE) else True:
                    continue
            # The far eye may sit on the head's outline (as Jazz's does): it
            # can draw past the edge; the rest of the face stays on the head.
            far = c - FACE_ORIGIN[0] >= 5 and ch in "WK"
            if 0 <= x < CW and 0 <= y < CH and (px[y][x] != KEY or far):
                px[y][x] = FACE_COLOURS[ch]


def fur_texture(px):
    """Hair: short strands slanting down and back (one shade darker), in
    staggered rows, with the odd lighter fleck, on the inside of every fur
    and tail area (not its edge, eyes or face)."""
    src = [row[:] for row in px]
    for y in range(1, CH - 1):
        for x in range(1, CW - 1):
            v = src[y][x]
            if not (88 <= v <= 94):
                continue
            if any(not (88 <= src[y + dy][x + dx] <= 95) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                continue
            row_shift = (y // 2) * 2 + (y // 2) % 3        # stagger each pair of rows
            if (x + y + row_shift) % 4 == 0 and y % 2 == 0:
                px[y][x] = min(95, v + 2)                     # a strand's head...
                if 88 <= src[y + 1][x - 1] <= 94:
                    px[y + 1][x - 1] = min(95, src[y + 1][x - 1] + 1)   # ...and its tail, down and back
            elif (x * 7 + y * 13) % 17 == 0 and v > 88:
                px[y][x] = v - 1                              # a lighter fleck


def fur_tufts(px):
    """Tufts: single hairs poking out of the fur's outline, up and back
    (on the tail, the head and the back), every few pixels."""
    src = [row[:] for row in px]
    for y in range(1, CH - 1):
        for x in range(1, CW - 1):
            v = src[y][x]
            if not (88 <= v <= 94):
                continue
            for dx, dy in ((0, -1), (-1, 0), (-1, -1)):
                nx, ny = x + dx, y + dy
                if src[ny][nx] != KEY or (x * 3 + y * 5) % 4:
                    continue
                # Only where the outline runs on beyond the tuft (no stray dots).
                if src[ny + dx][nx - dy] == KEY and src[ny - dx][nx + dy] == KEY:
                    px[ny][nx] = 93
                    break


def render(p):
    """One frame: (w, h, indices) cropped, and the anchor within it."""
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, CW * SS, CH * SS)
    ctx = cairo.Context(surf)
    ctx.set_antialias(cairo.ANTIALIAS_NONE)
    ctx.scale(SS, SS)
    draw(ctx, p)
    surf.flush()
    data = bytes(surf.get_data())
    stride = surf.get_stride()
    # Majority per pixel (premultiplied ARGB, little-endian: B G R A).
    px = [[KEY] * CW for _ in range(CH)]
    for y in range(CH):
        for x in range(CW):
            votes = {}
            for sy in range(SS):
                row = (y * SS + sy) * stride
                for sx in range(SS):
                    o = row + (x * SS + sx) * 4
                    a = data[o + 3]
                    idx = data[o + 2] if a >= 128 else KEY
                    votes[idx] = votes.get(idx, 0) + 1
            best = max(votes.items(), key=lambda kv: kv[1])[0]
            if votes.get(KEY, 0) > SS * SS // 2:
                best = KEY
            elif best == KEY:
                best = max((kv for kv in votes.items() if kv[0] != KEY), key=lambda kv: kv[1])[0]
            px[y][x] = best
    if FUR_TEXTURE:
        fur_texture(px)
        fur_tufts(px)
    stamp_face(px, p)
    # A dark edge where the sprite meets the background.
    out = [row[:] for row in px]
    for y in range(CH):
        for x in range(CW):
            v = px[y][x]
            if v == KEY:
                continue
            edge = any(not (0 <= x + dx < CW and 0 <= y + dy < CH) or px[y + dy][x + dx] == KEY
                       for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            if edge:
                out[y][x] = EDGE.get(v, 15)
    # Crop to what's drawn.
    ys = [y for y in range(CH) if any(v != KEY for v in out[y])]
    xs = [x for x in range(CW) if any(out[y][x] != KEY for y in range(CH))]
    x0, x1, y0, y1 = min(xs), max(xs) + 1, min(ys), max(ys) + 1
    crop = [out[y][x0:x1] for y in range(y0, y1)]
    return x1 - x0, y1 - y0, crop, AX - x0, AY - y0


def frames():
    """name -> list of poses."""
    F = {}
    F["stand"] = [Pose(tail=-4, band=0), Pose(tail=0, bob=-0.5, band=0.5), Pose(tail=4, band=1), Pose(tail=0, bob=-0.5, band=0.5)]
    walk = []
    for i in range(6):
        t = i / 6 * 2 * math.pi
        walk.append(Pose(legs=(math.sin(t) * 30, -math.sin(t) * 30), knees=(max(0, math.cos(t)) * 2.2, max(0, -math.cos(t)) * 2.2),
                         bob=abs(math.sin(t)) * 0.8, tail=math.sin(t) * 6, band=1 + math.sin(t), lean=4))
    F["walk"] = walk
    run = []
    for i in range(4):
        t = i / 4 * 2 * math.pi
        run.append(Pose(legs=(math.sin(t) * 48, -math.sin(t) * 48), knees=(max(0, math.cos(t)) * 3.5, max(0, -math.cos(t)) * 3.5),
                        bob=abs(math.sin(t)) * 1.5, tail=12 + math.sin(t) * 6, band=2.5, ears=1.2, lean=14, arm=-10))
    F["run"] = run
    F["jump"] = [Pose(legs=(25, -35), knees=(2.5, 1), bob=1, tail=18, band=2.5, arm=20, look=0.6, lean=-6)]
    F["fall"] = [Pose(legs=(-15, 20), knees=(0, 0.5), bob=0, tail=-20, band=-1.5, arm=40, look=-0.6, ears=-1)]
    F["glide"] = [Pose(glide=1.0, legs=(55, -55), knees=(0, 0), tail=30, band=2.5, ears=1.5, lean=10, arm=60, gun=False),
                  Pose(glide=0.85, legs=(50, -50), knees=(0, 0), tail=34, band=3.2, ears=1.5, lean=10, arm=55, gun=False, bob=0.5)]
    F["shoot"] = [Pose(arm=0, tail=-6, band=1, lean=-4), Pose(arm=6, tail=-8, band=1.5, lean=-8, bob=-0.5)]
    F["hurt"] = [Pose(hurt=True, legs=(-30, 25), arm=70, tail=-30, ears=-1.5, lean=-18, band=-2, gun=False)]
    F["die"] = [Pose(hurt=True, spin=a, legs=(-30, 25), arm=80, tail=-30, ears=-1.5, gun=False) for a in (-30, -70, -110, -150)]
    F["lookup"] = [Pose(look=1.0, arm=75, tail=6, lean=-10, band=0.5)]
    F["crouch"] = [Pose(crouch=1.0, look=-1.0, arm=-25, tail=-14, legs=(35, -30), band=0)]
    F["swim"] = [Pose(swim=s, legs=(l, -l), lean=25, tail=12, ears=1.5, band=2.5, gun=False) for s, l in ((0, 30), (-2, -10), (-3, -40), (-1, 0))]
    F["spring"] = [Pose(legs=(-5, 5), knees=(0, 0), bob=2, tail=-10, band=-3, arm=85, look=1.0, ears=-1.5)]
    F["thrown"] = [Pose(spin=a, legs=(40, -40), knees=(3, 3), tail=25, arm=50, gun=False) for a in (0, 90, 180, 270)]
    F["cheer"] = [Pose(arm=90, look=1.0, bob=b, tail=t, band=1.5) for b, t in ((0, 0), (1.5, 8))]
    return F


def main():
    F = frames()
    sheet_w = 0
    rendered = []   # (name, i, w, h, px, ax, ay, x)
    for name, poses in F.items():
        for i, p in enumerate(poses):
            w, h, px, ax, ay = render(p)
            rendered.append((name, i, w, h, px, ax, ay, sheet_w))
            sheet_w += w
    sheet_h = max(r[3] for r in rendered)
    raw = bytearray([KEY]) * (sheet_w * sheet_h)
    for name, i, w, h, px, ax, ay, x in rendered:
        for y in range(h):
            for xx in range(w):
                raw[y * sheet_w + x + xx] = px[y][xx]
    os.makedirs(os.path.join(ROOT, "scripts", "sprites"), exist_ok=True)
    with open(os.path.join(ROOT, "scripts", "sprites", "riff.raw"), "wb") as f:
        f.write(raw)
    lines = ["-- Riff's frames in riff.raw (drawn by tools/make_riff.py; don't edit by hand).",
             "-- x, y, w, h in the sheet; ax, ay: the anchor (between his feet) within the frame.",
             "return {", f"  width = {sheet_w}, height = {sheet_h},", "  anims = {"]
    for name, poses in F.items():
        fr = [r for r in rendered if r[0] == name]
        items = ", ".join(f"{{ x = {r[7]}, y = 0, w = {r[2]}, h = {r[3]}, ax = {r[5]}, ay = {r[6]} }}" for r in fr)
        lines.append(f"    {name} = {{ {items} }},")
    lines += ["  },", "}", ""]
    with open(os.path.join(ROOT, "scripts", "sprites", "riff.lua"), "w") as f:
        f.write("\n".join(lines))
    # The preview: every frame on a sky-coloured strip, 4x.
    img = Image.new("RGB", (sheet_w, sheet_h), (64, 96, 160))
    for y in range(sheet_h):
        for x in range(sheet_w):
            v = raw[y * sheet_w + x]
            if v != KEY:
                img.putpixel((x, y), PREVIEW.get(v, (255, 0, 255)))
    img = img.resize((sheet_w * 4, sheet_h * 4), Image.NEAREST)
    img.save(os.path.join(ROOT, "assets", "riff_preview.png"))
    print(f"{len(rendered)} frames, sheet {sheet_w}x{sheet_h}")


if __name__ == "__main__":
    main()

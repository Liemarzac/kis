# Track geometry shared by make_track.py and data/station/make_station.py: dimensions, colours, and
# helpers sweeping profiles along centre lines into a bmesh with a vertex colour layer. Imported by
# those scripts from inside Blender; not run on its own.
import math

CELL = 20.0                     # The grid's cells, in metres: kisRail/kisTrack.h has the same.
DIAGONAL = CELL * math.sqrt(2.0)    # A straight's length laid on the grid's diagonals, corner to corner.

# Chunky, like a toy's track: the bed is half a cell wide, the rails and sleepers about 2.8 times a real
# track's, and the gauge a little wider still. kisRail/kisTrack.h has the bed's width, the gauge and the
# rails' top.
GAUGE = 4.0                     # Between the inner faces of the rail heads.
RAIL_SCALE = 2.5                # Of RAIL_PROFILE, a real rail's.
RAIL_HEAD_W = 0.072 * RAIL_SCALE
RAIL_X = GAUGE / 2 + RAIL_HEAD_W / 2

BALLAST_TOP_W, BALLAST_BOTTOM_W, BALLAST_TOP_Z = 8.4, 10.0, 0.60
SLEEPER_LEN, SLEEPER_W, SLEEPER_Z0, SLEEPER_Z1 = 6.4, 1.0, 0.50, 0.85
SLEEPER_SPACING = 2.5
RAIL_Z0 = SLEEPER_Z1 + 0.03     # On its pad; its top is then at 1.29.

BALLAST = (0.36, 0.34, 0.31)
SLEEPER = (0.62, 0.61, 0.57)
RAIL = (0.30, 0.25, 0.21)       # Rusty sides.
RAIL_HEAD = (0.62, 0.63, 0.66)  # Polished by the wheels.

# Flat-bottom rail profile, (x, z) around its own centre line, clockwise seen along the track (like the
# ballast's, which sweep() relies on for outward faces): up the left side, across the head, down the right.
RAIL_PROFILE = [(-0.075, 0.000), (-0.075, 0.012), (-0.010, 0.030), (-0.008, 0.115), (-0.036, 0.128), (-0.036, 0.165),
                (0.036, 0.165), (0.036, 0.128), (0.008, 0.115), (0.010, 0.030), (0.075, 0.012), (0.075, 0.000)]
RAIL_HEAD_TOP_EDGE = 5          # From profile point 5 to 6: the running surface, painted RAIL_HEAD.

# ---------------------------------------------------------------- centre lines
# A centre line is a function of the distance s along it, giving the position and the unit tangent.
def straight_line(s):
    return (0.0, s), (0.0, 1.0)

def point(line, s, x, z):
    # x across the centre line, positive on the right of the direction of travel.
    (px, py), (tx, ty) = line(s)
    return (px + ty * x, py - tx * x, z)

def paint(faces, color, col_layer):
    for f in faces:
        f.smooth = False
        for l in f.loops:
            l[col_layer] = (*color, 1.0)

def sweep(bm, col_layer, line, length, nSegs, profile, closed, colors):
    # A profile, (x, z) across the centre line, swept along it. colors[i] paints the faces from profile point i.
    rings = []
    for iSeg in range(nSegs + 1):
        s = length * iSeg / nSegs
        rings.append([bm.verts.new(point(line, s, x, z)) for (x, z) in profile])
    nEdges = len(profile) if closed else len(profile) - 1
    for iSeg in range(nSegs):
        a, b = rings[iSeg], rings[iSeg + 1]
        for i in range(nEdges):
            j = (i + 1) % len(profile)
            f = bm.faces.new((a[i], a[j], b[j], b[i]))
            paint([f], colors[i], col_layer)

def box_along(bm, col_layer, line, s, half_len_s, x0, x1, z0, z1, color):
    # A box across the centre line at s, half_len_s long along it.
    v = [bm.verts.new(point(line, s + ds, x, z)) for z in (z0, z1) for ds in (-half_len_s, half_len_s) for x in (x0, x1)]
    idx = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    paint([bm.faces.new([v[i] for i in q]) for q in idx], color, col_layer)

def shifted_line(x, y):
    # A straight centre line starting at (x, y), heading +Y.
    def line(s):
        return (x, y + s), (0.0, 1.0)
    return line

def make_ballast(bm, col_layer, line, length, dz=0.0):
    nSegs = max(1, int(math.ceil(length / 1.0)))
    hb, ht = BALLAST_BOTTOM_W / 2, BALLAST_TOP_W / 2
    sweep(bm, col_layer, line, length, nSegs, [(-hb, 0.0), (-ht, BALLAST_TOP_Z + dz), (ht, BALLAST_TOP_Z + dz), (hb, 0.0)], False, [BALLAST] * 3)

def make_track_bed(bm, col_layer, line, length, dz=0.0, keep_sleeper=None):
    # Ballast, sleepers evenly spaced so pieces tile (the first and last half a spacing from the ends),
    # and rails, along a centre line; dz lowers or raises it all, keep_sleeper(s) leaves sleepers out.
    make_ballast(bm, col_layer, line, length, dz)
    make_sleepers(bm, col_layer, line, length, dz, keep_sleeper)
    make_rails(bm, col_layer, line, length, max(1, int(math.ceil(length / 1.0))) * 2, dz)

def make_sleepers(bm, col_layer, line, length, dz=0.0, keep_sleeper=None):
    nSleepers = max(1, round(length / SLEEPER_SPACING))
    spacing = length / nSleepers
    for i in range(nSleepers):
        s = spacing * (i + 0.5)
        if keep_sleeper is None or keep_sleeper(s):
            box_along(bm, col_layer, line, s, SLEEPER_W / 2, -SLEEPER_LEN / 2, SLEEPER_LEN / 2, SLEEPER_Z0 + dz, SLEEPER_Z1 + dz, SLEEPER)

def make_rails(bm, col_layer, line, length, nSegs, dz=0.0):
    colors = [RAIL_HEAD if i == RAIL_HEAD_TOP_EDGE else RAIL for i in range(len(RAIL_PROFILE))]
    for side in (-1.0, 1.0):
        profile = [(side * RAIL_X + RAIL_SCALE * x, RAIL_Z0 + dz + RAIL_SCALE * z) for (x, z) in RAIL_PROFILE]
        sweep(bm, col_layer, line, length, nSegs, profile, True, colors)

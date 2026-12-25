# Draws the toolbar's icons as TGA files: tool_select.tga, tool_track.tga, tool_switch.tga, tool_station.tga,
# tool_train.tga, tool_signal.tga and tool_remove.tga, the switches' switch_left.tga and switch_right.tga,
# the station sizes' station_1.tga to station_4.tga, the trains' train_1.tga to train_4.tga, and the
# turn buttons' turn_view_left.tga, turn_view_right.tga and turn_piece.tga. Plain Python, no Blender:
#   python3 data/ui/make_icons.py data/ui
# Each icon is a pictogram on a rounded dark tile, drawn with 4x4 supersampling.
import math, os, struct, sys

SIZE = 128
SAMPLES = 4

out_dir = os.path.abspath(sys.argv[1])
os.makedirs(out_dir, exist_ok=True)

TILE = (0.19, 0.22, 0.27)
TILE_EDGE = (0.30, 0.34, 0.40)
INK = (0.92, 0.93, 0.95)
STEEL = (0.70, 0.73, 0.78)
WOOD = (0.62, 0.48, 0.32)
RED = (0.93, 0.22, 0.18)
AMBER = (1.00, 0.70, 0.15)
GREEN = (0.25, 0.85, 0.55)
BLUE = (0.30, 0.55, 0.90)
PLATFORM = (0.80, 0.79, 0.74)
BRICK = (0.72, 0.36, 0.26)

# ---------------------------------------------------------------- shapes, in units of the icon (0..1, Y down)
def rect(x0, y0, x1, y1):
    return lambda x, y: x0 <= x <= x1 and y0 <= y <= y1

def rounded_rect(x0, y0, x1, y1, r):
    def inside(x, y):
        cx = min(max(x, x0 + r), x1 - r)
        cy = min(max(y, y0 + r), y1 - r)
        return (x - cx) ** 2 + (y - cy) ** 2 <= r * r
    return inside

def circle(cx, cy, r):
    return lambda x, y: (x - cx) ** 2 + (y - cy) ** 2 <= r * r

def segment(x0, y0, x1, y1, w):
    # A thick line with round ends.
    def inside(x, y):
        dx, dy = x1 - x0, y1 - y0
        t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        return (x - x0 - t * dx) ** 2 + (y - y0 - t * dy) ** 2 <= (w / 2) ** 2
    return inside

def polygon(points):
    def inside(x, y):
        c = False
        n = len(points)
        for i in range(n):
            (xa, ya), (xb, yb) = points[i], points[(i + 1) % n]
            if (ya > y) != (yb > y) and x < (xb - xa) * (y - ya) / (yb - ya) + xa:
                c = not c
        return c
    return inside

# ---------------------------------------------------------------- icons: lists of (shape, colour), painted in order
def tile():
    return [(rounded_rect(0.02, 0.02, 0.98, 0.98, 0.16), TILE_EDGE), (rounded_rect(0.06, 0.06, 0.94, 0.94, 0.13), TILE)]

def select_icon():
    # A mouse pointer.
    layers = tile()
    layers.append((polygon([(0.32, 0.14), (0.32, 0.76), (0.46, 0.63), (0.56, 0.86), (0.67, 0.81), (0.57, 0.59), (0.76, 0.58)]), INK))
    return layers

def track_icon():
    layers = tile()
    for i in range(6):                                      # Sleepers, then rails over them.
        y = 0.17 + i * 0.13
        layers.append((rect(0.24, y, 0.76, y + 0.06), WOOD))
    layers.append((rect(0.33, 0.12, 0.39, 0.88), STEEL))
    layers.append((rect(0.61, 0.12, 0.67, 0.88), STEEL))
    return layers

def switch_icon(side):
    # A track seen from above going up, and a track curving off it to one side (-1 left, 1 right).
    def make():
        layers = tile()
        arc = []
        for i in range(9):
            a = math.radians(45.0) * i / 8
            arc.append((0.50 + side * 0.62 * (1.0 - math.cos(a)), 0.86 - 0.62 * math.sin(a)))
        for width, colour in ((0.20, WOOD), (0.07, STEEL)):
            layers.append((segment(0.50, 0.86, 0.50, 0.14, width), colour))
            for (xa, ya), (xb, yb) in zip(arc, arc[1:]):
                layers.append((segment(xa, ya, xb, yb, width), colour))
        return layers
    return make

def station_icon():
    layers = tile()
    layers.append((polygon([(0.14, 0.40), (0.50, 0.18), (0.86, 0.40)]), INK))         # Canopy roof.
    layers.append((rect(0.20, 0.40, 0.25, 0.70), INK))                                  # Columns.
    layers.append((rect(0.75, 0.40, 0.80, 0.70), INK))
    layers.append((rect(0.47, 0.40, 0.53, 0.70), INK))
    layers.append((rect(0.10, 0.70, 0.90, 0.80), STEEL))                                # Platform.
    layers.append((rect(0.10, 0.84, 0.90, 0.87), WOOD))                                 # Track beside it.
    return layers

def train_icon():
    layers = tile()
    layers.append((rounded_rect(0.12, 0.30, 0.88, 0.70, 0.06), BLUE))                   # Body.
    layers.append((rect(0.12, 0.58, 0.88, 0.64), INK))                                   # Stripe.
    for x in (0.20, 0.36, 0.52):                                                          # Windows.
        layers.append((rect(x, 0.38, x + 0.11, 0.50), INK))
    layers.append((polygon([(0.70, 0.38), (0.80, 0.38), (0.86, 0.50), (0.70, 0.50)]), INK))   # Cab window.
    for x in (0.26, 0.42, 0.62, 0.78):                                                    # Wheels.
        layers.append((circle(x, 0.74, 0.065), STEEL))
    layers.append((rect(0.08, 0.80, 0.92, 0.84), STEEL))                                 # Rail.
    return layers

def signal_icon():
    layers = tile()
    layers.append((rect(0.47, 0.50, 0.53, 0.90), STEEL))                                 # Post.
    layers.append((rect(0.38, 0.88, 0.62, 0.92), STEEL))                                 # Base.
    layers.append((rounded_rect(0.34, 0.10, 0.66, 0.62, 0.08), (0.06, 0.06, 0.07)))     # Head.
    layers.append((circle(0.50, 0.21, 0.07), AMBER))                                     # Lamps, top to bottom.
    layers.append((circle(0.50, 0.36, 0.07), GREEN))
    layers.append((circle(0.50, 0.51, 0.07), RED))
    return layers

def remove_icon():
    layers = tile()
    layers.append((segment(0.28, 0.28, 0.72, 0.72, 0.13), RED))
    layers.append((segment(0.72, 0.28, 0.28, 0.72, 0.13), RED))
    return layers

def station_size_icon(n):
    # A station seen from above, its n tracks running across: an island platform between each two
    # tracks, and a side platform with the building beyond the last, as make_station.py lays them.
    def make():
        layers = tile()
        top, bottom = 0.14, 0.86
        rows = "BP" + "TP" * (n - 1) + "T"      # Top to bottom: the station's left to right.
        h = (bottom - top) / len(rows)
        for i, kind in enumerate(rows):
            y0 = top + i * h
            if kind == "T":
                layers.append((rect(0.12, y0 + h * 0.30, 0.88, y0 + h * 0.70), WOOD))
                layers.append((rect(0.12, y0 + h * 0.36, 0.88, y0 + h * 0.44), STEEL))
                layers.append((rect(0.12, y0 + h * 0.56, 0.88, y0 + h * 0.64), STEEL))
            elif kind == "P":
                layers.append((rect(0.22, y0 + h * 0.12, 0.78, y0 + h * 0.88), PLATFORM))
            else:
                layers.append((rect(0.36, y0 + h * 0.05, 0.64, y0 + h * 0.95), BRICK))
        return layers
    return make

def train_size_icon(n):
    # A train seen from the side: a red locomotive and n green carriages, on a rail.
    def make():
        layers = tile()
        unit = 0.80 / (1.4 + n + 0.1 * n)
        x = 0.10
        for i in range(n + 1):
            w = unit * (1.4 if i == 0 else 1.0)
            colour = (0.85, 0.20, 0.15) if i == 0 else (0.20, 0.60, 0.40)
            layers.append((rounded_rect(x, 0.40, x + w, 0.64, 0.02), colour))
            if i == 0:
                layers.append((rect(x + w - unit * 0.30, 0.44, x + w - unit * 0.08, 0.52), INK))
                layers.append((rect(x, 0.40, x + unit * 0.12, 0.64), AMBER))
            else:
                layers.append((rect(x + w * 0.15, 0.45, x + w * 0.85, 0.52), INK))
            for wx in (x + w * 0.25, x + w * 0.75):
                layers.append((circle(wx, 0.67, unit * 0.13), STEEL))
            x += w + unit * 0.1
        layers.append((rect(0.08, 0.72, 0.92, 0.75), STEEL))
        return layers
    return make

def turn_arrow(cx, cy, r, side, colour, start, sweep):
    # An arc from the angle start (degrees, anticlockwise from the right), sweep degrees long, with an arrow
    # head at its end: anticlockwise for side -1 (as turning left), its mirror image for 1.
    def at(a, radius):
        a = math.radians(a)
        return (cx - side * radius * math.cos(a), cy - radius * math.sin(a))
    points = [at(start + sweep * i / 24, r) for i in range(25)]
    layers = [(segment(xa, ya, xb, yb, 0.085), colour) for (xa, ya), (xb, yb) in zip(points, points[1:])]
    end = start + sweep
    layers.append((polygon([at(end - 4, r - 0.14), at(end - 4, r + 0.14), at(end + 38, r)]), colour))
    return layers

def turn_view_icon(side):
    # A camera, and an arrow over it the way the view turns: left (-1, anticlockwise) or right (1).
    def make():
        layers = tile()
        layers.append((rounded_rect(0.28, 0.52, 0.72, 0.82, 0.05), STEEL))
        layers.append((rect(0.40, 0.46, 0.60, 0.54), STEEL))
        layers.append((circle(0.50, 0.67, 0.105), TILE))
        layers.append((circle(0.50, 0.67, 0.060), INK))
        layers += turn_arrow(0.50, 0.52, 0.34, side, INK, 20, 120)
        return layers
    return make

def turn_piece_icon():
    # A piece of track in a turning arrow.
    layers = tile()
    for i in range(4):
        y = 0.345 + i * 0.09
        layers.append((rect(0.37, y, 0.63, y + 0.045), WOOD))
    layers.append((rect(0.42, 0.32, 0.46, 0.68), STEEL))
    layers.append((rect(0.54, 0.32, 0.58, 0.68), STEEL))
    layers += turn_arrow(0.50, 0.50, 0.33, -1, (1.00, 0.82, 0.25), 60, 260)
    return layers

ICONS = {
    "tool_select": select_icon,
    "tool_track": track_icon,
    "tool_switch": switch_icon(-1),
    "switch_left": switch_icon(-1),
    "switch_right": switch_icon(1),
    "tool_station": station_icon,
    "tool_train": train_icon,
    "tool_signal": signal_icon,
    "tool_remove": remove_icon,
    "station_1": station_size_icon(1),
    "station_2": station_size_icon(2),
    "station_3": station_size_icon(3),
    "station_4": station_size_icon(4),
    "train_1": train_size_icon(1),
    "train_2": train_size_icon(2),
    "train_3": train_size_icon(3),
    "train_4": train_size_icon(4),
    "turn_view_left": turn_view_icon(-1),
    "turn_view_right": turn_view_icon(1),
    "turn_piece": turn_piece_icon,
}

# ---------------------------------------------------------------- rasterizing
def write_tga(path, layers):
    with open(path, "wb") as f:
        f.write(struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, SIZE, SIZE, 24, 0x20))     # Top-down rows.
        rows = bytearray()
        for py in range(SIZE):
            for px in range(SIZE):
                acc = [0.0, 0.0, 0.0]
                for sy in range(SAMPLES):
                    for sx in range(SAMPLES):
                        x = (px + (sx + 0.5) / SAMPLES) / SIZE
                        y = (py + (sy + 0.5) / SAMPLES) / SIZE
                        color = (0.10, 0.11, 0.13)          # The toolbar's colour.
                        for shape, c in layers:
                            if shape(x, y):
                                color = c
                        for i in range(3):
                            acc[i] += color[i]
                r, g, b = (a / (SAMPLES * SAMPLES) for a in acc)
                rows += bytes((int(b * 255 + 0.5), int(g * 255 + 0.5), int(r * 255 + 0.5)))
        f.write(rows)

for name, make in ICONS.items():
    write_tga(os.path.join(out_dir, name + ".tga"), make())
    print("WROTE", name)

# Builds data/train/train.blend and, from its collections, locomotive.fbx and carriage.fbx: a chunky toy
# diesel locomotive and a carriage for the toy track (data/track/track_geometry.py).
# Run from the repository root: Blender -b --factory-startup --python data/train/make_train.py -- data/train
# The .blend is the source of truth once edited by hand: rerunning this overwrites it.
#
# Each vehicle is centred on its origin, its front towards +Y, its wheels on Z = 0 (the rails' top: the
# game puts it there). Its bogies pivot k_kisTrainBogieInset from its ends. kisRail/kisTrain.h has the
# lengths and the inset: change them together.
import bpy, bmesh, math, os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "track"))
from track_geometry import GAUGE, RAIL_HEAD_W, paint

out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
os.makedirs(out_dir, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0      # No train.blend1 backup.

LOCOMOTIVE_LENGTH = 12.0
CARRIAGE_LENGTH = 10.0
BOGIE_INSET = 2.5
WIDTH = 6.6
WHEEL_R = 0.75
WHEEL_W = 0.45
WHEEL_X = GAUGE / 2 + RAIL_HEAD_W / 2       # On the rails' centre lines.
FRAME_Z0, FRAME_Z1 = 1.5, 2.1               # The underframe, over the bogies.
BODY_Z1 = 6.2
ROOF_Z1 = 6.9

DARK = (0.12, 0.12, 0.13)
STEEL = (0.45, 0.46, 0.48)
RED = (0.78, 0.13, 0.10)
YELLOW = (0.98, 0.78, 0.10)
ROOF = (0.30, 0.31, 0.33)
GLASS = (0.10, 0.16, 0.22)
GREEN = (0.10, 0.42, 0.28)
CREAM = (0.93, 0.88, 0.72)
LAMP = (1.0, 0.97, 0.85)

def box(bm, col, x0, x1, y0, y1, z0, z1, color):
    v = [bm.verts.new((x, y, z)) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
    idx = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    paint([bm.faces.new([v[i] for i in q]) for q in idx], color, col)

def wheel(bm, col, x, y):
    # A cylinder across the track (along X), resting on Z = 0.
    n = 14
    rings = []
    for side in (-1, 1):
        cx = x + side * WHEEL_W / 2
        rings.append([bm.verts.new((cx, y + WHEEL_R * math.cos(2 * math.pi * i / n), WHEEL_R + WHEEL_R * math.sin(2 * math.pi * i / n))) for i in range(n)])
    a, b = rings
    for i in range(n):
        j = (i + 1) % n
        paint([bm.faces.new((a[i], a[j], b[j], b[i]))], DARK, col)
    paint([bm.faces.new(list(reversed(a))), bm.faces.new(b)], STEEL, col)

def bogie(bm, col, y):
    # Two axles under a frame, pivoting at y.
    for dy in (-1.1, 1.1):
        for side in (-1, 1):
            wheel(bm, col, side * WHEEL_X, y + dy)
    box(bm, col, -WHEEL_X - 0.5, WHEEL_X + 0.5, y - 1.9, y + 1.9, WHEEL_R - 0.2, FRAME_Z0, DARK)

def underframe(bm, col, length):
    half = length / 2
    bogie(bm, col, half - BOGIE_INSET)
    bogie(bm, col, -(half - BOGIE_INSET))
    box(bm, col, -WIDTH / 2 + 0.2, WIDTH / 2 - 0.2, -half, half, FRAME_Z0, FRAME_Z1, DARK)
    for y in (-half - 0.35, half):                                  # Buffer beams' buffers.
        for side in (-1, 1):
            box(bm, col, side * 2.0 - 0.35, side * 2.0 + 0.35, y, y + 0.35, 1.55, 2.05, STEEL)

def make_locomotive(name):
    bm = bmesh.new()
    col = bm.loops.layers.color.new("Col")
    half = LOCOMOTIVE_LENGTH / 2
    underframe(bm, col, LOCOMOTIVE_LENGTH)
    cab = 2.2
    # The engine room between the cabs, narrower, with grilles; a cab at each end, yellow at its nose.
    box(bm, col, -WIDTH / 2 + 0.5, WIDTH / 2 - 0.5, -half + cab, half - cab, FRAME_Z1, BODY_Z1 - 0.4, RED)
    box(bm, col, -WIDTH / 2 + 0.7, WIDTH / 2 - 0.7, -half + cab, half - cab, BODY_Z1 - 0.4, BODY_Z1 - 0.1, ROOF)
    for y in (-1.6, 0.0, 1.6):
        for side in (-1, 1):
            x = side * (WIDTH / 2 - 0.5)
            box(bm, col, x - 0.03, x + 0.03, y - 0.6, y + 0.6, 3.2, 4.8, DARK)
    for end in (-1, 1):
        y0, y1 = sorted((end * half, end * (half - cab)))
        box(bm, col, -WIDTH / 2, WIDTH / 2, y0, y1, FRAME_Z1, BODY_Z1, RED)
        box(bm, col, -WIDTH / 2 + 0.2, WIDTH / 2 - 0.2, y0 - 0.1, y1 + 0.1, BODY_Z1, ROOF_Z1, ROOF)
        ny = end * half
        ny0, ny1 = sorted((ny, ny + end * 0.06))
        box(bm, col, -WIDTH / 2 + 0.1, WIDTH / 2 - 0.1, ny0, ny1, FRAME_Z1, 4.4, YELLOW)        # Warning panel.
        box(bm, col, -WIDTH / 2 + 0.5, WIDTH / 2 - 0.5, ny0, ny1, 4.6, 5.9, GLASS)             # Windscreen.
        for side in (-1, 1):
            box(bm, col, side * 2.2 - 0.3, side * 2.2 + 0.3, ny0 - end * 0.02, ny1 + end * 0.02, 2.6, 3.2, LAMP)
            sx = side * WIDTH / 2
            sy0, sy1 = sorted((end * (half - 0.4), end * (half - cab + 0.4)))
            box(bm, col, sx - 0.04, sx + 0.04, sy0, sy1, 4.6, 5.8, GLASS)                       # Side windows.
    return make_object(name, bm)

def make_carriage(name):
    bm = bmesh.new()
    col = bm.loops.layers.color.new("Col")
    half = CARRIAGE_LENGTH / 2
    underframe(bm, col, CARRIAGE_LENGTH)
    box(bm, col, -WIDTH / 2, WIDTH / 2, -half + 0.2, half - 0.2, FRAME_Z1, BODY_Z1, GREEN)
    box(bm, col, -WIDTH / 2 + 0.2, WIDTH / 2 - 0.2, -half + 0.1, half - 0.1, BODY_Z1, ROOF_Z1, ROOF)
    for side in (-1, 1):
        sx = side * WIDTH / 2
        box(bm, col, sx - 0.03, sx + 0.03, -half + 0.2, half - 0.2, 4.2, 5.8, CREAM)            # The window band.
        for i in range(3):
            y = -half + 1.9 + i * 3.1
            box(bm, col, sx - 0.06, sx + 0.06, y - 1.1, y + 1.1, 4.45, 5.55, GLASS)
    for end in (-1, 1):                                                                          # Gangway doors.
        ey0, ey1 = sorted((end * (half - 0.2), end * (half - 0.05)))
        box(bm, col, -0.9, 0.9, ey0, ey1, FRAME_Z1, 5.6, DARK)
    return make_object(name, bm)

material = bpy.data.materials.new("train_vertex_color")
material.use_nodes = True
bsdf = material.node_tree.nodes["Principled BSDF"]
vc = material.node_tree.nodes.new("ShaderNodeVertexColor")
vc.layer_name = "Col"
material.node_tree.links.new(vc.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.6

def make_object(name, bm):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.use_auto_smooth = True
    me.auto_smooth_angle = math.radians(30)
    me.materials.append(material)
    ob = bpy.data.objects.new(name, me)
    current_collection.objects.link(ob)
    return ob

# One collection per exported file, each with one object: one submesh per .kmesh.
for name, make in (("locomotive", make_locomotive), ("carriage", make_carriage)):
    current_collection = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(current_collection)
    make(name)

blend = os.path.join(out_dir, "train.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend, relative_remap=True, compress=True)
for layer_collection in bpy.context.view_layer.layer_collection.children:
    bpy.context.view_layer.active_layer_collection = layer_collection
    bpy.ops.export_scene.fbx(filepath=os.path.join(out_dir, layer_collection.name + ".fbx"), use_active_collection=True, path_mode='STRIP')
print("WROTE", blend)

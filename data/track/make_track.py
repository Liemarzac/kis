# Builds data/track/track.blend, the ground's grass.tga and, from the .blend's collections,
# track_straight.fbx, track_arc_left.fbx, track_arc_right.fbx, track_switch_left.fbx,
# track_switch_right.fbx, the same five laid diagonally (track_straight_diagonal.fbx, ...),
# switch_arrow.fbx and ground.fbx.
# Run from the repository root: Blender -b --factory-startup --python data/track/make_track.py -- data/track
# The .blend is the source of truth once edited by hand: rerunning this overwrites it.
#
# Track is laid like a wooden toy set, its pieces joined end to end, each crossing one cell of the grid.
# Every piece starts at its origin heading +Y, its centre line on the ground plane (Z = 0):
# - the straight crosses from the middle of a side to the middle of the opposite one;
# - the left arc turns 45 degrees left, from the middle of a side to a far corner: a curve, then a short
#   straight to the corner; the right arc is its mirror image;
# - the left switch is a straight and a left arc from the same origin; the right switch mirrors it.
# The diagonal pieces are those the game lays heading a diagonal of the grid, in their own frame: the
# straight crosses from corner to corner, and the arcs start at a corner, their short straight first.
# kisRail/kisTrack.h has the same dimensions: change both together.
import bpy, bmesh, math, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from track_geometry import *

out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
os.makedirs(out_dir, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0      # No track.blend1 backup.

ARC_RADIUS = CELL / 2 * (1.0 + math.sqrt(2.0))
ARC_LEAD = CELL / 2 * (math.sqrt(2.0) - 1.0)    # The short straight at the corner's end.
ARC_CURVE = ARC_RADIUS * math.radians(45.0)
ARC_LENGTH = ARC_CURVE + ARC_LEAD

# ---------------------------------------------------------------- centre lines
# A centre line is a function of the distance s along it, giving the position and the unit tangent.
def arc_line(diagonal, side):
    # side is -1 to turn left, 1 to turn right.
    def line(s):
        before = min(s, ARC_LEAD) if diagonal else 0.0
        a = min(s - before, ARC_CURVE) / ARC_RADIUS
        after = max(s - before - ARC_CURVE, 0.0)
        x = ARC_RADIUS * (1.0 - math.cos(a)) + after * math.sin(a)
        y = before + ARC_RADIUS * math.sin(a) + after * math.cos(a)
        return (side * x, y), (side * math.sin(a), math.cos(a))
    return line

def arc_offset(diagonal, y):
    # How far an arc is from the straight, y along it; its far end's offset beyond its end.
    line = arc_line(diagonal, 1)
    lo, hi = 0.0, ARC_LENGTH
    for _ in range(40):
        s = (lo + hi) / 2
        lo, hi = (s, hi) if line(s)[0][1] < y else (lo, s)
    return line(lo)[0][0]

def make_piece(name, line, length):
    bm = bmesh.new()
    col_layer = bm.loops.layers.color.new("Col")
    make_track_bed(bm, col_layer, line, length)
    return make_object(name, bm)

def make_switch(name, diagonal, side):
    # The straight, then the arc a little lower where their beds overlap, its sleepers left out where the
    # straight's are; the straight's sleepers near the origin reach under the arc's rails too.
    length = DIAGONAL if diagonal else CELL
    bm = bmesh.new()
    col_layer = bm.loops.layers.color.new("Col")
    make_ballast(bm, col_layer, straight_line, length)
    make_rails(bm, col_layer, straight_line, length, 40)
    nSleepers = round(length / SLEEPER_SPACING)
    spacing = length / nSleepers
    line = arc_line(diagonal, side)
    end_y = line(ARC_LENGTH)[0][1]
    for i in range(nSleepers):
        y = spacing * (i + 0.5)
        offset = arc_offset(diagonal, y)
        reach = offset + SLEEPER_LEN / 2 if offset < SLEEPER_LEN and y < end_y else SLEEPER_LEN / 2
        x0, x1 = (-reach, SLEEPER_LEN / 2) if side < 0 else (-SLEEPER_LEN / 2, reach)
        box_along(bm, col_layer, straight_line, y, SLEEPER_W / 2, x0, x1, SLEEPER_Z0, SLEEPER_Z1, SLEEPER)
    def keep(s):
        return abs(line(s)[0][0]) >= SLEEPER_LEN
    make_track_bed(bm, col_layer, line, ARC_LENGTH, dz=-0.03, keep_sleeper=keep)
    return make_object(name, bm)

def make_switch_arrow(name):
    # A flat yellow arrow pointing +Y, a little over the rails, centred on the origin: the game lays it on
    # the route a switch is set to.
    bm = bmesh.new()
    col_layer = bm.loops.layers.color.new("Col")
    z0, z1 = 1.35, 1.6
    outline = [(-0.6, -2.0), (0.6, -2.0), (0.6, 0.2), (1.6, 0.2), (0.0, 2.2), (-1.6, 0.2), (-0.6, 0.2)]
    bottom = [bm.verts.new((x, y, z0)) for (x, y) in outline]
    top = [bm.verts.new((x, y, z1)) for (x, y) in outline]
    faces = [bm.faces.new(top), bm.faces.new(list(reversed(bottom)))]
    n = len(outline)
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new((bottom[i], bottom[j], top[j], top[i])))
    paint(faces, (0.98, 0.80, 0.12), col_layer)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return make_object(name, bm)

# ---------------------------------------------------------------- ground
def write_tga(path, size, pixel):
    with open(path, "wb") as f:
        f.write(struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, size, size, 24, 0))
        rows = bytearray()
        for y in range(size):           # Bottom-up, matching descriptor 0.
            for x in range(size):
                r, g, b = pixel((x + 0.5) / size, (y + 0.5) / size)
                rows += bytes((int(min(max(b, 0), 1) * 255 + 0.5), int(min(max(g, 0), 1) * 255 + 0.5), int(min(max(r, 0), 1) * 255 + 0.5)))
        f.write(rows)

def grass_pixel(u, v):
    # One grid cell of grass, its edges drawn as a faint line: tiled once per cell.
    n = math.sin(u * 37.0 + 1.3) * math.cos(v * 29.0) + 0.5 * math.sin(u * 91.0 - v * 73.0) + 0.3 * math.sin(u * 211.0 + v * 173.0)
    t = 0.5 + 0.2 * n
    color = (0.16 + 0.07 * t, 0.29 + 0.10 * t, 0.10 + 0.03 * t)
    edge = min(u, 1.0 - u, v, 1.0 - v)
    if edge < 0.008:
        color = tuple(c * 1.35 + 0.03 for c in color)
    return color

def make_ground(name, nCells):
    # nCells x nCells grid cells of grass centred on a cell centre at the origin, a little below Z = 0:
    # the texture repeats once per cell, so its edges draw the grid.
    write_tga(os.path.join(out_dir, "grass.tga"), 256, grass_pixel)
    image = bpy.data.images.load(os.path.join(out_dir, "grass.tga"))
    image.filepath = "//grass.tga"
    ground_mat = bpy.data.materials.new("ground")
    ground_mat.use_nodes = True
    tex = ground_mat.node_tree.nodes.new("ShaderNodeTexImage")
    tex.image = image
    ground_mat.node_tree.links.new(tex.outputs["Color"], ground_mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])

    half = nCells * CELL / 2
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    verts = [bm.verts.new((x, y, -0.02)) for (x, y) in ((-half, -half), (half, -half), (half, half), (-half, half))]
    face = bm.faces.new(verts)      # Facing +Z.
    for l in face.loops:
        l[uv].uv = ((l.vert.co.x + half) / CELL, (l.vert.co.y + half) / CELL)
    ob = make_object(name, bm, ground_mat)
    ob.data.use_auto_smooth = False
    return ob

material = bpy.data.materials.new("track_vertex_color")
material.use_nodes = True
bsdf = material.node_tree.nodes["Principled BSDF"]
vc = material.node_tree.nodes.new("ShaderNodeVertexColor")
vc.layer_name = "Col"
material.node_tree.links.new(vc.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.9

current_collection = None

def make_object(name, bm, mat=None):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.use_auto_smooth = True
    me.auto_smooth_angle = math.radians(30)
    me.materials.append(mat if mat is not None else material)
    ob = bpy.data.objects.new(name, me)
    current_collection.objects.link(ob)
    return ob

def collection(name):
    global current_collection
    current_collection = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(current_collection)
    return current_collection

# One collection per exported file, each with one object: one submesh per .kmesh.
# kisRail/kisTrackLayout.cpp relies on these names.
for diagonal in (False, True):
    suffix = "_diagonal" if diagonal else ""
    collection("track_straight" + suffix)
    make_piece("track_straight" + suffix, straight_line, DIAGONAL if diagonal else CELL)
    for side, hand in ((-1, "left"), (1, "right")):
        collection("track_arc_" + hand + suffix)
        make_piece("track_arc_" + hand + suffix, arc_line(diagonal, side), ARC_LENGTH)
        collection("track_switch_" + hand + suffix)
        make_switch("track_switch_" + hand + suffix, diagonal, side)
collection("switch_arrow")
make_switch_arrow("switch_arrow")
collection("ground")
make_ground("ground", 31)

blend = os.path.join(out_dir, "track.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend, relative_remap=True, compress=True)
for layer_collection in bpy.context.view_layer.layer_collection.children:
    bpy.context.view_layer.active_layer_collection = layer_collection
    bpy.ops.export_scene.fbx(filepath=os.path.join(out_dir, layer_collection.name + ".fbx"), use_active_collection=True, path_mode='STRIP')
print("WROTE", blend)

# Builds data/track/track.blend, the ground's grass.tga and, from the .blend's collections,
# track_straight.fbx, track_arc_left.fbx, track_arc_right.fbx, track_switch_left.fbx,
# track_switch_right.fbx, switch_arrow.fbx and ground.fbx.
# Run from the repository root: Blender -b --factory-startup --python data/track/make_track.py -- data/track
# The .blend is the source of truth once edited by hand: rerunning this overwrites it.
#
# Track is laid like a wooden toy set, its pieces joined end to end. Every piece starts at its origin
# heading +Y, its centre line on the ground plane (Z = 0):
# - the straight is one unit long (CELL, also the ground's grid);
# - the left arc turns 45 degrees left on a radius of one unit; the right arc is its mirror image;
# - the left switch is a straight and a left arc from the same origin; the right switch mirrors it.
# kisRail/kisTrack.h has the same dimensions: change both together.
import bpy, bmesh, math, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from track_geometry import *

out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
os.makedirs(out_dir, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0      # No track.blend1 backup.

ARC_RADIUS = CELL
ARC_ANGLE = math.radians(45.0)
ARC_LENGTH = ARC_RADIUS * ARC_ANGLE

# ---------------------------------------------------------------- centre lines
# A centre line is a function of the distance s along it, giving the position and the unit tangent.
def arc_left_line(s):
    a = s / ARC_RADIUS
    return (-ARC_RADIUS + ARC_RADIUS * math.cos(a), ARC_RADIUS * math.sin(a)), (-math.sin(a), math.cos(a))

def arc_right_line(s):
    (px, py), (tx, ty) = arc_left_line(s)
    return (-px, py), (-tx, ty)

def make_piece(name, line, length):
    bm = bmesh.new()
    col_layer = bm.loops.layers.color.new("Col")
    make_track_bed(bm, col_layer, line, length)
    return make_object(name, bm)

def make_switch(name, arc_line, side):
    # The straight, then the arc a little lower where their beds overlap, its sleepers left out where the
    # straight's are; the straight's sleepers near the origin reach under the arc's rails too.
    bm = bmesh.new()
    col_layer = bm.loops.layers.color.new("Col")
    make_ballast(bm, col_layer, straight_line, CELL)
    make_rails(bm, col_layer, straight_line, CELL, 40)
    nSleepers = round(CELL / SLEEPER_SPACING)
    spacing = CELL / nSleepers
    for i in range(nSleepers):
        y = spacing * (i + 0.5)
        offset = ARC_RADIUS - math.sqrt(ARC_RADIUS * ARC_RADIUS - y * y)     # The arc's centre line from the straight's.
        reach = offset + SLEEPER_LEN / 2 if offset < SLEEPER_LEN else SLEEPER_LEN / 2
        x0, x1 = (-reach, SLEEPER_LEN / 2) if side < 0 else (-SLEEPER_LEN / 2, reach)
        box_along(bm, col_layer, straight_line, y, SLEEPER_W / 2, x0, x1, SLEEPER_Z0, SLEEPER_Z1, SLEEPER)
    def keep(s):
        return ARC_RADIUS * (1.0 - math.cos(s / ARC_RADIUS)) >= SLEEPER_LEN
    make_track_bed(bm, col_layer, arc_line, ARC_LENGTH, dz=-0.03, keep_sleeper=keep)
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
collection("track_straight")
make_piece("track_straight", straight_line, CELL)
collection("track_arc_left")
make_piece("track_arc_left", arc_left_line, ARC_LENGTH)
collection("track_arc_right")
make_piece("track_arc_right", arc_right_line, ARC_LENGTH)
collection("track_switch_left")
make_switch("track_switch_left", arc_left_line, -1)
collection("track_switch_right")
make_switch("track_switch_right", arc_right_line, 1)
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

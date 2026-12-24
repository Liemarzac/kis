# Builds data/station/station.blend and, from its collections, station_1.fbx to station_4.fbx: stations
# with 1 to 4 tracks.
# Run from the repository root: Blender -b --factory-startup --python data/station/make_station.py -- data/station
# The .blend is the source of truth once edited by hand: rerunning this overwrites it.
#
# A station is a track piece of 1 to 4 parallel tracks, with no points between them: switches on the
# track around it lead to them. Its first track starts at its origin heading +Y, like a straight, and
# runs 3 units (a unit is a straight's length). Each next track is SPACING to its left (-X), as far as a
# switch's arc, a diagonal straight and an arc back take track sideways; that also takes it STAGGER
# further along, so it starts that much later and ends that much sooner. Each track has a platform on
# its left: between two tracks an island, with a canopy; beyond the last, a side platform with the
# building behind it.
# kisRail/kisTrack.h (k_kisStationUnits, the spacing and stagger) and kisRail/kisStation.h (the platforms'
# inset, the side's width) have the same dimensions: change them together.
import bpy, bmesh, math, os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "track"))
from track_geometry import *

out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
os.makedirs(out_dir, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0      # No station.blend1 backup.

S2 = math.sqrt(0.5)
LENGTH = 3 * CELL
SPACING = (2.0 - S2) * CELL
STAGGER = (3.0 * S2 - 2.0) * CELL
PLATFORM_INSET = 2.0            # From each end of its track.
PLATFORM_Z = 2.4                # Its top, about 1.1 m above the rails.
PLATFORM_GAP = BALLAST_TOP_W / 2 + 0.2      # From a track's centre line to the platform's edge.
SIDE_PLATFORM_W = 7.0
BUILDING_DEPTH = 8.0

PLATFORM = (0.56, 0.55, 0.52)
PLATFORM_TOP = (0.70, 0.69, 0.66)
EDGE_LINE = (0.92, 0.80, 0.20)
CANOPY = (0.20, 0.27, 0.25)
POST = (0.25, 0.30, 0.29)
BRICK = (0.55, 0.28, 0.21)
ROOF = (0.22, 0.22, 0.25)
WINDOW = (0.85, 0.78, 0.50)

def box(bm, col_layer, x0, x1, y0, y1, z0, z1, color):
    box_along(bm, col_layer, straight_line, (y0 + y1) / 2, (y1 - y0) / 2, x0, x1, z0, z1, color)

def make_platform(bm, col_layer, x0, x1, y0, y1):
    # A platform from x0 (left) to x1, with a yellow line along its track sides.
    box(bm, col_layer, x0, x1, y0, y1, 0.0, PLATFORM_Z - 0.1, PLATFORM)
    box(bm, col_layer, x0 - 0.3, x1 + 0.3, y0, y1, PLATFORM_Z - 0.1, PLATFORM_Z, PLATFORM_TOP)
    return y0, y1

def make_canopy(bm, col_layer, cx, w, y0, y1):
    # Chunky posts down the middle of a platform and a roof over it.
    y = y0 + 3.0
    while y < y1 - 1.0:
        box(bm, col_layer, cx - 0.4, cx + 0.4, y - 0.4, y + 0.4, PLATFORM_Z, PLATFORM_Z + 6.0, POST)
        y += 9.0
    box(bm, col_layer, cx - w / 2, cx + w / 2, y0, y1, PLATFORM_Z + 6.0, PLATFORM_Z + 6.6, CANOPY)

def make_station(name, nTracks):
    bm = bmesh.new()
    col_layer = bm.loops.layers.color.new("Col")
    for i in range(nTracks):
        x = -i * SPACING
        y0 = i * STAGGER
        length = LENGTH - 2 * i * STAGGER
        make_track_bed(bm, col_layer, shifted_line(x, y0), length)

        # Its platform on its left, as long as the shorter of the tracks beside it.
        if i + 1 < nTracks:
            py0, py1 = (i + 1) * STAGGER + PLATFORM_INSET, LENGTH - (i + 1) * STAGGER - PLATFORM_INSET
            x0, x1 = x - SPACING + PLATFORM_GAP, x - PLATFORM_GAP
            make_platform(bm, col_layer, x0, x1, py0, py1)
            for ex in (x0 + 0.5, x1 - 1.0):
                box(bm, col_layer, ex, ex + 0.5, py0, py1, PLATFORM_Z, PLATFORM_Z + 0.01, EDGE_LINE)
            make_canopy(bm, col_layer, (x0 + x1) / 2, x1 - x0 - 3.0, LENGTH / 2 - 14.0, LENGTH / 2 + 14.0)
        else:
            py0, py1 = y0 + PLATFORM_INSET, y0 + length - PLATFORM_INSET
            x1 = x - PLATFORM_GAP
            x0 = x - BALLAST_BOTTOM_W / 2 - SIDE_PLATFORM_W
            make_platform(bm, col_layer, x0, x1, py0, py1)
            box(bm, col_layer, x1 - 1.0, x1 - 0.5, py0, py1, PLATFORM_Z, PLATFORM_Z + 0.01, EDGE_LINE)

            # The building behind it: brick, a roof, and windows facing the platform.
            bx0, bx1 = x0 - BUILDING_DEPTH, x0
            by0, by1 = LENGTH / 2 - 12.0, LENGTH / 2 + 12.0
            box(bm, col_layer, bx0, bx1, by0, by1, 0.0, 9.0, BRICK)
            box(bm, col_layer, bx0 - 0.6, bx1 + 0.6, by0 - 0.6, by1 + 0.6, 9.0, 9.8, ROOF)
            box(bm, col_layer, bx0 + 1.5, bx1 - 1.5, by0 + 1.5, by1 - 1.5, 9.8, 11.4, ROOF)
            for wy in (by0 + 4.0, LENGTH / 2, by1 - 4.0):
                box(bm, col_layer, bx1, bx1 + 0.1, wy - 1.2, wy + 1.2, PLATFORM_Z + 1.0, PLATFORM_Z + 4.0, WINDOW)
            make_canopy(bm, col_layer, (x0 + x1) / 2, x1 - x0, by0, by1)
    return make_object(name, bm)

material = bpy.data.materials.new("station_vertex_color")
material.use_nodes = True
bsdf = material.node_tree.nodes["Principled BSDF"]
vc = material.node_tree.nodes.new("ShaderNodeVertexColor")
vc.layer_name = "Col"
material.node_tree.links.new(vc.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.9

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
for n in range(1, 5):
    current_collection = bpy.data.collections.new("station_%d" % n)
    bpy.context.scene.collection.children.link(current_collection)
    make_station("station_%d" % n, n)

blend = os.path.join(out_dir, "station.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend, relative_remap=True, compress=True)
for layer_collection in bpy.context.view_layer.layer_collection.children:
    bpy.context.view_layer.active_layer_collection = layer_collection
    bpy.ops.export_scene.fbx(filepath=os.path.join(out_dir, layer_collection.name + ".fbx"), use_active_collection=True, path_mode='STRIP')
print("WROTE", blend)

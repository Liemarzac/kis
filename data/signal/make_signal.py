# Builds data/signal/signal.blend, its lens textures and signal.fbx.
# Run from the repository root: Blender -b --factory-startup --python data/signal/make_signal.py -- data/signal
# The .blend is the source of truth once edited by hand: rerunning this overwrites it.
import bpy, bmesh, math, os, struct, sys
from mathutils import Vector

out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
os.makedirs(out_dir, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)

# ---------------------------------------------------------------- textures
def write_tga(path, size, pixel):
    with open(path, "wb") as f:
        f.write(struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, size, size, 24, 0))
        rows = bytearray()
        for y in range(size):           # Bottom-up, matching descriptor 0.
            for x in range(size):
                r, g, b = pixel((x + 0.5) / size, (y + 0.5) / size)
                rows += bytes((int(min(max(b, 0), 1) * 255 + 0.5), int(min(max(g, 0), 1) * 255 + 0.5), int(min(max(r, 0), 1) * 255 + 0.5)))
        f.write(rows)

def lens_pixel(base):
    def pixel(u, v):
        r = math.hypot(u - 0.5, v - 0.5) * 2.0          # 0 at the centre, 1 at the lens rim.
        if r > 1.0:
            return tuple(c * 0.25 for c in base)
        fresnel = 0.9 + 0.1 * math.cos(r * 36.0)         # Concentric rings of a Fresnel lens.
        falloff = 0.6 + 0.4 * (1.0 - r * r)
        hot = 0.45 * (1.0 - r) ** 3                      # Whiter centre, where the lamp is.
        return tuple((c * falloff * fresnel) * (1.0 - hot) + hot for c in base)
    return pixel

LENSES = {
    "red":    (1.00, 0.10, 0.06),
    "yellow": (1.00, 0.66, 0.08),   # UK "single yellow": amber.
    "green":  (0.15, 1.00, 0.62),   # UK signal green is blue-green.
}
images = {}
for name, base in LENSES.items():
    path = os.path.join(out_dir, "lens_%s.tga" % name)
    write_tga(path, 128, lens_pixel(base))
    img = bpy.data.images.load(path)
    img.filepath = "//lens_%s.tga" % name     # Relative to the scene.
    images[name] = img

# ---------------------------------------------------------------- body geometry
bm = bmesh.new()
col_layer = bm.loops.layers.color.new("Col")

def paint(faces, color):
    for f in faces:
        f.smooth = False
        for l in f.loops:
            l[col_layer] = (*color, 1.0)

def box(bm, xmin, xmax, ymin, ymax, zmin, zmax, color):
    v = [bm.verts.new((x, y, z)) for z in (zmin, zmax) for y in (ymin, ymax) for x in (xmin, xmax)]
    idx = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    faces = [bm.faces.new([v[i] for i in q]) for q in idx]
    paint(faces, color)
    return faces

def cylinder_z(bm, cx, cy, r, zmin, zmax, segs, color):
    bot = [bm.verts.new((cx + r * math.cos(2 * math.pi * i / segs), cy + r * math.sin(2 * math.pi * i / segs), zmin)) for i in range(segs)]
    top = [bm.verts.new((v.co.x, v.co.y, zmax)) for v in bot]
    faces = [bm.faces.new((bot[i], bot[(i + 1) % segs], top[(i + 1) % segs], top[i])) for i in range(segs)]
    paint(faces, color)
    for f in faces:
        f.smooth = True
    paint([bm.faces.new(list(reversed(bot))), bm.faces.new(top)], color)

def hood(bm, cx, cz, r, t, y0, y1, color, segs=14):
    # Part of a tube around the lens axis (+Y), open at the bottom: shades the lens from above.
    a0, a1 = math.radians(-25), math.radians(205)
    angles = [a0 + (a1 - a0) * i / segs for i in range(segs + 1)]
    def ring(radius, y):
        return [bm.verts.new((cx + radius * math.cos(a), y, cz + radius * math.sin(a))) for a in angles]
    oi, oo, ii, io = ring(r + t, y0), ring(r + t, y1), ring(r, y0), ring(r, y1)
    faces, smooth = [], []
    for i in range(segs):
        smooth.append(bm.faces.new((oi[i], oo[i], oo[i + 1], oi[i + 1])))     # Outside.
        smooth.append(bm.faces.new((ii[i], ii[i + 1], io[i + 1], io[i])))     # Inside.
        faces.append(bm.faces.new((io[i], io[i + 1], oo[i + 1], oo[i])))     # Front rim.
    for e in (0, segs):
        q = (oi[e], ii[e], io[e], oo[e]) if e == 0 else (oi[e], oo[e], io[e], ii[e])
        faces.append(bm.faces.new(q))
    paint(faces + smooth, color)
    for f in smooth:
        f.smooth = True

CONCRETE = (0.50, 0.50, 0.47)
POST = (0.36, 0.38, 0.40)
BLACK = (0.035, 0.035, 0.035)
WHITE = (0.85, 0.85, 0.85)

POST_R = 0.08
HEAD_W, HEAD_D, HEAD_H = 0.36, 0.28, 1.30
HEAD_ZC = 4.25
HEAD_Y0 = POST_R + 0.03                      # Behind the backplate: post, then the plate, then the head.
HEAD_Y1 = HEAD_Y0 + HEAD_D
LAMP_Z = [HEAD_ZC - 0.45, HEAD_ZC - 0.15, HEAD_ZC + 0.15, HEAD_ZC + 0.45]   # Red, yellow, green, top yellow.
LENS_R = 0.10

box(bm, -0.35, 0.35, -0.35, 0.35, 0.0, 0.40, CONCRETE)
box(bm, -0.18, 0.18, -0.18, 0.18, 0.40, 0.46, POST)                               # Base flange.
cylinder_z(bm, 0.0, 0.0, POST_R, 0.46, HEAD_ZC + 0.60, 20, POST)
box(bm, -0.03, 0.03, -0.03, POST_R + 0.01, HEAD_ZC - 0.10, HEAD_ZC + 0.10, POST)  # Bracket.
# Backplate: white border around a black plate, just behind the head.
box(bm, -0.39, 0.39, HEAD_Y0 - 0.03, HEAD_Y0 - 0.015, HEAD_ZC - 0.84, HEAD_ZC + 0.84, WHITE)
box(bm, -0.33, 0.33, HEAD_Y0 - 0.015, HEAD_Y0, HEAD_ZC - 0.78, HEAD_ZC + 0.78, BLACK)
box(bm, -HEAD_W / 2, HEAD_W / 2, HEAD_Y0, HEAD_Y1, HEAD_ZC - HEAD_H / 2, HEAD_ZC + HEAD_H / 2, BLACK)
for z in LAMP_Z:
    hood(bm, 0.0, z, LENS_R + 0.015, 0.008, HEAD_Y1, HEAD_Y1 + 0.15, BLACK)

def make_object(name, bm, material):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.use_auto_smooth = True
    me.auto_smooth_angle = math.radians(40)
    me.materials.append(material)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob

body_mat = bpy.data.materials.new("signal_body")
body_mat.use_nodes = True
bsdf = body_mat.node_tree.nodes["Principled BSDF"]
vc = body_mat.node_tree.nodes.new("ShaderNodeVertexColor")
vc.layer_name = "Col"
body_mat.node_tree.links.new(vc.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.7
make_object("signal_body", bm, body_mat)

# ---------------------------------------------------------------- lenses
def lens(name, texture, cz, segs=24):
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    y = HEAD_Y1 + 0.005
    centre = bm.verts.new((0.0, y + 0.02, cz))           # Slightly domed.
    rim = [bm.verts.new((LENS_R * math.cos(2 * math.pi * i / segs), y, cz + LENS_R * math.sin(2 * math.pi * i / segs))) for i in range(segs)]
    for i in range(segs):
        f = bm.faces.new((centre, rim[(i + 1) % segs], rim[i]))   # Facing +Y.
        f.smooth = True
        for l in f.loops:
            p = l.vert.co
            l[uv].uv = (0.5 + p.x / (2 * LENS_R), 0.5 + (p.z - cz) / (2 * LENS_R))
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    bsdf = nodes["Principled BSDF"]
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = images[texture]
    mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Emission"])
    bsdf.inputs["Emission Strength"].default_value = 2.0
    ob = make_object(name, bm, mat)
    ob.data.use_auto_smooth = False
    return ob

# Bottom to top. kisEngine relies on this order: body, red, yellow, green, top yellow.
lens("lamp_red", "red", LAMP_Z[0])
lens("lamp_yellow", "yellow", LAMP_Z[1])
lens("lamp_green", "green", LAMP_Z[2])
lens("lamp_yellow_top", "yellow", LAMP_Z[3])

# A view of the signal in Blender; not exported.
cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
cam.location = (4.0, 7.5, 4.0)
cam.rotation_euler = (math.radians(86), 0.0, math.radians(152))
bpy.context.scene.collection.objects.link(cam)
bpy.context.scene.camera = cam
sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
sun.rotation_euler = (math.radians(40), math.radians(20), math.radians(150))
bpy.context.scene.collection.objects.link(sun)

blend = os.path.join(out_dir, "signal.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend, relative_remap=True)
bpy.ops.export_scene.fbx(filepath=os.path.join(out_dir, "signal.fbx"), path_mode='STRIP')
print("WROTE", blend)

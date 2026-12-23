"""Cycles renders of the FM1 assembly: blender -b -P tools/render_product.py -- <repo> [shots]
Input is mech/fm1_assembly.glb (exported from mech/fm1_assembly.sc, not kept in git)."""
import bpy, sys, math, os
from mathutils import Vector
args = sys.argv[sys.argv.index("--") + 1:]
ROOT, shots = args[0], (args[1] if len(args) > 1 else "hero,exploded,open,rear").split(",")
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, "mech/fm1_assembly.glb"))
sc = bpy.context.scene
MM = 0.001
objs = [o for o in sc.objects if o.type == "MESH"]
ENC = {"Bottom shell": ("#17181a", .6), "Top shell": ("#17181a", .55), "White keymat": ("#e4e1d8", .5), "Black keymat": ("#08080a", .45),
       "Display carrier": ("#17181a", .6), "Slider cap": ("#77797c", .5), "Volume knob": ("#77797c", .5), "Encoder knob": ("#b3140f", .4),
       "Display module": ("#050608", .15), "Speaker": ("#151515", .6), "Battery": ("#b9bdc4", .35), "Screw": ("#a9adb3", .25)}
def srgb(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in c] + [1]
def mat(name, col, rough, metal=0., trans=0., emit=None):
    m = bpy.data.materials.get(name)
    if m: return m
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = srgb(col); b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal; b.inputs["Transmission Weight"].default_value = trans
    if emit: b.inputs["Emission Color"].default_value = srgb(emit[0]); b.inputs["Emission Strength"].default_value = emit[1]
    return m
def base(o):
    # the body's own name, or its nearest named ancestor
    while o:
        n = o.name
        for k in list(ENC) + ["Window", "Light pin"]:
            if n.startswith(k): return k
        o = o.parent
    return None
parts = {}
for o in objs:
    k = base(o); parts.setdefault(k or "PCB", []).append(o)
    if k is None: continue
    m = (mat("Window", "#8fa3b0", .03, trans=1.) if k == "Window" else mat("Light pin", "#dff2ff", .1, trans=.8, emit=("#7fe0ff", .6)) if k == "Light pin"
         else mat(k, *ENC[k], metal=1. if k == "Screw" else 0.))
    o.data.materials.clear(); o.data.materials.append(m)
print({k: len(v) for k, v in parts.items()})
for o in parts.get("PCB", []):
    if "fm1_main_PCB" in o.name or (o.parent and "fm1_main_PCB" in o.parent.name):
        o.data.materials.clear(); o.data.materials.append(mat("Soldermask", "#0b4a26", .35))
# the picture on the display: a simple page drawn with emission strips just above the module
def strip(x0, x1, y0, y1, col, s=2.2):
    bpy.ops.mesh.primitive_plane_add(size=1); p = bpy.context.object
    p.scale = ((x1 - x0) * MM, (y1 - y0) * MM, 1); p.location = ((x0 + x1) / 2 * MM, -(y0 + y1) / 2 * MM, 9.08 * MM)
    p.name = "Screen"; p.data.materials.append(mat("scr" + col, col, .5, emit=(col, s))); parts.setdefault("Screen", []).append(p)
X0, Y0 = 9.4, 5.35
strip(X0, X0 + 23.4, Y0, Y0 + 23.4, "#04121c", .5)
strip(X0 + 1, X0 + 22.4, Y0 + 1, Y0 + 3.4, "#d8261c")
for i, h in enumerate([15, 9, 12, 6, 10, 4]):
    c = ["#2fd3ff", "#2fd3ff", "#ffb02f", "#ffb02f", "#7dff8a", "#7dff8a"][i]
    for p in parts["Screen"][-1:]: pass
    x = X0 + 1.4 + i * 3.6; strip(x, x + 2.4, Y0 + 21.6 - h, Y0 + 21.6, c, 2.5)
for p in parts["Screen"]:
    if p is not parts["Screen"][0]: p.location.z += .02 * MM
def tops(o):
    while o.parent: o = o.parent
    return o
def lift(k, dz):
    for o in parts.get(k, []):
        w = o.matrix_world.copy(); w.translation.z += dz * MM; o.matrix_world = w
C = Vector((78.25 * MM, -45.2 * MM, 3 * MM))
# floor and light
bpy.ops.mesh.primitive_plane_add(size=60, location=(C.x, C.y, -7.12 * MM)); floor = bpy.context.object
floor.data.materials.append(mat("Floor", "#c9ccd0", .6))
def area(loc, size, power, col="#ffffff"):
    l = bpy.data.lights.new("a", "AREA"); l.size = size; l.energy = power; l.color = srgb(col)[:3]
    o = bpy.data.objects.new("a", l); sc.collection.objects.link(o); o.location = C + Vector(loc); o.rotation_euler = (C - o.location).to_track_quat("-Z", "Y").to_euler()
area((-.35, .3, .5), .35, 9); area((.45, .15, .35), .3, 4, "#fff1e0"); area((.05, -.5, .45), .4, 4)
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (.75, .8, .88, 1); w.node_tree.nodes["Background"].inputs[1].default_value = .5
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
sc.render.engine = "CYCLES"; sc.cycles.samples = 160; sc.cycles.use_denoising = True
p = bpy.context.preferences.addons["cycles"].preferences
for t in ("OPTIX", "CUDA"):
    try:
        p.compute_device_type = t; p.get_devices()
        for d in p.devices: d.use = d.type == t
        sc.cycles.device = "GPU"; break
    except Exception as e: print("gpu", t, e)
sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"; sc.view_settings.exposure = -.35
sc.render.resolution_x, sc.render.resolution_y = 1920, 1200
def shoot(name, loc, target, lens, res=None):
    cam.location = C + Vector(loc) * MM; t = C + Vector(target) * MM
    cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler(); cam.data.lens = lens; cam.data.clip_start = .001
    sc.render.resolution_x, sc.render.resolution_y = res or (1920, 1200)
    sc.render.filepath = os.path.join(ROOT, f"docs/renders/{name}.png"); bpy.ops.render.render(write_still=True)
if "hero" in shots: shoot("enclosure_hero", (-130, -300, 270), (0, -2, 2), 72)
if "rear" in shots: shoot("enclosure_rear", (-60, 260, 95), (-2, 0, 2), 60, (1920, 900))
if "open" in shots:
    hidden = [o for k in ("Top shell", "Window") for o in parts.get(k, [])]
    for o in hidden: o.hide_render = True
    shoot("enclosure_open", (-110, -270, 290), (0, -2, 0), 70)
    for o in hidden: o.hide_render = False
if "exploded" in shots:
    order = [("Screw", -62), ("Bottom shell", -45), ("Battery", -24), ("Slider cap", 4), ("Display carrier", 14), ("Display module", 24), ("Screen", 24.4),
             ("Speaker", 20), ("White keymat", 30), ("Black keymat", 52), ("Light pin", 70), ("Top shell", 92), ("Window", 112), ("Encoder knob", 122), ("Volume knob", 122)]
    for k, dz in order: lift(k, dz)
    floor.location.z = -90 * MM
    shoot("enclosure_exploded", (-240, -560, 250), (0, 0, 32), 70, (1600, 1600))

#!/usr/bin/env python3
"""Pip 3D моделін Blender-де (bpy) жасайды: денесі, көздері, шыбықты антеннасы, 7 сүйек, 4 анимация.
Іске қосу:  python make_pip.py out.glb      (bpy орнатылған Python)
Одан кейін: python a3d/tools/a3d_export.py --check out.glb -o pip.a3d  ->  --header pip.a3d -o pip_a3d.h"""
import bpy, bmesh, math, sys
from mathutils import Vector

out = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else (sys.argv[1] if len(sys.argv) > 1 else "pip.glb")

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = 30

def srgb(r, g, b):
    return (r / 255, g / 255, b / 255, 1)

def mat(name, rgb, rough=0.6):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = srgb(*rgb)
    bsdf.inputs["Roughness"].default_value = rough
    return m

M_BODY = mat("pip_body", (127, 232, 255), 0.55)
M_FOOT = mat("pip_foot", (84, 176, 205), 0.6)
M_EYE = mat("pip_eye", (8, 12, 20), 0.25)
M_WARM = mat("pip_warm", (255, 159, 67), 0.5)

parts = []
def sphere(name, loc, scale, material, group, sub=2):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1, location=loc)
    o = bpy.context.active_object
    o.name = name
    o.scale = scale
    bpy.ops.object.transform_apply(scale=True)
    bpy.ops.object.shade_smooth()
    o.data.materials.append(material)
    vg = o.vertex_groups.new(name=group)
    vg.add(list(range(len(o.data.vertices))), 1.0, "REPLACE")
    parts.append(o)
    return o

def cylinder(name, loc, radius, depth, material, group):
    bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=radius, depth=depth, location=loc)
    o = bpy.context.active_object
    o.name = name
    bpy.ops.object.shade_smooth()
    o.data.materials.append(material)
    vg = o.vertex_groups.new(name=group)
    vg.add(list(range(len(o.data.vertices))), 1.0, "REPLACE")
    parts.append(o)
    return o

# Бет -Y жаққа қарайды (glTF-те +Z). Дене орталығы z=1.
sphere("body", (0, 0, 1.0), (1.0, 0.95, 0.92), M_BODY, "Body", sub=3)
sphere("eyeL", (-0.36, -0.82, 1.18), (0.10, 0.07, 0.15), M_EYE, "EyeL", sub=2)
sphere("eyeR", (0.36, -0.82, 1.18), (0.10, 0.07, 0.15), M_EYE, "EyeR", sub=2)
sphere("cheekL", (-0.62, -0.68, 0.88), (0.15, 0.05, 0.09), M_WARM, "Body", sub=1)
sphere("cheekR", (0.62, -0.68, 0.88), (0.15, 0.05, 0.09), M_WARM, "Body", sub=1)
sphere("footL", (-0.38, -0.12, 0.10), (0.26, 0.34, 0.14), M_FOOT, "FootL", sub=1)
sphere("footR", (0.38, -0.12, 0.10), (0.26, 0.34, 0.14), M_FOOT, "FootR", sub=1)
cylinder("stem", (0, 0, 2.12), 0.035, 0.46, M_FOOT, "Antenna")
sphere("tip", (0, 0, 2.42), (0.13, 0.13, 0.13), M_WARM, "Antenna", sub=2)

for o in bpy.data.objects: o.select_set(False)
for o in parts: o.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
pip = bpy.context.active_object
pip.name = "Pip"

# ---- сүйектер ----
bpy.ops.object.armature_add(location=(0, 0, 0))
arm = bpy.context.active_object
arm.name = "PipRig"
arm.data.name = "PipRig"
bpy.ops.object.mode_set(mode="EDIT")
eb = arm.data.edit_bones
for b in list(eb): eb.remove(b)
def bone(name, head, tail, parent=None):
    b = eb.new(name)
    b.head, b.tail = Vector(head), Vector(tail)
    if parent: b.parent = eb[parent]
    return b
bone("Root", (0, 0, 0), (0, 0, 0.3))
bone("Body", (0, 0, 1.0), (0, 0, 1.6), "Root")
bone("Antenna", (0, 0, 1.9), (0, 0, 2.5), "Body")
bone("EyeL", (-0.36, -0.82, 1.18), (-0.36, -0.82, 1.38), "Body")
bone("EyeR", (0.36, -0.82, 1.18), (0.36, -0.82, 1.38), "Body")
bone("FootL", (-0.38, -0.12, 0.1), (-0.38, -0.12, 0.3), "Root")
bone("FootR", (0.38, -0.12, 0.1), (0.38, -0.12, 0.3), "Root")
bpy.ops.object.mode_set(mode="OBJECT")

pip.parent = arm
mod = pip.modifiers.new("Armature", "ARMATURE")
mod.object = arm

# ---- анимациялар ----
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="POSE")
pb = arm.pose.bones
for b in pb: b.rotation_mode = "XYZ"
arm.animation_data_create()

def key(bn, frame, loc=None, rot=None, scl=None):
    b = pb[bn]
    if loc is not None:
        b.location = loc; b.keyframe_insert("location", frame=frame)
    if rot is not None:
        b.rotation_euler = tuple(math.radians(v) for v in rot); b.keyframe_insert("rotation_euler", frame=frame)
    if scl is not None:
        b.scale = scl; b.keyframe_insert("scale", frame=frame)

def reset_pose():
    for b in pb:
        b.location = (0, 0, 0); b.rotation_euler = (0, 0, 0); b.scale = (1, 1, 1)

def new_action(name, length):
    reset_pose()
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    arm.animation_data.action = act
    act.use_frame_range = True
    act.frame_start, act.frame_end = 1, length
    return act

def all_bones_key(frame):          # айналымды жабу үшін бастапқы кадр
    for b in pb:
        key(b.name, frame, (0, 0, 0), (0, 0, 0), (1, 1, 1))

# 1) Idle: тыныс алу, антенна тербелісі, көз қысу (3.2 с)
N = 96
new_action("Idle", N)
for f, s in ((1, 1.0), (24, 1.045), (48, 1.0), (72, 1.045), (96, 1.0)):
    k = 1.0 - (s - 1.0) * 0.45
    key("Body", f, scl=(k, k, s))
for f, (rx, ry) in ((1, (0, 0)), (24, (7, 5)), (48, (0, 0)), (72, (-7, -5)), (96, (0, 0))):
    key("Antenna", f, rot=(rx, ry, 0))
for e in ("EyeL", "EyeR"):
    for f, z in ((1, 1), (60, 1), (63, 0.1), (66, 1), (96, 1)):
        key(e, f, scl=(1, 1, z))

# 2) Happy: секіру, қуанған көз (1.6 с)
N = 48
new_action("Happy", N)
for f, z, s in ((1, 0.0, (1.12, 1.12, 0.84)), (10, 0.28, (0.94, 0.94, 1.12)), (24, 0.5, (0.96, 0.96, 1.06)),
                (38, 0.28, (0.94, 0.94, 1.12)), (48, 0.0, (1.12, 1.12, 0.84))):
    key("Root", f, loc=(0, 0, z))
    key("Body", f, scl=s)
for f, r in ((1, 0), (7, 22), (13, -22), (19, 22), (25, -22), (31, 22), (37, -22), (43, 14), (48, 0)):
    key("Antenna", f, rot=(r, 0, 0))
for e in ("EyeL", "EyeR"):
    for f in (1, 48):
        key(e, f, scl=(1.15, 1, 0.32))

# 3) Sleep: баяу тыныс, жұмық көз, салбыраған антенна (4 с)
N = 120
new_action("Sleep", N)
for f, s in ((1, 1.0), (60, 1.06), (120, 1.0)):
    key("Body", f, scl=(1.0 - (s - 1.0) * 0.5, 1.0 - (s - 1.0) * 0.5, s))
key("Root", 1, rot=(0, 0, 0)); key("Root", 120, rot=(0, 0, 0))
key("Body", 1, rot=(0, 7, 0)); key("Body", 120, rot=(0, 7, 0))
for f, r in ((1, 40), (60, 46), (120, 40)):
    key("Antenna", f, rot=(r, 0, 0))
for e in ("EyeL", "EyeR"):
    for f in (1, 120):
        key(e, f, scl=(1.1, 1, 0.08))

# 4) Spin: бір айналым, шағын секіріс (1 с)
N = 30
new_action("Spin", N)
for f, z, a in ((1, 0, 0), (8, 0.22, 90), (15, 0.3, 180), (23, 0.18, 270), (30, 0, 360)):
    key("Root", f, loc=(0, 0, z), rot=(0, 0, a))
for f, r in ((1, 0), (10, 25), (20, -25), (30, 0)):
    key("Antenna", f, rot=(r, 0, 0))

reset_pose()
bpy.ops.object.mode_set(mode="OBJECT")
# Әр action-ды NLA жолына салу: glTF экспортері бәрін клип ретінде алады
for act in bpy.data.actions:
    tr = arm.animation_data.nla_tracks.new()
    tr.name = act.name
    tr.strips.new(act.name, 1, act)
arm.animation_data.action = None

bpy.ops.object.select_all(action="DESELECT")
pip.select_set(True); arm.select_set(True)
bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", use_selection=True, export_apply=False,
                          export_animations=True, export_animation_mode="NLA_TRACKS", export_skins=True,
                          export_materials="EXPORT", export_cameras=False, export_lights=False, export_yup=True)
print("OK", out, "tris:", sum(len(p.vertices) for p in [pip.data.polygons]) if False else len(pip.data.polygons))

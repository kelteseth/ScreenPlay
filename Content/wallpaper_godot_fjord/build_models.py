# SPDX-License-Identifier: BSD-3-Clause
# Usage: blender -b --factory-startup -P build_models.py -- <asset folder> models
# Builds the cave, the fjord and the props and exports them as glb for Godot.
# Blender coords: Z up, camera looks along +Y (glTF export turns +Y into -Z).
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector, noise
from mathutils.bvhtree import BVHTree

args = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = args[0], args[1]
os.makedirs(OUT, exist_ok=True)
random.seed(7)

bpy.ops.wm.read_factory_settings(use_empty=True)


def fbm(p, octaves=3):
    return noise.fractal(p, 0.5, 2.0, octaves, noise_basis='PERLIN_ORIGINAL')


def smoothstep(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def terrace(h, step, softness=0.35):
    # Soft steps: flat ledges where snow settles, steep faces between them.
    k = h / step
    f = k - math.floor(k)
    f = smoothstep(0.5 - softness, 0.5 + softness, f)
    return (math.floor(k) + f) * step


def make_material(name):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    return mat


def mesh_object(name, verts, faces, mat):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    obj = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(obj)
    me.materials.append(mat)
    for p in me.polygons:
        p.use_smooth = True
    return obj


def fix_normals(obj, inward_axis=None, up=False):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    for f in bm.faces:
        if up:
            wrong = f.normal.z < 0
        elif inward_axis:
            cen = f.calc_center_median()
            wrong = f.normal.dot(inward_axis(cen) - cen) < 0
        else:
            continue
        if wrong:
            f.normal_flip()
    if not up and not inward_axis:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()


def grid_faces(nx, ny, wrap=False):
    faces = []
    row = nx if wrap else nx + 1
    for j in range(ny):
        for i in range(nx):
            a = j * row + i
            b = j * row + ((i + 1) % nx if wrap else i + 1)
            faces.append((a, b, b + row, a + row))
    return faces


rock_mat = make_material("Rock")
cave_mat = make_material("CaveRock")
floor_mat = make_material("CaveFloor")
ice_mat = make_material("Ice")

# ---------------------------------------------------------------- cave
CAVE_BACK = -7.0
# The cave sits high up in the head wall of the fjord.
SEA = -220.0


def mouth_y(theta):
    # Ragged mouth: the roof overhangs the drop, the right wall is a pillar.
    up = math.sin(theta)
    side = math.cos(theta)
    y = 4.6 + 1.0 * fbm(Vector((theta * 1.5, 3.1, 0.0)), 2)
    y += 2.6 * smoothstep(-0.3, 0.8, up)
    y += 2.2 * smoothstep(0.55, 0.95, side)
    return y


NU, NV = 160, 34
cave_verts = []
for j in range(NV + 1):
    v = j / NV
    for i in range(NU):
        th = 2 * math.pi * i / NU
        y = CAVE_BACK + (mouth_y(th) - CAVE_BACK) * v
        cx, cz = math.cos(th), math.sin(th)
        e = 0.7
        sx = math.copysign(abs(cx) ** e, cx)
        sz = math.copysign(abs(cz) ** e, cz)
        p = Vector((sx * (6.2 + 0.8 * v), y, 1.6 + sz * (3.6 + 0.6 * v)))
        n = Vector((cx, 0, cz))
        d = 1.2 * fbm(p * 0.22, 3)
        # Chunky shelves instead of a smooth tube.
        d = terrace(d, 0.45, 0.3) + 0.25 * fbm(p * 0.8 + Vector((5, 5, 5)), 2)
        d -= 0.9 * smoothstep(0.75, 1.0, v)
        p += n * d
        p.z = max(p.z, -4.0)
        cave_verts.append(tuple(p))
cave_faces = grid_faces(NU, NV, wrap=True)
cave_verts.append((0.0, CAVE_BACK - 1.0, 1.6))
cap = len(cave_verts) - 1
for i in range(NU):
    cave_faces.append((cap, (i + 1) % NU, i))
cave = mesh_object("Cave", cave_verts, cave_faces, cave_mat)
fix_normals(cave, inward_axis=lambda c: Vector((0, c.y, 1.6)))

# ---------------------------------------------------------------- floor and cliff lip
FX, FY = 84, 96
floor_verts = []
for j in range(FY + 1):
    y = CAVE_BACK - 1 + (13 - CAVE_BACK + 1) * j / FY
    for i in range(FX + 1):
        x = -14 + 28 * i / FX
        z = 0.1 * fbm(Vector((x * 0.5, y * 0.5, 0)), 2)
        # The floor rounds off into the sheer drop down to the sea.
        edge = 5.0 + 0.6 * fbm(Vector((x * 0.25, 2.0, 0)), 2) - 0.015 * x * x
        z -= 40.0 * smoothstep(edge - 0.3, edge + 4.0, y) ** 2
        z += 0.35 * smoothstep(4.0, 7.0, abs(x))
        # Snow drifts piled up at the entrance.
        z += 0.25 * smoothstep(1.0, 4.0, y) * (1 - smoothstep(4.5, 6.0, y)) * (0.6 + 0.4 * fbm(Vector((x * 0.3, y * 0.3, 7)), 2))
        floor_verts.append((x, y, z))
floor = mesh_object("Floor", floor_verts, grid_faces(FX, FY), floor_mat)
fix_normals(floor, up=True)

# ---------------------------------------------------------------- stalactites and icicles
bvh = BVHTree.FromObject(cave, bpy.context.evaluated_depsgraph_get())


def hanging_cones(spots, radius, sides, rings, jitter):
    verts, faces = [], []
    for (x, y, length) in spots:
        hit, *_ = bvh.ray_cast(Vector((x, y, 1.6)), Vector((0, 0, 1)))
        if hit is None:
            continue
        top = hit + Vector((0, 0, 0.3))
        r = radius(length)
        base = len(verts)
        for k in range(rings):
            t = k / rings
            rr = r * (1 - t) ** 1.4
            for s in range(sides):
                a = 2 * math.pi * s / sides
                rj = rr * random.uniform(1 - jitter, 1 + jitter)
                verts.append(tuple(top + Vector((math.cos(a) * rj + 0.03 * k, math.sin(a) * rj, -(length + 0.3) * t))))
        verts.append(tuple(top + Vector((0.06, 0, -(length + 0.3)))))
        tip = len(verts) - 1
        for k in range(rings - 1):
            for s in range(sides):
                a = base + k * sides + s
                b = base + k * sides + (s + 1) % sides
                faces.append((a, b, b + sides, a + sides))
        for s in range(sides):
            faces.append((base + (rings - 1) * sides + s, base + (rings - 1) * sides + (s + 1) % sides, tip))
    return verts, faces


sv, sf = hanging_cones([(-3.4, 4.0, 1.6), (-3.9, 2.6, 1.0), (1.0, 3.6, 0.6), (3.6, 3.4, 1.0),
                        (-2.2, 2.0, 0.7), (2.9, 2.4, 0.5), (-0.8, 1.2, 0.4)],
                       lambda l: 0.14 + 0.12 * l, 9, 5, 0.15)
stal = mesh_object("Stalactites", sv, sf, cave_mat)
fix_normals(stal)

# Icicles only hang from the cold lip of the mouth.
ice_spots = []
for k in range(26):
    th = random.uniform(0.35, 2.8)
    x = math.cos(th) * 5.5
    ice_spots.append((x, mouth_y(th) - random.uniform(0.6, 1.3), random.uniform(0.3, 1.4) ** 1.5))
iv, ifc = hanging_cones(ice_spots, lambda l: 0.05 + 0.06 * l, 7, 4, 0.1)
icicles = mesh_object("Icicles", iv, ifc, ice_mat)
fix_normals(icicles)

# ---------------------------------------------------------------- fjord mountains


def fjord_edges(y):
    # Left and right shore of the fjord. The left wall closes in far away, the
    # right side opens up to the sea where the sun sets.
    left = 0.3 * y - 650.0 + 60.0 * math.sin(y / 300.0)
    right = 0.6 * y + 300.0 + 80.0 * math.sin(y / 350.0 + 1.0) + 1500.0 * smoothstep(1800.0, 3000.0, y)
    return left, right


def mountain_height(x, y):
    # Height above the sea.
    left, right = fjord_edges(y)
    d = max(left - x, x - right)
    if d < 0:
        return -6.0
    peak = 300.0 + 220.0 * (0.5 + 0.5 * fbm(Vector((x * 0.001, y * 0.001, 1.0)), 2))
    peak *= 1.0 - 0.75 * smoothstep(1500.0, 3500.0, y)
    # Fjord walls rise almost straight out of the water.
    h = peak * smoothstep(0.0, 300.0, d) ** 0.4
    h += 120.0 * fbm(Vector((x * 0.0035, y * 0.0035, 2.0)), 4)
    # Ribs and gullies running down the walls.
    h += 160.0 * abs(fbm(Vector((x * 0.0015, y * 0.008, 5.0)), 3)) * smoothstep(0.0, 150.0, d)
    h = 0.5 * h + 0.5 * terrace(h, 80.0 + 30.0 * fbm(Vector((x * 0.0025, y * 0.0025, 9.0)), 1))
    return max(h - 4.0, -6.0)


MX, MY = 260, 180
mverts = []
ys = [10.0 + (4500.0 - 10.0) * (j / MY) ** 1.6 for j in range(MY + 1)]
for y in ys:
    left, right = fjord_edges(y)
    x0, x1 = left - 300.0 - 0.5 * y, right + 300.0 + 0.5 * y
    for i in range(MX + 1):
        x = x0 + (x1 - x0) * i / MX
        mverts.append((x, y, SEA + mountain_height(x, y)))
mountains = mesh_object("Mountains", mverts, grid_faces(MX, MY), rock_mat)
fix_normals(mountains, up=True)

# ---------------------------------------------------------------- baked sun shadows
# Real-time shadows over kilometres at a sunset angle are blurry and costly, so
# the sun visibility is baked for a few sun heights (the shader blends between
# them) and the ambient occlusion goes into alpha. Must match the sun's yaw in
# wallpaper.tscn and SUN_HEIGHTS in terrain.gdshader.
SUN_YAW = 2.78
SUN_HEIGHTS = (1.0, 6.0, 16.0)
mountain_bvh = BVHTree.FromObject(mountains, bpy.context.evaluated_depsgraph_get())


def sun_dir(height_deg, yaw_offset=0.0):
    h, y = math.radians(height_deg), SUN_YAW + yaw_offset
    return Vector((math.sin(y) * math.cos(h), -math.cos(y) * math.cos(h), math.sin(h)))


AO_DIRS = []
for k in range(12):
    a, z = 2.399963 * k, 0.15 + 0.8 * (k + 0.5) / 12
    AO_DIRS.append(Vector((math.cos(a) * math.sqrt(1 - z * z), math.sin(a) * math.sqrt(1 - z * z), z)))


def sun_light(p, n):
    o = p + n * 2.0
    vis = []
    for h in SUN_HEIGHTS:
        # Three slightly spread rays give a soft shadow edge.
        rays = [sun_dir(h + dh, dy) for dh, dy in ((0, 0), (0.6, 0.012), (-0.4, -0.012))]
        vis.append(sum(mountain_bvh.ray_cast(o, d, 6000.0)[0] is None for d in rays) / 3.0)
    open_sky = sum(mountain_bvh.ray_cast(o, d, 400.0)[0] is None for d in AO_DIRS if d.dot(n) > -0.2)
    return vis + [0.25 + 0.75 * open_sky / len(AO_DIRS)]


col = mountains.data.color_attributes.new("Col", 'FLOAT_COLOR', 'POINT')
for v in mountains.data.vertices:
    col.data[v.index].color = sun_light(v.co, v.normal)
mountains.data.color_attributes.active_color = col

# ---------------------------------------------------------------- imported props


def import_asset(name):
    before = set(bpy.data.objects)
    fbx = os.path.join(SRC, name + ".fbx")
    if os.path.exists(fbx):
        bpy.ops.import_scene.fbx(filepath=fbx)
    else:
        bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, name + ".gltf"))
    objs = [o for o in bpy.data.objects if o not in before]
    meshes = [o for o in objs if o.type == 'MESH']
    bpy.context.view_layer.update()
    for o in meshes:
        mw = o.matrix_world.copy()
        o.parent = None
        o.data = o.data.copy()
        o.data.transform(mw)
        o.matrix_world = Matrix.Identity(4)
    for o in objs:
        if o.type != 'MESH':
            bpy.data.objects.remove(o)
    if len(meshes) > 1:
        with bpy.context.temp_override(active_object=meshes[0], selected_editable_objects=meshes):
            bpy.ops.object.join()
    proto = meshes[0]
    proto.name = name
    for p in proto.data.polygons:
        p.use_smooth = True
    bpy.context.scene.collection.objects.unlink(proto)
    return proto


def place(proto, loc, rot_z=0.0, scale=1.0):
    obj = bpy.data.objects.new(proto.name + "_inst", proto.data.copy())
    bpy.context.scene.collection.objects.link(obj)
    obj.location = loc
    obj.rotation_euler = (0.0, 0.0, rot_z)
    obj.scale = (scale,) * 3 if isinstance(scale, (int, float)) else scale
    return obj


def join(objs, name):
    bpy.context.view_layer.update()
    for o in objs:
        o.data.transform(o.matrix_world)
        o.matrix_world = Matrix.Identity(4)
    with bpy.context.temp_override(active_object=objs[0], selected_editable_objects=objs):
        bpy.ops.object.join()
    objs[0].name = name
    objs[0].data.name = name
    return objs[0]


def use_material(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    for p in obj.data.polygons:
        p.material_index = 0


floor_bvh = BVHTree.FromObject(floor, bpy.context.evaluated_depsgraph_get())


def floor_z(x, y):
    hit, *_ = floor_bvh.ray_cast(Vector((x, y, 10)), Vector((0, 0, -1)))
    return hit.z if hit else 0.0


rocks = [import_asset("Rock_Medium_%d" % i) for i in range(1, 4)]
for r in rocks:
    use_material(r, rock_mat)
bonfire = import_asset("Bonfire")
log = import_asset("WoodLog")
pot = import_asset("Pot")

rock_spots = [(4.6, 4.0, 0.32), (5.6, 3.2, 0.45), (-4.8, 4.0, 0.28), (1.4, 4.2, 0.14),
              (4.8, 0.5, 0.28), (2.4, 3.6, 0.13), (5.6, -2.5, 0.3), (-3.9, -3.2, 0.2)]
rock_objs = []
for (x, y, s) in rock_spots:
    rock_objs.append(place(random.choice(rocks), (x, y, floor_z(x, y) - 0.1 * s), random.uniform(0, 6.28),
                           (s * random.uniform(0.9, 1.3), s * random.uniform(0.9, 1.3), s * random.uniform(0.8, 1.3))))

FIRE = (-2.3, 1.8)
props = [place(bonfire, (FIRE[0], FIRE[1], floor_z(*FIRE)), 0.4, 0.55)]
props.append(place(log, (FIRE[0] + 0.5, FIRE[1] + 1.5, floor_z(FIRE[0] + 0.5, FIRE[1] + 1.5) + 0.05), 0.2, 0.26))
props.append(place(log, (FIRE[0] - 1.5, FIRE[1] - 0.2, floor_z(FIRE[0] - 1.5, FIRE[1] - 0.2) + 0.05), 1.75, 0.28))
props.append(place(pot, (FIRE[0] + 0.9, FIRE[1] - 0.5, floor_z(FIRE[0] + 0.9, FIRE[1] - 0.5)), 0.8, 0.22))
ring = []
for k in range(9):
    a = 2 * math.pi * k / 9
    x, y = FIRE[0] + math.cos(a) * 0.62, FIRE[1] + math.sin(a) * 0.62
    ring.append(place(rocks[k % 3], (x, y, floor_z(x, y) - 0.03), a, 0.09))
cave_rocks = join(rock_objs + ring, "CaveRocks")
camp = join(props, "Camp")

# A flat-topped boulder by the fire to sit on, with a fur pelt over it.
SEAT = (-0.75, 2.5)
bm = bmesh.new()
bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.0)
for v in bm.verts:
    p = v.co
    p += p.normalized() * 0.18 * fbm(p * 1.7 + Vector((3, 1, 0)), 2)
    v.co = Vector((p.x * 0.48, p.y * 0.38, min(p.z * 0.42 + 0.16, 0.36 + 0.03 * p.x)))
seat_me = bpy.data.meshes.new("Seat")
bm.to_mesh(seat_me)
bm.free()
seat = bpy.data.objects.new("Seat", seat_me)
bpy.context.scene.collection.objects.link(seat)
seat.location = (SEAT[0], SEAT[1], floor_z(*SEAT) - 0.05)
seat.rotation_euler = (0, 0, 0.5)
seat_me.materials.append(cave_mat)
for p in seat_me.polygons:
    p.use_smooth = True
bpy.context.view_layer.update()
seat_me.transform(seat.matrix_world)
seat.matrix_world = Matrix.Identity(4)
seat_bvh = BVHTree.FromObject(seat, bpy.context.evaluated_depsgraph_get())

fur_mat = make_material("Fur")
PX, PY = 28, 20
pverts, puvs = [], []
for j in range(PY + 1):
    for i in range(PX + 1):
        u, v = i / PX, j / PY
        x, y = SEAT[0] + (u - 0.5) * 1.05, SEAT[1] + (v - 0.5) * 0.8
        hit, *_ = seat_bvh.ray_cast(Vector((x, y, 3.0)), Vector((0, 0, -1)))
        z = (hit.z if hit else floor_z(x, y)) + 0.03 + 0.02 * fbm(Vector((x * 4, y * 4, 1)), 2)
        pverts.append((x, y, z))
        puvs.append((u, v))
pfaces = []
for f in grid_faces(PX, PY):
    cu = sum(puvs[k][0] for k in f) / 4 - 0.5
    cv = sum(puvs[k][1] for k in f) / 4 - 0.5
    # Ragged hide outline instead of a rectangle.
    edge = 0.42 + 0.06 * fbm(Vector((math.atan2(cv, cu) * 2.0, 4.0, 0)), 2)
    if math.hypot(cu, cv * 1.25) < edge:
        pfaces.append(f)
pelt = mesh_object("Pelt", pverts, pfaces, fur_mat)
uv = pelt.data.uv_layers.new(name="UVMap")
for poly in pelt.data.polygons:
    for li in poly.loop_indices:
        uv.data[li].uv = puvs[pelt.data.loops[li].vertex_index]
fix_normals(pelt, up=True)

# Ice floes drifting in the fjord.
floes = []
for k in range(30):
    y = random.uniform(600, 2200)
    left, right = fjord_edges(y)
    x = random.uniform(left + 40.0, min(right, 0.3 * y))
    s = random.uniform(8.0, 20.0)
    floes.append(place(random.choice(rocks), (x, y, SEA - 0.4), random.uniform(0, 6.28), (s * 2.2, s * 1.8, 0.4)))
ice_floes = join(floes, "IceFloes")
use_material(ice_floes, rock_mat)

# A longship far below shows how high up the cave is.
boat = import_asset("VikingBoat")
size = max(boat.dimensions)
bpy.context.scene.collection.objects.link(boat)
boat.data.transform(Matrix.Scale(40.0 / size, 4))
boat.location = (480.0, 1500.0, SEA - 0.3)
boat.rotation_euler = (0.0, 0.0, 2.5)
print("BOAT materials", [m.name for m in boat.data.materials], "size", size)


def water_point(sx, sy):
    # Where the camera's view through screen point (sx, sy) meets the sea; must
    # match the Camera3D in wallpaper.tscn.
    t = math.tan(math.radians(31.0))
    d = Vector(((sx * 2 - 1) * t * 16 / 9, 1.0, (1 - sy * 2) * t))
    p = -0.12
    d = Vector((d.x, d.y * math.cos(p) - d.z * math.sin(p), d.y * math.sin(p) + d.z * math.cos(p)))
    cam = Vector((0.3, -1.8, 2.1))
    return cam + d * ((SEA - cam.z) / d.z)


def sea_stack(base, radius, height, verts, faces):
    # A jagged rock spire rising out of the sea, flat shaded so its facets read sharp.
    sides, rings = 9, 9
    first = len(verts)
    seed = Vector((base.x * 0.01, base.y * 0.01, 3.0))
    for k in range(rings):
        t = k / rings
        r = radius * (1 - t) ** 0.9 * (0.8 + 0.4 * fbm(seed + Vector((t * 3, 0, 0)), 2))
        for s in range(sides):
            a = 2 * math.pi * s / sides + 0.4 * fbm(seed + Vector((s, k, 1)), 1)
            rr = r * random.uniform(0.75, 1.2)
            verts.append((base.x + math.cos(a) * rr, base.y + math.sin(a) * rr, SEA - 6.0 + (height + 6.0) * t))
    lean = Vector((random.uniform(-0.15, 0.15), random.uniform(-0.15, 0.15), 0)) * height
    verts.append(tuple(base + lean + Vector((0, 0, SEA + height))))
    tip = len(verts) - 1
    for k in range(rings - 1):
        for s in range(sides):
            a = first + k * sides + s
            b = first + k * sides + (s + 1) % sides
            faces.append((a, b, b + sides, a + sides))
    for s in range(sides):
        faces.append((first + (rings - 1) * sides + s, first + (rings - 1) * sides + (s + 1) % sides, tip))


# Sea stacks: a cluster with the wreck, a lone one far out and one on the right.
stack_verts, stack_faces = [], []
for (sx, sy, radius, height, count) in [(0.48, 0.555, 40.0, 150.0, 4), (0.51, 0.457, 60.0, 150.0, 2), (0.745, 0.57, 25.0, 80.0, 2)]:
    centre = water_point(sx, sy)
    for k in range(count):
        offset = Vector((random.uniform(-1.8, 1.8), random.uniform(-1.0, 1.0), 0)) * radius * (k > 0)
        scale = 1.0 if k == 0 else random.uniform(0.35, 0.7)
        sea_stack(Vector((centre.x, centre.y, 0)) + offset, radius * scale, height * scale, stack_verts, stack_faces)
stacks = mesh_object("SeaStacks", stack_verts, stack_faces, rock_mat)
for p in stacks.data.polygons:
    p.use_smooth = False
fix_normals(stacks)
col = stacks.data.color_attributes.new("Col", 'FLOAT_COLOR', 'POINT')
for v in stacks.data.vertices:
    col.data[v.index].color = sun_light(v.co, v.normal)
stacks.data.color_attributes.active_color = col

# A longship broken on the main stack: the stern and the mast are gone and the
# hull lies over on its side.
wreck = bpy.data.objects.new("Wreck", boat.data.copy())
bpy.context.scene.collection.objects.link(wreck)
bm = bmesh.new()
bm.from_mesh(wreck.data)
lo = min(v.co.y for v in bm.verts)
hi = max(v.co.y for v in bm.verts)
bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, lo + 0.6 * (hi - lo), 0),
                       plane_no=(0.3, 0.9, 0.3), clear_outer=True)
bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 7.0),
                       plane_no=(0.15, 0.1, 1.0), clear_outer=True)
bm.to_mesh(wreck.data)
bm.free()
main = water_point(0.48, 0.555)
wreck.location = (main.x + 30.0, main.y - 42.0, SEA + 1.0)
wreck.rotation_euler = (math.radians(20), math.radians(24), 0.6)
wreck.scale = (1.8, 1.8, 1.8)

# Pines: big stylized ones on the ledges, plus a group on the near right shore.
pine_protos = [import_asset("Pine_%d" % i) for i in (2, 4, 5)]
for p in pine_protos:
    # Sway weight in the red vertex channel: roots stay put, tips bend.
    zmax = max(v.co.z for v in p.data.vertices) or 1.0
    for old in list(p.data.color_attributes):
        p.data.color_attributes.remove(old)
    col = p.data.color_attributes.new("Col", 'BYTE_COLOR', 'POINT')
    for v in p.data.vertices:
        w = max(0.0, v.co.z / zmax) ** 1.5
        col.data[v.index].color = (w, 0.0, 0.0, 1.0)
    p.data.color_attributes.active_color = col
placements = {p.name: [] for p in pine_protos}
tries = 0
while sum(map(len, placements.values())) < 160 and tries < 40000:
    tries += 1
    y = random.uniform(300, 2200)
    left, right = fjord_edges(y)
    x = random.choice((left - random.uniform(5, 500), right + random.uniform(5, 300)))
    z = mountain_height(x, y)
    if not (6.0 < z < 650):
        continue
    gx = mountain_height(x + 5, y) - mountain_height(x - 5, y)
    gy = mountain_height(x, y + 5) - mountain_height(x, y - 5)
    if math.hypot(gx, gy) / 10.0 > 0.8:
        continue
    proto = random.choice(pine_protos + [pine_protos[2]] * 2)
    base = Vector((x, y, SEA + z - 1.0))
    light = sun_light(base + Vector((0, 0, 6.0)), Vector((0, 0, 1)))
    placements[proto.name].append((tuple(base), random.uniform(0, 6.28), random.uniform(12.0, 20.0), light))
pines = []
for p in pine_protos:
    bpy.context.scene.collection.objects.link(p)
    pines.append(p)


def write_multimesh(path, items):
    # Godot MultiMesh with row-major 3x4 transforms and the baked sun light as
    # custom data; the mesh is assigned at runtime.
    values = []
    for (x, y, z), rot, s, light in items:
        c, sn = math.cos(rot) * s, math.sin(rot) * s
        values += [c, 0, sn, x, 0, s, 0, z, -sn, 0, c, -y] + light
    with open(path, "w", newline="\n") as f:
        f.write('[gd_resource type="MultiMesh" format=3]\n\n[resource]\n')
        f.write("transform_format = 1\n")
        f.write("use_custom_data = true\n")
        f.write("instance_count = %d\n" % len(items))
        f.write("buffer = PackedFloat32Array(%s)\n" % ", ".join("%.4f" % v for v in values))


for name, items in placements.items():
    write_multimesh(os.path.join(OUT, name.lower() + ".tres"), items)

for mat in bpy.data.materials:
    if mat.use_nodes and "Principled BSDF" in mat.node_tree.nodes:
        bsdf = mat.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Roughness"].default_value = 0.9
        bsdf.inputs["Alpha"].default_value = 1.0
        c = bsdf.inputs["Base Color"].default_value
        bsdf.inputs["Base Color"].default_value = (c[0], c[1], c[2], 1.0)


def merge_material_slots(obj):
    # Every import brings its own "Wood.003" style copies; collapse them so each
    # joined mesh has one surface (one draw call) per real material.
    canonical = {}
    for m in bpy.data.materials:
        canonical.setdefault(m.name.split(".")[0], m)
    names = [canonical[s.material.name.split(".")[0]].name for s in obj.material_slots]
    unique = list(dict.fromkeys(names))
    remap = [unique.index(n) for n in names]
    indices = [remap[p.material_index] for p in obj.data.polygons]
    obj.data.materials.clear()
    for n in unique:
        obj.data.materials.append(bpy.data.materials[n])
    for p, i in zip(obj.data.polygons, indices):
        p.material_index = i


for o in [camp, boat, wreck] + pines:
    merge_material_slots(o)

# ---------------------------------------------------------------- export


def export(objs, name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    # Textures and materials are assigned in Godot, so none are embedded here.
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format='GLB',
                              use_selection=True, export_apply=True, export_yup=True,
                              export_vertex_color='ACTIVE', export_normals=True,
                              export_texcoords=True, export_materials='EXPORT',
                              export_image_format='NONE')
    tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in objs)
    print("EXPORT", name, "tris", tris)


# Cave pieces are only lit by the fire; the landscape only by the sun.
export([cave, stal, floor, cave_rocks, camp, seat, pelt, icicles], "cave")
export([mountains, ice_floes, stacks, boat, wreck], "fjord")
export(pines, "pines")

"""
SECTOR-09 Blender 5.2 LTS Headless Asset Production & Post-Processing Pipeline.
Creates all 15 core environment assets with:
  - Exact real-world dimensions (meters in Blender -> cm in Unreal at Scale 1,1,1)
  - Clean hard-surface / damaged geometry & multi-material slots (max 2)
  - Full Phase 4 Cleanup: Merge by Distance, Delete Loose, Consistent Normals,
    Box/Smart UV unwrap, Transform Apply, Bottom-Center Pivot
  - Custom UCX_<Model>_00..NN Convex Collision meshes (NoCollision for rubble)
  - Raw .blend & .fbx preservation + Optimized FBX export + AssetManifest.csv & Audit JSON
Run with:
  "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --python ArtSource/Sector09/generate_sector09_assets.py
"""
import bpy
import bmesh
import math
import os
import json
import csv
import random
from mathutils import Vector, Matrix, Euler

PROJECT_ROOT = r"C:\Users\jinug\Desktop\SEUNGMIN_BAEK\Unreal_Project\Middle_Test"
RAW_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Raw")
BLEND_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Blender")
EXPORT_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Export")
REPORT_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Reports")

for d in (RAW_DIR, BLEND_DIR, EXPORT_DIR, REPORT_DIR):
    os.makedirs(d, exist_ok=True)


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 1.0


def get_or_create_mat(name, base_color=(0.35, 0.37, 0.39, 1.0), metallic=0.1, roughness=0.75, emission=None):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = base_color
        bsdf.inputs["Metallic"].default_value = metallic
        bsdf.inputs["Roughness"].default_value = roughness
        if emission is not None and "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = emission
            if "Emission Strength" in bsdf.inputs:
                bsdf.inputs["Emission Strength"].default_value = 4.0
    return mat


def add_box(bm, cx, cy, cz, sx, sy, sz, mat_idx=0, rot_euler=(0.0, 0.0, 0.0), bevel_amt=0.0):
    m_scale = Matrix.Diagonal((sx, sy, sz, 1.0))
    m_rot = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
    m_trans = Matrix.Translation((cx, cy, cz))
    res = bmesh.ops.create_cube(bm, size=1.0, matrix=m_trans @ m_rot @ m_scale)
    verts = res["verts"]
    faces = list({f for v in verts for f in v.link_faces})
    for f in faces:
        f.material_index = mat_idx
    if bevel_amt > 0.0:
        edges = list({e for f in faces for e in f.edges})
        bmesh.ops.bevel(bm, geom=edges, offset=bevel_amt, segments=1, affect='EDGES', clamp_overlap=True)
    return verts


def add_cyl(bm, cx, cy, cz, r1, r2, depth, segs=16, mat_idx=0, rot_euler=(0.0, 0.0, 0.0)):
    m_rot = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
    m_trans = Matrix.Translation((cx, cy, cz))
    res = bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=segs,
        radius1=r1, radius2=r2, depth=depth, matrix=m_trans @ m_rot
    )
    verts = res["verts"]
    for f in {f for v in verts for f in v.link_faces}:
        f.material_index = mat_idx
    return verts


def make_mesh_object(name, bm, materials):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for m in materials:
        obj.data.materials.append(m)
    return obj


def make_ucx_box(name, cx, cy, cz, sx, sy, sz, rot_euler=(0.0, 0.0, 0.0)):
    bm = bmesh.new()
    add_box(bm, cx, cy, cz, sx, sy, sz, rot_euler=rot_euler)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def make_ucx_prism(name, cx, cy, cz, r, h, segs=8):
    bm = bmesh.new()
    add_cyl(bm, cx, cy, cz, r, r, h, segs=segs)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def make_ucx_wedge_ramp(name, w, d, h):
    """Convex smooth ramp collision ascending along +Y from Y=-d/2 (Z=0) to Y=+d/2 (Z=h)."""
    bm = bmesh.new()
    hw, hd = w * 0.5, d * 0.5
    v0 = bm.verts.new((-hw, -hd, 0.0))
    v1 = bm.verts.new(( hw, -hd, 0.0))
    v2 = bm.verts.new(( hw,  hd, 0.0))
    v3 = bm.verts.new((-hw,  hd, 0.0))
    v4 = bm.verts.new((-hw,  hd, h))
    v5 = bm.verts.new(( hw,  hd, h))
    v6 = bm.verts.new((-hw, -hd, 0.08))
    v7 = bm.verts.new(( hw, -hd, 0.08))
    bm.faces.new((v0, v3, v2, v1))  # bottom
    bm.faces.new((v6, v7, v5, v4))  # top ramp slope
    bm.faces.new((v3, v4, v5, v2))  # back vertical
    bm.faces.new((v0, v1, v7, v6))  # front lip
    bm.faces.new((v0, v6, v4, v3))  # left
    bm.faces.new((v1, v2, v5, v7))  # right
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def box_project_uvs(obj, scale=0.5):
    """Clean tri-planar/box UV projection directly on mesh loops (works reliably headless)."""
    mesh = obj.data
    if not mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap")
    uv_layer = mesh.uv_layers.active.data
    for poly in mesh.polygons:
        n = poly.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            if az >= ax and az >= ay:
                u, v = co.x * scale, co.y * scale
            elif ax >= ay and ax >= az:
                u, v = co.y * scale, co.z * scale
            else:
                u, v = co.x * scale, co.z * scale
            uv_layer[li].uv = (u, v)


def cleanup_and_audit(obj, target_w_cm, target_d_cm, target_h_cm, ucx_objs):
    """Phase 4 Blender Cleanup, Transform Normalization, UV Check & Metrics Audit."""
    # 1. Cleanup bmesh: merge doubles, delete loose, recalc normals
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)
    loose_verts = [v for v in bm.verts if not v.link_faces]
    if loose_verts:
        bmesh.ops.delete(bm, geom=loose_verts, context='VERTS')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()

    # 2. Apply transforms
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    for u in ucx_objs:
        u.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)

    # 3. Clean Box UVs
    box_project_uvs(obj, scale=0.5)

    # 4. Flat/auto sharp shading on hard-surface edges
    for poly in obj.data.polygons:
        poly.use_smooth = False

    # 5. Compute exact Triangle Count & Bounding Box
    obj.data.calc_loop_triangles()
    tri_count = len(obj.data.loop_triangles)
    vert_count = len(obj.data.vertices)
    mat_count = len(obj.data.materials)
    uv_count = len(obj.data.uv_layers)

    xs = [v.co.x for v in obj.data.vertices]
    ys = [v.co.y for v in obj.data.vertices]
    zs = [v.co.z for v in obj.data.vertices]
    bw = round((max(xs) - min(xs)) * 100.0, 1)
    bd = round((max(ys) - min(ys)) * 100.0, 1)
    bh = round((max(zs) - min(zs)) * 100.0, 1)

    return {
        "verts": vert_count,
        "tris": tri_count,
        "materials": mat_count,
        "uv_channels": uv_count,
        "ucx_count": len(ucx_objs),
        "actual_cm": [bw, bd, bh],
        "target_cm": [target_w_cm, target_d_cm, target_h_cm],
        "min_z_cm": round(min(zs) * 100.0, 2),
    }


def export_asset(name, main_obj, ucx_objs, target_dims, subfolder, budget_str):
    audit = cleanup_and_audit(main_obj, target_dims[0], target_dims[1], target_dims[2], ucx_objs)

    # Save Blender source file
    blend_path = os.path.join(BLEND_DIR, f"{name}.blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)

    # Export Raw copy (main mesh only) and Final Export (main mesh + UCX collisions)
    raw_fbx = os.path.join(RAW_DIR, f"{name}_Raw.fbx")
    export_fbx = os.path.join(EXPORT_DIR, f"{name}.fbx")

    bpy.ops.object.select_all(action='DESELECT')
    main_obj.select_set(True)
    bpy.ops.export_scene.fbx(
        filepath=raw_fbx,
        use_selection=True,
        global_scale=1.0,
        apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_ALL',
        axis_forward='-Y',
        axis_up='Z',
        mesh_smooth_type='FACE',
        use_mesh_modifiers=True,
    )

    bpy.ops.object.select_all(action='DESELECT')
    main_obj.select_set(True)
    for u in ucx_objs:
        u.select_set(True)
    bpy.ops.export_scene.fbx(
        filepath=export_fbx,
        use_selection=True,
        global_scale=1.0,
        apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_ALL',
        axis_forward='-Y',
        axis_up='Z',
        mesh_smooth_type='FACE',
        use_mesh_modifiers=True,
    )

    audit["model_id"] = name
    audit["subfolder"] = subfolder
    audit["budget_tris"] = budget_str
    audit["raw_path"] = f"ArtSource/Sector09/Raw/{name}_Raw.fbx"
    audit["blend_path"] = f"ArtSource/Sector09/Blender/{name}.blend"
    audit["export_path"] = f"ArtSource/Sector09/Export/{name}.fbx"
    print(f"[BUILT] {name}: tris={audit['tris']} verts={audit['verts']} mats={audit['materials']} "
          f"ucx={audit['ucx_count']} size={audit['actual_cm']}cm (target {audit['target_cm']}cm)")
    return audit


# =============================================================================
# 15 CORE SECTOR-09 MODELS
# =============================================================================

def build_concrete_barrier():
    """1. SM_ConcreteBarrier_A (250 x 65 x 110 cm)"""
    reset_scene()
    m_conc = get_or_create_mat("M_Concrete_Primary", (0.50, 0.50, 0.47, 1.0), 0.0, 0.88)
    m_trim = get_or_create_mat("M_Hazard_Trim", (0.77, 0.61, 0.22, 1.0), 0.15, 0.65)
    bm = bmesh.new()

    # Jersey profile extruded along X (length 2.50m)
    # Profile points in (Y, Z): symmetrical tapered concrete barrier
    profile = [
        (-0.325, 0.00), (-0.325, 0.18), (-0.20, 0.34), (-0.12, 1.04), (-0.08, 1.10),
        ( 0.08, 1.10),  ( 0.12, 1.04),  ( 0.20, 0.34), ( 0.325, 0.18), ( 0.325, 0.00),
    ]
    n = len(profile)
    # 5 lengthwise segments so we get recessed end bevels & forklift notches
    x_stops = [-1.25, -1.18, -0.55, 0.55, 1.18, 1.25]
    rings = []
    for xi, x in enumerate(x_stops):
        sc = 0.96 if xi in (0, len(x_stops) - 1) else 1.0
        ring = [bm.verts.new((x, py * sc, pz)) for (py, pz) in profile]
        rings.append(ring)
    for r_idx in range(len(rings) - 1):
        r0, r1 = rings[r_idx], rings[r_idx + 1]
        for i in range(n):
            j = (i + 1) % n
            f = bm.faces.new((r0[i], r1[i], r1[j], r0[j]))
            f.material_index = 0
    bm.faces.new(list(reversed(rings[0]))).material_index = 0
    bm.faces.new(rings[-1]).material_index = 0

    # Top recessed steel lifting loops & hazard corner markers
    for lx in (-0.85, 0.85):
        add_box(bm, lx, 0.0, 1.07, 0.24, 0.12, 0.06, mat_idx=1, bevel_amt=0.01)
    # Center drainage / forklift cutout ribs visually recessed at base
    for fx in (-0.55, 0.55):
        add_box(bm, fx, 0.0, 0.06, 0.22, 0.66, 0.12, mat_idx=1)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_ConcreteBarrier_A", bm, [m_conc, m_trim])
    ucx = [make_ucx_box("UCX_SM_ConcreteBarrier_A_00", 0.0, 0.0, 0.55, 2.50, 0.65, 1.10)]
    return export_asset("SM_ConcreteBarrier_A", obj, ucx, (250, 65, 110), "Covers", "500~1200")


def build_container():
    """2. SM_Container_Closed_A (606 x 244 x 259 cm)"""
    reset_scene()
    m_body = get_or_create_mat("M_Container_Body", (0.28, 0.34, 0.31, 1.0), 0.45, 0.62)
    m_frame = get_or_create_mat("M_Container_Frame", (0.18, 0.20, 0.22, 1.0), 0.70, 0.50)
    bm = bmesh.new()

    L, W, H = 6.06, 2.44, 2.59
    # Inner core box
    add_box(bm, 0.0, 0.0, H * 0.5, L - 0.14, W - 0.14, H - 0.14, mat_idx=0)

    # Outer structural perimeter frame beams (top, bottom, 4 corner posts)
    beam = 0.16
    for sy in (-1, 1):
        add_box(bm, 0.0, sy * (W * 0.5 - beam * 0.5), beam * 0.5, L, beam, beam, mat_idx=1)
        add_box(bm, 0.0, sy * (W * 0.5 - beam * 0.5), H - beam * 0.5, L, beam, beam, mat_idx=1)
    for sx in (-1, 1):
        add_box(bm, sx * (L * 0.5 - beam * 0.5), 0.0, beam * 0.5, beam, W, beam, mat_idx=1)
        add_box(bm, sx * (L * 0.5 - beam * 0.5), 0.0, H - beam * 0.5, beam, W, beam, mat_idx=1)
        for sy in (-1, 1):
            add_box(bm, sx * (L * 0.5 - beam * 0.5), sy * (W * 0.5 - beam * 0.5), H * 0.5, beam, beam, H, mat_idx=1)

    # Corrugated side ribs (16 per side)
    num_ribs = 16
    for i in range(num_ribs):
        rx = -L * 0.44 + (L * 0.88) * (i / (num_ribs - 1))
        for sy in (-1, 1):
            add_box(bm, rx, sy * (W * 0.5 - 0.04), H * 0.5, 0.14, 0.08, H - 0.34, mat_idx=0)
        # Roof ribs
        add_box(bm, rx, 0.0, H - 0.04, 0.14, W - 0.34, 0.08, mat_idx=0)

    # Front cargo doors: 4 vertical locking bars & hinges on +X end
    for ly in (-0.82, -0.34, 0.34, 0.82):
        add_cyl(bm, L * 0.5 - 0.03, ly, H * 0.5, 0.025, 0.025, H - 0.36, segs=8, mat_idx=1)
    # Center door seam bar
    add_box(bm, L * 0.5 - 0.05, 0.0, H * 0.5, 0.05, 0.06, H - 0.32, mat_idx=1)
    # Back end horizontal stiffeners on -X end
    for hz in (0.65, 1.30, 1.95):
        add_box(bm, -L * 0.5 + 0.04, 0.0, hz, 0.08, W - 0.32, 0.10, mat_idx=0)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_Container_Closed_A", bm, [m_body, m_frame])
    ucx = [make_ucx_box("UCX_SM_Container_Closed_A_00", 0.0, 0.0, H * 0.5, L, W, H)]
    return export_asset("SM_Container_Closed_A", obj, ucx, (606, 244, 259), "Containers", "2000~4000")


def build_broken_concrete_wall():
    """3. SM_ConcreteWall_Broken_A (400 x 30 x 400 cm)"""
    reset_scene()
    m_conc = get_or_create_mat("M_Concrete_Damaged", (0.48, 0.47, 0.44, 1.0), 0.0, 0.90)
    m_rebar = get_or_create_mat("M_Rebar_Rust", (0.36, 0.21, 0.14, 1.0), 0.75, 0.65)
    bm = bmesh.new()

    # Base heavy concrete plinth (4.0m x 0.34m x 0.45m)
    add_box(bm, 0.0, 0.0, 0.225, 4.00, 0.34, 0.45, mat_idx=0, bevel_amt=0.02)

    # Stepped/jagged concrete wall columns creating a dramatic shell-blast breach on upper-right!
    cols = [
        (-1.75, 0.50, 4.00),
        (-1.25, 0.52, 3.92),
        (-0.75, 0.52, 3.70),
        (-0.25, 0.52, 3.10),
        ( 0.25, 0.52, 2.25),
        ( 0.75, 0.52, 1.65),
        ( 1.25, 0.52, 1.95),
        ( 1.75, 0.50, 2.75),
    ]
    rng = random.Random(42)
    for cx, cw, ch in cols:
        # Main concrete segment
        t = 0.28 + rng.uniform(-0.02, 0.02)
        add_box(bm, cx, 0.0, ch * 0.5, cw, t, ch, mat_idx=0, bevel_amt=0.015)
        # Fractured jagged top chunk
        if ch < 3.8:
            add_box(bm, cx + rng.uniform(-0.08, 0.08), rng.uniform(-0.02, 0.02),
                    ch + 0.08, cw * 0.65, t * 0.85, 0.22, mat_idx=0,
                    rot_euler=(rng.uniform(-0.15, 0.15), rng.uniform(-0.25, 0.25), rng.uniform(-0.1, 0.1)))

    # Vertical structural concrete pilasters on left & right ends
    add_box(bm, -1.90, 0.0, 2.00, 0.22, 0.36, 4.00, mat_idx=0, bevel_amt=0.02)
    add_box(bm,  1.90, 0.0, 1.38, 0.22, 0.36, 2.76, mat_idx=0, bevel_amt=0.02)

    # Exposed bent steel rebar rods protruding from blasted edge
    rebar_spots = [
        (-0.20, 3.15, 0.25, 0.45), (0.05, 2.65, -0.35, 0.55), (0.35, 2.28, 0.15, 0.50),
        ( 0.70, 1.70, 0.40, 0.48), (1.00, 1.78, -0.25, 0.45), (1.35, 2.02, 0.20, 0.42),
        ( 1.65, 2.80, -0.30, 0.38), (-0.65, 3.72, 0.35, 0.35),
    ]
    for rx, rz, tilt_y, rlen in rebar_spots:
        add_cyl(bm, rx, 0.04, rz + rlen * 0.35, 0.015, 0.015, rlen, segs=6, mat_idx=1,
                rot_euler=(rng.uniform(-0.2, 0.2), tilt_y, 0.0))
        add_cyl(bm, rx + 0.08, -0.05, rz + rlen * 0.28, 0.014, 0.014, rlen * 0.85, segs=6, mat_idx=1,
                rot_euler=(rng.uniform(-0.25, 0.25), -tilt_y * 0.7, 0.0))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_ConcreteWall_Broken_A", bm, [m_conc, m_rebar])
    # 2 convex collision boxes: full lower wall + tall left intact wall (so bullets pass through upper breach!)
    ucx = [
        make_ucx_box("UCX_SM_ConcreteWall_Broken_A_00", 0.0, 0.0, 0.90, 4.00, 0.34, 1.80),
        make_ucx_box("UCX_SM_ConcreteWall_Broken_A_01", -1.10, 0.0, 2.85, 1.80, 0.32, 2.10),
    ]
    return export_asset("SM_ConcreteWall_Broken_A", obj, ucx, (400, 30, 400), "Architecture", "1500~3000")


def build_sedan_wreck():
    """4. SM_Vehicle_Sedan_Wreck_A (450 x 180 x 150 cm)"""
    reset_scene()
    m_body = get_or_create_mat("M_Vehicle_Wreck", (0.31, 0.26, 0.22, 1.0), 0.55, 0.68)
    m_dark = get_or_create_mat("M_Vehicle_Chassis", (0.12, 0.13, 0.14, 1.0), 0.35, 0.82)
    bm = bmesh.new()

    # Main lower chassis body (4.35 x 1.76 x 0.62, lifted above axles Z=0.34..0.96)
    add_box(bm, 0.0, 0.0, 0.64, 4.32, 1.72, 0.58, mat_idx=0, bevel_amt=0.08)
    # Sloped dented front hood (+X)
    add_box(bm, 1.38, 0.0, 0.82, 1.48, 1.66, 0.26, mat_idx=0, rot_euler=(0.0, 0.08, 0.0), bevel_amt=0.05)
    # Rear trunk deck (-X)
    add_box(bm, -1.52, 0.0, 0.84, 1.15, 1.66, 0.28, mat_idx=0, rot_euler=(0.0, -0.04, 0.0), bevel_amt=0.05)

    # Heavy bumpers & front grille/headlight sockets
    add_box(bm,  2.18, 0.0, 0.48, 0.22, 1.78, 0.32, mat_idx=1, bevel_amt=0.04)
    add_box(bm, -2.18, 0.0, 0.50, 0.22, 1.78, 0.32, mat_idx=1, bevel_amt=0.04)
    add_box(bm,  2.16, 0.0, 0.72, 0.10, 1.05, 0.22, mat_idx=1)

    # Cabin roof (slightly crushed/tilted for war-wreck silhouette, Z=1.42)
    add_box(bm, -0.18, 0.0, 1.43, 1.85, 1.42, 0.14, mat_idx=0, rot_euler=(0.03, -0.02, 0.0), bevel_amt=0.04)
    # Hollow window frames: A-pillars, B-pillars, C-pillars (left & right)
    for sy in (-1, 1):
        py = sy * 0.72
        # A-pillar (front windshield slant)
        add_box(bm,  0.78, py, 1.16, 0.10, 0.10, 0.64, mat_idx=0, rot_euler=(sy * -0.14, -0.45, 0.0))
        # B-pillar (center door divider)
        add_box(bm, -0.08, py, 1.17, 0.11, 0.09, 0.56, mat_idx=0, rot_euler=(sy * -0.12, 0.0, 0.0))
        # C-pillar (rear slanted roof post)
        add_box(bm, -1.04, py, 1.16, 0.16, 0.10, 0.62, mat_idx=0, rot_euler=(sy * -0.14, 0.42, 0.0))
        # Side wheel fender flares
        for wx in (-1.34, 1.34):
            add_box(bm, wx, sy * 0.85, 0.56, 0.82, 0.10, 0.44, mat_idx=0, bevel_amt=0.02)

    # Interior dark dashboard & seats (visible through shattered open windows!)
    add_box(bm,  0.52, 0.0, 0.92, 0.45, 1.44, 0.30, mat_idx=1)
    add_box(bm, -0.25, -0.36, 0.96, 0.46, 0.46, 0.52, mat_idx=1, rot_euler=(0.0, -0.15, 0.0))
    add_box(bm, -0.25,  0.36, 0.96, 0.46, 0.46, 0.52, mat_idx=1, rot_euler=(0.0, -0.15, 0.0))
    add_box(bm, -0.82,  0.0,  0.94, 0.44, 1.32, 0.46, mat_idx=1, rot_euler=(0.0, -0.12, 0.0))

    # 4 Wheels (tires + steel hub rims, slightly deflated bottom)
    for wx in (-1.34, 1.34):
        for sy in (-1, 1):
            # Tire
            add_cyl(bm, wx, sy * 0.78, 0.32, 0.33, 0.33, 0.24, segs=16, mat_idx=1,
                    rot_euler=(math.pi * 0.5, 0.0, 0.0))
            # Rim hub
            add_cyl(bm, wx, sy * 0.81, 0.32, 0.19, 0.19, 0.22, segs=12, mat_idx=0,
                    rot_euler=(math.pi * 0.5, 0.0, 0.0))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_Vehicle_Sedan_Wreck_A", bm, [m_body, m_dark])
    # 2 clean convex boxes: lower hull + upper cabin (lets shots skim cleanly over hood/trunk!)
    ucx = [
        make_ucx_box("UCX_SM_Vehicle_Sedan_Wreck_A_00", 0.0, 0.0, 0.48, 4.50, 1.80, 0.96),
        make_ucx_box("UCX_SM_Vehicle_Sedan_Wreck_A_01", -0.16, 0.0, 1.22, 2.05, 1.48, 0.54),
    ]
    return export_asset("SM_Vehicle_Sedan_Wreck_A", obj, ucx, (450, 180, 150), "Vehicles", "4000~8000")


def build_cargo_crate():
    """5. SM_CargoCrate_A (120 x 100 x 100 cm)"""
    reset_scene()
    m_main = get_or_create_mat("M_Crate_Body", (0.48, 0.44, 0.36, 1.0), 0.25, 0.72)
    m_frame = get_or_create_mat("M_Crate_Frame", (0.24, 0.27, 0.29, 1.0), 0.65, 0.55)
    bm = bmesh.new()

    W, D, H = 1.20, 1.00, 1.00
    # Base pallet skids
    for sy in (-0.36, 0.0, 0.36):
        add_box(bm, 0.0, sy, 0.05, W - 0.04, 0.14, 0.10, mat_idx=1)
    # Main inner body
    add_box(bm, 0.0, 0.0, 0.54, W - 0.10, D - 0.10, H - 0.18, mat_idx=0, bevel_amt=0.02)
    # Heavy outer steel corner frame posts & perimeter rails
    p = 0.08
    for sx in (-1, 1):
        for sy in (-1, 1):
            add_box(bm, sx * (W * 0.5 - p * 0.5), sy * (D * 0.5 - p * 0.5), 0.54, p, p, H - 0.12, mat_idx=1)
    for hz in (0.14, 0.95):
        for sy in (-1, 1):
            add_box(bm, 0.0, sy * (D * 0.5 - p * 0.5), hz, W, p, p, mat_idx=1)
        for sx in (-1, 1):
            add_box(bm, sx * (W * 0.5 - p * 0.5), 0.0, hz, p, D, p, mat_idx=1)
    # Recessed side horizontal reinforcing ribs
    for rz in (0.36, 0.56, 0.76):
        add_box(bm, 0.0, 0.0, rz, W - 0.04, D - 0.06, 0.05, mat_idx=0)
    # Top lid plate + 2 latch clasps
    add_box(bm, 0.0, 0.0, 0.97, W - 0.16, D - 0.16, 0.06, mat_idx=0, bevel_amt=0.01)
    for lx in (-0.32, 0.32):
        add_box(bm, lx, D * 0.5 - 0.02, 0.88, 0.10, 0.05, 0.12, mat_idx=1)
        add_box(bm, lx, -D * 0.5 + 0.02, 0.88, 0.10, 0.05, 0.12, mat_idx=1)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_CargoCrate_A", bm, [m_main, m_frame])
    ucx = [make_ucx_box("UCX_SM_CargoCrate_A_00", 0.0, 0.0, H * 0.5, W, D, H)]
    return export_asset("SM_CargoCrate_A", obj, ucx, (120, 100, 100), "Props", "800~2000")


def build_platform_deck():
    """6. SM_Platform_Deck_A (600 x 400 x 25 cm)"""
    reset_scene()
    m_steel = get_or_create_mat("M_Platform_Steel", (0.28, 0.31, 0.34, 1.0), 0.72, 0.55)
    m_trim = get_or_create_mat("M_Hazard_Trim", (0.77, 0.61, 0.22, 1.0), 0.30, 0.60)
    bm = bmesh.new()

    W, D, H = 6.00, 4.00, 0.25
    # Perimeter structural I-beam skirt
    for sy in (-1, 1):
        add_box(bm, 0.0, sy * (D * 0.5 - 0.09), H * 0.5, W, 0.18, H, mat_idx=1, bevel_amt=0.015)
    for sx in (-1, 1):
        add_box(bm, sx * (W * 0.5 - 0.09), 0.0, H * 0.5, 0.18, D - 0.36, H, mat_idx=1, bevel_amt=0.015)
    # Modular tread-plate floor panels (3x2 grid)
    for ix in (-1.92, 0.0, 1.92):
        for iy in (-0.95, 0.95):
            add_box(bm, ix, iy, H - 0.04, 1.88, 1.86, 0.08, mat_idx=0, bevel_amt=0.01)
    # Underside cross-beams
    for ix in (-2.0, -1.0, 0.0, 1.0, 2.0):
        add_box(bm, ix, 0.0, 0.08, 0.12, D - 0.36, 0.14, mat_idx=0)
    add_box(bm, 0.0, 0.0, 0.08, W - 0.36, 0.14, 0.14, mat_idx=0)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_Platform_Deck_A", bm, [m_steel, m_trim])
    ucx = [make_ucx_box("UCX_SM_Platform_Deck_A_00", 0.0, 0.0, H * 0.5, W, D, H)]
    return export_asset("SM_Platform_Deck_A", obj, ucx, (600, 400, 25), "Architecture", "1000~2500")


def build_platform_support():
    """7. SM_Platform_Support_A (600 x 400 x 350 cm, open walkable underside!)"""
    reset_scene()
    m_steel = get_or_create_mat("M_Steel_Beam", (0.26, 0.29, 0.32, 1.0), 0.78, 0.52)
    m_conc = get_or_create_mat("M_Anchor_Concrete", (0.48, 0.48, 0.45, 1.0), 0.0, 0.88)
    bm = bmesh.new()

    W, D, H = 6.00, 4.00, 3.25  # sits cleanly under deck (deck bottom=3.25, top=3.50)
    col_x, col_y = W * 0.5 - 0.22, D * 0.5 - 0.22

    # 4 Corner H-beam columns + concrete footing pedestals + upper corner gussets
    ucx = []
    idx = 0
    for sx in (-1, 1):
        for sy in (-1, 1):
            px, py = sx * col_x, sy * col_y
            # Concrete footing
            add_box(bm, px, py, 0.16, 0.44, 0.44, 0.32, mat_idx=1, bevel_amt=0.02)
            # H-beam (web + 2 flanges)
            add_box(bm, px, py, H * 0.5, 0.08, 0.26, H, mat_idx=0)
            add_box(bm, px - 0.10, py, H * 0.5, 0.06, 0.28, H, mat_idx=0)
            add_box(bm, px + 0.10, py, H * 0.5, 0.06, 0.28, H, mat_idx=0)
            # High angled corner gussets (Z >= 2.55m -> plenty of headroom!)
            add_box(bm, px - sx * 0.45, py, H - 0.45, 0.90, 0.10, 0.12, mat_idx=0,
                    rot_euler=(0.0, sx * 0.78, 0.0))
            add_box(bm, px, py - sy * 0.45, H - 0.45, 0.10, 0.90, 0.12, mat_idx=0,
                    rot_euler=(-sy * 0.78, 0.0, 0.0))
            ucx.append(make_ucx_box(f"UCX_SM_Platform_Support_A_{idx:02d}", px, py, H * 0.5, 0.42, 0.42, H))
            idx += 1

    # Perimeter upper support girders (Z = 3.05..3.25)
    for sy in (-1, 1):
        add_box(bm, 0.0, sy * col_y, H - 0.12, W - 0.20, 0.22, 0.24, mat_idx=0)
    for sx in (-1, 1):
        add_box(bm, sx * col_x, 0.0, H - 0.12, 0.22, D - 0.20, 0.24, mat_idx=0)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_Platform_Support_A", bm, [m_steel, m_conc])
    return export_asset("SM_Platform_Support_A", obj, ucx, (600, 400, 325), "Architecture", "1500~3500")


def build_industrial_stairs():
    """8. SM_IndustrialStairs_A (180 x 500 x 350 cm, ascends along +Y!)"""
    reset_scene()
    m_steel = get_or_create_mat("M_Stair_Steel", (0.28, 0.31, 0.34, 1.0), 0.75, 0.55)
    m_rail = get_or_create_mat("M_Hazard_Trim", (0.77, 0.61, 0.22, 1.0), 0.35, 0.55)
    bm = bmesh.new()

    W, D, H = 1.80, 5.00, 3.50
    slope_len = math.hypot(D, H)
    slope_ang = math.atan2(H, D)  # pitch around X to climb along +Y

    # Twin side structural channel stringers
    for sx in (-1, 1):
        add_box(bm, sx * (W * 0.5 - 0.06), 0.0, H * 0.5 - 0.04, 0.10, slope_len, 0.28, mat_idx=0,
                rot_euler=(slope_ang, 0.0, 0.0))

    # 16 beveled treads ascending from Y = -D/2 (Z=0) to Y = +D/2 (Z=H)
    steps = 16
    for i in range(steps):
        t = (i + 0.5) / steps
        sy = -D * 0.5 + t * D
        sz = (i + 1) / steps * H
        add_box(bm, 0.0, sy, sz - 0.03, W - 0.16, D / steps + 0.04, 0.06, mat_idx=0, bevel_amt=0.008)

    # Top landing lip plate & bottom anchor plate
    add_box(bm, 0.0,  D * 0.5 - 0.12, H - 0.04, W, 0.24, 0.08, mat_idx=1)
    add_box(bm, 0.0, -D * 0.5 + 0.08, 0.03, W, 0.16, 0.06, mat_idx=1)

    # Integrated side handrails & vertical stanchions
    for sx in (-1, 1):
        rx = sx * (W * 0.5 - 0.05)
        add_box(bm, rx, 0.0, H * 0.5 + 0.96, 0.05, slope_len, 0.05, mat_idx=1, rot_euler=(slope_ang, 0.0, 0.0))
        add_box(bm, rx, 0.0, H * 0.5 + 0.52, 0.04, slope_len, 0.04, mat_idx=0, rot_euler=(slope_ang, 0.0, 0.0))
        for p in (0.05, 0.35, 0.65, 0.95):
            py = -D * 0.5 + p * D
            pz = p * H
            add_box(bm, rx, py, pz + 0.48, 0.05, 0.05, 1.00, mat_idx=0)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_IndustrialStairs_A", bm, [m_steel, m_rail])
    # Smooth convex ramp collision for silky-smooth character movement!
    ucx = [make_ucx_wedge_ramp("UCX_SM_IndustrialStairs_A_00", W - 0.08, D, H)]
    return export_asset("SM_IndustrialStairs_A", obj, ucx, (180, 500, 350), "Architecture", "1200~2800")


def build_industrial_railing():
    """9. SM_IndustrialRailing_A (200 x 10 x 110 cm)"""
    reset_scene()
    m_steel = get_or_create_mat("M_Rail_Steel", (0.28, 0.31, 0.34, 1.0), 0.78, 0.50)
    m_trim = get_or_create_mat("M_Hazard_Trim", (0.77, 0.61, 0.22, 1.0), 0.30, 0.58)
    bm = bmesh.new()

    W, H = 2.00, 1.10
    # 3 Vertical stanchion posts + floor mounting plates
    for px in (-0.95, 0.0, 0.95):
        add_box(bm, px, 0.0, H * 0.5, 0.06, 0.06, H, mat_idx=0)
        add_box(bm, px, 0.0, 0.015, 0.14, 0.10, 0.03, mat_idx=0)
    # Top rail (hazard yellow), mid rail, toe kick-plate
    add_box(bm, 0.0, 0.0, H - 0.03, W, 0.07, 0.06, mat_idx=1, bevel_amt=0.01)
    add_box(bm, 0.0, 0.0, 0.58, W, 0.045, 0.045, mat_idx=0)
    add_box(bm, 0.0, 0.0, 0.10, W, 0.03, 0.16, mat_idx=1)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_IndustrialRailing_A", bm, [m_steel, m_trim])
    ucx = [make_ucx_box("UCX_SM_IndustrialRailing_A_00", 0.0, 0.0, H * 0.5, W, 0.10, H)]
    return export_asset("SM_IndustrialRailing_A", obj, ucx, (200, 10, 110), "Architecture", "500~1200")


def build_robot_charging_pad():
    """10. SM_RobotChargingPad_A (400 x 400 x 25 cm)"""
    reset_scene()
    m_steel = get_or_create_mat("M_Pad_Steel", (0.26, 0.29, 0.32, 1.0), 0.72, 0.55)
    m_emit = get_or_create_mat("M_Pad_HazardEmissive", (0.85, 0.68, 0.22, 1.0), 0.15, 0.45, (0.95, 0.72, 0.18, 1.0))
    bm = bmesh.new()

    W, H = 4.00, 0.25
    # Main beveled square steel base slab
    add_box(bm, 0.0, 0.0, H * 0.5, W, W, H, mat_idx=0, bevel_amt=0.08)
    # 4 corner bumper clamps & perimeter hazard trim strips
    for sx in (-1, 1):
        for sy in (-1, 1):
            add_box(bm, sx * 1.65, sy * 1.65, H - 0.02, 0.52, 0.52, 0.06, mat_idx=0, bevel_amt=0.02)
            # 4 recessed charging contact plates
            add_box(bm, sx * 0.82, sy * 0.82, H - 0.01, 0.55, 0.55, 0.04, mat_idx=1, bevel_amt=0.01)
    # Perimeter hazard bars
    for s in (-1, 1):
        add_box(bm, 0.0, s * 1.82, H - 0.01, 2.40, 0.12, 0.04, mat_idx=1)
        add_box(bm, s * 1.82, 0.0, H - 0.01, 0.12, 2.40, 0.04, mat_idx=1)
    # Center circular induction ring
    add_cyl(bm, 0.0, 0.0, H - 0.01, 0.68, 0.68, 0.04, segs=16, mat_idx=0)
    add_cyl(bm, 0.0, 0.0, H + 0.005, 0.42, 0.42, 0.02, segs=16, mat_idx=1)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_RobotChargingPad_A", bm, [m_steel, m_emit])
    ucx = [make_ucx_box("UCX_SM_RobotChargingPad_A_00", 0.0, 0.0, H * 0.5, W, W, H)]
    return export_asset("SM_RobotChargingPad_A", obj, ucx, (400, 400, 25), "Industrial", "2000~4000")


def build_robot_maintenance_gantry():
    """11. SM_RobotMaintenanceGantry_A (450 x 180 x 450 cm)"""
    reset_scene()
    m_steel = get_or_create_mat("M_Gantry_Steel", (0.28, 0.31, 0.34, 1.0), 0.78, 0.50)
    m_emit = get_or_create_mat("M_Gantry_Warning", (0.85, 0.65, 0.20, 1.0), 0.20, 0.40, (0.95, 0.72, 0.18, 1.0))
    bm = bmesh.new()

    W, D, H = 4.50, 1.80, 4.50
    # Left & Right heavy A-frame industrial towers (leaving 2.9m open center arch!)
    for sx in (-1, 1):
        tx = sx * 1.82
        # Anchor plinth
        add_box(bm, tx, 0.0, 0.25, 0.86, D, 0.50, mat_idx=0, bevel_amt=0.03)
        # Main vertical tower spine + front/rear angled legs
        add_box(bm, tx, 0.0, 2.30, 0.54, 0.75, 4.00, mat_idx=0, bevel_amt=0.02)
        add_box(bm, tx, -0.58, 1.85, 0.28, 0.26, 3.20, mat_idx=0, rot_euler=(0.14, 0.0, 0.0))
        add_box(bm, tx,  0.58, 1.85, 0.28, 0.26, 3.20, mat_idx=0, rot_euler=(-0.14, 0.0, 0.0))
        # Side control box & warning beacon
        add_box(bm, tx - sx * 0.34, 0.0, 1.45, 0.24, 0.58, 0.78, mat_idx=0, bevel_amt=0.02)
        add_box(bm, tx - sx * 0.47, 0.0, 1.62, 0.04, 0.38, 0.18, mat_idx=1)
        # Top beacon cap
        add_cyl(bm, tx, 0.0, H - 0.12, 0.16, 0.12, 0.24, segs=12, mat_idx=1)

    # Overhead heavy gantry truss bridge (Z = 3.75..4.42)
    add_box(bm, 0.0, 0.0, 4.18, W, 1.10, 0.44, mat_idx=0, bevel_amt=0.03)
    for sy in (-0.48, 0.48):
        add_box(bm, 0.0, sy, 3.82, W - 0.40, 0.14, 0.22, mat_idx=0)
    # Truss diagonal struts across top bridge
    for dx in (-1.2, -0.6, 0.0, 0.6, 1.2):
        add_box(bm, dx, 0.0, 4.00, 0.12, 0.90, 0.38, mat_idx=0)

    # Central overhead service hoist + dual articulated hydraulic maintenance arms
    add_box(bm, 0.0, 0.0, 3.68, 0.95, 0.72, 0.38, mat_idx=0, bevel_amt=0.02)
    add_box(bm, 0.0, 0.38, 3.68, 0.62, 0.06, 0.14, mat_idx=1)
    for sx in (-1, 1):
        add_cyl(bm, sx * 0.85, 0.25, 3.25, 0.09, 0.07, 0.90, segs=10, mat_idx=0,
                rot_euler=(0.35, sx * 0.22, 0.0))
        add_box(bm, sx * 0.95, 0.48, 2.82, 0.24, 0.28, 0.24, mat_idx=1, bevel_amt=0.02)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_RobotMaintenanceGantry_A", bm, [m_steel, m_emit])
    # 3 convex boxes: Left Tower, Right Tower, Top Bridge (open center!)
    ucx = [
        make_ucx_box("UCX_SM_RobotMaintenanceGantry_A_00", -1.82, 0.0, 2.20, 0.86, 1.70, 4.40),
        make_ucx_box("UCX_SM_RobotMaintenanceGantry_A_01",  1.82, 0.0, 2.20, 0.86, 1.70, 4.40),
        make_ucx_box("UCX_SM_RobotMaintenanceGantry_A_02",  0.00, 0.0, 4.10, 4.50, 1.15, 0.75),
    ]
    return export_asset("SM_RobotMaintenanceGantry_A", obj, ucx, (450, 180, 450), "Industrial", "4000~9000")


def build_reactor_cooling_unit():
    """12. SM_ReactorCoolingUnit_A (300 x 300 x 450 cm)"""
    reset_scene()
    m_steel = get_or_create_mat("M_Reactor_Steel", (0.27, 0.30, 0.33, 1.0), 0.75, 0.52)
    m_emit = get_or_create_mat("M_Reactor_Glow", (0.90, 0.42, 0.14, 1.0), 0.10, 0.35, (0.98, 0.48, 0.14, 1.0))
    bm = bmesh.new()

    H = 4.50
    # Armored octagonal concrete/steel base plinth (3.0m wide)
    add_cyl(bm, 0.0, 0.0, 0.35, 1.50, 1.42, 0.70, segs=8, mat_idx=0)
    # Central reactor core cylinder
    add_cyl(bm, 0.0, 0.0, 2.25, 1.08, 0.98, 3.30, segs=16, mat_idx=0)

    # 8 stacked radial cooling heat-exchanger fins around core
    for iz in range(8):
        fz = 0.95 + iz * 0.36
        rad = 1.24 - iz * 0.012
        add_cyl(bm, 0.0, 0.0, fz, rad, rad, 0.12, segs=16, mat_idx=0)

    # 4 heavy diagonal armored buttress piers with vertical emissive status strips
    for k in range(4):
        ang = math.radians(45.0 + k * 90.0)
        bx, by = math.cos(ang) * 1.16, math.sin(ang) * 1.16
        add_box(bm, bx, by, 2.15, 0.52, 0.44, 3.60, mat_idx=0, rot_euler=(0.0, 0.0, ang), bevel_amt=0.03)
        # Vertical glowing status bar on outer face of each buttress
        ex, ey = math.cos(ang) * 1.43, math.sin(ang) * 1.43
        add_box(bm, ex, ey, 2.25, 0.05, 0.14, 2.20, mat_idx=1, rot_euler=(0.0, 0.0, ang))

    # 4 external heavy vertical coolant pipes on cardinal sides
    for k in range(4):
        ang = math.radians(k * 90.0)
        px, py = math.cos(ang) * 1.28, math.sin(ang) * 1.28
        add_cyl(bm, px, py, 2.05, 0.14, 0.14, 3.20, segs=10, mat_idx=0)
        # Pipe manifold collars
        for cz in (1.10, 2.20, 3.30):
            add_cyl(bm, px, py, cz, 0.18, 0.18, 0.14, segs=10, mat_idx=0)

    # Top exhaust turbine shroud & vented crown (Z = 3.85..4.50)
    add_cyl(bm, 0.0, 0.0, 4.18, 1.32, 1.18, 0.64, segs=16, mat_idx=0)
    add_cyl(bm, 0.0, 0.0, 4.46, 0.92, 0.92, 0.08, segs=16, mat_idx=1)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_ReactorCoolingUnit_A", bm, [m_steel, m_emit])
    ucx = [make_ucx_prism("UCX_SM_ReactorCoolingUnit_A_00", 0.0, 0.0, H * 0.5, 1.48, H, segs=8)]
    return export_asset("SM_ReactorCoolingUnit_A", obj, ucx, (300, 300, 450), "Industrial", "5000~10000")


def build_blast_wall():
    """13. SM_BlastWall_A (400 x 50 x 240 cm)"""
    reset_scene()
    m_conc = get_or_create_mat("M_BlastWall_Concrete", (0.45, 0.46, 0.45, 1.0), 0.08, 0.85)
    m_emit = get_or_create_mat("M_Faction_Strip", (0.20, 0.62, 0.92, 1.0), 0.15, 0.35, (0.20, 0.62, 0.92, 1.0))
    bm = bmesh.new()

    W, D, H = 4.00, 0.50, 2.40
    # Heavy T-wall splayed base
    add_box(bm, 0.0, 0.0, 0.22, W, D, 0.44, mat_idx=0, bevel_amt=0.03)
    # Main armored vertical wall body
    add_box(bm, 0.0, 0.0, 1.32, W - 0.08, 0.34, 2.00, mat_idx=0, bevel_amt=0.03)
    # Ballistic beveled top cap
    add_box(bm, 0.0, 0.0, H - 0.08, W - 0.16, 0.28, 0.16, mat_idx=0, bevel_amt=0.03)
    # 5 heavy vertical structural buttress ribs
    for rx in (-1.75, -0.88, 0.0, 0.88, 1.75):
        add_box(bm, rx, 0.0, 1.12, 0.22, 0.48, 2.10, mat_idx=0, bevel_amt=0.02)
    # Horizontal faction status light strip (front & back, swaps Blue/Red MI!)
    for sy in (-1, 1):
        add_box(bm, 0.0, sy * 0.18, 1.88, 3.20, 0.04, 0.10, mat_idx=1)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_BlastWall_A", bm, [m_conc, m_emit])
    ucx = [make_ucx_box("UCX_SM_BlastWall_A_00", 0.0, 0.0, H * 0.5, W, D, H)]
    return export_asset("SM_BlastWall_A", obj, ucx, (400, 50, 240), "Covers", "800~2000")


def build_concrete_rubble():
    """14. SM_ConcreteRubble_A (100 x 80 x 35 cm, decorative NoCollision)"""
    reset_scene()
    m_conc = get_or_create_mat("M_Rubble_Concrete", (0.48, 0.47, 0.43, 1.0), 0.0, 0.92)
    m_rebar = get_or_create_mat("M_Rebar_Rust", (0.38, 0.22, 0.14, 1.0), 0.72, 0.68)
    bm = bmesh.new()

    rng = random.Random(109)
    # Low mound of broken slabs & angular chunks
    chunks = [
        ( 0.00,  0.00, 0.08, 0.62, 0.48, 0.16, (0.08, -0.10, 0.25)),
        (-0.24,  0.14, 0.14, 0.44, 0.34, 0.18, (-0.18, 0.22, -0.40)),
        ( 0.26, -0.12, 0.12, 0.42, 0.30, 0.16, (0.20, 0.15, 0.65)),
        ( 0.05,  0.04, 0.22, 0.34, 0.28, 0.14, (0.14, -0.24, 1.10)),
        (-0.34, -0.20, 0.07, 0.26, 0.22, 0.12, (-0.12, 0.16, 0.50)),
        ( 0.36,  0.22, 0.06, 0.24, 0.20, 0.11, (0.10, -0.14, -0.80)),
        (-0.10, -0.28, 0.06, 0.22, 0.18, 0.10, (0.05, 0.18, 0.15)),
        ( 0.18,  0.24, 0.09, 0.20, 0.18, 0.13, (-0.22, -0.12, 0.90)),
    ]
    for cx, cy, cz, sx, sy, sz, rot in chunks:
        add_box(bm, cx, cy, cz, sx, sy, sz, mat_idx=0, rot_euler=rot, bevel_amt=0.025)
    # Protruding bent rebar bits
    for rx, ry, rz, ryaw in [(-0.12, 0.10, 0.20, 0.4), (0.18, -0.08, 0.18, -0.9), (0.02, 0.12, 0.26, 1.2)]:
        add_cyl(bm, rx, ry, rz, 0.012, 0.012, 0.42, segs=6, mat_idx=1, rot_euler=(1.1, 0.2, ryaw))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_ConcreteRubble_A", bm, [m_conc, m_rebar])
    # Zero collision by design (decorative rubble)
    return export_asset("SM_ConcreteRubble_A", obj, [], (100, 80, 35), "Rubble", "500~1500")


def build_industrial_barrel():
    """15. SM_IndustrialBarrel_A (60 x 60 x 90 cm)"""
    reset_scene()
    m_drum = get_or_create_mat("M_Barrel_Metal", (0.34, 0.24, 0.18, 1.0), 0.65, 0.58)
    m_band = get_or_create_mat("M_Barrel_Band", (0.72, 0.54, 0.18, 1.0), 0.35, 0.55)
    bm = bmesh.new()

    R, H = 0.29, 0.90
    # Main cylinder drum body
    add_cyl(bm, 0.0, 0.0, H * 0.5, R, R, H - 0.04, segs=20, mat_idx=0)
    # Top & bottom rolled chimes + twin rolling hoops
    for hz, rh, m_idx in [(0.025, 0.035, 0), (0.31, 0.04, 1), (0.59, 0.04, 1), (0.875, 0.035, 0)]:
        add_cyl(bm, 0.0, 0.0, hz, R + 0.015, R + 0.015, rh, segs=20, mat_idx=m_idx)
    # Top lid bung caps
    add_cyl(bm,  0.12,  0.06, H - 0.01, 0.035, 0.035, 0.03, segs=8, mat_idx=1)
    add_cyl(bm, -0.14, -0.05, H - 0.01, 0.022, 0.022, 0.03, segs=8, mat_idx=1)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = make_mesh_object("SM_IndustrialBarrel_A", bm, [m_drum, m_band])
    ucx = [make_ucx_prism("UCX_SM_IndustrialBarrel_A_00", 0.0, 0.0, H * 0.5, R + 0.01, H, segs=12)]
    return export_asset("SM_IndustrialBarrel_A", obj, ucx, (60, 60, 90), "Props", "500~1200")


def main():
    builders = [
        build_concrete_barrier,
        build_container,
        build_broken_concrete_wall,
        build_sedan_wreck,
        build_cargo_crate,
        build_platform_deck,
        build_platform_support,
        build_industrial_stairs,
        build_industrial_railing,
        build_robot_charging_pad,
        build_robot_maintenance_gantry,
        build_reactor_cooling_unit,
        build_blast_wall,
        build_concrete_rubble,
        build_industrial_barrel,
    ]
    results = []
    for fn in builders:
        results.append(fn())

    # Write JSON audit report
    audit_path = os.path.join(REPORT_DIR, "asset_audit.json")
    with open(audit_path, "w", encoding="utf-8") as f:
        json.dump(results, f, indent=2, ensure_ascii=False)

    # Write AssetManifest.csv in project root (Part 11 deliverable)
    csv_path = os.path.join(PROJECT_ROOT, "AssetManifest.csv")
    with open(csv_path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow([
            "ModelID", "Source", "Status", "UnrealFolder", "RawPath", "BlendPath", "ExportFBXPath",
            "Verts", "LOD0_Tris", "Budget_Tris", "MaterialSlots", "UVChannels", "UCX_Collisions",
            "ActualSize_cm", "TargetSize_cm"
        ])
        for r in results:
            w.writerow([
                r["model_id"], "Blender 5.2 CLI", "Exported",
                f"/Game/Environment/Sector09/Meshes/{r['subfolder']}/{r['model_id']}",
                r["raw_path"], r["blend_path"], r["export_path"],
                r["verts"], r["tris"], r["budget_tris"], r["materials"], r["uv_channels"], r["ucx_count"],
                "x".join(str(v) for v in r["actual_cm"]),
                "x".join(str(v) for v in r["target_cm"]),
            ])

    print(f"\n=== ALL {len(results)} CORE MODELS GENERATED, CLEANED & EXPORTED ===")
    print(f"Audit JSON: {audit_path}")
    print(f"Manifest CSV: {csv_path}")


if __name__ == "__main__":
    main()

"""
SECTOR-09 Central Boss (SIEGE-01 : TITAN) Standby Maintenance Bay Hero Assets.
Builds 3 modular, combat-safe hero assets in Blender 5.2 LTS:
  1. SM_BossDockingPad_A   (1100 x 1100 x 12 cm) — Flush octagonal heavy mech docking turntable
  2. SM_BossRig_Tower_A    (360 x 260 x 920 cm)  — Colossal A-frame maintenance tower w/ service balconies
  3. SM_BossRig_Bridge_A   (460 x 1540 x 320 cm) — Overhead gantry crane truss + articulated servicing arms
"""
import bpy
import bmesh
import math
import os
import json
import csv
from mathutils import Vector, Matrix, Euler

PROJECT_ROOT = r"C:\Users\jinug\Desktop\SEUNGMIN_BAEK\Unreal_Project\Middle_Test"
RAW_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Raw")
BLEND_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Blender")
EXPORT_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Export")
REPORT_DIR = os.path.join(PROJECT_ROOT, "ArtSource", "Sector09", "Reports")


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 1.0


def get_mat(name):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    return bpy.data.materials.new(name=name)


def add_box(bm, cx, cy, cz, sx, sy, sz, mat_idx=0, rot_euler=(0.0, 0.0, 0.0), bevel_amt=0.0):
    m_scale = Matrix.Diagonal((sx, sy, sz, 1.0))
    m_rot = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
    m_trans = Matrix.Translation((cx, cy, cz))
    res = bmesh.ops.create_cube(bm, size=1.0, matrix=m_trans @ m_rot @ m_scale)
    faces = list({f for v in res["verts"] for f in v.link_faces})
    for f in faces:
        f.material_index = mat_idx
    if bevel_amt > 0.0:
        edges = list({e for f in faces for e in f.edges})
        bmesh.ops.bevel(bm, geom=edges, offset=bevel_amt, segments=1, affect='EDGES', clamp_overlap=True)
    return res["verts"]


def add_cyl(bm, cx, cy, cz, r1, r2, depth, segs=16, mat_idx=0, rot_euler=(0.0, 0.0, 0.0)):
    m_rot = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
    m_trans = Matrix.Translation((cx, cy, cz))
    res = bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=segs,
        radius1=r1, radius2=r2, depth=depth, matrix=m_trans @ m_rot
    )
    for f in {f for v in res["verts"] for f in v.link_faces}:
        f.material_index = mat_idx
    return res["verts"]


def box_project_uvs(obj, scale=0.45):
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


def finalize_and_export(name, bm, mats, target_dims, subfolder, budget_str):
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context='VERTS')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for m in mats:
        obj.data.materials.append(m)

    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    box_project_uvs(obj, scale=0.45)
    for poly in obj.data.polygons:
        poly.use_smooth = False

    obj.data.calc_loop_triangles()
    tris = len(obj.data.loop_triangles)
    verts = len(obj.data.vertices)
    xs = [v.co.x for v in obj.data.vertices]
    ys = [v.co.y for v in obj.data.vertices]
    zs = [v.co.z for v in obj.data.vertices]
    actual = [round((max(xs)-min(xs))*100, 1), round((max(ys)-min(ys))*100, 1), round((max(zs)-min(zs))*100, 1)]

    blend_path = os.path.join(BLEND_DIR, f"{name}.blend")
    raw_fbx = os.path.join(RAW_DIR, f"{name}_Raw.fbx")
    export_fbx = os.path.join(EXPORT_DIR, f"{name}.fbx")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    for p in (raw_fbx, export_fbx):
        bpy.ops.export_scene.fbx(
            filepath=p, use_selection=True, global_scale=1.0,
            apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL',
            axis_forward='-Y', axis_up='Z', mesh_smooth_type='FACE', use_mesh_modifiers=True
        )
    print(f"[BOSS_RIG] {name}: tris={tris} verts={verts} size={actual}cm (target {list(target_dims)}cm)")
    return {
        "model_id": name, "subfolder": subfolder, "budget_tris": budget_str,
        "verts": verts, "tris": tris, "materials": len(mats), "uv_channels": 1, "ucx_count": 0,
        "actual_cm": actual, "target_cm": list(target_dims), "min_z_cm": round(min(zs)*100, 2),
        "raw_path": f"ArtSource/Sector09/Raw/{name}_Raw.fbx",
        "blend_path": f"ArtSource/Sector09/Blender/{name}.blend",
        "export_path": f"ArtSource/Sector09/Export/{name}.fbx",
    }


def build_boss_docking_pad():
    """1. SM_BossDockingPad_A (1100 x 1100 x 12 cm): Flush octagonal Titan re-commissioning turntable."""
    reset_scene()
    m0 = get_mat("M_BossPad_Steel")
    m1 = get_mat("M_BossPad_Emit")
    bm = bmesh.new()

    # Main flush beveled octagonal steel docking ring (radius 5.5m, height 0.08m)
    add_cyl(bm, 0.0, 0.0, 0.035, 5.50, 5.32, 0.07, segs=8, mat_idx=0)
    # Inner recessed heavy mech turntable core (radius 3.4m, height 0.10m)
    add_cyl(bm, 0.0, 0.0, 0.045, 3.40, 3.30, 0.09, segs=16, mat_idx=0)
    # Glowing circular reactor power conduit ring around TITAN's feet (radius 2.45m)
    for k in range(8):
        ang = math.radians(k * 45.0 + 22.5)
        ex, ey = math.cos(ang) * 2.55, math.sin(ang) * 2.55
        add_box(bm, ex, ey, 0.085, 1.35, 0.18, 0.03, mat_idx=1, rot_euler=(0.0, 0.0, ang + math.pi * 0.5))
    # 8 Heavy radial floor docking rail tracks + outer clamp blocks
    for k in range(8):
        ang = math.radians(k * 45.0)
        rx, ry = math.cos(ang) * 4.25, math.sin(ang) * 4.25
        add_box(bm, rx, ry, 0.06, 2.05, 0.42, 0.08, mat_idx=0, rot_euler=(0.0, 0.0, ang))
        # Outer glowing docking alignment beacon strips at R=5.05m
        bx, by = math.cos(ang) * 5.05, math.sin(ang) * 5.05
        add_box(bm, bx, by, 0.10, 0.34, 0.62, 0.05, mat_idx=1, rot_euler=(0.0, 0.0, ang))
    # 4 Diagonal armored foot-lock chock brackets at R=3.55m (low 12cm profile)
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        cx, cy = math.cos(ang) * 3.55, math.sin(ang) * 3.55
        add_box(bm, cx, cy, 0.08, 0.85, 0.95, 0.12, mat_idx=0, rot_euler=(0.0, 0.0, ang), bevel_amt=0.02)
    return finalize_and_export("SM_BossDockingPad_A", bm, [m0, m1], (1100, 1100, 12), "Industrial", "1500~4000")


def build_boss_rig_tower():
    """2. SM_BossRig_Tower_A (360 x 260 x 920 cm): Colossal A-frame Titan maintenance gantry tower."""
    reset_scene()
    m0 = get_mat("M_BossRig_Steel")
    m1 = get_mat("M_BossRig_Emit")
    bm = bmesh.new()

    H = 9.20
    # Heavy reinforced armored concrete/steel anchor plinth (3.6m x 2.6m x 0.9m)
    add_box(bm, 0.0, 0.0, 0.45, 3.60, 2.50, 0.90, mat_idx=0, bevel_amt=0.06)
    # Twin heavy angled A-frame legs (front/rear along X, tapering slightly inward toward top)
    for sx in (-1, 1):
        add_box(bm, sx * 1.12, 0.0, 4.75, 0.62, 1.30, 8.50, mat_idx=0,
                rot_euler=(0.0, sx * 0.055, 0.0), bevel_amt=0.04)
        # Outer diagonal hydraulic buttress struts
        add_box(bm, sx * 1.48, 0.0, 2.25, 0.34, 0.65, 3.60, mat_idx=0,
                rot_euler=(0.0, sx * 0.22, 0.0), bevel_amt=0.02)
    # Central vertical elevator / cable conduit shaft
    add_box(bm, 0.0, 0.0, 4.65, 0.86, 0.92, 8.20, mat_idx=0, bevel_amt=0.03)
    # Horizontal heavy structural cross-girders every 2.0m
    for gz in (2.20, 4.20, 6.20, 8.20):
        w = 2.85 - (gz / H) * 0.45
        add_box(bm, 0.0, 0.0, gz, w, 1.45, 0.36, mat_idx=0, bevel_amt=0.02)
    # 2 Cantilevered Maintenance Catwalk Service Balconies on +Y (inner boss-facing) side at Z=4.2m & Z=6.8m!
    for bz in (4.20, 6.80):
        add_box(bm, 0.0, 1.15, bz, 2.70, 0.95, 0.16, mat_idx=0, bevel_amt=0.02)
        # Balcony safety railing
        add_box(bm, 0.0, 1.58, bz + 0.88, 2.70, 0.06, 0.07, mat_idx=1)
        add_box(bm, 0.0, 1.58, bz + 0.46, 2.70, 0.05, 0.05, mat_idx=0)
        for rx in (-1.28, 0.0, 1.28):
            add_box(bm, rx, 1.58, bz + 0.46, 0.06, 0.06, 0.90, mat_idx=0)
    # Glowing vertical amber/orange maintenance bay status strips on front/back & top crown
    for sx in (-1, 1):
        add_box(bm, sx * 0.92, 0.72, 5.20, 0.10, 0.08, 4.80, mat_idx=1)
        add_box(bm, sx * 0.92, -0.72, 5.20, 0.10, 0.08, 4.80, mat_idx=1)
    # Heavy top crane saddle cap (Z=8.75..9.20)
    add_box(bm, 0.0, 0.0, 8.95, 2.70, 1.90, 0.50, mat_idx=0, bevel_amt=0.04)
    add_cyl(bm, 0.0, 0.0, 9.25, 0.24, 0.18, 0.24, segs=12, mat_idx=1)
    return finalize_and_export("SM_BossRig_Tower_A", bm, [m0, m1], (360, 260, 920), "Industrial", "2500~6000")


def build_boss_rig_bridge():
    """3. SM_BossRig_Bridge_A (460 x 1540 x 320 cm): Overhead 15.4m gantry crane spanning OVER TITAN + articulated maintenance arms!"""
    reset_scene()
    m0 = get_mat("M_BossBridge_Steel")
    m1 = get_mat("M_BossBridge_Emit")
    bm = bmesh.new()

    # Local origin Z=0 is at bridge underside (will be placed at Z=860 cm -> well above TITAN head Z=622 cm!)
    # Twin colossal horizontal box-girder rails spanning Y = -7.7m to +7.7m (15.4m span!)
    span = 15.40
    for sx in (-1.25, 1.25):
        add_box(bm, sx, 0.0, 1.05, 0.62, span, 1.45, mat_idx=0, bevel_amt=0.04)
        # Upper & lower flange caps
        add_box(bm, sx, 0.0, 1.82, 0.84, span + 0.10, 0.18, mat_idx=0)
        add_box(bm, sx, 0.0, 0.28, 0.84, span + 0.10, 0.18, mat_idx=0)
        # Side emissive bay warning strips along the full bridge span
        for sy in (-4.4, 0.0, 4.4):
            add_box(bm, sx + (0.33 if sx > 0 else -0.33), sy, 1.05, 0.05, 2.80, 0.18, mat_idx=1)

    # Cross-truss struts tying front & rear girders together every 2.2m
    for iy in range(-6, 7):
        cy = iy * 1.20
        add_box(bm, 0.0, cy, 1.65, 2.40, 0.22, 0.22, mat_idx=0)
        add_box(bm, 0.0, cy, 0.42, 2.40, 0.22, 0.22, mat_idx=0)

    # Central heavy overhead Mech Servicing Trolley & Hoist Housing right above TITAN (X=0, Y=0)
    add_box(bm, 0.0, 0.0, 1.20, 3.30, 3.80, 1.65, mat_idx=0, bevel_amt=0.06)
    add_box(bm, 0.0, 0.0, 0.25, 2.50, 2.80, 0.35, mat_idx=1)

    # 4 Articulated Hydraulic Mech Servicing / Re-Commissioning Arms hanging DOWN from Z=0.2m to Z=-1.65m
    # (In world space: Z = 860 - 165 = 695 cm -> hovering dramatically ~70cm above TITAN's shoulders!)
    arm_configs = [
        (-1.35, -2.35,  0.35,  0.22),
        (-1.35,  2.35, -0.35,  0.22),
        ( 1.35, -2.35,  0.35, -0.22),
        ( 1.35,  2.35, -0.35, -0.22),
    ]
    for ax, ay, tilt_x, tilt_y in arm_configs:
        # Upper shoulder turret mount
        add_cyl(bm, ax, ay, 0.05, 0.34, 0.34, 0.42, segs=12, mat_idx=0)
        # Upper hydraulic boom angled slightly inward toward TITAN's silhouette
        add_box(bm, ax * 0.90, ay * 0.88, -0.68, 0.26, 0.26, 1.28, mat_idx=0,
                rot_euler=(tilt_x, tilt_y, 0.0), bevel_amt=0.02)
        # Elbow actuator cylinder
        add_cyl(bm, ax * 0.78, ay * 0.74, -1.25, 0.20, 0.20, 0.36, segs=10, mat_idx=0,
                rot_euler=(0.0, math.pi * 0.5, 0.0))
        # Lower servicing clamp head + amber work lamp pod
        add_box(bm, ax * 0.72, ay * 0.66, -1.62, 0.38, 0.46, 0.34, mat_idx=0, bevel_amt=0.03)
        add_box(bm, ax * 0.72, ay * 0.62, -1.78, 0.26, 0.28, 0.08, mat_idx=1)

    # Twin heavy draped maintenance umbilical hoses hanging straight down behind TITAN (-X = -1.6m)
    for sy in (-0.95, 0.95):
        add_cyl(bm, -1.65, sy, -1.10, 0.11, 0.11, 2.40, segs=10, mat_idx=0, rot_euler=(0.0, 0.12, 0.0))
        add_cyl(bm, -1.78, sy, -2.30, 0.15, 0.15, 0.24, segs=10, mat_idx=1)

    return finalize_and_export("SM_BossRig_Bridge_A", bm, [m0, m1], (460, 1540, 380), "Industrial", "3000~7000")


def main():
    boss_assets = [
        build_boss_docking_pad(),
        build_boss_rig_tower(),
        build_boss_rig_bridge(),
    ]
    out_json = os.path.join(REPORT_DIR, "asset_audit_boss_rig.json")
    with open(out_json, "w", encoding="utf-8") as f:
        json.dump(boss_assets, f, indent=2, ensure_ascii=False)

    # Append to AssetManifest.csv (deduplicating by ModelID)
    all_json = os.path.join(REPORT_DIR, "asset_audit_all.json")
    all_items = []
    if os.path.exists(all_json):
        with open(all_json, "r", encoding="utf-8") as f:
            all_items = [x for x in json.load(f) if x["model_id"] not in {y["model_id"] for y in boss_assets}]
    all_items.extend(boss_assets)
    with open(all_json, "w", encoding="utf-8") as f:
        json.dump(all_items, f, indent=2, ensure_ascii=False)

    csv_path = os.path.join(PROJECT_ROOT, "AssetManifest.csv")
    with open(csv_path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow([
            "ModelID", "Source", "Status", "UnrealFolder", "RawPath", "BlendPath", "ExportFBXPath",
            "Verts", "LOD0_Tris", "Budget_Tris", "MaterialSlots", "UVChannels", "UCX_Collisions",
            "ActualSize_cm", "TargetSize_cm"
        ])
        for r in all_items:
            w.writerow([
                r["model_id"], "Blender 5.2 CLI", "Exported",
                f"/Game/Environment/Sector09/Meshes/{r['subfolder']}/{r['model_id']}",
                r["raw_path"], r["blend_path"], r["export_path"],
                r["verts"], r["tris"], r["budget_tris"], r["materials"], r["uv_channels"], r["ucx_count"],
                "x".join(str(v) for v in r["actual_cm"]),
                "x".join(str(v) for v in r["target_cm"]),
            ])
    print(f"\n=== BOSS RIG ASSETS BUILT ({len(boss_assets)} new, TOTAL {len(all_items)} models!) ===")


if __name__ == "__main__":
    main()

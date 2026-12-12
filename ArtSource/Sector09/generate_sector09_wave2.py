"""
SECTOR-09 Wave 2 Blender 5.2 LTS Asset Production Pipeline.
Creates 12 additional specification models (A03, A04, A07, B06, B09, D03, D06, E04, F02, F09, F12, ConcretePad)
with exact cm dimensions, clean UVs, Phase 4 cleanup, FBX export, and updates AssetManifest.csv.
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


def get_mat(name, col=(0.35, 0.37, 0.39, 1.0), met=0.2, rough=0.72):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name=name)
    if m.node_tree:
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            bsdf.inputs["Base Color"].default_value = col
            bsdf.inputs["Metallic"].default_value = met
            bsdf.inputs["Roughness"].default_value = rough
    return m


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
    for f in {f for v in res["verts"] for f in v.link_faces}:
        f.material_index = mat_idx
    return res["verts"]


def box_project_uvs(obj, scale=0.5):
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
    box_project_uvs(obj, scale=0.5)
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

    print(f"[WAVE2] {name}: tris={tris} verts={verts} size={actual}cm (target {list(target_dims)}cm)")
    return {
        "model_id": name, "subfolder": subfolder, "budget_tris": budget_str,
        "verts": verts, "tris": tris, "materials": len(mats), "uv_channels": 1, "ucx_count": 0,
        "actual_cm": actual, "target_cm": list(target_dims), "min_z_cm": round(min(zs)*100, 2),
        "raw_path": f"ArtSource/Sector09/Raw/{name}_Raw.fbx",
        "blend_path": f"ArtSource/Sector09/Blender/{name}.blend",
        "export_path": f"ArtSource/Sector09/Export/{name}.fbx",
    }


def build_industrial_charger():
    """A03: SM_IndustrialCharger_A (100 x 80 x 220 cm)"""
    reset_scene()
    m0 = get_mat("M_Charger_Body")
    m1 = get_mat("M_Charger_Emit")
    bm = bmesh.new()
    # Heavy bolted base plinth
    add_box(bm, 0.0, 0.0, 0.14, 1.00, 0.80, 0.28, 0, bevel_amt=0.02)
    # Main armored vertical tower chassis
    add_box(bm, 0.0, 0.0, 1.12, 0.88, 0.68, 1.72, 0, bevel_amt=0.03)
    # Side cooling louver ribs
    for iz in range(5):
        add_box(bm, 0.0, 0.0, 0.55 + iz * 0.16, 0.94, 0.42, 0.05, 0)
    # Top sloped cap hood + beacon
    add_box(bm, 0.0, 0.0, 2.04, 0.92, 0.72, 0.18, 0, bevel_amt=0.03)
    add_cyl(bm, 0.0, 0.0, 2.16, 0.12, 0.10, 0.10, 12, 1)
    # Front recessed status screen + vertical charge indicator bars (+X face)
    add_box(bm, 0.45, 0.0, 1.50, 0.04, 0.44, 0.30, 1)
    for sy in (-0.28, 0.28):
        add_box(bm, 0.45, sy, 0.95, 0.04, 0.06, 0.55, 1)
    # Cable output socket collar at lower front
    add_cyl(bm, 0.46, 0.0, 0.42, 0.11, 0.11, 0.14, 12, 0, (0.0, math.pi * 0.5, 0.0))
    return finalize_and_export("SM_IndustrialCharger_A", bm, [m0, m1], (100, 80, 220), "Industrial", "1000~2500")


def build_power_cable():
    """A04: SM_PowerCable_A (320 x 45 x 12 cm, floor cable bundle with protector bridges)"""
    reset_scene()
    m0 = get_mat("M_Cable_Sheath")
    m1 = get_mat("M_Cable_Ramp")
    bm = bmesh.new()
    # 3 heavy parallel rubber-armored cables running along X (3.20m)
    for cy, rad in [(-0.11, 0.042), (0.0, 0.048), (0.11, 0.042)]:
        add_cyl(bm, 0.0, cy, rad, rad, rad, 3.20, 10, 0, (0.0, math.pi * 0.5, 0.0))
    # 3 heavy floor cable-protector clamp bridges with yellow hazard trim
    for bx in (-1.05, 0.0, 1.05):
        add_box(bm, bx, 0.0, 0.055, 0.36, 0.45, 0.11, 1, bevel_amt=0.025)
    # End coupling collars
    for ex in (-1.56, 1.56):
        add_box(bm, ex, 0.0, 0.06, 0.14, 0.36, 0.12, 0, bevel_amt=0.015)
    return finalize_and_export("SM_PowerCable_A", bm, [m0, m1], (320, 45, 12), "Props", "300~1000")


def build_warning_sign():
    """A07/F10: SM_WarningSign_A (80 x 15 x 180 cm)"""
    reset_scene()
    m0 = get_mat("M_Sign_Steel")
    m1 = get_mat("M_Sign_Hazard")
    bm = bmesh.new()
    # Concrete/steel anchor base
    add_box(bm, 0.0, 0.0, 0.08, 0.68, 0.28, 0.16, 0, bevel_amt=0.02)
    # Twin vertical steel angle posts
    for sx in (-0.28, 0.28):
        add_box(bm, sx, 0.0, 0.92, 0.05, 0.05, 1.72, 0)
    # Main sign backing plate & hazard border
    add_box(bm, 0.0, 0.0, 1.42, 0.80, 0.06, 0.56, 0, bevel_amt=0.01)
    add_box(bm, 0.0, 0.035, 1.42, 0.72, 0.02, 0.48, 1)
    add_box(bm, 0.0, -0.035, 1.42, 0.72, 0.02, 0.48, 1)
    return finalize_and_export("SM_WarningSign_A", bm, [m0, m1], (80, 15, 180), "Props", "300~800")


def build_forklift_wreck():
    """B09: SM_Forklift_Wreck_A (300 x 120 x 220 cm)"""
    reset_scene()
    m0 = get_mat("M_Forklift_Body")
    m1 = get_mat("M_Forklift_Dark")
    bm = bmesh.new()
    # Main chassis & heavy rear counterweight (-X rear, +X forks!)
    add_box(bm, -0.35, 0.0, 0.55, 1.65, 1.14, 0.62, 0, bevel_amt=0.05)
    add_box(bm, -0.96, 0.0, 0.68, 0.52, 1.18, 0.78, 0, bevel_amt=0.06)
    # Operator seat & steering column
    add_box(bm, -0.45, 0.0, 1.05, 0.44, 0.48, 0.14, 1)
    add_box(bm, -0.62, 0.0, 1.28, 0.12, 0.46, 0.44, 1)
    add_cyl(bm, 0.12, 0.0, 1.08, 0.04, 0.04, 0.62, 8, 1, (0.0, -0.32, 0.0))
    # Overhead ROPS roll-cage (4 steel pillars + slotted roof grate)
    for sx, x_pos in [(-1, -0.82), (1, 0.28)]:
        for sy in (-1, 1):
            add_box(bm, x_pos, sy * 0.50, 1.52, 0.07, 0.07, 1.24, 1,
                    rot_euler=(0.0, 0.12 if sx == -1 else -0.15, 0.0))
    add_box(bm, -0.26, 0.0, 2.14, 1.15, 1.08, 0.08, 1, bevel_amt=0.01)
    # Twin tall vertical hydraulic mast rails (+X front)
    for sy in (-0.34, 0.34):
        add_box(bm, 0.54, sy, 1.18, 0.14, 0.12, 2.04, 1)
        # Long steel forks extending forward
        add_box(bm, 1.08, sy, 0.12, 1.08, 0.12, 0.06, 1)
        add_box(bm, 0.58, sy, 0.42, 0.08, 0.12, 0.62, 1)
    # Mast cross-bars
    for mz in (0.65, 1.35, 2.08):
        add_box(bm, 0.54, 0.0, mz, 0.10, 0.76, 0.10, 1)
    # 4 heavy industrial tires
    for wx, rad in [(-0.88, 0.26), (0.28, 0.32)]:
        for sy in (-1, 1):
            add_cyl(bm, wx, sy * 0.54, rad, rad, rad, 0.20, 14, 1, (math.pi * 0.5, 0.0, 0.0))
    return finalize_and_export("SM_Forklift_Wreck_A", bm, [m0, m1], (300, 120, 220), "Vehicles", "1500~3500")


def build_container_damaged():
    """B06: SM_Container_Damaged_A (606 x 244 x 259 cm, warped blast-damaged container with bent open doors)"""
    reset_scene()
    m0 = get_mat("M_Container_Body")
    m1 = get_mat("M_Container_Frame")
    bm = bmesh.new()
    L, W, H = 6.06, 2.44, 2.59
    # Slightly collapsed/dented main shell (rear 4.6m intact, front 1.4m blast-opened)
    add_box(bm, -0.35, 0.0, H * 0.48, L - 0.85, W - 0.14, H - 0.20, 0)
    # Perimeter frame beams (front top beam bent down by blast!)
    beam = 0.16
    for sy in (-1, 1):
        add_box(bm, 0.0, sy * (W * 0.5 - beam * 0.5), beam * 0.5, L, beam, beam, 1)
        add_box(bm, -0.5, sy * (W * 0.5 - beam * 0.5), H - beam * 0.5, L - 1.0, beam, beam, 1)
        add_box(bm, 2.35, sy * (W * 0.5 - beam * 0.5), H - 0.24, 1.35, beam, beam, 1, rot_euler=(0.0, 0.18, 0.0))
    for sx in (-1, 1):
        for sy in (-1, 1):
            add_box(bm, sx * (L * 0.5 - beam * 0.5), sy * (W * 0.5 - beam * 0.5), H * 0.5, beam, beam, H, 1)
    # Corrugated side panels (14 ribs, slight dent inward on mid-right)
    for i in range(14):
        rx = -2.65 + 4.95 * (i / 13.0)
        dent = 0.16 if 7 <= i <= 10 else 0.0
        for sy in (-1, 1):
            y_off = sy * (W * 0.5 - 0.04 - (dent if sy > 0 else 0.0))
            add_box(bm, rx, y_off, H * 0.49, 0.14, 0.08, H - 0.34, 0,
                    rot_euler=(dent * 0.5 if sy > 0 else 0.0, 0.0, 0.0))
    # Blown-open skewed front doors (+X end)
    add_box(bm, 3.10, -1.15, H * 0.48, 0.08, 1.12, H - 0.28, 0, rot_euler=(0.0, 0.05, 0.65))
    add_box(bm, 3.22,  0.96, H * 0.46, 0.08, 1.12, H - 0.34, 0, rot_euler=(0.08, -0.06, -0.95))
    return finalize_and_export("SM_Container_Damaged_A", bm, [m0, m1], (606, 244, 259), "Containers", "2000~4500")


def build_transformer():
    """D03: SM_Transformer_A (250 x 180 x 230 cm)"""
    reset_scene()
    m0 = get_mat("M_Trans_Steel")
    m1 = get_mat("M_Trans_Accent")
    bm = bmesh.new()
    # Concrete/steel skid plinth
    add_box(bm, 0.0, 0.0, 0.14, 2.50, 1.80, 0.28, 0, bevel_amt=0.02)
    # Main heavy transformer oil tank
    add_box(bm, 0.0, 0.0, 1.02, 1.85, 1.24, 1.48, 0, bevel_amt=0.04)
    # Side cooling radiator fin banks (+Y and -Y)
    for sy in (-0.76, 0.76):
        for fx in (-0.72, -0.48, -0.24, 0.0, 0.24, 0.48, 0.72):
            add_box(bm, fx, sy, 1.02, 0.06, 0.26, 1.26, 0)
        add_cyl(bm, 0.0, sy, 1.54, 0.06, 0.06, 1.65, 10, 0, (0.0, math.pi * 0.5, 0.0))
        add_cyl(bm, 0.0, sy, 0.48, 0.06, 0.06, 1.65, 10, 0, (0.0, math.pi * 0.5, 0.0))
    # Top cylindrical conservator oil expansion tank
    add_cyl(bm, -0.35, 0.0, 2.02, 0.24, 0.24, 1.35, 14, 0, (0.0, math.pi * 0.5, 0.0))
    # 3 Tall ribbed HV ceramic insulator bushings on top
    for bx in (-0.52, 0.0, 0.52):
        add_cyl(bm, bx, 0.34, 2.02, 0.09, 0.06, 0.56, 10, 1)
        for rz in (1.88, 2.00, 2.12, 2.22):
            add_cyl(bm, bx, 0.34, rz, 0.13, 0.13, 0.035, 10, 1)
    # Side control cabinet & amber status bar
    add_box(bm, 1.04, 0.0, 0.96, 0.34, 0.72, 0.96, 0, bevel_amt=0.02)
    add_box(bm, 1.22, 0.0, 1.26, 0.03, 0.44, 0.14, 1)
    return finalize_and_export("SM_Transformer_A", bm, [m0, m1], (250, 180, 230), "Industrial", "2000~4500")


def build_heat_vent():
    """D06: SM_HeatVent_A (180 x 180 x 220 cm)"""
    reset_scene()
    m0 = get_mat("M_Vent_Steel")
    m1 = get_mat("M_Vent_Core")
    bm = bmesh.new()
    # Heavy bolted octagonal/square armored base
    add_box(bm, 0.0, 0.0, 0.22, 1.80, 1.80, 0.44, 0, bevel_amt=0.04)
    # Central vertical exhaust shaft
    add_box(bm, 0.0, 0.0, 1.15, 1.44, 1.44, 1.44, 0, bevel_amt=0.04)
    # Armored sloped top exhaust cowling hood
    add_box(bm, 0.08, 0.0, 1.98, 1.62, 1.56, 0.42, 0, rot_euler=(0.0, -0.14, 0.0), bevel_amt=0.04)
    # Louvered front & back thermal exhaust slats with warm emissive glow recessed inside
    add_box(bm, 0.0, 0.0, 1.20, 1.48, 1.10, 0.95, 1)
    for iz in range(5):
        lz = 0.80 + iz * 0.20
        for sx in (-0.74, 0.74):
            add_box(bm, sx, 0.0, lz, 0.10, 1.22, 0.07, 0, rot_euler=(0.0, 0.35 if sx > 0 else -0.35, 0.0))
    return finalize_and_export("SM_HeatVent_A", bm, [m0, m1], (180, 180, 220), "Industrial", "1000~2500")


def build_military_truck_wreck():
    """F02: SM_MilitaryTruck_Wreck_A (600 x 240 x 280 cm, 6x6 armored cargo transport)"""
    reset_scene()
    m0 = get_mat("M_Truck_Armor")
    m1 = get_mat("M_Truck_Chassis")
    bm = bmesh.new()
    # Heavy steel frame rails (6.0m)
    add_box(bm, 0.0, 0.0, 0.74, 5.88, 1.68, 0.34, 1)
    # Armored forward engine hood & bullbar (+X front)
    add_box(bm, 2.22, 0.0, 1.34, 1.42, 2.18, 0.86, 0, bevel_amt=0.06)
    add_box(bm, 2.94, 0.0, 0.92, 0.24, 2.34, 0.42, 1, bevel_amt=0.03)
    # Armored cab cabin (Z=0.95..2.58)
    add_box(bm, 1.02, 0.0, 1.68, 1.28, 2.24, 1.56, 0, bevel_amt=0.05)
    add_box(bm, 1.02, 0.0, 2.52, 1.18, 2.14, 0.14, 0, bevel_amt=0.03)
    # Recessed dark armored windshield visor
    add_box(bm, 1.66, 0.0, 2.02, 0.06, 1.88, 0.44, 1)
    # Rear heavy cargo flatbed & armored side walls (-X rear)
    add_box(bm, -1.32, 0.0, 1.08, 3.30, 2.34, 0.24, 1)
    for sy in (-1, 1):
        add_box(bm, -1.32, sy * 1.12, 1.58, 3.26, 0.12, 0.86, 0, bevel_amt=0.02)
    add_box(bm, -2.92, 0.0, 1.56, 0.12, 2.30, 0.84, 0, bevel_amt=0.02)
    # 3 Curved steel cargo canopy ribs (stripped/war-torn open back!)
    for rx in (-2.60, -1.32, -0.05):
        for sy in (-1, 1):
            add_box(bm, rx, sy * 1.10, 2.32, 0.07, 0.07, 0.88, 1)
        add_box(bm, rx, 0.0, 2.74, 0.07, 2.24, 0.08, 1)
    # 6 Massive military off-road wheels (1 front axle + 2 rear tandem axles)
    for wx in (2.05, -0.82, -2.18):
        for sy in (-1, 1):
            add_cyl(bm, wx, sy * 1.04, 0.54, 0.54, 0.54, 0.38, 16, 1, (math.pi * 0.5, 0.0, 0.0))
            add_cyl(bm, wx, sy * 1.08, 0.54, 0.28, 0.28, 0.34, 12, 0, (math.pi * 0.5, 0.0, 0.0))
    return finalize_and_export("SM_MilitaryTruck_Wreck_A", bm, [m0, m1], (600, 240, 280), "Vehicles", "3500~8000")


def build_security_fence():
    """F09: SM_SecurityFence_A (300 x 15 x 200 cm)"""
    reset_scene()
    m0 = get_mat("M_Fence_Steel")
    m1 = get_mat("M_Fence_Concrete")
    bm = bmesh.new()
    # Low concrete jersey anchor curb
    add_box(bm, 0.0, 0.0, 0.12, 3.00, 0.22, 0.24, 1, bevel_amt=0.02)
    # 3 Steel vertical H-posts + angled top security outriggers
    for px in (-1.45, 0.0, 1.45):
        add_box(bm, px, 0.0, 1.05, 0.08, 0.08, 1.80, 0)
        add_box(bm, px, 0.12, 1.98, 0.06, 0.32, 0.06, 0, rot_euler=(0.65, 0.0, 0.0))
    # Horizontal top/mid/bottom rails
    for rz in (0.30, 1.08, 1.84):
        add_box(bm, 0.0, 0.0, rz, 3.00, 0.05, 0.06, 0)
    # Vertical steel security pickets (13 bars, open shoot-through gaps visually)
    for i in range(13):
        bx = -1.32 + 2.64 * (i / 12.0)
        add_box(bm, bx, 0.0, 1.07, 0.028, 0.028, 1.54, 0)
    # Top razor-wire strand bars
    for wy, wz in [(0.08, 1.94), (0.18, 2.02)]:
        add_box(bm, 0.0, wy, wz, 3.00, 0.025, 0.025, 0)
    return finalize_and_export("SM_SecurityFence_A", bm, [m0, m1], (300, 15, 200), "Covers", "500~1500")


def build_cable_drum():
    """F12: SM_CableDrum_A (120 x 100 x 120 cm)"""
    reset_scene()
    m0 = get_mat("M_Drum_Flange")
    m1 = get_mat("M_Drum_Cable")
    bm = bmesh.new()
    # Twin heavy circular side flanges standing upright (axis along Y)
    for sy in (-0.42, 0.42):
        add_cyl(bm, 0.0, sy, 0.60, 0.60, 0.60, 0.09, 20, 0, (math.pi * 0.5, 0.0, 0.0))
        add_cyl(bm, 0.0, sy, 0.60, 0.22, 0.22, 0.13, 12, 1, (math.pi * 0.5, 0.0, 0.0))
    # Wound ribbed cable coils around center drum
    for iy in range(7):
        cy = -0.30 + iy * 0.10
        add_cyl(bm, 0.0, cy, 0.60, 0.46, 0.46, 0.085, 20, 1, (math.pi * 0.5, 0.0, 0.0))
    return finalize_and_export("SM_CableDrum_A", bm, [m0, m1], (120, 100, 120), "Props", "600~1500")


def build_faction_panel():
    """E04: SM_FactionPanel_A (150 x 24 x 220 cm, sleek Team Blue / Red display pylon)"""
    reset_scene()
    m0 = get_mat("M_Pylon_Steel")
    m1 = get_mat("M_Pylon_Emit")
    bm = bmesh.new()
    # Armored heavy pedestal base
    add_box(bm, 0.0, 0.0, 0.18, 1.50, 0.52, 0.36, 0, bevel_amt=0.04)
    # Twin angled side armor columns
    for sx in (-0.64, 0.64):
        add_box(bm, sx, 0.0, 1.24, 0.20, 0.24, 1.92, 0, bevel_amt=0.02)
    # Top & bottom cross headers
    add_box(bm, 0.0, 0.0, 2.14, 1.48, 0.24, 0.16, 0, bevel_amt=0.02)
    add_box(bm, 0.0, 0.0, 0.42, 1.26, 0.22, 0.14, 0)
    # Central dark backing + glowing segmented faction display bars (front & back!)
    add_box(bm, 0.0, 0.0, 1.28, 1.08, 0.10, 1.58, 0)
    for iz in (0.72, 1.08, 1.44, 1.80):
        add_box(bm, 0.0, 0.06, iz, 0.86, 0.03, 0.16, 1)
        add_box(bm, 0.0, -0.06, iz, 0.86, 0.03, 0.16, 1)
    return finalize_and_export("SM_FactionPanel_A", bm, [m0, m1], (150, 24, 220), "Industrial", "500~1200")


def build_concrete_pad():
    """Industrial concrete foundation slab (600 x 600 x 14 cm) to ground Zones A/B/C/F cleanly."""
    reset_scene()
    m0 = get_mat("M_Pad_Concrete")
    m1 = get_mat("M_Pad_Trim")
    bm = bmesh.new()
    # Main beveled slab (Z = 0..0.10, flush slight curb above ground)
    add_box(bm, 0.0, 0.0, 0.05, 6.00, 6.00, 0.10, 0, bevel_amt=0.04)
    # 2x2 raised expansion-joint concrete panels
    for sx in (-1.45, 1.45):
        for sy in (-1.45, 1.45):
            add_box(bm, sx, sy, 0.11, 2.78, 2.78, 0.03, 0, bevel_amt=0.01)
    # Perimeter subtle steel curb strips
    for s in (-2.94, 2.94):
        add_box(bm, 0.0, s, 0.095, 5.88, 0.10, 0.04, 1)
        add_box(bm, s, 0.0, 0.095, 0.10, 5.88, 0.04, 1)
    return finalize_and_export("SM_ConcretePad_A", bm, [m0, m1], (600, 600, 14), "Architecture", "300~800")


def main():
    builders = [
        build_industrial_charger,
        build_power_cable,
        build_warning_sign,
        build_forklift_wreck,
        build_container_damaged,
        build_transformer,
        build_heat_vent,
        build_military_truck_wreck,
        build_security_fence,
        build_cable_drum,
        build_faction_panel,
        build_concrete_pad,
    ]
    wave2 = [fn() for fn in builders]

    # Merge with Wave 1 audit JSON & AssetManifest.csv
    w2_json = os.path.join(REPORT_DIR, "asset_audit_wave2.json")
    with open(w2_json, "w", encoding="utf-8") as f:
        json.dump(wave2, f, indent=2, ensure_ascii=False)

    w1_json = os.path.join(REPORT_DIR, "asset_audit.json")
    all_items = []
    if os.path.exists(w1_json):
        with open(w1_json, "r", encoding="utf-8") as f:
            all_items = [x for x in json.load(f) if x["model_id"] not in {y["model_id"] for y in wave2}]
    all_items.extend(wave2)
    with open(os.path.join(REPORT_DIR, "asset_audit_all.json"), "w", encoding="utf-8") as f:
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
    print(f"\n=== WAVE 2 COMPLETE: {len(wave2)} new models (TOTAL {len(all_items)} custom SECTOR-09 models!) ===")


if __name__ == "__main__":
    main()

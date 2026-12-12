"""
SECTOR-09 Master Layout Specification & Protected-Zone Validator.
Used for Phase 2 (Graybox) and Phase 6 (Final Mesh Placement).
All coordinates are in Unreal cm (1uu = 1cm), ground Z = 0.0,
with exact 180-degree rotational symmetry around MapCenter (0, 0, 0).
"""
import math
import json

# Reference dimensions (W=X, D=Y, H=Z in cm) matching the 15 core models
MODEL_DIMS = {
    "SM_ConcreteBarrier_A":        (250.0, 65.0, 110.0),
    "SM_Container_Closed_A":       (606.0, 244.0, 259.0),
    "SM_ConcreteWall_Broken_A":    (400.0, 30.0, 400.0),
    "SM_Vehicle_Sedan_Wreck_A":    (450.0, 180.0, 150.0),
    "SM_CargoCrate_A":             (120.0, 100.0, 100.0),
    "SM_Platform_Deck_A":          (600.0, 400.0, 25.0),
    "SM_Platform_Support_A":       (600.0, 400.0, 350.0),
    "SM_IndustrialStairs_A":       (180.0, 500.0, 350.0),
    "SM_IndustrialRailing_A":      (200.0, 10.0, 110.0),
    "SM_RobotChargingPad_A":       (400.0, 400.0, 25.0),
    "SM_RobotMaintenanceGantry_A": (450.0, 180.0, 450.0),
    "SM_ReactorCoolingUnit_A":     (300.0, 300.0, 450.0),
    "SM_BlastWall_A":              (400.0, 50.0, 240.0),
    "SM_ConcreteRubble_A":         (100.0, 80.0, 35.0),
    "SM_IndustrialBarrel_A":       (60.0, 60.0, 90.0),
}

# Protected zones verified from Phase 0 BattleGround inspection
PROTECTED_CIRCLES = [
    ("Blue_ProductionCore",   -7600.0, -7600.0, 420.0),
    ("Red_ProductionCore",     7600.0,  7600.0, 420.0),
    ("BlueSpawn_1",           -8100.0, -7200.0, 300.0),
    ("BlueSpawn_2",           -7200.0, -8100.0, 300.0),
    ("RedSpawn_1",             8100.0,  7200.0, 300.0),
    ("RedSpawn_2",             7200.0,  8100.0, 300.0),
    ("Blue_Spawner_Top",      -7600.0, -7150.0, 300.0),
    ("Blue_Spawner_Bot",      -7150.0, -7600.0, 300.0),
    ("Red_Spawner_Top",        7150.0,  7600.0, 300.0),
    ("Red_Spawner_Bot",        7600.0,  7150.0, 300.0),
    ("Blue_Turret_Top",       -7600.0, -1800.0, 520.0),
    ("Blue_Turret_Bot",       -1800.0, -7600.0, 520.0),
    ("Red_Turret_Top",         1800.0,  7600.0, 520.0),
    ("Red_Turret_Bot",         7600.0,  1800.0, 520.0),
]

NEUTRAL_ROBOTS = [
    ("Overload_Blue", -3600.0, -1400.0,  21.3),
    ("Barrier_Blue",  -1400.0, -3600.0,  68.7),
    ("Overload_Red",   3600.0,  1400.0, -158.7),
    ("Barrier_Red",    1400.0,  3600.0, -111.3),
]

# Road centerline segments (x1, y1, x2, y2), half_width = 700 cm
ROAD_SEGMENTS = [
    (-7600.0, -7600.0, -7600.0,     0.0),  # West straight
    (-7600.0,     0.0,     0.0,  7600.0),  # DiagTop
    (    0.0,  7600.0,  7600.0,  7600.0),  # North straight
    (-7600.0, -7600.0,     0.0, -7600.0),  # South straight
    (    0.0, -7600.0,  7600.0,     0.0),  # DiagBot
    ( 7600.0,     0.0,  7600.0,  7600.0),  # East straight
]


def point_to_segment_dist(px, py, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    if l2 == 0:
        return math.hypot(px - x1, py - y1)
    t = max(0.0, min(1.0, ((px - x1) * dx + (py - y1) * dy) / l2))
    proj_x, proj_y = x1 + t * dx, y1 + t * dy
    return math.hypot(px - proj_x, py - proj_y)


def local_to_world(ox, oy, oz, yaw_deg, lx, ly, lz=0.0, lyaw=0.0):
    rad = math.radians(yaw_deg)
    c, s = math.cos(rad), math.sin(rad)
    wx = ox + lx * c - ly * s
    wy = oy + lx * s + ly * c
    wz = oz + lz
    wyaw = ((yaw_deg + lyaw + 180.0) % 360.0) - 180.0
    return (round(wx, 1), round(wy, 1), round(wz, 1), round(wyaw, 1))


def build_layout():
    items = []
    counters = {}

    def add_item(zone, short_name, model_id, x, y, z, yaw, scale=(1.0, 1.0, 1.0),
                 variant="Default", collision="Block", allow_road_span=False, allow_robot_pad=False):
        key = f"{zone}_{short_name}"
        counters[key] = counters.get(key, 0) + 1
        idx = counters[key]
        label = f"ENV_{zone}_{short_name}_{idx:02d}"
        items.append({
            "label": label,
            "zone": zone,
            "folder": f"Sector09/Zone_{zone}",
            "model_id": model_id,
            "loc": [round(x, 1), round(y, 1), round(z, 1)],
            "rot": [0.0, round(((yaw + 180.0) % 360.0) - 180.0, 1), 0.0],
            "scale": [round(scale[0], 3), round(scale[1], 3), round(scale[2], 3)],
            "variant": variant,
            "collision": collision,
            "allow_road_span": allow_road_span,
            "allow_robot_pad": allow_robot_pad,
        })

    def add_sym(zone, short_name, model_id, x, y, z, yaw, scale=(1.0, 1.0, 1.0),
                variant="Default", variant_mirror=None, collision="Block", allow_road_span=False):
        add_item(zone, short_name, model_id, x, y, z, yaw, scale, variant, collision, allow_road_span)
        mv = variant_mirror if variant_mirror is not None else variant
        add_item(zone, short_name, model_id, -x, -y, z, yaw + 180.0, scale, mv, collision, allow_road_span)

    # =========================================================================
    # ZONE A: 4 NEUTRAL ROBOT MAINTENANCE BAYS (exact robot locations)
    # =========================================================================
    for tag, rx, ry, ryaw in NEUTRAL_ROBOTS:
        # Charging Pad directly beneath robot (flush top at Z = +4 cm)
        add_item("A", "ChargingPad", "SM_RobotChargingPad_A", rx, ry, -21.0, ryaw,
                 variant="HazardSteel", allow_robot_pad=True)

        # Maintenance Gantry behind robot (+90 yaw so wide 4.5m arch frames the robot cleanly!)
        gx, gy, gz, gyaw = local_to_world(rx, ry, 0.0, ryaw, -380.0, 0.0, 0.0, 90.0)
        add_item("A", "MaintenanceGantry", "SM_RobotMaintenanceGantry_A", gx, gy, gz, gyaw,
                 variant="DarkSteel", allow_robot_pad=True)

        # Flanking industrial cargo/power cabinets & barrels outside 450cm combat circle
        for side_y in (-360.0, 360.0):
            cx, cy, cz, cyaw = local_to_world(rx, ry, 0.0, ryaw, -300.0, side_y, 0.0, 0.0)
            add_item("A", "ChargerCrate", "SM_CargoCrate_A", cx, cy, cz, cyaw,
                     scale=(0.9, 0.9, 1.8), variant="CrateDark")
        for side_y in (-540.0, 540.0):
            bx, by, bz, byaw = local_to_world(rx, ry, 0.0, ryaw, 220.0, side_y, 0.0, 90.0 if side_y > 0 else -90.0)
            add_item("A", "BayBarrier", "SM_ConcreteBarrier_A", bx, by, bz, byaw, variant="Concrete")
            dx, dy, dz, dyaw = local_to_world(rx, ry, 0.0, ryaw, -120.0, side_y, 0.0, 0.0)
            add_item("A", "BayBarrel", "SM_IndustrialBarrel_A", dx, dy, dz, dyaw, variant="RustMetal")

    # =========================================================================
    # ZONE B: 2 ABANDONED LOGISTICS WAREHOUSES (180-deg symmetric NW & SE)
    # Center: B_NW (-3050, +2100, yaw=-45) and B_SE (+3050, -2100, yaw=+135)
    # Clear of BOTH DiagTop road (>10m!) AND NW Reactor Cooling Unit (-2050,+2050)!
    # =========================================================================
    bx0, by0, byaw0 = -3050.0, 2100.0, -45.0
    # Open-wall broken concrete warehouse structure (minimum 4 open entry/exit paths)
    b_walls = [
        (-480.0, -340.0, 90.0),   # Back-left wall (leaves 280cm center breach!)
        (-480.0,  340.0, 90.0),   # Back-right wall
        (   0.0, -680.0,  0.0),   # Side-left wall
        (   0.0,  680.0,  0.0),   # Side-right wall
    ]
    for lx, ly, lyaw in b_walls:
        wx, wy, wz, wyaw = local_to_world(bx0, by0, 0.0, byaw0, lx, ly, 0.0, lyaw)
        add_sym("B", "BrokenWall", "SM_ConcreteWall_Broken_A", wx, wy, wz, wyaw, variant="ConcreteDamaged")

    # Staggered shipping containers (passage width >= 340 cm for dash/TPS camera)
    b_containers = [
        (  60.0, -280.0,  12.0, "ContainerOlive"),
        ( 260.0,  280.0,  -8.0, "ContainerRust"),
        (-740.0,  180.0,  86.0, "ContainerSlate"),
    ]
    for lx, ly, lyaw, var in b_containers:
        wx, wy, wz, wyaw = local_to_world(bx0, by0, 0.0, byaw0, lx, ly, 0.0, lyaw)
        add_sym("B", "Container", "SM_Container_Closed_A", wx, wy, wz, wyaw, variant=var)

    # Warehouse entrance cargo crates, barriers, barrels & rubble
    b_crates = [
        ( 560.0, -460.0,  15.0, (1.0, 1.0, 1.0)),
        ( 680.0, -390.0, -10.0, (1.0, 1.0, 1.0)),
        (-280.0,  520.0,  25.0, (1.2, 1.1, 1.2)),
        (-680.0, -450.0,   5.0, (1.1, 1.0, 1.0)),
    ]
    for lx, ly, lyaw, sc in b_crates:
        wx, wy, wz, wyaw = local_to_world(bx0, by0, 0.0, byaw0, lx, ly, 0.0, lyaw)
        add_sym("B", "CargoCrate", "SM_CargoCrate_A", wx, wy, wz, wyaw, scale=sc, variant="CrateTan")

    for lx, ly, lyaw in [(880.0, -120.0, 90.0), (-580.0, -820.0, 20.0)]:
        wx, wy, wz, wyaw = local_to_world(bx0, by0, 0.0, byaw0, lx, ly, 0.0, lyaw)
        add_sym("B", "WarehouseBarrier", "SM_ConcreteBarrier_A", wx, wy, wz, wyaw, variant="Concrete")

    for lx, ly in [(-420.0, -560.0), (-410.0, 560.0), (420.0, 520.0)]:
        wx, wy, wz, wyaw = local_to_world(bx0, by0, 0.0, byaw0, lx, ly, 0.0, 35.0)
        add_sym("B", "Rubble", "SM_ConcreteRubble_A", wx, wy, wz, wyaw, variant="Concrete", collision="NoCollision")

    for lx, ly in [(240.0, -560.0), (310.0, -530.0), (-720.0, 460.0)]:
        wx, wy, wz, wyaw = local_to_world(bx0, by0, 0.0, byaw0, lx, ly, 0.0, 0.0)
        add_sym("B", "Barrel", "SM_IndustrialBarrel_A", wx, wy, wz, wyaw, variant="RustMetal")

    # =========================================================================
    # ZONE C: 2 ELEVATED TACTICAL PLATFORMS (180-deg symmetric North & South)
    # Center: C_North (-1100, +4200, yaw=-90) and C_South (+1100, -4200, yaw=+90)
    # =========================================================================
    cx0, cy0, cyaw0 = -1100.0, 4200.0, -90.0
    # Deck (top at Z=350 -> bottom Z=325) + Open Support Frame (Z=0..350)
    add_sym("C", "PlatformDeck", "SM_Platform_Deck_A", cx0, cy0, 325.0, cyaw0, variant="DarkSteel")
    add_sym("C", "PlatformSupport", "SM_Platform_Support_A", cx0, cy0, 0.0, cyaw0, variant="DarkSteel")

    # Two opposing staircases ascending directly onto West (-300) and East (+300) deck edges!
    # Imported FBX ascends along local -Y, so lyaw=+90 climbs +X onto West edge (-300), lyaw=-90 climbs -X onto East edge (+300).
    for sx, sy, syaw in [(-550.0, 0.0, 90.0), (550.0, 0.0, -90.0)]:
        wx, wy, wz, wyaw = local_to_world(cx0, cy0, 0.0, cyaw0, sx, sy, 0.0, syaw)
        add_sym("C", "Stairs", "SM_IndustrialStairs_A", wx, wy, wz, wyaw, variant="DarkSteel")

    # Railings along back & side edges (leaving front center 200cm drop-off escape gap!)
    c_rails = [
        (-200.0, -195.0,   0.0),  # Back left
        (   0.0, -195.0,   0.0),  # Back center
        ( 200.0, -195.0,   0.0),  # Back right
        (-200.0,  195.0,   0.0),  # Front left (front center X=0 is OPEN drop gap!)
        ( 200.0,  195.0,   0.0),  # Front right
    ]
    for lx, ly, lyaw in c_rails:
        wx, wy, wz, wyaw = local_to_world(cx0, cy0, 350.0, cyaw0, lx, ly, 0.0, lyaw)
        add_sym("C", "Railing", "SM_IndustrialRailing_A", wx, wy, wz, wyaw, variant="HazardSteel")

    # Center sightline-limiting armor shield on deck (prevents full-map sniper dominance)
    wx, wy, wz, wyaw = local_to_world(cx0, cy0, 350.0, cyaw0, 0.0, 15.0, 0.0, 0.0)
    add_sym("C", "SightBlocker", "SM_BlastWall_A", wx, wy, wz, wyaw,
            scale=(0.55, 0.6, 0.68), variant="DarkSteel")

    # Under-platform cover crate
    wx, wy, wz, wyaw = local_to_world(cx0, cy0, 0.0, cyaw0, 0.0, 0.0, 0.0, 25.0)
    add_sym("C", "UnderCrate", "SM_CargoCrate_A", wx, wy, wz, wyaw, variant="CrateTan")

    # =========================================================================
    # ZONE D: CENTRAL REACTOR FACILITY (outside [-1600,+1600]^2 Boss Plaza!)
    # =========================================================================
    # 4 Giant Reactor Cooling Units at the 4 diagonal corners (dist = 2900 cm from boss)
    d_corners = [
        (-2050.0, -2050.0,   45.0),
        (-2050.0,  2050.0,  -45.0),
        ( 2050.0, -2050.0,  135.0),
        ( 2050.0,  2050.0, -135.0),
    ]
    for dx, dy, dyaw in d_corners:
        add_item("D", "CoolingUnit", "SM_ReactorCoolingUnit_A", dx, dy, 0.0, dyaw, variant="ReactorSteel")

    # Flanking perimeter concrete barriers & transformer crates outside plaza (4-way symmetric)
    d_barriers = [
        (-1850.0,  -950.0,  90.0),
        (-1850.0,   950.0,  90.0),
        ( 1850.0,  -950.0, -90.0),
        ( 1850.0,   950.0, -90.0),
        ( -950.0, -1850.0,   0.0),
        (  950.0, -1850.0,   0.0),
        ( -950.0,  1850.0, 180.0),
        (  950.0,  1850.0, 180.0),
    ]
    for bx, by, byaw in d_barriers:
        add_item("D", "PlazaBarrier", "SM_ConcreteBarrier_A", bx, by, 0.0, byaw, variant="Concrete")

    # Secondary power distribution / transformer crates adjacent to cooling towers
    d_power = [
        (-2450.0, -1550.0,  90.0),
        ( 2450.0,  1550.0, -90.0),
        (-1550.0,  2450.0,   0.0),
        ( 1550.0, -2450.0, 180.0),
    ]
    for px, py, pyaw in d_power:
        add_item("D", "PowerUnit", "SM_CargoCrate_A", px, py, 0.0, pyaw,
                 scale=(1.5, 1.2, 2.0), variant="CrateDark")

    # =========================================================================
    # ZONE E: BASE DEFENSE ZONES (Blue SW -7600,-7600 & Red NE +7600,+7600)
    # =========================================================================
    # Rear Blast Walls behind Cores & Spawns (well clear of PlayerStarts)
    e_walls = [
        (-8650.0, -8050.0,  90.0),
        (-8550.0, -8550.0, -45.0),
        (-8050.0, -8650.0,   0.0),
        (-6600.0, -8650.0,   0.0),
        (-8650.0, -6600.0,  90.0),
    ]
    for ex, ey, eyaw in e_walls:
        add_sym("E", "BlastWall", "SM_BlastWall_A", ex, ey, 0.0, eyaw,
                variant="BaseBlue", variant_mirror="BaseRed")

    # Base auxiliary cooling/power machinery flanking outer base corners (leaving center diagonal exit WIDE OPEN!)
    add_sym("E", "AuxFacility", "SM_ReactorCoolingUnit_A", -8550.0, -6150.0, 0.0, 0.0,
            scale=(0.65, 0.65, 0.65), variant="BaseBlue", variant_mirror="BaseRed")
    add_sym("E", "AuxFacility", "SM_ReactorCoolingUnit_A", -6150.0, -8550.0, 0.0, 90.0,
            scale=(0.65, 0.65, 0.65), variant="BaseBlue", variant_mirror="BaseRed")
    add_sym("E", "PowerSupply", "SM_CargoCrate_A", -6550.0, -5850.0, 0.0, 90.0,
            scale=(1.2, 1.0, 1.6), variant="CrateDark", variant_mirror="CrateDark")
    add_sym("E", "PowerSupply", "SM_CargoCrate_A", -5850.0, -6550.0, 0.0, 0.0,
            scale=(1.2, 1.0, 1.6), variant="CrateDark", variant_mirror="CrateDark")

    # Base exit Gantry Pillars strictly outside 700cm road half-width (leaving diagonal vista clear!)
    add_sym("E", "GatePillar", "SM_BlastWall_A", -8550.0, -5650.0, 0.0, 90.0,
            scale=(0.35, 1.4, 2.0), variant="BaseBlue", variant_mirror="BaseRed")
    add_sym("E", "GatePillar", "SM_BlastWall_A", -6650.0, -5650.0, 0.0, 90.0,
            scale=(0.35, 1.4, 2.0), variant="BaseBlue", variant_mirror="BaseRed")
    add_sym("E", "GatePillar", "SM_BlastWall_A", -5650.0, -8550.0, 0.0, 0.0,
            scale=(0.35, 1.4, 2.0), variant="BaseBlue", variant_mirror="BaseRed")
    add_sym("E", "GatePillar", "SM_BlastWall_A", -5650.0, -6650.0, 0.0, 0.0,
            scale=(0.35, 1.4, 2.0), variant="BaseBlue", variant_mirror="BaseRed")

    # =========================================================================
    # ZONE F: ROADSIDE COVER, WRECKED VEHICLES & SW/NE LOGISTICS YARDS
    # =========================================================================
    # F-1: SW / NE Mid-Field Logistics Cover Yard around (-5000, -4900) & (+5000, +4900)
    add_sym("F", "YardContainer", "SM_Container_Closed_A", -5300.0, -4700.0, 0.0, 35.0, variant="ContainerOlive")
    add_sym("F", "YardContainer", "SM_Container_Closed_A", -4650.0, -5350.0, 0.0, -55.0, variant="ContainerRust")
    add_sym("F", "YardCrate", "SM_CargoCrate_A", -4750.0, -4450.0, 0.0, 15.0, variant="CrateTan")
    add_sym("F", "YardCrate", "SM_CargoCrate_A", -4350.0, -4950.0, 0.0, -20.0, variant="CrateTan")
    add_sym("F", "YardBarrier", "SM_ConcreteBarrier_A", -5600.0, -5500.0, 0.0, 45.0, variant="Concrete")
    add_sym("F", "YardBarrel", "SM_IndustrialBarrel_A", -5050.0, -4980.0, 0.0, 0.0, variant="RustMetal")
    add_sym("F", "YardBarrel", "SM_IndustrialBarrel_A", -4970.0, -5040.0, 0.0, 0.0, variant="RustMetal")

    # F-2: Wrecked Sedans strictly outside road edges (>= 950 cm from road centerlines!)
    f_vehicles = [
        (-6350.0, -4200.0,  78.0),   # West road inner shoulder (Blue Top approach)
        (-4200.0, -6350.0,  12.0),   # South road inner shoulder (Blue Bot approach)
        (-5200.0,   750.0,  38.0),   # DiagTop inner shoulder (mid-west pocket)
    ]
    for vx, vy, vyaw in f_vehicles:
        add_sym("F", "SedanWreck", "SM_Vehicle_Sedan_Wreck_A", vx, vy, 0.0, vyaw, variant="WreckMetal")

    # F-3: Roadside Concrete Barriers (tactical cover outside road & turret range)
    f_barriers = [
        (-6400.0, -3500.0,  82.0),
        (-6400.0, -4900.0,  98.0),
        (-3500.0, -6400.0,   8.0),
        (-4900.0, -6400.0, -10.0),
        (-5250.0,   900.0,  45.0),
        (-4800.0,   400.0,  45.0),
        ( -750.0,  5150.0,  45.0),
        (-3600.0, -5000.0,  15.0),
        (-5000.0, -3600.0,  75.0),
        # Outer NW/SE corner building approach cover
        (-6350.0,  6450.0, -45.0),
    ]
    for bx, by, byaw in f_barriers:
        add_sym("F", "RoadBarrier", "SM_ConcreteBarrier_A", bx, by, 0.0, byaw, variant="Concrete")

    # F-4: Roadside Cargo Crates, Industrial Barrels & Rubble (NoCollision for rubble!)
    f_crates = [
        (-6350.0, -3150.0,  10.0),
        (-3150.0, -6350.0,  80.0),
        ( -450.0,  5350.0,  45.0),
    ]
    for cx, cy, cyaw in f_crates:
        add_sym("F", "RoadCrate", "SM_CargoCrate_A", cx, cy, 0.0, cyaw, variant="CrateTan")

    f_barrels = [
        (-6250.0, -3780.0),
        (-6180.0, -3820.0),
        (-3780.0, -6250.0),
        (-3820.0, -6180.0),
        (-5350.0,   980.0),
    ]
    for bx, by in f_barrels:
        add_sym("F", "RoadBarrel", "SM_IndustrialBarrel_A", bx, by, 0.0, 0.0, variant="RustMetal")

    f_rubble = [
        (-6200.0, -4450.0, 20.0),
        (-4450.0, -6200.0, 70.0),
        (-5000.0,   950.0, 45.0),
        (-6550.0,  6850.0, 15.0),
        (-8550.0, -5600.0, 35.0),
        (-5600.0, -8550.0, 55.0),
    ]
    for rx, ry, ryaw in f_rubble:
        add_sym("F", "Rubble", "SM_ConcreteRubble_A", rx, ry, 0.0, ryaw,
                variant="Concrete", collision="NoCollision")

    return items


def validate_layout(items):
    errors = []
    warnings = []
    for it in items:
        x, y, z = it["loc"]
        model_id = it["model_id"]
        sx, sy, sz = it["scale"]
        w, d, h = MODEL_DIMS[model_id]
        radius = 0.5 * math.hypot(w * sx, d * sy)

        # 1. Playable map bounds check (within +/-8950)
        if abs(x) + 0.5 * min(w * sx, d * sy) > 8950.0 or abs(y) + 0.5 * min(w * sx, d * sy) > 8950.0:
            errors.append(f"{it['label']} out of playable bounds at ({x}, {y})")

        # 2. Protected gameplay circles (Cores, Spawns, Spawners, Turrets)
        for pname, px, py, prad in PROTECTED_CIRCLES:
            dist = math.hypot(x - px, y - py)
            if dist < prad:
                errors.append(f"{it['label']} ({x},{y}) inside protected {pname} (dist={dist:.0f} < {prad})")

        # 3. Road clearance (road half-width = 700 cm)
        if not it["allow_road_span"]:
            min_rd = min(point_to_segment_dist(x, y, *seg) for seg in ROAD_SEGMENTS)
            eff_half = 0.45 * min(w * sx, d * sy)
            if min_rd < 700.0 + eff_half:
                errors.append(f"{it['label']} ({x},{y}) encroaches road (dist={min_rd:.0f} < {700+eff_half:.0f})")

        # 4. Central Boss Plaza clearance ([-1600, +1600]^2)
        if abs(x) < 1600.0 + 0.35 * min(w * sx, d * sy) and abs(y) < 1600.0 + 0.35 * min(w * sx, d * sy):
            errors.append(f"{it['label']} ({x},{y}) inside Central Boss Plaza [-1600,+1600]^2")

        # 5. Neutral Robot combat radius (>= 320 cm except ChargingPad/Gantry)
        if not it["allow_robot_pad"]:
            for rname, rx, ry, _ in NEUTRAL_ROBOTS:
                dist = math.hypot(x - rx, y - ry)
                if dist < 420.0:
                    errors.append(f"{it['label']} ({x},{y}) too close to {rname} (dist={dist:.0f} < 420)")

        # 6. Existing Corner Buildings clearance
        for cb_name, cx_min, cx_max, cy_min, cy_max in [
            ("CornerBuilding_Top", -8260, -6960, 6960, 8260),
            ("CornerBuilding_Bottom", 6960, 8260, -8260, -6960),
        ]:
            if cx_min <= x <= cx_max and cy_min <= y <= cy_max:
                errors.append(f"{it['label']} ({x},{y}) overlaps {cb_name}")

    return errors, warnings


if __name__ == "__main__":
    layout = build_layout()
    errs, warns = validate_layout(layout)
    print(f"Total planned actors: {len(layout)}")
    by_zone = {}
    for it in layout:
        by_zone[it["zone"]] = by_zone.get(it["zone"], 0) + 1
    print("By zone:", by_zone)
    print(f"Validation errors: {len(errs)}")
    for e in errs:
        print("  ERROR:", e)
    with open("ArtSource/Sector09/Reports/layout_plan.json", "w", encoding="utf-8") as f:
        json.dump(layout, f, indent=2, ensure_ascii=False)
    print("Wrote ArtSource/Sector09/Reports/layout_plan.json")

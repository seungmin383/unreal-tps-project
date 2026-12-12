# SECTOR-09 — Phase 0 Map & Project Analysis (`MapAnalysis.md`)

> 모든 데이터는 Unreal Engine 5.7.1 에디터(`UEAgent` MCP) 및 프로젝트 소스/설정을 직접 조회하여 기록했습니다. 추측 값은 포함하지 않았습니다.

## 1. 프로젝트 및 엔진 환경
- **Project Name**: `Middle_Test`
- **Engine Version**: `5.7.1-48512491+++UE5+Release-5.7` (`WindowsEditor`, `x64`)
- **Current Open Level**: `/Game/Maps/BattleGround` (Non-World Partition, Streaming Sublevels: `0`, Total Actors: `732`)
- **Default Maps (`Config/DefaultEngine.ini`)**:
  - `GameDefaultMap`: `/Game/Maps/BattleGround.BattleGround`
  - `EditorStartupMap`: `/Game/Maps/BattleGround.BattleGround`
  - `GlobalDefaultGameMode`: `/Script/Middle_Test.TPSAOSGameMode`
- **Git 상태 (작업 시작 시점)**:
  - 현재 브랜치: `exam` (`origin/exam` 대비 ahead 1)
  - 기존 사용자 수정 파일(보존 대상, 절대 되돌리지 않음): `CentralBoss.cpp/h`, `PlayerCombatComp.cpp`, `RobotMinion.cpp/h`, `TPSAOSHUD.cpp`

## 2. 렌더링 및 충돌 설정 (실제 조회 결과)
- **RHI / Shading**: `D3D12`, Deferred Rendering (`SM6`)
- **GI / Reflections**: Lumen (`r.DynamicGlobalIlluminationMethod=1`, `r.ReflectionMethod=1`, `r.GenerateMeshDistanceFields=True`)
- **Shadows**: Virtual Shadow Maps (`r.Shadow.Virtual.Enable=1`), `r.AllowStaticLighting=False`
- **Ray Tracing / Substrate**: `r.RayTracing=True`, `r.Substrate=True`
- **Weapon Hitscan Channel (`PlayerCombatComp.cpp:244`)**: `ECC_Visibility` (`LineTraceSingleByChannel`)
- **Melee Sweep Channel (`PlayerCombatComp.cpp:333`)**: `ECC_Pawn`
- **Camera Probe Channel (`TPS_Player.cpp:234`)**: `ECC_Camera`
- **중요 규칙**: 장식용 잔해/케이블/데칼은 반드시 `NoCollision`으로 설정하여 총기 `ECC_Visibility` 트레이스나 플레이어 이동을 방해하지 않도록 함.

## 3. 플레이어 캐릭터 규격 (실제 CDO & C++ 조회 결과)
- **DefaultPawnClass**: `/Game/BP/BPTPS_Player.BPTPS_Player_C` (`ATPS_Player`)
- **Capsule Radius**: `34.0 cm` (직경 `68.0 cm`)
- **Capsule Half-Height**: `88.0 cm` (**전체 신장 `176.0 cm`**, 슬라이드 시 HalfHeight `52.0 cm` = `104.0 cm`)
- **Movement (`PlayerMovementComp.h`)**:
  - `NormalSpeed`: `650 cm/s`, `SprintSpeed`: `1000 cm/s`, `FiringSpeed`: `600 cm/s`, `AimingSpeed`: `450 cm/s`
  - `SlideInitialSpeed`: `1300 cm/s` (`0.65s`), `DashSpeed`: `2200 cm/s` (`0.25s` = 약 `550 cm` 순간 이동)
  - `JumpMaxCount`: `2` (더블 점프), `JumpZVelocity`: `600 cm/s`, `MaxStepHeight`: `45 cm`, `WalkableFloorAngle`: `44.77°`
- **TPS Camera (`TPS_Player.cpp:228-235`)**:
  - `SpringArm` Relative Location `(0, 0, 50)`, `TargetArmLength = 320 cm`, `SocketOffset = (0, 65, 45)`
- **치수 보정 결론**: 실제 신장 `176 cm`는 기획서 가정치(`180 cm`)와 2.2% 이내로 일치하므로 표준 cm 치수를 그대로 적용하되, 고속 Sprint(`1000 cm/s`)/Dash(`550 cm`) 및 TPS 카메라 오프셋(`Y +65`, `Length 320`)을 고려해 주요 통로 폭을 최소 `300~450 cm` 이상 확보함.

## 4. 월드 좌표, Bounds 및 대칭 구조
- **Scene Bounds (전체)**: Min `(-9880, -9880, -1496)` ~ Max `(+9880, +9880, +4500)`
- **플레이 가능 바닥 (`Terrain/Ground`, 324 Cube 타일)**:
  - `X ∈ [-9000, +9000]`, `Y ∈ [-9000, +9000]` (**180m × 180m**), 지면 상단 **`Z = 0.0 cm`**
- **외곽 경계 벽 (`ArenaBoundaryWalls`, 52 Cube)**: `X = ±9200`, `Y = ±9200`, 높이 `0 ~ 4000 cm`
- **NavMesh (`Arena_NavMeshBounds`)**: Center `(0, 0, 200)`, Extent `(9500, 9500, 1000)` (`Z ∈ [-800, +1200]`)
- **맵 중심 및 180° 회전 대칭 공식**:
  - `MapCenter = (0, 0, 0)`
  - 대칭 변환: `(X', Y', Yaw') = (-X, -Y, Yaw + 180°)`
- **기존 코너 미완성 건물 (`Scene_UnfinishedBuilding` 모듈, 보존 대상)**:
  - `CornerBuilding_Top` (NW 외곽): `X ∈ [-8245, -7000]`, `Y ∈ [+7000, +8226]`, `Z ∈ [4, 1204]`
  - `CornerBuilding_Bottom` (SE 외곽): `X ∈ [+7000, +8245]`, `Y ∈ [-8226, -7000]`, `Z ∈ [4, 1204]`

## 5. 핵심 게임플레이 액터 좌표 (보호 대상)
| 분류 | Actor Label | Class | Location (cm) | Rotation (P,Y,R) | 주요 파라미터 / Bounds |
|---|---|---|---|---|---|
| Blue 본진 코어 | `Blue_ProductionCore` | `ProductionCore` | `(-7600, -7600, 125)` | `(0, 45, 0)` | Extent `(177, 177, 215)` |
| Red 본진 코어 | `Red_ProductionCore` | `ProductionCore` | `(+7600, +7600, 125)` | `(0, -135, 0)` | Extent `(177, 177, 215)` |
| Blue 스폰 1/2 | `BlueSpawn_1` / `2` | `PlayerStart` | `(-8100, -7200, 110)` / `(-7200, -8100, 110)` | `(0, 45, 0)` | 반경 250cm 보호 |
| Red 스폰 1/2 | `RedSpawn_1` / `2` | `PlayerStart` | `(+8100, +7200, 110)` / `(+7200, +8100, 110)` | `(0, -135, 0)` | 반경 250cm 보호 |
| Blue 스포너 Top/Bot | `Blue_Spawner_Top` / `Bot` | `MinionSpawner` | `(-7600, -7150, 50)` / `(-7150, -7600, 50)` | `(0, 90, 0)` / `(0, 0, 0)` | 도로 직진 웨이포인트 |
| Red 스포너 Top/Bot | `Red_Spawner_Top` / `Bot` | `MinionSpawner` | `(+7150, +7600, 50)` / `(+7600, +7150, 50)` | `(0, 180, 0)` / `(0, -90, 0)` | 도로 직진 웨이포인트 |
| Blue 포탑 Top/Bot | `Blue_Turret_Top` / `Bot` | `TurretActor` | `(-7600, -1800, 4)` / `(-1800, -7600, 4)` | `(0, 90, 0)` / `(0, 0, 0)` | `AttackRange = 2000 cm` |
| Red 포탑 Top/Bot | `Red_Turret_Top` / `Bot` | `TurretActor` | `(+1800, +7600, 4)` / `(+7600, +1800, 4)` | `(0, 180, 0)` / `(0, -90, 0)` | `AttackRange = 2000 cm` |
| 중앙 보스 | `Central_SiegeBoss` | `CentralBoss` | `(0, 0, 314)` | `(0, 0, 0)` | `Aggro=1800`, `Leash=1500`, `Shockwave=900`, 기존 Plaza `[-1600,+1600]²` |
| 중립 로봇 1 | `OverloadRobot_BlueSide` | `NeutralRobot` | `(-3600, -1400, 112)` | `(0, 21.3, 0)` | `OVERLOAD`, `Attack=280`, `Leash=1600` |
| 중립 로봇 2 | `BarrierRobot_BlueSide` | `NeutralRobot` | `(-1400, -3600, 112)` | `(0, 68.7, 0)` | `BARRIER`, `Attack=280`, `Leash=1600` |
| 중립 로봇 3 | `OverloadRobot_RedSide` | `NeutralRobot` | `(+3600, +1400, 112)` | `(0, -158.7, 0)` | `OVERLOAD`, `Attack=280`, `Leash=1600` |
| 중립 로봇 4 | `BarrierRobot_RedSide` | `NeutralRobot` | `(+1400, +3600, 112)` | `(0, -111.3, 0)` | `BARRIER`, `Attack=280`, `Leash=1600` |

## 6. 기존 도로 범위 (`ArenaRoads`, 폭 `1400 cm`, `Z = 0~4 cm`)
- **West 직선 (Blue Top)**: `X ∈ [-8300, -6900]`, `Y ∈ [-6900, -745]`
- **South 직선 (Blue Bot)**: `X ∈ [-6900, -745]`, `Y ∈ [-8300, -6900]`
- **North 직선 (Red Top)**: `X ∈ [+745, +6900]`, `Y ∈ [+6900, +8300]`
- **East 직선 (Red Bot)**: `X ∈ [+6900, +8300]`, `Y ∈ [+745, +6900]`
- **DiagTop 대각선**: `(-7600, 0) ↔ (0, +7600)` (`y - x = 7600`, 반폭 `700 cm`)
- **DiagBot 대각선**: `(0, -7600) ↔ (+7600, 0)` (`x - y = 7600`, 반폭 `700 cm`)
- **45° 커브 4개**: `(-7600, 0)`, `(0, +7600)`, `(0, -7600)`, `(+7600, 0)`

## 7. 기존 라이팅 설정 (`BattleGround` PersistentLevel 기준선)
- `SunLight` (`DirectionalLight`, Stationary): Rotation `(-40, -35, 0)`, Intensity `7.0`, Color `(255,255,255)`
- `SkyLight`: Intensity `1.55`, `RealTimeCapture = True`
- `HeightFog` (`ExponentialHeightFog`): `FogDensity = 0.004`, `FogHeightFalloff = 0.2`
- `GlobalPostProcess` (`PostProcessVolume`): 기본 배치

## 8. 기존 재사용 가능 에셋 및 외부 도구 현황
- **재사용 가능한 프로젝트 내 고품질 에셋**:
  - `/Game/Scene_UnfinishedBuilding/`: Megascans 콘크리트 잔해(`SM_Ind_Rub_Pile_Concrete_M_01/05`, `Broken_01~06`), 메탈 드럼(`SM_Ind_Fac_Container_Drum_Metal_Worn_02`), 목재 팔레트, 콘크리트 벽/기둥/보/계단, 누수/기름/먼지 데칼 11종(`MI_Decal_Leak_Dirt/Grease/Grime_*`), Megascans 콘크리트 머티리얼 다수
  - `/Game/Fab/SoulCity/`: 산업용 파이프(`SM_Slums_Pipe_*`), 환기구(`SM_Slums_Vent_*`), 비계(`SM_Slums_Scaffolding_*`), 가로등(`Streetlight`), 표지판(`SM_Slums_Sign*`), 금속 머티리얼(`MI_Slums_Metalwork*`), 스파크/스팀 VFX(`P_WeldSparks`, `P_Steam_Jet_Emissive_Subtle`)
  - `/Game/Asset/StarterContent/`: 먼지 VFX(`P_Ambient_Dust`), 금속/콘크리트 PBR 머티리얼
- **도구 점검 결과**:
  - **Unreal MCP (`UEAgent`)**: 정상 연결 및 동작 확인
  - **Blender CLI**: `Blender 5.2.2 LTS` 로컬 실행 가능 (`C:\Program Files\Blender Foundation\Blender 5.2\blender.exe`) → 헤드리스 Python 스크립트로 15종 핵심 모델 제작/최적화/UV/UCX 충돌체/LOD/FBX 출력 자동화 가능
  - **Blender MCP / Tripo**: Blender GUI Addon 미연결(`localhost:9876` 응답 없음, 애드온 구버전) 및 Tripo 유료 크레딧 미승인 상태 → 유료 생성 미실행. 모든 15종 필수 모델은 Blender 5.2 CLI로 직접 고품질 하드서피스/파손 모델링하여 제작하고, 추후 Tripo 교체용 프롬프트는 `ArtSource/Sector09/TripoPrompts.md`에 별도 기록함.

## 9. 기준선 스크린샷
- 탑뷰 기준선: `Saved/Screenshots/Phase0_TopView_Baseline.png`
- 블루팀 본진 시점 기준선: `Saved/Screenshots/Phase0_BlueBase_Baseline.png`

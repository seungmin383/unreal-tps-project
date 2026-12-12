# SECTOR-09 — Environment Placement Specification (`EnvironmentPlacement.md`)

> 모든 신규 환경 액터는 `/Game/Maps/BattleGround`의 PersistentLevel을 파괴적으로 변경하지 않고 전용 `AlwaysLoaded` 스트리밍 서브레벨 **`/Game/Maps/SL_Sector09_Environment`**에 배치되었습니다. 원본 백업 레벨은 `/Game/Maps/BattleGround_Backup`에 보존되어 있습니다.

## 1. 제작 규모 요약 (Wave 1 + Wave 2 + Central Boss Maintenance Bay 완료)
- **신규 Blender 5.2 제작 Static Mesh**: **30종** (필수 15종 + 확장 12종 + **중앙 보스 재정비 베이 전용 3종**: `SM_BossDockingPad_A`, `SM_BossRig_Tower_A`, `SM_BossRig_Bridge_A`)
- **공용 PBR 머티리얼**: 마스터 `M_Environment_Master` 1종 + 인스턴스 `MI_*` **19종**
- **레벨 배치 총계 (`SL_Sector09_Environment`)**: **StaticMeshActor 318개** (기존 304 + 보스 정비 베이 14), **DecalActor 24개**, **VFX Emitter 10개** (기존 8 + 보스 용접 스파크 2), **SpotLight 2개** (보스 상부 작업등) = **총 354 액터**
- **대칭 기준**: `MapCenter = (0, 0, 0)`, 180° 회전 대칭 `(X', Y', Yaw') = (-X, -Y, Yaw + 180°)`

## 2. 구역별 최종 구성

### Zone A — 중립 로봇 정비소 (4개 캠프, 180° 대칭)
- **위치**: `OverloadRobot_BlueSide (-3600, -1400)`, `BarrierRobot_BlueSide (-1400, -3600)` 및 Red 대칭 2곳
- **구성**:
  - `ENV_W2_A_BaySlab_01~04` (`SM_ConcretePad_A`): 정비소 전체를 접지하는 콘크리트 기반 슬래브
  - `ENV_A_ChargingPad_01~04` (`SM_RobotChargingPad_A`): 로봇 발바닥(`Z=+4cm`) 밀착 충전 플랫폼(황색 중립 발광)
  - `ENV_A_MaintenanceGantry_01~04` (`SM_RobotMaintenanceGantry_A`): 로봇 후방 `380 cm` 아치형 정비 프레임 + 상단 스파크 VFX 4개
  - `ENV_A_ChargerCrate_01~08` → **`SM_IndustrialCharger_A`** (전용 산업용 충전기 8기) + `ENV_W2_A_Cable_01~08` (`SM_PowerCable_A`, `NoCollision`)
  - `ENV_W2_A_Sign_01~04` (`SM_WarningSign_A`), `ENV_A_BayBarrier_01~08`, `ENV_A_BayBarrel_01~08`

### Zone B — 폐물류 창고 구역 (2개 구역, 180° 대칭)
- **위치**: `B_NW (-3050, +2100, Yaw -45°)` / `B_SE (+3050, -2100, Yaw +135°)`
- **구성**:
  - `ENV_W2_B_FloorSlab_01~04` (`SM_ConcretePad_A`): 창고 내부 콘크리트 바닥 슬래브(`12m × 14m`)
  - `ENV_B_BrokenWall_01~08` (`SM_ConcreteWall_Broken_A`): 4면 개방형 파손 콘크리트 벽 + Megascans 기둥 8개 / 천장 보 6개(`NoCollision`) / 잔해 더미 6개(`NoCollision`)
  - `ENV_B_Container_01~06`: 정상 컨테이너 4기(`Olive`/`Slate`) + **파손 컨테이너(`SM_Container_Damaged_A`) 2기(`Rust`)** 엇갈림 배치(통로 폭 `≥ 340 cm`)
  - `ENV_W2_B_Forklift_01~02` (`SM_Forklift_Wreck_A`), `ENV_W2_B_CableDrum_01~02` (`SM_CableDrum_A`), 화물 상자 8개, 방벽 4개, 드럼통 6개, 잔해 6개

### Zone C — 고가 플랫폼 구역 (2개 구역, 180° 대칭)
- **위치**: `C_North (-1100, +4200, Yaw -90°)` / `C_South (+1100, -4200, Yaw +90°)`
- **구성**:
  - `ENV_W2_C_GroundSlab_01~02` (`SM_ConcretePad_A`), `ENV_C_PlatformDeck_01~02` (`Z=350 cm`), `ENV_C_PlatformSupport_01~02` (하부 완전 개방형 H빔)
  - `ENV_C_Stairs_01~04` (`SM_IndustrialStairs_A`, 시각 전용 `NoCollision`) + **`ENV_C_StairNavRamp_01~04`** (비가시 `35°` 매끄러운 경사 콜라이더 → 플레이어 걸림 방지 및 `VALID_FULL` NavMesh 연결 달성)
  - `ENV_C_Railing_01~10` (전면 중앙 `200 cm` 낙하 출구 개방), `ENV_C_SightBlocker_01~02` (전장 전체 조준 차단 장갑판)

### Zone D — 중앙 발전 시설 & 중앙 보스 재정비 베이 (`(0, 0)` 보스 광장)
- **기준**: 기존 `Terrain/CentralPlaza` (`[-1600, +1600]²`, 상면 `Z=4 cm`) 및 `Central_SiegeBoss` (`SIEGE-01 : TITAN`, `Z=314`, 발바닥 `Z=6 cm`, 머리 `Z=622 cm`, 스케일 캡슐 반경 `119 cm`) 이동·공격 공간 100% 보존
- **중앙 보스 재정비 베이 (Standby Maintenance Bay — 100% 전투 안전 모듈러 설계)**:
  - `ENV_BOSS_DockingPad_01` (`SM_BossDockingPad_A`, `1100×1100×14 cm`, `(0, 0, -1.5)`, `NoCollision`): 보스 발바닥 아래 밀착되는 팔각형 대형 메카 도킹 턴테이블 + 발광 전력 링
  - `ENV_BOSS_RigTower_01~02` (`SM_BossRig_Tower_A`, `407×288×937 cm`, `(0, ±680, 4)`, `Yaw 0°/180°`, `BOX` 콜리전): 180° 대칭 쌍둥이 대형 A-프레임 갠트리 타워 + 보스 측을 향하는 2단 캔틸레버 정비 발코니(중앙 아치 개방 폭 **10.35m** — 보스 캡슐 직경의 4.3배 이상)
  - `ENV_BOSS_RigBridge_01` (`SM_BossRig_Bridge_A`, `361×1550×445 cm`, `(0, 0, 900)`, `NoCollision`): 양 타워 상단에 밀착 거치되는 15.5m 상부 정비 크레인 브릿지 + 보스 머리 위 `~96 cm` 여유 높이로 내려오는 4개 유압 정비 암 + 후방(`-X`) 엄빌리컬 호스 2줄
  - `ENV_BOSS_ServiceCharger_01~02` (`SM_IndustrialCharger_A`, `(0, ±855, 4)`): 타워 후면 밀착 전력 충전 터미널 2기
  - `ENV_BOSS_UmbilicalCable_01~08` (`SM_PowerCable_A`, `NoCollision`): 4개 코너 냉각 타워(`±2050, ±2050`)에서 보스 도킹 패드로 직결되는 방사형 대형 전력 케이블 트렁크 8세그먼트
  - `VFX_S09_BossRig_Sparks_01~02` (`P_WeldSparks`, `(±95, ∓160, 725)`): 상부 정비 암 끝단 간헐적 용접 스파크 2기
  - `LIGHT_S09_BossRig_Spot_01~02` (`SpotLight`, `4200 lm`, 웜 앰버, `CastShadows=False`, `(±220, 0, 880)`): 보스 상부 재정비 작업 스포트라이트 2기
- **광장 외곽 발전 설비**:
  - `ENV_D_CoolingUnit_01~04` (`SM_ReactorCoolingUnit_A`) at `(±2050, ±2050)` + 상단 스팀 VFX 4개 + 대형 산업 배관 4개
  - `ENV_D_PowerUnit_01~04` → **`SM_Transformer_A`** (고압 변압기 4기) + `ENV_W2_D_HeatVent_01~04` (`SM_HeatVent_A`, 열 배출 장치 4기)
  - `ENV_W2_D_PowerCable_01~04` (`NoCollision`), `ENV_W2_D_Sign_01~04`, 외곽 엄폐 방벽 8개

### Zone E — 본진 방어 구역 (Blue SW `(-7600, -7600)` / Red NE `(+7600, +7600)`)
- **구성**:
  - `ENV_E_BlastWall_01~10` (`SM_BlastWall_A`, 팀 컬러 스트립 `Blue #329EEA` / `Red #E83D32`)
  - `ENV_W2_E_FactionPanel_01~04` (`SM_FactionPanel_A`, 진영 표시 발광 파일론 4기)
  - `ENV_E_AuxFacility_01~04`, `ENV_E_PowerSupply_01~04`, `ENV_W2_E_SecFence_01~04` (`SM_SecurityFence_A`)
  - `ENV_E_GatePillar_01~08` + `ENV_E_GateBeam_01~04` (`Z=475 cm`, `NoCollision`, 미니언 출입구 갠트리)

### Zone F — 도로 교전 구역 및 전초 물류 야드 (180° 대칭)
- **SW/NE 전초 물류 야드** `(±5000, ±5000)`: 콘크리트 슬래브 `ENV_W2_F_YardSlab_01~02`, 컨테이너 4개, 보안 펜스 4개, 케이블 드럼 4개, 화물 상자 4개, 방벽 2개, 드럼통 4개
- **대형 폐차량**: **`ENV_W2_F_MilTruck_01~02` (`SM_MilitaryTruck_Wreck_A`, 6×6 군용 수송차량 2대)** + `ENV_F_SedanWreck_01~06` (`SM_Vehicle_Sedan_Wreck_A`, 폐승용차 6대, 도로 중심선 `≥ 950 cm` 이격)
- **도로변 엄폐·조명·잔해**: 콘크리트 방벽 20개, 화물 상자 6개, 드럼통 10개, 잔해 12개(`NoCollision`), 가로등 12개(`Streetlight`, `0.38x`, `NoCollision`)

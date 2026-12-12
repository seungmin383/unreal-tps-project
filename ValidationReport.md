# SECTOR-09 — Optimization & Verification Report (`ValidationReport.md`)

> 구현 완료와 검증 완료를 엄격히 구분하며, 실제 Unreal MCP 호출·NavMesh 쿼리·2인 멀티플레이 PIE 및 스크린샷 결과를 근거로 기록했습니다.

## 1. 모델 제작 및 최적화 결과 (Wave 1 + Wave 2 + Boss Rig = 30종 전체 완료)
- **신규 제작 모델**: **30종** (필수 15종 + 확장 12종 + 중앙 보스 재정비 베이 3종, [AssetManifest.csv](file:///c:/Users/jinug/Desktop/SEUNGMIN_BAEK/Unreal_Project/Middle_Test/AssetManifest.csv) 기록)
- **폴리곤 및 LOD**: 전 모델 LOD0 목표 예산 준수(`136 ~ 1,488 tris`) + 언리얼 **3단계 LOD (LOD0 100% / LOD1 50% / LOD2 20%)** 적용.
- **머티리얼 최적화**: 전 모델 2슬롯 이내, 공용 `M_Environment_Master` + Non-VT PBR `MI_*` 19종 공유 → `PCD3D_SM6` 컴파일 오류/경고 **0건**.
- **충돌체 최적화**:
  - 장식용 잔해·전력 케이블·천장 보·게이트 빔·가로등·**보스 도킹 패드 및 상부 정비 브릿지**: `NoCollision` 명시 적용 (`ECC_Visibility` 총기 트레이스 및 보스 기동 방해 없음)
  - 보스 갠트리 타워(`SM_BossRig_Tower_A`): 단순 `BOX` 콜리전 1개(중앙 아치 10.35m 완전 개방)
  - 고가 플랫폼 계단: 시각 메시 `NoCollision` + 비가시 `35°` 매끄러운 경사 콜라이더(`ENV_C_StairNavRamp_01~04`) 적용으로 보행 걸림 해소 및 NavMesh 완전 연결.

## 2. 실제 수행한 검증 결과 **[검증 완료]**

| 검증 항목 | 검증 방법 | 실제 결과 | 판정 |
|---|---|---|---|
| 원본 보호 및 서브레벨 분리 | `/Game/Maps/BattleGround_Backup` + `SL_Sector09_Environment` | 기존 C++ 수정 6파일·기존 게임플레이 액터 전원 무손상, `dirty_package_count: 0` | **PASS** |
| 에셋 무결성 감사 (최종) | UEAgent `audit_level_actors` (**1,089 액터** 전수 스캔) | `actor_duplicate: 0`, `actor_missing_mesh: 0`, `actor_missing_material: 0`, `actor_below_kill_z: 0` | **PASS** |
| NavMesh 경로 및 대칭성 (최종) | `RebuildNavigation` + `find_path_to_location_synchronously` | Top/Bot 도로 풀 경로(`10,981.9 cm` / `11,014.5 cm`), **Blue→Boss `7,600.0 cm` == Red→Boss `7,600.0 cm`**, 보스 출구 6방향(`+X/-X 1400cm`, `+Y/-Y 1510cm`, `NE/SW 1697.1cm`) 전원 `VALID_FULL` 및 오차 `0.0 cm` | **PASS** |
| 보스 정비 베이 5방향 레이캐스트 | `line_trace_single` (`Z=250`, `+X/-X/NE/SW/+Z`) | 전방·후방·대각선·상부(+Z 1100cm) **5방향 모두 `CLEAR`** (도킹 패드/브릿지/케이블 충돌 0건) | **PASS** |
| 고가 플랫폼 계단 NavMesh 연결 | `find_path_to_location_synchronously` (양측 플랫폼 + 양방향 계단) | `Ground_to_CNorth_Deck: VALID_FULL (1151.0cm, Z:24→360)`, `NorthStair_to_Deck: VALID_FULL (867.6cm, Z:27→360)`, `Ground_to_CSouth_Deck: VALID_FULL (1151.8cm, Z:24→361)` | **PASS** |
| 2인 ListenServer PIE 검증 (보스 베이 포함) | `start_play_in_editor(ListenServer, 2 clients)` + Server/Client `audit_level_actors` + 라이브 월드 조회 | Server(`1,108` 액터)·Client(`1,093` 액터) 감사 결함 **0건**, 양측 모두 `total_SM=1,013`, `ENV_BOSS_SM=14`, `BossLights=2`, `BossSparks=2` 동기화, `Central_SiegeBoss @ (0.0, 0.0, 314.0)` 충돌 밀림 없음 (기존 Wave 2 미니언 48/48기 `400.0 cm/s` 주행 검증 포함) | **PASS** |
| PIE 신규 Error/Warning | `execute_python(engine_log_level="Warning")` | 신규 Warning/Error **0건** | **PASS** |
| 시각적 완성도 검수 | `capture_viewport` (Wave 1 7종 + Wave 2 6종 + **BossRig 3종**) + `capture_pie_screenshot` 2종 직접 확인 | 보스 도킹 패드·쌍둥이 갠트리 타워 내향 발코니·상부 크레인 브릿지 밀착 정렬·4200lm 웜 앰버 조명 밸런스·4방향 전력 케이블 대칭 확인 완료 | **PASS** |

## 3. 수동 확인 권장 항목 **[미검증]**
- 에디터 PIE에서 플레이어 직접 조작(WASD/Sprint/Slide/Dash/Double Jump) 시 고가 플랫폼 계단 체감 및 TPS 카메라 근접 벽면 클리핑 테스트.
- 실전 교전 사이클(포탑 타게팅 → 중립 로봇 처치/버프 획득 → 중앙 보스 교전 및 리쉬 복귀) 및 포커스 상태 `Stat Unit` / `Stat GPU` 프레임 실측.
- 필요 시 `ArtSource/Sector09/TripoPrompts.md` 기반 Tripo 유료 생성 메시 교체(현재 미실행).

## 4. 최종 스크린샷 (`Saved/Screenshots/`)
- 기준선: `Phase0_TopView_Baseline.png`, `Phase0_BlueBase_Baseline.png`
- 1차(Wave 1): `Final_01_TopView.png` ~ `Final_08_LivePIE.png`
- Wave 2: `Wave2_01_TopView.png`, `Wave2_02_BlueBase.png`, `Wave2_04_CentralBoss.png`, `Wave2_05_NeutralRobotBay.png`, `Wave2_06_Warehouse.png`, `Wave2_07_MilitaryTruck.png`, `Wave2_08_LivePIE.png`
- 중앙 보스 재정비 베이: `BossRig_01_Hero.png`, `BossRig_02_CloseUp.png`, `BossRig_03_TopView.png`
- 산업 폐허 전장 바닥 교체: `Ground_01_TopView.png`, `Ground_02_BossHero.png`, `Ground_03_PlayerEyeLevel.png`

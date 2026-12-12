# SECTOR-09 — TPS AOS 전장 환경 제작 최종 보고서

> **프로젝트**: `Middle_Test` (2vs2 하이퍼 TPS + AOS) | **엔진**: Unreal Engine 5.7.1 (D3D12, Lumen, Virtual Shadow Maps)
> **대상 맵**: `/Game/Maps/BattleGround` + 환경 전용 스트리밍 서브레벨 `/Game/Maps/SL_Sector09_Environment` (백업: `/Game/Maps/BattleGround_Backup`)
> **작성일**: 2026-12-07 | **제작 환경**: Unreal MCP (`UEAgent`) + Blender 5.2.2 LTS CLI

---

## 1. 작업 개요 및 핵심 성과

기존 프로토타입 상태의 `/Game/Maps/BattleGround`는 도로·포탑·본진·중앙 보스·중립 로봇 등 게임플레이 시스템은 구현되어 있었으나 내부 전장 공간이 비어 있었습니다. 본 작업에서는 **기존 게임플레이 시스템과 C++ 코드를 100% 보호**하면서 전쟁으로 폐쇄된 미래형 군수 산업 단지 콘셉트(**SECTOR-09**)의 완성도 높은 180° 회전 대칭 전장 환경을 구축하고, 멀티플레이 PIE 및 NavMesh 검증까지 완료했습니다.

| 핵심 지표 | 달성 결과 | 비고 |
|---|---|---|
| **신규 3D 모델 제작** | **30종** (필수 15 + 확장 12 + 보스 정비 베이 3) | Blender 5.2 LTS 제작, UV/법선/정리/3단계 LOD/충돌체 적용 |
| **공용 머티리얼 시스템** | **Master 2종 + MI 20종** | `M_Environment_Master`(MI 19) + 월드 정렬 전장 바닥 `M_Sector09_Ground_Master`(MI 1), 컴파일 경고 0건 |
| **배치 환경 액터 총계** | **354 액터** (`SL_Sector09_Environment`) | StaticMesh 318 + Decal 24 + VFX 10 + SpotLight 2 (원본 비파괴) |
| **대칭 정확도 (NavMesh)** | **Blue→Boss `7,600.0 cm` == Red→Boss `7,600.0 cm`** | 보스 출구 6방향 포함 오차 `0.0 cm` (완전 180° 대칭) |
| **에셋 무결성 감사** | **1,089 액터 전수 스캔 결함 0건** | Missing Material/Mesh 0, Duplicate 0, Below KillZ 0 |
| **멀티플레이 PIE 검증** | **2인 ListenServer Server/Client 동기화 PASS** | Client `1,013` StaticMesh + `ENV_BOSS_SM=14` 동기화, 신규 경고 0건 |

---

## 2. Before / After 시각 비교

| 작업 전 (Phase 0 기준선) | 작업 후 (SECTOR-09 최종 완성) |
|---|---|
| ![Before TopView](Saved/Screenshots/Phase0_TopView_Baseline.png) | ![After TopView](Saved/Screenshots/Ground_01_TopView.png) |
| ![Before BlueBase](Saved/Screenshots/Phase0_BlueBase_Baseline.png) | ![After BlueBase](Saved/Screenshots/Wave2_02_BlueBase.png) |

---

## 3. 구역별 레벨 디자인 및 결과물

### 3.1. 실측 기반 월드 좌표 및 보호 영역
- **플레이 가능 지면**: `X ∈ [-9000, +9000]`, `Y ∈ [-9000, +9000]` (`180m × 180m`, 지면 `Z = 0.0 cm`)
- **플레이어 실측 규격**: Capsule `R = 34 cm`, `H = 176 cm`, Sprint `1000 cm/s`, Dash `550 cm`, 더블 점프, 히트스캔 채널 `ECC_Visibility`
- **보호 대상(침범 0건 검증)**: 도로 6직선+4커브(반폭 `700 cm`), 본진 코어 2기, 포탑 4기(`AttackRange 2000 cm`), 미니언 스포너 4기, `PlayerStart` 4개, 중앙 보스 광장 `[-1600, +1600]²`, 중립 로봇 4기 전투 반경, 기존 코너 건물 2동.

### 3.2. 6개 구역별 구성 요약

| 구역 | 중심 좌표 (대칭 쌍) | 전술적 역할 | 주요 배치 에셋 |
|---|---|---|---|
| **A. 중립 로봇 정비소** | `(-3600,-1400)`, `(-1400,-3600)` 및 Red 대칭 | 버프 쟁탈 및 소규모 국지전 | 콘크리트 슬래브 4, 충전 패드 4, 정비 갠트리 4, 산업용 충전기 8, 전력 케이블 8, 경고 표지판 4, 방벽 8, 스파크 VFX 4 |
| **B. 폐물류 창고** | `(-3050,+2100)` / `(+3050,-2100)` | 라인↔중앙 시야 차단, 근·중거리 우회 교전 | 바닥 슬래브 4, 반파 콘크리트 벽 8, 정상 컨테이너 4, 파손 컨테이너 2, 폐지게차 2, 케이블 드럼 2, Megascans 기둥/보/잔해 20 |
| **C. 고가 플랫폼** | `(-1100,+4200)` / `(+1100,-4200)` | 제한적 고지대 저격 및 수직 기동 | 하부 개방 지지대 2, 데크 2(`Z=350cm`), 양방향 계단 4 + 매끄러운 경사 콜라이더 4, 난간 10(중앙 낙하 출구), 시야 제한 장갑판 2 |
| **D. 중앙 발전 시설 & 보스 재정비 베이** | `(0, 0)` 중앙 광장 및 외곽 `±1850~2450` | 맵 핵심 랜드마크, 대기 보스(`TITAN`) 재정비 스토리텔링 및 보스전 | **보스 도킹 패드 1, 쌍둥이 갠트리 타워 2(발코니 내향, 10.35m 아치 개방), 상부 15.5m 크레인 브릿지/유압 암 1(`NoCollision`), 방사형 전력 케이블 8, 용접 스파크 2, 작업 스포트라이트 2**, 대형 냉각 타워 4 + 증기 VFX 4, 변압기 4, 열 배출 장치 4, 배관 4, 외곽 방벽 8 |
| **E. 본진 방어 구역** | `(-7600,-7600)` / `(+7600,+7600)` | 본진 생산 코어 강조 및 진영 식별 | 대형 방폭벽 10(블루/레드 발광), 진영 표시 파일론 4, 보조 설비 8, 미니언 도로 출입구 갠트리 4, 보안 펜스 4 |
| **F. 도로 및 전초 야드** | `(±5000,±5000)` 및 도로 내측 갓길 | 도로 전진 엄폐, 측면 우회 교전 | 6×6 폐군용 수송차량 2, 폐승용차 6, 전초 야드 슬래브 2 + 컨테이너 4, 콘크리트 방벽 20, 드럼통 10, 가로등 12, 잔해 12 |

### 3.3. 구역별 스크린샷
- **Zone A (중립 로봇 정비소)**: ![Zone A](Saved/Screenshots/Wave2_05_NeutralRobotBay.png)
- **Zone B (폐물류 창고)**: ![Zone B](Saved/Screenshots/Wave2_06_Warehouse.png)
- **Zone C (고가 플랫폼)**: ![Zone C](Saved/Screenshots/Final_07_ElevatedPlatform.png)
- **Zone D (중앙 보스 재정비 베이 + 산업 폐허 바닥)**: ![Zone D Hero](Saved/Screenshots/Ground_02_BossHero.png)
- **플레이어 눈높이 전장 바닥 시점**: ![Ground EyeLevel](Saved/Screenshots/Ground_03_PlayerEyeLevel.png)
- **Zone D (중앙 보스 재정비 베이 후면 클로즈업)**: ![Zone D CloseUp](Saved/Screenshots/BossRig_02_CloseUp.png)
- **Zone D (중앙 광장 대칭 탑뷰)**: ![Zone D TopView](Saved/Screenshots/BossRig_03_TopView.png)
- **Zone E (레드팀 본진)**: ![Zone E](Saved/Screenshots/Final_03_RedBase.png)
- **Zone F (6×6 폐군용 수송차량)**: ![Zone F](Saved/Screenshots/Wave2_07_MilitaryTruck.png)
- **실시간 2인 ListenServer PIE**: ![Live PIE](Saved/Screenshots/Wave2_08_LivePIE.png)

---

## 4. 3D 모델 제작 및 최적화 명세 (총 30종)

모든 모델은 `ArtSource/Sector09/{Raw, Blender, Export}/`에 원본·작업 파일·최종 FBX를 분리 보존하고, 언리얼 엔진 임포트 후 **LOD0(100%) / LOD1(50%) / LOD2(20%)** 3단계 LOD와 맞춤형 충돌체를 적용했습니다. (전체 경로 및 수치: `AssetManifest.csv`)

| # | 모델 ID | 목표 치수 (cm) | 실측 치수 (cm) | LOD0 Tris | 예산 (Tris) | 충돌체 방식 |
|---|---|---|---|---:|---|---|
| 1 | `SM_ConcreteBarrier_A` | 250×65×110 | 250×66×110 | 228 | 500~1200 | Box |
| 2 | `SM_Container_Closed_A` | 606×244×259 | 606×244×259 | 892 | 2000~4000 | Box |
| 3 | `SM_ConcreteWall_Broken_A` | 400×30×400 | 402×36×401 | 876 | 1500~3000 | ComplexAsSimple |
| 4 | `SM_Vehicle_Sedan_Wreck_A` | 450×180×150 | 458×184×155 | 988 | 4000~8000 | 4-Hull Convex |
| 5 | `SM_CargoCrate_A` | 120×100×100 | 120×101×100 | 352 | 800~2000 | Box |
| 6 | `SM_Platform_Deck_A` | 600×400×25 | 600×400×25 | 512 | 1000~2500 | Box |
| 7 | `SM_Platform_Support_A` | 600×400×325 | 600×400×325 | 464 | 1500~3500 | ComplexAsSimple |
| 8 | `SM_IndustrialStairs_A` | 180×500×350 | 180×516×464 | 896 | 1200~2800 | 시각 `NoCollision` + 35° 경사 램프 |
| 9 | `SM_IndustrialRailing_A` | 200×10×110 | 204×10×110 | 140 | 500~1200 | Box |
| 10 | `SM_RobotChargingPad_A` | 400×400×25 | 400×400×27 | 564 | 2000~4000 | Box |
| 11 | `SM_RobotMaintenanceGantry_A` | 450×180×450 | 450×186×450 | 768 | 4000~9000 | ComplexAsSimple |
| 12 | `SM_ReactorCoolingUnit_A` | 300×300×450 | 300×300×450 | 1,488 | 5000~10000 | 10-DOP Z |
| 13 | `SM_BlastWall_A` | 400×50×240 | 400×50×240 | 376 | 800~2000 | Box |
| 14 | `SM_ConcreteRubble_A` | 100×80×35 | 102×76×41 | 412 | 500~1500 | **NoCollision** |
| 15 | `SM_IndustrialBarrel_A` | 60×60×90 | 61×61×90 | 436 | 500~1200 | 10-DOP Z |
| 16 | `SM_IndustrialCharger_A` | 100×80×220 | 103×80×221 | 316 | 1000~2500 | Box |
| 17 | `SM_PowerCable_A` | 320×45×12 | 326×45×12 | 328 | 300~1000 | **NoCollision** |
| 18 | `SM_WarningSign_A` | 80×15×180 | 80×28×178 | 136 | 300~800 | Box |
| 19 | `SM_Forklift_Wreck_A` | 300×120×220 | 284×128×220 | 548 | 1500~3500 | 4-Hull Convex |
| 20 | `SM_Container_Damaged_A` | 606×244×259 | 684×298×259 | 492 | 2000~4500 | ComplexAsSimple |
| 21 | `SM_Transformer_A` | 250×180×230 | 250×180×230 | 1,048 | 2000~4500 | Box |
| 22 | `SM_HeatVent_A` | 180×180×220 | 181×180×230 | 264 | 1000~2500 | Box |
| 23 | `SM_MilitaryTruck_Wreck_A` | 600×240×280 | 604×250×278 | 1,076 | 3500~8000 | 4-Hull Convex |
| 24 | `SM_SecurityFence_A` | 300×15×200 | 300×38×210 | 332 | 500~1500 | Box |
| 25 | `SM_CableDrum_A` | 120×100×120 | 120×97×120 | 772 | 600~1500 | Box |
| 26 | `SM_FactionPanel_A` | 150×24×220 | 150×52×222 | 296 | 500~1200 | Box |
| 27 | `SM_ConcretePad_A` | 600×600×14 | 600×600×13 | 268 | 300~800 | Box |
| 28 | `SM_BossDockingPad_A` | 1100×1100×12 | 1100×1100×14 | 552 | 1500~4000 | **NoCollision** (바닥 밀착 턴테이블) |
| 29 | `SM_BossRig_Tower_A` | 360×260×920 | 407×288×937 | 784 | 2500~6000 | Box (중앙 10.35m 개방) |
| 30 | `SM_BossRig_Bridge_A` | 460×1540×380 | 361×1550×445 | 1,440 | 3000~7000 | **NoCollision** (보스 상부 기동 보호) |

---

## 5. 검증 결과 및 이슈 해결 기록

### 5.1. 실제 검증 통과 항목 (`VERIFIED`)
- **에셋 무결성 (`audit_level_actors`, 1,089 액터)**: `actor_missing_material: 0`, `actor_missing_mesh: 0`, `actor_duplicate: 0`, `actor_below_kill_z: 0`.
- **총기 트레이스(`ECC_Visibility`) 및 보스 기동 여유**: 보스 중심(`Z=250`) 전방·후방·대각선·상부(+Z 1100cm) 5방향 레이캐스트 **전원 `CLEAR`**, 플랫폼 하부(`Z=120`) 및 도로 중앙(`Z=80`) 통과 `null`, 도킹 패드/상부 브릿지/장식 잔해/케이블 `NoCollision` 100%.
- **NavMesh 경로 및 대칭성**: Top/Bot 도로 풀 경로(`10,981.9 cm` / `11,014.5 cm`), **Blue Base → Boss (`7,600.0 cm`) == Red Base → Boss (`7,600.0 cm`)**, 보스 출구 6방향(`±X 1400cm`, `±Y 1510cm`, `NE/SW 1697.1cm`) 및 고가 플랫폼 양측 계단 → 데크(`Z=360`) 모두 **`VALID_FULL`**.
- **2인 ListenServer PIE 실측**: Server(`1,108` 액터)·Client(`1,093` 액터) 무결성 0건, 양측 `StaticMeshActor 1,013개`(`ENV_BOSS_SM=14` 포함) 동기화, `Central_SiegeBoss @ (0.0, 0.0, 314.0)` 충돌 밀림 없음, Wave 2 미니언 48/48기 `400.0 cm/s` 주행 검증 포함, 신규 Warning/Error **0건**.

### 5.2. 작업 중 수정 완료한 결함
1. **VirtualTexture 샘플러 충돌** → `M_Environment_Master` 및 `MI_*` 19종을 Non-VT PBR 텍스처로 통일하여 컴파일 경고 `0건` 달성.
2. **1차 시각 검수 결함 4건** → 계단 역방향(`180°` 반전), 정비 갠트리 측면 회전(`+90°`) 및 충전기 과발광 해소, 창고-냉각탑 간섭 재배치 및 어두운 먼지 파티클 제거, 가로등 스케일(`0.38`) 보정.
3. **고가 플랫폼 계단 NavMesh 단절** → 시각 계단 `NoCollision` + 비가시 `35°` 매끄러운 경사 콜라이더로 `PARTIAL → VALID_FULL` 해결.
4. **중앙 보스 스포트라이트 과노출 보정** → 초기 `18,000 lm` 2기 중첩 시 보스 전면·도킹 패드 하이라이트 포화를 `4,200 lm` 웜 앰버로 조정하여 금속 질감과 발광 코어 대비 확보.
5. **잔디 바닥 톤 불일치 개선** → `Terrain/Ground` 324개 타일의 녹색 잔디(`Ground03-basecolor`)를 월드 좌표 기반 2레이어(건조 자갈·먼지 + 노후 콘크리트) 매크로 블렌딩 머티리얼(`M_Sector09_Ground_Master` / `MI_Ground_Sector09_Industrial`)로 교체하여 10m 타일 이음매 없는 전장 지면을 완성하고 2인 PIE 동기화(324/324) 검증 완료.

### 5.3. 수동 플레이 확인 권장 항목 (`UNVERIFIED`)
- PIE에서 플레이어 직접 조작(WASD/Sprint/Slide/Dash/Double Jump) 시 계단 주행 감각 및 TPS 카메라 벽면 클리핑 체감 확인.
- 1분 이상 실전 교전 풀 사이클(포탑 → 중립 로봇 버프 → 중앙 보스 전투/리쉬 복귀) 및 포커스 상태 `Stat Unit` / `Stat GPU` 프레임 실측.

---

## 6. 관련 산출물 파일 목록
- `MapAnalysis.md` — Phase 0 프로젝트/맵 실측 분석
- `EnvironmentPlacement.md` — 6개 구역 상세 배치 명세
- `ValidationReport.md` — 최적화 및 검증 상세 로그
- `AssetManifest.csv` — 30종 에셋 정량 매니페스트
- `ArtSource/Sector09/TripoPrompts.md` — 추후 Tripo 교체용 프롬프트 라이브러리
- `ArtSource/Sector09/{sector09_layout.py, generate_sector09_assets.py, generate_sector09_wave2.py, generate_sector09_boss_rig.py}` — 자동화 제작 및 검증 스크립트

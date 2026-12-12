# SECTOR-09 — Tripo / Text-to-3D Replacement Prompts

> 현재 작업 세션에서는 유료 크레딧 소모 방지 및 Blender MCP 미연결 상태에 따라 15종 필수 모델을 모두 **Blender 5.2 LTS에서 직접 제작/최적화/UCX 충돌체 생성/FBX 임포트**하여 프로젝트가 즉시 완성 및 플레이 가능하도록 구성했습니다.
> 추후 유기적 파손 형태(폐승용차, 파손 벽, 잔해 등)를 Tripo로 교체하고자 할 때 아래 프롬프트를 그대로 사용하고 `ArtSource/Sector09/Raw/`에 저장한 뒤 Blender 후처리 파이프라인을 거치면 동일 에셋명으로 즉시 교체(Reimport)할 수 있습니다.

## 공통 스타일 프롬프트
```
Realistic game-ready 3D environment prop for a war-damaged futuristic military industrial district. Semi-realistic post-apocalyptic science fiction aesthetic, functional industrial design, dark gunmetal steel, desaturated gray concrete, subtle rust, chipped paint, scratches and believable surface wear. Realistic proportions, clean readable silhouette, physically based materials, restrained details. Single isolated asset, complete geometry from all sides, no environment, no ground plane, no pedestal, no characters, no text, no logo, no floating components, no smoke, no fire, no particle effects.
```

## 교체 권장 모델 5종
1. **`SM_Vehicle_Sedan_Wreck_A`** (450×180×150 cm, LOD0: 4,000~8,000 tris)
   - Prompt: `Wrecked futuristic military-civilian utility sedan, dented hood, shattered empty window frames, rusted dark matte chassis, flat weathered tires, realistic 4.5m x 1.8m x 1.5m proportions.` + 공통 프롬프트
2. **`SM_ConcreteWall_Broken_A`** (400×30×400 cm, LOD0: 1,500~3,000 tris)
   - Prompt: `War-damaged industrial reinforced concrete wall section with diagonal shell-blast breach on upper corner, chipped concrete edges, bent exposed steel rebar rods, 4m wide x 0.3m thick x 4m tall.` + 공통 프롬프트
3. **`SM_RobotMaintenanceGantry_A`** (450×180×450 cm, LOD0: 4,000~9,000 tris)
   - Prompt: `Heavy futuristic military robot maintenance gantry frame, twin dark gunmetal steel A-frame towers, overhead service truss with hydraulic repair arms and hazard stripe trim, 4.5m wide x 1.8m deep x 4.5m tall.` + 공통 프롬프트
4. **`SM_ReactorCoolingUnit_A`** (300×300×450 cm, LOD0: 5,000~10,000 tris)
   - Prompt: `Large futuristic military power-plant reactor cooling tower unit, armored octagonal base, cylindrical finned heat exchanger core, external steel coolant pipes, top exhaust turbine shroud, 3m x 3m x 4.5m tall.` + 공통 프롬프트
5. **`SM_ConcreteRubble_A`** (100×80×35 cm, LOD0: 500~1,500 tris)
   - Prompt: `Cluster of broken weathered concrete slabs, chunks, gravel pile and protruding rusty rebar fragments, low profile 1m x 0.8m x 0.35m.` + 공통 프롬프트

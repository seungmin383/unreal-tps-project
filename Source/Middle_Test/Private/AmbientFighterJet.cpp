#include "AmbientFighterJet.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	void ConfigureAmbientMeshComponent(UStaticMeshComponent* Comp)
	{
		if (Comp == nullptr)
		{
			return;
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetCastShadow(false);
		Comp->bReceivesDecals = false;
		Comp->bAffectDistanceFieldLighting = false;
		Comp->SetRenderCustomDepth(false);
	}
}

AAmbientFighterJet::AAmbientFighterJet()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicates(false);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	JetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JetMesh"));
	JetMesh->SetupAttachment(RootScene);
	ConfigureAmbientMeshComponent(JetMesh);

	AfterburnerLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AfterburnerLeft"));
	AfterburnerLeft->SetupAttachment(JetMesh);
	ConfigureAmbientMeshComponent(AfterburnerLeft);

	AfterburnerRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AfterburnerRight"));
	AfterburnerRight->SetupAttachment(JetMesh);
	ConfigureAmbientMeshComponent(AfterburnerRight);

	ContrailLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ContrailLeft"));
	ContrailLeft->SetupAttachment(JetMesh);
	ConfigureAmbientMeshComponent(ContrailLeft);

	ContrailRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ContrailRight"));
	ContrailRight->SetupAttachment(JetMesh);
	ConfigureAmbientMeshComponent(ContrailRight);

	FlybyAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("FlybyAudio"));
	FlybyAudio->SetupAttachment(RootScene);
	FlybyAudio->bAutoActivate = false;
	FlybyAudio->bAllowSpatialization = true;
	FlybyAudio->bOverrideAttenuation = true;
	FlybyAudio->AttenuationOverrides.bAttenuate = true;
	FlybyAudio->AttenuationOverrides.bSpatialize = true;
	FlybyAudio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	FlybyAudio->AttenuationOverrides.AttenuationShapeExtents = FVector(6500.f, 0.f, 0.f);
	FlybyAudio->AttenuationOverrides.FalloffDistance = 42000.f;
}

void AAmbientFighterJet::BeginPlay()
{
	Super::BeginPlay();

	// Load Tripo-generated stealth fighter jet StaticMesh (18m real-world scale, +X forward, +Z up)
	if (UStaticMesh* FighterSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Ambient/FighterJet/SM_AmbientFighterJet.SM_AmbientFighterJet")))
	{
		JetMesh->SetStaticMesh(FighterSM);
	}

	// Setup twin glowing afterburner thruster cones at the exact rear nozzles (-830 cm rear, Y=+-105 cm, Z=+16 cm)
	if (UStaticMesh* ConeSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")))
	{
		AfterburnerLeft->SetStaticMesh(ConeSM);
		AfterburnerRight->SetStaticMesh(ConeSM);

		// Pitch +90 maps local +Z (cone tip) to -X (backward behind nozzle)
		AfterburnerLeft->SetRelativeLocationAndRotation(FVector(-1085.f, -106.f, 16.f), FRotator(90.f, 0.f, 0.f));
		AfterburnerLeft->SetRelativeScale3D(FVector(0.92f, 0.92f, 5.2f));

		AfterburnerRight->SetRelativeLocationAndRotation(FVector(-1085.f, 106.f, 16.f), FRotator(90.f, 0.f, 0.f));
		AfterburnerRight->SetRelativeScale3D(FVector(0.92f, 0.92f, 5.2f));

		if (UMaterialInterface* ABMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Ambient/M_VFX_JetAfterburner.M_VFX_JetAfterburner")))
		{
			AfterburnerMID = UMaterialInstanceDynamic::Create(ABMat, this);
			AfterburnerLeft->SetMaterial(0, AfterburnerMID);
			AfterburnerRight->SetMaterial(0, AfterburnerMID);
		}
	}

	// Setup twin wingtip vapor contrails trailing 52m behind wingtips (X=-472, Y=+-575, Z=+27)
	if (UStaticMesh* CylSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		ContrailLeft->SetStaticMesh(CylSM);
		ContrailRight->SetStaticMesh(CylSM);

		ContrailLeft->SetRelativeLocationAndRotation(FVector(-3050.f, -575.f, 27.f), FRotator(90.f, 0.f, 0.f));
		ContrailLeft->SetRelativeScale3D(FVector(0.26f, 0.26f, 52.f));

		ContrailRight->SetRelativeLocationAndRotation(FVector(-3050.f, 575.f, 27.f), FRotator(90.f, 0.f, 0.f));
		ContrailRight->SetRelativeScale3D(FVector(0.26f, 0.26f, 52.f));

		if (UMaterialInterface* CTMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Ambient/M_VFX_JetContrail.M_VFX_JetContrail")))
		{
			ContrailMID = UMaterialInstanceDynamic::Create(CTMat, this);
			ContrailLeft->SetMaterial(0, ContrailMID);
			ContrailRight->SetMaterial(0, ContrailMID);
		}
	}

	PhaseSeed = FMath::FRandRange(0.f, 6.28318f);
}

void AAmbientFighterJet::InitFlightPath(
	const FVector& InStart,
	const FVector& InControl,
	const FVector& InEnd,
	float InDuration,
	float InExtraBankDeg,
	float InScale,
	bool bInEnableAudio,
	float InNightFactor)
{
	StartPos = InStart;
	ControlPos = InControl;
	EndPos = InEnd;
	FlightDuration = FMath::Max(3.0f, InDuration);
	ExtraBankDeg = InExtraBankDeg;
	NightFactor = FMath::Clamp(InNightFactor, 0.f, 1.f);
	bAudioEnabled = bInEnableAudio;
	ElapsedTime = 0.f;
	bInitialized = true;

	SetActorScale3D(FVector(FMath::Clamp(InScale, 0.35f, 1.85f)));

	// Place immediately at start with initial heading
	UpdateFlightTransform(0.f, 0.016f);

	// Start subtle jet turbine flyby roar (only on formation leader)
	if (bAudioEnabled && FlybyAudio != nullptr)
	{
		if (USoundBase* JetSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Asset/StarterContent/Audio/Steam01_Cue.Steam01_Cue")))
		{
			FlybyAudio->SetSound(JetSound);
			FlybyAudio->SetVolumeMultiplier(0.01f);
			FlybyAudio->SetPitchMultiplier(0.95f);
			FlybyAudio->Play(FMath::FRandRange(0.f, 1.5f));
		}
	}
}

void AAmbientFighterJet::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bInitialized)
	{
		return;
	}

	ElapsedTime += DeltaTime;
	const float Alpha = ElapsedTime / FlightDuration;
	if (Alpha >= 1.0f)
	{
		if (FlybyAudio != nullptr && FlybyAudio->IsPlaying())
		{
			FlybyAudio->Stop();
		}
		Destroy();
		return;
	}

	UpdateFlightTransform(Alpha, DeltaTime);
}

void AAmbientFighterJet::UpdateFlightTransform(float Alpha, float DeltaTime)
{
	const float T = FMath::Clamp(Alpha, 0.f, 1.f);
	const float OneMinusT = 1.f - T;

	// Quadratic Bezier position, velocity (tangent), and acceleration (curvature)
	const FVector Pos = (OneMinusT * OneMinusT) * StartPos
		+ (2.f * OneMinusT * T) * ControlPos
		+ (T * T) * EndPos;

	const FVector Vel = (2.f * OneMinusT) * (ControlPos - StartPos)
		+ (2.f * T) * (EndPos - ControlPos);

	const FVector Accel = 2.f * (EndPos - 2.f * ControlPos + StartPos);

	const FVector Fwd = Vel.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	FRotator BaseRot = Fwd.Rotation();

	// Compute aerodynamic bank roll from lateral turn acceleration + subtle patrol sway
	const FVector RightVec = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal();
	const float LateralCurvature = FVector::DotProduct(Accel, RightVec) / FMath::Max(1.f, Vel.Size());
	const float SwayBank = FMath::Sin(ElapsedTime * 0.85f + PhaseSeed) * 8.f;
	const float TargetRoll = FMath::Clamp(LateralCurvature * 28.f + ExtraBankDeg + SwayBank, -44.f, 44.f);

	CurrentRollDeg = (ElapsedTime <= KINDA_SMALL_NUMBER)
		? TargetRoll
		: FMath::FInterpTo(CurrentRollDeg, TargetRoll, DeltaTime, 2.8f);

	BaseRot.Roll = CurrentRollDeg;

	SetActorLocationAndRotation(Pos, BaseRot);
	UpdateVFXAndAudio(T, Pos, Vel / FlightDuration);
}

void AAmbientFighterJet::UpdateVFXAndAudio(float Alpha, const FVector& WorldPos, const FVector& WorldVel)
{
	// 1. Dynamic afterburner throttle pulse (more vivid at night)
	if (AfterburnerMID != nullptr)
	{
		const float Pulse = 0.88f + 0.16f * FMath::Sin(ElapsedTime * 19.f + PhaseSeed);
		const float NightBoost = FMath::Lerp(1.0f, 1.55f, NightFactor);
		AfterburnerMID->SetScalarParameterValue(TEXT("Intensity"), Pulse * NightBoost);
	}

	// 2. Smooth contrail fade-in / fade-out near horizon boundaries
	if (ContrailMID != nullptr)
	{
		const float HorizonFade = FMath::SmoothStep(0.0f, 0.14f, Alpha) * FMath::SmoothStep(1.0f, 0.84f, Alpha);
		const float BaseOpacity = FMath::Lerp(0.44f, 0.20f, NightFactor);
		ContrailMID->SetScalarParameterValue(TEXT("OpacityScale"), BaseOpacity * HorizonFade);
	}

	// 3. Doppler-shifted ambient jet flyby roar relative to local player camera
	if (bAudioEnabled && FlybyAudio != nullptr && FlybyAudio->IsPlaying())
	{
		const float HorizonEnv = FMath::SmoothStep(0.0f, 0.18f, Alpha) * FMath::SmoothStep(1.0f, 0.78f, Alpha);
		float DopplerPitch = 0.78f;
		float DistGain = 1.0f;

		if (UWorld* World = GetWorld())
		{
			if (const APlayerController* PC = World->GetFirstPlayerController())
			{
				FVector CamLoc = FVector::ZeroVector;
				FRotator CamRot = FRotator::ZeroRotator;
				PC->GetPlayerViewPoint(CamLoc, CamRot);

				const FVector ToCam = CamLoc - WorldPos;
				const float Dist = ToCam.Size();
				const FVector DirToCam = ToCam / FMath::Max(1.f, Dist);
				const FVector VelDir = WorldVel.GetSafeNormal();

				// +1 when flying straight toward player, -1 when receding away
				const float ApproachDot = FVector::DotProduct(VelDir, DirToCam);
				DopplerPitch = FMath::Lerp(0.56f, 1.04f, (ApproachDot + 1.f) * 0.5f);
				DistGain = FMath::Clamp(1.f - ((Dist - 9500.f) / 32000.f), 0.08f, 1.0f);
			}
		}

		FlybyAudio->SetPitchMultiplier(DopplerPitch);
		FlybyAudio->SetVolumeMultiplier(0.30f * HorizonEnv * DistGain);
	}
}

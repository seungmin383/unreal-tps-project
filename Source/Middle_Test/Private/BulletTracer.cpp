#include "BulletTracer.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ABulletTracer::ABulletTracer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	bReplicates = false;
	SetActorEnableCollision(false);

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	TracerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TracerMesh"));
	TracerMesh->SetupAttachment(RootScene);
	TracerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TracerMesh->SetCastShadow(false);
	TracerMesh->SetReceivesDecals(false);
	TracerMesh->bCastDynamicShadow = false;
	TracerMesh->bCastStaticShadow = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		TracerMesh->SetStaticMesh(CylinderFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TracerMatFinder(
		TEXT("/Game/Asset/Effects/M_BulletTracer_Hitscan.M_BulletTracer_Hitscan"));
	if (TracerMatFinder.Succeeded())
	{
		BaseTracerMaterial = TracerMatFinder.Object;
		TracerMesh->SetMaterial(0, BaseTracerMaterial);
	}

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(RootScene);
	MuzzleLight->SetCastShadows(false);
	MuzzleLight->SetAttenuationRadius(260.f);
	MuzzleLight->SetSourceRadius(6.f);
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetVisibility(false);
}

void ABulletTracer::InitTracer(
	const FVector& InStart,
	const FVector& InEnd,
	const FLinearColor& InTracerColor,
	const FLinearColor& InCoreColor,
	float InSpeed,
	float InMaxLength,
	float InRadius,
	float InEmissiveIntensity,
	float InFadeDuration,
	bool bInStaticLingeringLine,
	bool bInEnableMuzzleLight)
{
	StartPos = InStart;
	EndPos = InEnd;

	const FVector Delta = EndPos - StartPos;
	TotalDistance = Delta.Size();
	if (TotalDistance < 25.f)
	{
		Destroy();
		return;
	}

	TravelDir = Delta / TotalDistance;
	BeamOrientation = FRotationMatrix::MakeFromZ(TravelDir).ToQuat();

	Speed = FMath::Max(1000.f, InSpeed);
	MaxLength = FMath::Max(40.f, InMaxLength);
	Radius = FMath::Max(0.25f, InRadius);
	EmissiveIntensity = FMath::Max(0.1f, InEmissiveIntensity);
	FadeDuration = FMath::Max(0.02f, InFadeDuration);
	bStaticLingeringLine = bInStaticLingeringLine;
	ElapsedTime = 0.f;
	bInitialized = true;

	SetActorLocation(StartPos);

	if (BaseTracerMaterial == nullptr)
	{
		BaseTracerMaterial = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Asset/Effects/M_BulletTracer_Hitscan.M_BulletTracer_Hitscan"));
	}

	if (TracerMesh != nullptr && BaseTracerMaterial != nullptr)
	{
		TracerMID = UMaterialInstanceDynamic::Create(BaseTracerMaterial, this);
		if (TracerMID != nullptr)
		{
			TracerMID->SetVectorParameterValue(TEXT("TracerColor"), InTracerColor);
			TracerMID->SetVectorParameterValue(TEXT("CoreColor"), InCoreColor);
			TracerMID->SetScalarParameterValue(TEXT("EmissiveIntensity"), EmissiveIntensity);
			TracerMID->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
			TracerMID->SetScalarParameterValue(TEXT("TailPower"), bStaticLingeringLine ? 0.35f : 0.65f);
			TracerMesh->SetMaterial(0, TracerMID);
		}
	}

	if (MuzzleLight != nullptr)
	{
		if (bInEnableMuzzleLight && !bStaticLingeringLine)
		{
			MuzzleLight->SetWorldLocation(StartPos);
			MuzzleLight->SetLightColor(InTracerColor);
			MuzzleLight->SetIntensity(MuzzleLightMaxIntensity);
			MuzzleLight->SetVisibility(true);
		}
		else
		{
			MuzzleLight->SetIntensity(0.f);
			MuzzleLight->SetVisibility(false);
		}
	}

	// Instant hitscan flash: span the full muzzle-to-impact line immediately on the fire frame
	UpdateSegmentVisual(0.f, TotalDistance, Radius, 1.0f);

	// Failsafe lifespan in case anything stalls
	SetLifeSpan(FMath::Clamp(FadeDuration + 0.15f, 0.12f, 1.5f));
}

void ABulletTracer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bInitialized)
	{
		Destroy();
		return;
	}

	ElapsedTime += DeltaTime;

	// Decay brief muzzle flash light
	if (MuzzleLight != nullptr && MuzzleLight->IsVisible())
	{
		const float LightAlpha = 1.0f - FMath::Clamp(ElapsedTime / MuzzleLightDuration, 0.f, 1.f);
		if (LightAlpha <= 0.01f)
		{
			MuzzleLight->SetIntensity(0.f);
			MuzzleLight->SetVisibility(false);
		}
		else
		{
			MuzzleLight->SetIntensity(MuzzleLightMaxIntensity * LightAlpha * LightAlpha);
		}
	}

	const float Progress = FMath::Clamp(ElapsedTime / FadeDuration, 0.f, 1.f);
	const float Alpha = 1.0f - Progress;
	if (Alpha <= 0.01f)
	{
		Destroy();
		return;
	}

	const float SmoothAlpha = bStaticLingeringLine ? (Alpha * Alpha) : FMath::Pow(Alpha, 1.25f);
	if (bStaticLingeringLine)
	{
		// Gently thin and fade the lingering sniper vapor trail
		const float DynamicRadius = Radius * FMath::Lerp(0.30f, 1.0f, Alpha);
		UpdateSegmentVisual(0.f, TotalDistance, DynamicRadius, SmoothAlpha);
		return;
	}

	// Instant hitscan flash: crisp full-span glow that clears forward from muzzle toward impact
	const float TailDist = TotalDistance * (Progress * Progress * 0.65f);
	const float DynamicRadius = Radius * FMath::Lerp(0.35f, 1.0f, Alpha);
	UpdateSegmentVisual(TailDist, TotalDistance, DynamicRadius, SmoothAlpha);
}

void ABulletTracer::UpdateSegmentVisual(float TailDist, float HeadDist, float CurrentRadius, float CurrentOpacity)
{
	if (TracerMesh == nullptr)
	{
		return;
	}

	const float SegLen = FMath::Max(4.f, HeadDist - TailDist);
	const FVector TailPos = StartPos + TravelDir * TailDist;
	const FVector HeadPos = StartPos + TravelDir * HeadDist;
	const FVector MidPos = (TailPos + HeadPos) * 0.5f;

	// /Engine/BasicShapes/Cylinder has height=100cm (Z: -50..+50) and radius=50cm
	const float ScaleXY = FMath::Max(0.002f, CurrentRadius / 50.f);
	const float ScaleZ = FMath::Max(0.02f, SegLen / 100.f);

	TracerMesh->SetWorldLocationAndRotation(MidPos, BeamOrientation);
	TracerMesh->SetWorldScale3D(FVector(ScaleXY, ScaleXY, ScaleZ));

	if (TracerMID != nullptr)
	{
		TracerMID->SetScalarParameterValue(TEXT("Opacity"), FMath::Clamp(CurrentOpacity, 0.f, 1.f));
	}
}

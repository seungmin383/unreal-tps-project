#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BulletTracer.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class MIDDLE_TEST_API ABulletTracer : public AActor
{
	GENERATED_BODY()

public:
	ABulletTracer();

	virtual void Tick(float DeltaTime) override;

	/**
	 * Initializes a high-speed streaking tracer or a thin lingering vapor trail
	 * between InStart (muzzle) and InEnd (hit / max-range point).
	 */
	void InitTracer(
		const FVector& InStart,
		const FVector& InEnd,
		const FLinearColor& InTracerColor,
		const FLinearColor& InCoreColor,
		float InSpeed = 22000.f,
		float InMaxLength = 700.f,
		float InRadius = 1.35f,
		float InEmissiveIntensity = 22.f,
		float InFadeDuration = 0.06f,
		bool bInStaticLingeringLine = false,
		bool bInEnableMuzzleLight = true
	);

protected:
	void UpdateSegmentVisual(float TailDist, float HeadDist, float CurrentRadius, float CurrentOpacity);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tracer")
	USceneComponent* RootScene = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tracer")
	UStaticMeshComponent* TracerMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tracer")
	UPointLightComponent* MuzzleLight = nullptr;

	UPROPERTY()
	UMaterialInterface* BaseTracerMaterial = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* TracerMID = nullptr;

	FVector StartPos = FVector::ZeroVector;
	FVector EndPos = FVector::ZeroVector;
	FVector TravelDir = FVector::ForwardVector;
	FQuat BeamOrientation = FQuat::Identity;

	float TotalDistance = 0.f;
	float Speed = 22000.f;
	float MaxLength = 700.f;
	float Radius = 1.35f;
	float EmissiveIntensity = 22.f;
	float FadeDuration = 0.06f;
	float ElapsedTime = 0.f;
	float MuzzleLightDuration = 0.045f;
	float MuzzleLightMaxIntensity = 2800.f;

	bool bStaticLingeringLine = false;
	bool bInitialized = false;
};

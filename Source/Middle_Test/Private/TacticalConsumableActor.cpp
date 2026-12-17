#include "TacticalConsumableActor.h"

#include "ArmoryCatalog.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "RobotMinion.h"
#include "TPSAOSFeel.h"
#include "TPS_Player.h"
#include "TeamInterface.h"

ATacticalConsumableActor::ATacticalConsumableActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(24.f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = CollisionSphere;

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(RootComponent);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SmokeCloudOuter = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SmokeCloudOuter"));
	SmokeCloudOuter->SetupAttachment(RootComponent);
	SmokeCloudOuter->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SmokeCloudOuter->SetVisibility(false);

	SmokeCloudInner = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SmokeCloudInner"));
	SmokeCloudInner->SetupAttachment(RootComponent);
	SmokeCloudInner->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SmokeCloudInner->SetVisibility(false);

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(RootComponent);
	BeaconLight->SetRelativeLocation(FVector(0.f, 0.f, 36.f));
	BeaconLight->SetIntensity(0.f);
	BeaconLight->SetAttenuationRadius(260.f);
	BeaconLight->SetCastShadows(false);

	if (UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		SmokeCloudOuter->SetStaticMesh(SphereMesh);
		SmokeCloudInner->SetStaticMesh(SphereMesh);
	}
}

void ATacticalConsumableActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATacticalConsumableActor, ConsumableType);
	DOREPLIFETIME(ATacticalConsumableActor, OwnerTeam);
	DOREPLIFETIME(ATacticalConsumableActor, bEffectDeployed);
	DOREPLIFETIME(ATacticalConsumableActor, EffectValue);
	DOREPLIFETIME(ATacticalConsumableActor, EffectDuration);
	DOREPLIFETIME(ATacticalConsumableActor, SensorHP);
}

void ATacticalConsumableActor::BeginPlay()
{
	Super::BeginPlay();
	SetupVisualForType();
}

void ATacticalConsumableActor::OnRep_ConsumableType()
{
	SetupVisualForType();
}

void ATacticalConsumableActor::InitConsumable(EConsumableType InType, ETeamType InTeam, AController* InInstigator,
                                              const FVector& InThrowVelocity, float InEffectValue, float InDuration)
{
	ConsumableType = InType;
	OwnerTeam = InTeam;
	InstigatorController = InInstigator;
	ProjectileVelocity = InThrowVelocity;
	EffectValue = InEffectValue;
	EffectDuration = InDuration;
	SensorHP = 40.f;

	if (InType == EConsumableType::ReconSensor)
	{
		bProjectileGrounded = true;
		bEffectDeployed = true;
		FuseDelay = 0.f;
		SetLifeSpan(FMath::Max(5.f, InDuration));
		Multicast_OnEffectDeployed(GetActorLocation());
	}
	else if (InType == EConsumableType::FragGrenade)
	{
		FuseDelay = 1.4f;
		SetLifeSpan(3.5f);
	}
	else if (InType == EConsumableType::SmokeGrenade)
	{
		FuseDelay = 0.9f;
		SetLifeSpan(InDuration + 2.5f);
	}
	else if (InType == EConsumableType::EMPGrenade)
	{
		FuseDelay = 1.0f;
		SetLifeSpan(3.0f);
	}

	SetupVisualForType();
}

void ATacticalConsumableActor::SetupVisualForType()
{
	if (ItemMesh == nullptr) return;
	if (const FArmoryCatalogItem* Item = FArmoryCatalog::FindConsumableItem(ConsumableType))
	{
		if (!Item->MeshPath.IsEmpty())
		{
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Item->MeshPath))
			{
				ItemMesh->SetStaticMesh(Mesh);
			}
		}
	}

	if (ConsumableType == EConsumableType::ReconSensor)
	{
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		if (BeaconLight != nullptr)
		{
			BeaconLight->SetLightColor((OwnerTeam == ETeamType::Blue) ? FLinearColor(0.2f, 0.8f, 1.f) : FLinearColor(1.f, 0.25f, 0.2f));
			BeaconLight->SetIntensity(900.f);
		}
	}
	else
	{
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ATacticalConsumableActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	if (World == nullptr) return;

	// Server-driven ballistic throw arc with bounce on floor/walls
	if (HasAuthority() && !bProjectileGrounded && !bEffectDeployed)
	{
		ProjectileVelocity.Z -= 1480.f * DeltaTime;
		const FVector CurLoc = GetActorLocation();
		const FVector NextLoc = CurLoc + ProjectileVelocity * DeltaTime;

		FHitResult Hit;
		FCollisionQueryParams QP;
		QP.AddIgnoredActor(this);
		if (InstigatorController.IsValid() && InstigatorController->GetPawn() != nullptr)
		{
			QP.AddIgnoredActor(InstigatorController->GetPawn());
		}

		if (World->LineTraceSingleByChannel(Hit, CurLoc, NextLoc, ECC_Visibility, QP))
		{
			SetActorLocation(Hit.ImpactPoint + Hit.ImpactNormal * 12.f);
			if (Hit.ImpactNormal.Z > 0.65f && ProjectileVelocity.Size() < 260.f)
			{
				ProjectileVelocity = FVector::ZeroVector;
				bProjectileGrounded = true;
			}
			else
			{
				ProjectileVelocity = FMath::GetReflectionVector(ProjectileVelocity, Hit.ImpactNormal) * 0.42f;
			}
		}
		else
		{
			SetActorLocation(NextLoc);
		}
	}

	if (HasAuthority() && !bEffectDeployed)
	{
		FuseElapsed += DeltaTime;
		if (FuseElapsed >= FuseDelay)
		{
			DeployEffectServer();
		}
	}

	if (bEffectDeployed)
	{
		DeployedElapsed += DeltaTime;
		if (ConsumableType == EConsumableType::SmokeGrenade && SmokeCloudOuter != nullptr && SmokeCloudInner != nullptr)
		{
			const float Expand = FMath::InterpEaseOut(0.15f, 1.0f, FMath::Clamp(DeployedElapsed / 0.85f, 0.f, 1.f), 2.2f);
			const float FadeOut = (DeployedElapsed > EffectDuration - 1.2f)
				? FMath::Clamp((EffectDuration - DeployedElapsed) / 1.2f, 0.f, 1.f)
				: 1.f;
			const float RadiusScale = (EffectValue / 50.f) * Expand * FMath::Max(0.05f, FadeOut);
			SmokeCloudOuter->SetRelativeScale3D(FVector(RadiusScale, RadiusScale, RadiusScale * 0.72f));
			SmokeCloudInner->SetRelativeScale3D(FVector(RadiusScale * 0.82f, RadiusScale * 0.82f, RadiusScale * 0.62f));
			SmokeCloudOuter->AddLocalRotation(FRotator(0.f, 16.f * DeltaTime, 0.f));
			SmokeCloudInner->AddLocalRotation(FRotator(0.f, -22.f * DeltaTime, 0.f));
		}
		else if (ConsumableType == EConsumableType::ReconSensor && BeaconLight != nullptr)
		{
			const float Pulse = 500.f + 500.f * FMath::Sin(DeployedElapsed * 5.0f);
			BeaconLight->SetIntensity(Pulse);
		}
	}
}

void ATacticalConsumableActor::DeployEffectServer()
{
	if (!HasAuthority() || bEffectDeployed || GetWorld() == nullptr) return;
	bEffectDeployed = true;
	bProjectileGrounded = true;
	const FVector Loc = GetActorLocation();

	if (ConsumableType == EConsumableType::FragGrenade)
	{
		constexpr float FragRadius = 480.f;
		const float MaxDmg = FMath::Max(20.f, EffectValue);
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			AActor* Act = *It;
			if (Act == nullptr || Act == this) continue;
			const bool bIsPlayer = Act->IsA<ATPS_Player>();
			const bool bIsMinion = Act->IsA<ARobotMinion>();
			if (!bIsPlayer && !bIsMinion) continue;

			const ETeamType TargetTeam = TPSAOSTeamUtils::GetActorTeam(Act);
			if (TargetTeam == OwnerTeam || (TargetTeam != ETeamType::Blue && TargetTeam != ETeamType::Red)) continue;

			const float Dist = FVector::Dist(Loc, Act->GetActorLocation());
			if (Dist <= FragRadius)
			{
				const float Falloff = FMath::Lerp(1.0f, 0.35f, Dist / FragRadius);
				FDamageEvent DmgEvt;
				Act->TakeDamage(MaxDmg * Falloff, DmgEvt, InstigatorController.Get(), this);
			}
		}
		Multicast_OnEffectDeployed(Loc);
		SetLifeSpan(1.0f);
	}
	else if (ConsumableType == EConsumableType::EMPGrenade)
	{
		const float EmpRadius = FMath::Max(300.f, EffectValue);
		const float StunDur = FMath::Max(1.0f, EffectDuration);
		// Disable enemy combat minions ONLY (Central Boss, Core, and Turrets are explicitly exempt!)
		for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
		{
			ARobotMinion* Minion = *It;
			if (Minion == nullptr || !Minion->IsAlive_Implementation()) continue;
			const ETeamType MinionTeam = Minion->GetTeam_Implementation();
			if (MinionTeam == OwnerTeam || (MinionTeam != ETeamType::Blue && MinionTeam != ETeamType::Red)) continue;
			if (FVector::Dist(Loc, Minion->GetActorLocation()) <= EmpRadius)
			{
				Minion->ApplyEMPStun(StunDur);
			}
		}
		Multicast_OnEffectDeployed(Loc);
		SetLifeSpan(1.2f);
	}
	else if (ConsumableType == EConsumableType::SmokeGrenade)
	{
		Multicast_OnEffectDeployed(Loc);
		SetLifeSpan(EffectDuration + 0.3f);
	}
}

void ATacticalConsumableActor::Multicast_OnEffectDeployed_Implementation(FVector_NetQuantize Location)
{
	UWorld* World = GetWorld();
	if (World == nullptr) return;
	const FVector Loc(Location);

	if (ConsumableType == EConsumableType::FragGrenade)
	{
		if (ItemMesh != nullptr) ItemMesh->SetVisibility(false, true);
		TPSAOSFeel::SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Mid_002_02.NS_Sub_EXP_Mid_002_02"), Loc, FRotator::ZeroRotator, FVector(1.35f));
		TPSAOSFeel::PlayRobotDestroyed(World, Loc, false);
	}
	else if (ConsumableType == EConsumableType::EMPGrenade)
	{
		if (ItemMesh != nullptr) ItemMesh->SetVisibility(false, true);
		TPSAOSFeel::SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), Loc + FVector(0.f, 0.f, 35.f), FRotator::ZeroRotator, FVector(2.8f));
		TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_EMP.S_Consumable_EMP"), Loc, ETPSAudioRange::Weapon, 0.95f, 0.96f, 1.04f);
	}
	else if (ConsumableType == EConsumableType::SmokeGrenade)
	{
		TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_Smoke.S_Consumable_Smoke"), Loc, ETPSAudioRange::Weapon, 0.88f, 0.95f, 1.05f);
		if (SmokeCloudOuter != nullptr && SmokeCloudInner != nullptr)
		{
			if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lobby/Materials/M_Lobby_Concrete.M_Lobby_Concrete")))
			{
				if (UMaterialInstanceDynamic* SmokeMID = UMaterialInstanceDynamic::Create(BaseMat, this))
				{
					SmokeCloudOuter->SetMaterial(0, SmokeMID);
					SmokeCloudInner->SetMaterial(0, SmokeMID);
				}
			}
			SmokeCloudOuter->SetVisibility(true);
			SmokeCloudInner->SetVisibility(true);
		}
	}
	else if (ConsumableType == EConsumableType::ReconSensor)
	{
		TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_Recon.S_Consumable_Recon"), Loc, ETPSAudioRange::Short, 0.78f, 0.98f, 1.04f);
	}
}

float ATacticalConsumableActor::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                                           AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || ConsumableType != EConsumableType::ReconSensor || SensorHP <= 0.f || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	const ETeamType AttackerTeam = TPSAOSTeamUtils::GetActorTeam(DamageCauser != nullptr ? DamageCauser : (EventInstigator ? EventInstigator->GetPawn() : nullptr));
	if (AttackerTeam == OwnerTeam || (AttackerTeam != ETeamType::Blue && AttackerTeam != ETeamType::Red))
	{
		return 0.f;
	}
	SensorHP = FMath::Max(0.f, SensorHP - DamageAmount);
	if (SensorHP <= 0.f)
	{
		Multicast_OnSensorDestroyed(GetActorLocation());
		Destroy();
	}
	return DamageAmount;
}

void ATacticalConsumableActor::Multicast_OnSensorDestroyed_Implementation(FVector_NetQuantize Location)
{
	TPSAOSFeel::SpawnCascade(GetWorld(), TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), FVector(Location), FRotator::ZeroRotator, FVector(1.2f));
	TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Audio/Armory/S_Armory_BuyFail.S_Armory_BuyFail"), FVector(Location), ETPSAudioRange::Short, 0.85f, 0.9f, 1.05f);
}

bool ATacticalConsumableActor::IsSightBlockedBySmoke(const UWorld* World, const FVector& Start, const FVector& End)
{
	if (World == nullptr) return false;
	for (TActorIterator<ATacticalConsumableActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const ATacticalConsumableActor* Act = *It;
		if (Act == nullptr || !Act->IsSmokeActive()) continue;
		const FVector Center = Act->GetActorLocation();
		const float Radius = Act->GetEffectRadius();
		const FVector Closest = FMath::ClosestPointOnSegment(Center, Start, End);
		if (FVector::DistSquared(Center, Closest) <= FMath::Square(Radius))
		{
			return true;
		}
	}
	return false;
}

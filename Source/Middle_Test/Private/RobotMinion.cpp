#include "RobotMinion.h"

#include "AIController.h"
#include "BulletTracer.h"
#include "CentralBoss.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "ProductionCore.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "TurretActor.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	void SyncMinionOutlineStencil(USkeletalMeshComponent* Mesh, UWorld* World, ETeamType MinionTeam, bool bDead)
	{
		if (Mesh == nullptr)
		{
			return;
		}
		if (bDead)
		{
			if (Mesh->bRenderCustomDepth)
			{
				Mesh->SetRenderCustomDepth(false);
			}
			return;
		}

		ETeamType LocalTeam = ETeamType::None;
		if (World != nullptr)
		{
			if (APlayerController* LocalPC = UGameplayStatics::GetPlayerController(World, 0))
			{
				if (APawn* LocalPawn = LocalPC->GetPawn())
				{
					LocalTeam = TPSAOSTeamUtils::GetActorTeam(LocalPawn);
				}
				if (LocalTeam == ETeamType::None)
				{
					if (const ATPSAOSPlayerState* PS = LocalPC->GetPlayerState<ATPSAOSPlayerState>())
					{
						LocalTeam = PS->Team;
					}
				}
			}
		}
		if (LocalTeam == ETeamType::None)
		{
			LocalTeam = ETeamType::Blue;
		}

		// Friendly minion -> Blue (4), Enemy minion -> Red (3)
		const int32 DesiredStencil = (MinionTeam == LocalTeam) ? 4 : 3;
		if (!Mesh->bRenderCustomDepth)
		{
			Mesh->SetRenderCustomDepth(true);
		}
		if (Mesh->CustomDepthStencilValue != DesiredStencil)
		{
			Mesh->SetCustomDepthStencilValue(DesiredStencil);
		}
	}
}

ARobotMinion::ARobotMinion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeleeSkMesh(
		TEXT("/Game/Asset/Minions/Melee/SKM_Minion_Melee.SKM_Minion_Melee"));
	if (MeleeSkMesh.Succeeded())
	{
		MeleeMesh = MeleeSkMesh.Object;
	}

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> RangedSkMesh(
		TEXT("/Game/Asset/Minions/Ranged/SKM_Minion_Ranged.SKM_Minion_Ranged"));
	if (RangedSkMesh.Succeeded())
	{
		RangedMesh = RangedSkMesh.Object;
	}

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SiegeSkMesh(
		TEXT("/Game/Asset/Minions/Siege/SKM_Minion_Siege.SKM_Minion_Siege"));
	if (SiegeSkMesh.Succeeded())
	{
		SiegeMesh = SiegeSkMesh.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_Idle.Anim_Minion_Idle"));
	if (IdleAnimAsset.Succeeded())
	{
		IdleAnim = IdleAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_Run.Anim_Minion_Run"));
	if (WalkAnimAsset.Succeeded())
	{
		WalkAnim = WalkAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> MeleeAtkAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_MeleeAttack.Anim_Minion_MeleeAttack"));
	if (MeleeAtkAnimAsset.Succeeded())
	{
		MeleeAttackAnim = MeleeAtkAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> RangedAtkAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_RangedAttack.Anim_Minion_RangedAttack"));
	if (RangedAtkAnimAsset.Succeeded())
	{
		RangedAttackAnim = RangedAtkAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> DeathAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_Death.Anim_Minion_Death"));
	if (DeathAnimAsset.Succeeded())
	{
		DeathAnim = DeathAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UParticleSystem> ExplosionFxAsset(
		TEXT("/Game/Asset/StarterContent/Particles/P_Explosion.P_Explosion"));
	if (ExplosionFxAsset.Succeeded())
	{
		DeathExplosionEffect = ExplosionFxAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> ExplosionSfxAsset(
		TEXT("/Game/Asset/StarterContent/Audio/Explosion_Cue.Explosion_Cue"));
	if (ExplosionSfxAsset.Succeeded())
	{
		DeathExplosionSound = ExplosionSfxAsset.Object;
	}

	if (GetMesh() != nullptr)
	{
		if (MeleeMesh != nullptr)
		{
			GetMesh()->SetSkeletalMesh(MeleeMesh);
		}
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetRelativeScale3D(FVector(2.85f));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		GetMesh()->SetReceivesDecals(false);
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		// Smaller movement/physics collision capsule so minions maneuver smoothly without snagging
		Capsule->InitCapsuleSize(26.f, 88.f);
		// Bullets trace against BulletHitboxCapsule & HeadHitboxSphere instead of the smaller physics capsule
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	}

	// Dedicated larger bullet/hitscan body hitbox (QueryOnly, blocks ECC_Visibility only)
	BulletHitboxCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("BulletHitboxCapsule"));
	if (BulletHitboxCapsule != nullptr)
	{
		BulletHitboxCapsule->SetupAttachment(RootComponent);
		BulletHitboxCapsule->InitCapsuleSize(56.f, 82.f);
		BulletHitboxCapsule->SetRelativeLocation(FVector(0.f, 0.f, -6.f));
		BulletHitboxCapsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		BulletHitboxCapsule->SetCollisionResponseToAllChannels(ECR_Ignore);
		BulletHitboxCapsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		BulletHitboxCapsule->SetGenerateOverlapEvents(false);
	}

	// Dedicated head hitbox collider attached to the 'head' bone (minion SkeletalMeshes have no PhysicsAsset)
	HeadHitboxSphere = CreateDefaultSubobject<USphereComponent>(TEXT("HeadHitboxSphere"));
	if (HeadHitboxSphere != nullptr)
	{
		if (GetMesh() != nullptr)
		{
			HeadHitboxSphere->SetupAttachment(GetMesh(), FName(TEXT("head")));
		}
		else
		{
			HeadHitboxSphere->SetupAttachment(RootComponent);
		}
		HeadHitboxSphere->SetUsingAbsoluteScale(true);
		HeadHitboxSphere->SetWorldScale3D(FVector::OneVector);
		HeadHitboxSphere->InitSphereRadius(24.f);
		HeadHitboxSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		HeadHitboxSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
		HeadHitboxSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		HeadHitboxSphere->SetGenerateOverlapEvents(false);
		HeadHitboxSphere->ComponentTags.Add(FName(TEXT("Headshot")));
	}

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(26.f);
	StatusText->SetVisibility(false);
	StatusText->SetHiddenInGame(true);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = 400.f;
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->bUseControllerDesiredRotation = false;
		MoveComp->RotationRate = FRotator(0.f, 260.f, 0.f);
		MoveComp->MaxAcceleration = 900.f;
		MoveComp->BrakingDecelerationWalking = 900.f;
		MoveComp->bUseRVOAvoidance = true;
		MoveComp->AvoidanceConsiderationRadius = 150.f;
		MoveComp->AvoidanceWeight = 0.5f;
		MoveComp->bRequestedMoveUseAcceleration = true;
	}
}

void ARobotMinion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARobotMinion, Team);
	DOREPLIFETIME(ARobotMinion, MinionType);
	DOREPLIFETIME(ARobotMinion, MaxHP);
	DOREPLIFETIME(ARobotMinion, CurrentHP);
	DOREPLIFETIME(ARobotMinion, bIsDead);
	DOREPLIFETIME(ARobotMinion, bIsBossEmpowered);
}

void ARobotMinion::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		if (!bBaseStatsCached)
		{
			BaseMaxHP = MaxHP;
			BaseAttackDamage = AttackDamage;
			bBaseStatsCached = true;
			CurrentHP = MaxHP;
			if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
			{
				ApplyDayNightScaling(GS->GetMonsterHPMultiplier(), GS->GetMonsterAttackMultiplier());
			}
		}
		else
		{
			CurrentHP = MaxHP;
		}
	}

	if (!bVisualsInitialized)
	{
		ApplyMinionVisuals();
	}
	SyncMinionOutlineStencil(GetMesh(), GetWorld(), Team, bIsDead);
}

void ARobotMinion::InitMinion(ETeamType InTeam, EMinionType InType, const TArray<FVector>& InWaypoints, bool bEmpoweredByBoss)
{
	Team = InTeam;
	MinionType = InType;
	LaneWaypoints = InWaypoints;
	CurrentWaypointIndex = 0;
	bIsBossEmpowered = bEmpoweredByBoss;

	float MoveSpeed = 400.f;
	switch (InType)
	{
	case EMinionType::MeleeInfantry:
		MaxHP = 120.f;
		AttackDamage = 12.f;
		AttackInterval = 1.0f;
		AttackRange = 220.f;
		MoveSpeed = 400.f;
		StructureDamageMultiplier = 1.0f;
		XPReward = 12;
		break;

	case EMinionType::RangedSupport:
		MaxHP = 80.f;
		AttackDamage = 16.f;
		AttackInterval = 1.5f;
		AttackRange = 1200.f;
		MoveSpeed = 400.f;
		StructureDamageMultiplier = 1.0f;
		XPReward = 12;
		break;

	case EMinionType::Siege:
		MaxHP = 350.f;
		AttackDamage = 35.f;
		AttackInterval = 2.0f;
		AttackRange = 800.f;
		MoveSpeed = 350.f;
		StructureDamageMultiplier = 1.5f;
		XPReward = 50;
		break;
	}

	// Design doc 11.4: Boss buff empowers newly spawned robots by +30% HP and +30% ATK
	if (bEmpoweredByBoss)
	{
		MaxHP *= 1.3f;
		AttackDamage *= 1.3f;
	}

	BaseMaxHP = MaxHP;
	BaseAttackDamage = AttackDamage;
	bBaseStatsCached = true;

	CurrentHP = MaxHP;
	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		ApplyDayNightScaling(GS->GetMonsterHPMultiplier(), GS->GetMonsterAttackMultiplier());
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = MoveSpeed;
		const float TurnYawRate = (InType == EMinionType::Siege) ? 170.f : ((InType == EMinionType::RangedSupport) ? 300.f : 260.f);
		MoveComp->RotationRate = FRotator(0.f, TurnYawRate, 0.f);
	}

	SetActorScale3D(FVector::OneVector);
	ApplyMinionVisuals();
	UpdateStatusText();
}

void ARobotMinion::ApplyDayNightScaling(float HPMultiplier, float AttackMultiplier)
{
	if (!HasAuthority())
	{
		return;
	}

	if (!bBaseStatsCached)
	{
		BaseMaxHP = MaxHP;
		BaseAttackDamage = AttackDamage;
		bBaseStatsCached = true;
	}

	const float ClampedHPMult = FMath::Max(1.f, HPMultiplier);
	const float ClampedAtkMult = FMath::Max(1.f, AttackMultiplier);
	const float OldMaxHP = FMath::Max(1.f, MaxHP);
	const float HPRatio = bIsDead ? 0.f : FMath::Clamp(CurrentHP / OldMaxHP, 0.f, 1.f);

	MaxHP = FMath::RoundToFloat(BaseMaxHP * ClampedHPMult);
	AttackDamage = BaseAttackDamage * ClampedAtkMult;

	if (!bIsDead)
	{
		CurrentHP = FMath::Clamp(HPRatio * MaxHP, 1.f, MaxHP);
		OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	}

	UpdateStatusText();
}

void ARobotMinion::OnRep_VisualProfile()
{
	ApplyMinionVisuals();
	UpdateStatusText();
}

void ARobotMinion::ApplyMinionVisuals()
{
	bVisualsInitialized = true;
	SyncMinionOutlineStencil(GetMesh(), GetWorld(), Team, bIsDead);

	USkeletalMeshComponent* SkMeshComp = GetMesh();
	if (SkMeshComp != nullptr)
	{
		USkeletalMesh* TargetMesh = MeleeMesh;
		float MeshScale = 2.85f;
		float TextHeight = 240.f;
		float MoveCapsuleRadius = 26.f;
		float HitboxRadius = 56.f;
		float HitboxHalfHeight = 82.f;
		float HeadRadius = 28.f;

		switch (MinionType)
		{
		case EMinionType::MeleeInfantry:
			// Raw ~83.3cm (crouched ~73cm) -> ~208cm visual height (clearly larger than 180cm player)
			TargetMesh = MeleeMesh;
			MeshScale = 2.85f;
			TextHeight = 240.f;
			MoveCapsuleRadius = 26.f;
			HitboxRadius = 56.f;
			HitboxHalfHeight = 82.f;
			HeadRadius = 28.f;
			break;
		case EMinionType::RangedSupport:
			// Raw ~97.9cm (crouched ~86cm) -> ~181cm visual height (matches 180cm player)
			TargetMesh = RangedMesh;
			MeshScale = 2.10f;
			TextHeight = 215.f;
			MoveCapsuleRadius = 22.f;
			HitboxRadius = 48.f;
			HitboxHalfHeight = 72.f;
			HeadRadius = 26.f;
			break;
		case EMinionType::Siege:
			// Raw ~93.6cm (crouched ~83cm) -> ~270cm visual height (1.5x player height)
			TargetMesh = SiegeMesh;
			MeshScale = 3.25f;
			TextHeight = 320.f;
			MoveCapsuleRadius = 36.f;
			HitboxRadius = 78.f;
			HitboxHalfHeight = 106.f;
			HeadRadius = 38.f;
			break;
		}

		// Movement/physics collision capsule: smaller than visual body
		if (UCapsuleComponent* Capsule = GetCapsuleComponent())
		{
			Capsule->SetCapsuleSize(MoveCapsuleRadius, 88.f, true);
			Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		}

		// Bullet/hitscan hitbox capsule: larger than visual body (bottom aligned to feet at Z=-88, top at neck so HeadHitboxSphere stays unobstructed)
		if (BulletHitboxCapsule == nullptr && RootComponent != nullptr)
		{
			BulletHitboxCapsule = NewObject<UCapsuleComponent>(this, TEXT("BulletHitboxCapsule"));
			if (BulletHitboxCapsule != nullptr)
			{
				BulletHitboxCapsule->SetupAttachment(RootComponent);
				BulletHitboxCapsule->RegisterComponent();
			}
		}
		if (BulletHitboxCapsule != nullptr)
		{
			BulletHitboxCapsule->SetCapsuleSize(HitboxRadius, HitboxHalfHeight, false);
			BulletHitboxCapsule->SetRelativeLocation(FVector(0.f, 0.f, -88.f + HitboxHalfHeight));
			BulletHitboxCapsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			BulletHitboxCapsule->SetCollisionResponseToAllChannels(ECR_Ignore);
			BulletHitboxCapsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			BulletHitboxCapsule->SetGenerateOverlapEvents(false);
		}

		if (TargetMesh != nullptr && SkMeshComp->GetSkeletalMeshAsset() != TargetMesh)
		{
			SkMeshComp->EmptyOverrideMaterials();
			SkMeshComp->SetSkeletalMesh(TargetMesh);
		}

		SkMeshComp->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
		SkMeshComp->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		SkMeshComp->SetRelativeScale3D(FVector(MeshScale));
		SkMeshComp->SetReceivesDecals(false);

		if (HeadHitboxSphere != nullptr && SkMeshComp->DoesSocketExist(FName(TEXT("head"))))
		{
			HeadHitboxSphere->SetUsingAbsoluteScale(true);
			HeadHitboxSphere->AttachToComponent(SkMeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("head")));
			HeadHitboxSphere->SetRelativeLocation(FVector::ZeroVector);
			HeadHitboxSphere->SetWorldScale3D(FVector::OneVector);
			HeadHitboxSphere->SetSphereRadius(HeadRadius);
		}

		// Create dynamic material instance for team color rim/tint
		TeamMID = SkMeshComp->CreateDynamicMaterialInstance(0);
		if (TeamMID != nullptr)
		{
			const FLinearColor TeamLinear = (Team == ETeamType::Blue)
				? FLinearColor(0.08f, 0.55f, 1.0f, 1.0f)
				: FLinearColor(1.0f, 0.14f, 0.10f, 1.0f);
			TeamMID->SetVectorParameterValue(TEXT("TeamColor"), TeamLinear);
			TeamMID->SetScalarParameterValue(TEXT("TeamTintStrength"), bIsBossEmpowered ? 0.24f : 0.15f);
			TeamMID->SetScalarParameterValue(TEXT("TeamRimIntensity"), bIsBossEmpowered ? 3.2f : 1.6f);
		}

		if (StatusText != nullptr)
		{
			StatusText->SetRelativeLocation(FVector(0.f, 0.f, TextHeight));
		}

		if (IdleAnim != nullptr)
		{
			SkMeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			SkMeshComp->PlayAnimation(IdleAnim, true);
			SkMeshComp->SetPlayRate(1.0f);
			bPlayingWalkAnim = false;
		}
	}
}

void ARobotMinion::UpdateAnimationState(float DeltaTime)
{
	if (bIsDead || GetWorld() == nullptr || GetMesh() == nullptr)
	{
		return;
	}

	const float Speed2D = GetVelocity().Size2D();
	const bool bIsMoving = Speed2D > 25.f;

	// Subtle cornering bank lean into turns so the robot doesn't spin rigidly on its vertical axis
	const float CurrentYaw = GetActorRotation().Yaw;
	if (!bPrevYawInitialized)
	{
		PrevActorYaw = CurrentYaw;
		bPrevYawInitialized = true;
	}
	const float SafeDt = FMath::Max(DeltaTime, 0.001f);
	const float YawRateDeg = FMath::FindDeltaAngleDegrees(PrevActorYaw, CurrentYaw) / SafeDt;
	PrevActorYaw = CurrentYaw;

	const float TargetBank = bIsMoving ? FMath::Clamp(YawRateDeg * 0.045f, -9.f, 9.f) : 0.f;
	CurrentTurnBank = FMath::FInterpTo(CurrentTurnBank, TargetBank, SafeDt, 8.f);
	GetMesh()->SetRelativeRotation(FRotator(-CurrentTurnBank, -90.0, 0.0));

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < AttackAnimLockUntil)
	{
		return;
	}

	if (bIsMoving && WalkAnim != nullptr)
	{
		if (!bPlayingWalkAnim)
		{
			GetMesh()->PlayAnimation(WalkAnim, true);
			// Desynchronize stride phase across minions so waves look organic
			const float AnimLen = WalkAnim->GetPlayLength();
			if (AnimLen > 0.05f)
			{
				GetMesh()->SetPosition(FMath::FRandRange(0.f, AnimLen), false);
			}
			bPlayingWalkAnim = true;
			bPlayingAttackAnim = false;
		}
		// Dynamically match animation cadence to actual ground velocity to prevent foot sliding
		float RefStrideSpeed = 420.f;
		if (MinionType == EMinionType::RangedSupport)
		{
			RefStrideSpeed = 370.f;
		}
		else if (MinionType == EMinionType::Siege)
		{
			RefStrideSpeed = 480.f;
		}
		const float DynamicPlayRate = FMath::Clamp(Speed2D / RefStrideSpeed, 0.55f, 1.85f);
		GetMesh()->SetPlayRate(DynamicPlayRate);
	}
	else if (!bIsMoving && (bPlayingWalkAnim || bPlayingAttackAnim) && IdleAnim != nullptr)
	{
		GetMesh()->PlayAnimation(IdleAnim, true);
		GetMesh()->SetPlayRate(1.0f);
		bPlayingWalkAnim = false;
		bPlayingAttackAnim = false;
	}
}

namespace
{
	float GetTargetSurfaceRadius2D(const AActor* Target)
	{
		if (Target == nullptr)
		{
			return 0.f;
		}
		if (Target->IsA<ATurretActor>() || Target->IsA<AProductionCore>())
		{
			FVector Origin, Extent;
			Target->GetActorBounds(true, Origin, Extent);
			return FMath::Max(Extent.X, Extent.Y);
		}
		if (const ACentralBoss* Boss = Cast<ACentralBoss>(Target))
		{
			if (const UCapsuleComponent* Cap = Boss->GetCapsuleComponent())
			{
				return Cap->GetScaledCapsuleRadius();
			}
			return 119.f;
		}
		return 0.f;
	}
}

void ARobotMinion::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Throttle outline stencil sync (~2 Hz) instead of every frame
	const float NowTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (bDeathDissolveActive)
	{
		DeathDissolveElapsed += DeltaTime;
		if (USkeletalMeshComponent* SkMesh = GetMesh())
		{
			// 0.0 ~ 0.55s: Smooth mechanical collapse onto the ground
			const float FallAlpha = FMath::InterpEaseIn(0.f, 1.f, FMath::Clamp(DeathDissolveElapsed / 0.55f, 0.f, 1.f), 2.2f);
			const FRotator FallRot = DeathMeshStartRot + FRotator(-82.f * FallAlpha, 0.f, 14.f * FallAlpha);
			const FVector FallLoc = DeathMeshStartLoc + FVector(0.f, 0.f, -24.f * FallAlpha);
			SkMesh->SetRelativeLocationAndRotation(FallLoc, FallRot);

			// 0.50 ~ 1.65s: Apply M_DeathDissolve and dissolve away cleanly
			constexpr float DissolveStart = 0.50f;
			constexpr float DissolveDur = 1.15f;
			if (DeathDissolveElapsed >= DissolveStart)
			{
				if (!bDissolveMaterialApplied)
				{
					bDissolveMaterialApplied = true;
					if (UMaterialInterface* DissolveBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Dissolve/M_DeathDissolve.M_DeathDissolve")))
					{
						if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(DissolveBase, this))
						{
							const FLinearColor TeamEdge = (Team == ETeamType::Blue)
								? FLinearColor(0.18f, 0.78f, 1.0f, 1.f)
								: FLinearColor(1.0f, 0.24f, 0.14f, 1.f);
							MID->SetVectorParameterValue(TEXT("BaseColorTint"), FLinearColor(0.13f, 0.15f, 0.18f, 1.f));
							MID->SetVectorParameterValue(TEXT("EdgeColor"), TeamEdge);
							MID->SetScalarParameterValue(TEXT("DissolveAmount"), 0.f);
							const int32 NumMats = SkMesh->GetNumMaterials();
							for (int32 i = 0; i < NumMats; ++i)
							{
								SkMesh->SetMaterial(i, MID);
							}
							DeathDissolveMID = MID;
						}
					}
				}
				const float DissolveAlpha = FMath::Clamp((DeathDissolveElapsed - DissolveStart) / DissolveDur, 0.f, 1.f);
				if (DeathDissolveMID.IsValid())
				{
					DeathDissolveMID->SetScalarParameterValue(TEXT("DissolveAmount"), DissolveAlpha);
				}
				if (DissolveAlpha >= 1.f)
				{
					SkMesh->SetVisibility(false, true);
					bDeathDissolveActive = false;
				}
			}
		}
		return;
	}

	if (FMath::Fmod(NowTime + static_cast<float>(GetUniqueID() % 10) * 0.05f, 0.5f) < DeltaTime)
	{
		SyncMinionOutlineStencil(GetMesh(), GetWorld(), Team, bIsDead);
	}
	UpdateAnimationState(DeltaTime);

	if (EMPVisualRemaining > 0.f && !bIsDead)
	{
		EMPVisualRemaining = FMath::Max(0.f, EMPVisualRemaining - DeltaTime);
		NextEMPSparkTime -= DeltaTime;
		if (NextEMPSparkTime <= 0.f)
		{
			NextEMPSparkTime = 0.45f;
			TPSAOSFeel::PlayEMPStunShock(GetWorld(), GetActorLocation());
		}
	}

	if (!HasAuthority() || bIsDead)
	{
		return;
	}
	if (EMPStunRemaining > 0.f)
	{
		EMPStunRemaining = FMath::Max(0.f, EMPStunRemaining - DeltaTime);
		if (AAIController* AICon = Cast<AAIController>(GetController()))
		{
			AICon->StopMovement();
		}
		return;
	}
	if (const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		if (GS->IsCombatDisabled())
		{
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				AICon->StopMovement();
			}
			return;
		}
	}

	AttackCooldown = FMath::Max(0.f, AttackCooldown - DeltaTime);

	// Validate current target
	AActor* Target = CurrentTarget.Get();
	if (Target != nullptr)
	{
		const float TargetRadius = GetTargetSurfaceRadius2D(Target);
		const float DistForChase = (TargetRadius > 0.f)
			? FMath::Max(0.f, FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) - TargetRadius)
			: FVector::Dist(GetActorLocation(), Target->GetActorLocation());
		const bool bStillValid = IsValid(Target) && TPSAOSTeamUtils::IsActorAlive(Target) &&
			TPSAOSTeamUtils::AreEnemies(this, Target) &&
			DistForChase <= ChaseRange;

		if (const AProductionCore* Core = Cast<AProductionCore>(Target))
		{
			if (Core->IsImmune())
			{
				Target = nullptr;
			}
		}

		if (!bStillValid)
		{
			Target = nullptr;
			CurrentTarget = nullptr;
		}
	}

	TargetScanTimer -= DeltaTime;
	if (Target == nullptr && TargetScanTimer <= 0.f)
	{
		Target = AcquireBestTarget();
		CurrentTarget = Target;
		TargetScanTimer = FMath::FRandRange(0.22f, 0.30f);
	}

	if (Target != nullptr)
	{
		const float TargetRadius = GetTargetSurfaceRadius2D(Target);
		float EffectiveRange = AttackRange + TargetRadius;
		if (const ATurretActor* EnemyTurret = Cast<ATurretActor>(Target))
		{
			// Always step inside turret's AttackRange so its out-of-range shield never blocks minion damage
			EffectiveRange = FMath::Min(EffectiveRange, FMath::Max(250.f, EnemyTurret->AttackRange - 120.f));
		}

		const float DistToTarget = (TargetRadius > 0.f)
			? FVector::Dist2D(GetActorLocation(), Target->GetActorLocation())
			: FVector::Dist(GetActorLocation(), Target->GetActorLocation());
		if (DistToTarget <= EffectiveRange)
		{
			bHasNavMoveGoal = false;
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				AICon->StopMovement();
			}
			const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero())
			{
				const FRotator DesiredRot(0.f, ToTarget.Rotation().Yaw, 0.f);
				const FRotator SmoothRot = FMath::RInterpTo(GetActorRotation(), DesiredRot, DeltaTime, 6.5f);
				SetActorRotation(SmoothRot);
			}
			if (AttackCooldown <= 0.f)
			{
				PerformAttack(Target);
				AttackCooldown = AttackInterval;
			}
		}
		else
		{
			MoveTowardsLocation(Target->GetActorLocation(), 0.40f);
		}
		return;
	}

	// Advance along lane waypoints (wider 320cm turn-in radius for smooth curving)
	if (LaneWaypoints.IsValidIndex(CurrentWaypointIndex))
	{
		const FVector Waypoint = LaneWaypoints[CurrentWaypointIndex];
		if (FVector::Dist2D(GetActorLocation(), Waypoint) <= 320.f)
		{
			CurrentWaypointIndex++;
			bHasNavMoveGoal = false;
		}
		else
		{
			MoveTowardsLocation(Waypoint, 0.95f);
		}
	}
}

AActor* ARobotMinion::AcquireBestTarget() const
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	const FVector MyLoc = GetActorLocation();
	const float DetectSq = FMath::Square(DetectionRange);

	// Temporarily retaliate against attacking enemy player if within range
	if (AggroAttacker.IsValid() && GetWorld()->GetTimeSeconds() < AggroExpireTime)
	{
		AActor* Attacker = AggroAttacker.Get();
		if (TPSAOSTeamUtils::IsActorAlive(Attacker) && TPSAOSTeamUtils::AreEnemies(this, Attacker) &&
			FVector::DistSquared(MyLoc, Attacker->GetActorLocation()) <= DetectSq)
		{
			return Attacker;
		}
	}

	// Priority 1: Enemy Minions & Enemy Allied Lane-Pushing Boss (ignore Neutral)
	AActor* BestMinion = nullptr;
	float BestMinionDistSq = DetectSq;
	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Other = *It;
		if (Other != nullptr && Other != this && Other->Team != ETeamType::Neutral &&
			TPSAOSTeamUtils::IsActorAlive(Other) && TPSAOSTeamUtils::AreEnemies(this, Other))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Other->GetActorLocation());
			if (DistSq < BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				BestMinion = Other;
			}
		}
	}
	for (TActorIterator<ACentralBoss> It(GetWorld()); It; ++It)
	{
		ACentralBoss* Boss = *It;
		if (Boss != nullptr && Boss->IsAlliedLanePush() &&
			TPSAOSTeamUtils::IsActorAlive(Boss) && TPSAOSTeamUtils::AreEnemies(this, Boss))
		{
			const float DistSq = FVector::DistSquared2D(MyLoc, Boss->GetActorLocation());
			if (DistSq < BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				BestMinion = Boss;
			}
		}
	}
	if (BestMinion != nullptr)
	{
		return BestMinion;
	}

	// Priority 2: Enemy Players
	AActor* BestPlayer = nullptr;
	float BestPlayerDistSq = DetectSq;
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player) && TPSAOSTeamUtils::AreEnemies(this, Player))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Player->GetActorLocation());
			if (DistSq < BestPlayerDistSq)
			{
				BestPlayerDistSq = DistSq;
				BestPlayer = Player;
			}
		}
	}
	if (BestPlayer != nullptr)
	{
		return BestPlayer;
	}

	// Priority 3: Enemy Turrets & Vulnerable Enemy Cores (use surface distance so large turret bases are detected reliably)
	AActor* BestStruct = nullptr;
	float BestStructDistSq = DetectSq;
	for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
	{
		ATurretActor* Turret = *It;
		if (Turret != nullptr && !Turret->IsDestroyed() && TPSAOSTeamUtils::AreEnemies(this, Turret))
		{
			const float SurfaceDist = FMath::Max(0.f, FVector::Dist2D(MyLoc, Turret->GetActorLocation()) - GetTargetSurfaceRadius2D(Turret));
			const float DistSq = FMath::Square(SurfaceDist);
			if (DistSq < BestStructDistSq)
			{
				BestStructDistSq = DistSq;
				BestStruct = Turret;
			}
		}
	}
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		AProductionCore* Core = *It;
		if (Core != nullptr && !Core->IsDestroyed() && !Core->IsImmune() && TPSAOSTeamUtils::AreEnemies(this, Core))
		{
			const float SurfaceDist = FMath::Max(0.f, FVector::Dist2D(MyLoc, Core->GetActorLocation()) - GetTargetSurfaceRadius2D(Core));
			const float DistSq = FMath::Square(SurfaceDist);
			if (DistSq < BestStructDistSq)
			{
				BestStructDistSq = DistSq;
				BestStruct = Core;
			}
		}
	}

	return BestStruct;
}

void ARobotMinion::MoveTowardsLocation(const FVector& Dest, float RepathInterval)
{
	UWorld* World = GetWorld();
	bool bMovedByNav = false;

	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		const float Now = (World != nullptr) ? World->GetTimeSeconds() : 0.f;
		const UPathFollowingComponent* PFC = AICon->GetPathFollowingComponent();
		const bool bIsMoving = (PFC != nullptr && PFC->GetStatus() == EPathFollowingStatus::Moving);

		if (bHasNavMoveGoal && bIsMoving)
		{
			const bool bDestMoved = FVector::DistSquared2D(LastNavDest, Dest) > FMath::Square(130.f);
			if (!bDestMoved || Now < NextRepathTime)
			{
				return;
			}
		}
		else if (bHasNavMoveGoal && !bIsMoving && Now < NextRepathTime)
		{
			bMovedByNav = false;
		}
		else
		{
			FVector NavDest = Dest;
			if (World != nullptr)
			{
				if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
				{
					FNavLocation Projected;
					if (NavSys->ProjectPointToNavigation(Dest, Projected, FVector(350.f, 350.f, 250.f)))
					{
						NavDest = Projected.Location;
					}
				}
			}

			const EPathFollowingRequestResult::Type Result = AICon->MoveToLocation(NavDest, 100.f, true, true, false, true);
			LastNavDest = Dest;
			NextRepathTime = Now + FMath::Max(0.20f, RepathInterval);
			bHasNavMoveGoal = (Result != EPathFollowingRequestResult::Failed);
			bMovedByNav = bHasNavMoveGoal;
		}
	}

	if (!bMovedByNav)
	{
		const FVector Dir = (Dest - GetActorLocation()).GetSafeNormal2D();
		AddMovementInput(Dir, 1.f);
	}
}

void ARobotMinion::PerformAttack(AActor* Target)
{
	if (Target == nullptr)
	{
		return;
	}

	float FinalDamage = AttackDamage;
	if (Target->IsA<ATurretActor>() || Target->IsA<AProductionCore>())
	{
		FinalDamage *= StructureDamageMultiplier;
	}

	FDamageEvent DmgEvent;
	Target->TakeDamage(FinalDamage, DmgEvent, GetController(), this);

	FVector VisualTargetLoc = Target->GetActorLocation();
	if (Target->IsA<ATurretActor>() || Target->IsA<AProductionCore>())
	{
		FVector Origin, Extent;
		Target->GetActorBounds(true, Origin, Extent);
		VisualTargetLoc = Origin;
	}
	Multicast_OnAttackVisual(VisualTargetLoc);
}

void ARobotMinion::Multicast_OnAttackVisual_Implementation(FVector_NetQuantize TargetLoc)
{
	if (GetWorld() == nullptr || bIsDead)
	{
		return;
	}

	if (USkeletalMeshComponent* SkMeshComp = GetMesh())
	{
		UAnimSequence* AttackAnim = (MinionType == EMinionType::MeleeInfantry) ? MeleeAttackAnim : RangedAttackAnim;
		if (AttackAnim != nullptr)
		{
			const float PlayRate = (MinionType == EMinionType::Siege) ? 1.1f : 1.4f;
			// Explicitly rewind to 0.0s so repeated stationary attacks replay the animation every hit
			SkMeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			SkMeshComp->SetAnimation(AttackAnim);
			SkMeshComp->SetPosition(0.0f, false);
			SkMeshComp->SetPlayRate(PlayRate);
			SkMeshComp->Play(false);
			bPlayingWalkAnim = false;
			bPlayingAttackAnim = true;
			const float AnimDur = (AttackAnim->GetPlayLength() > 0.05f) ? (AttackAnim->GetPlayLength() / PlayRate) : 0.55f;
			AttackAnimLockUntil = GetWorld()->GetTimeSeconds() + FMath::Min(AnimDur, FMath::Max(0.35f, AttackInterval * 0.85f));
		}
	}

	// Visual energy beam & spatial attack SFX for Minion attacks (replaces DrawDebugLine)
	if (MinionType != EMinionType::MeleeInfantry)
	{
		const FVector MuzzleLoc = GetActorLocation() + FVector(0.f, 0.f, (MinionType == EMinionType::Siege) ? 150.f : 85.f) + GetActorForwardVector() * 55.f;
		const FVector EndLoc(TargetLoc);
		const FLinearColor TeamBeamCol = (Team == ETeamType::Blue)
			? FLinearColor(0.18f, 0.72f, 1.0f, 1.0f)
			: FLinearColor(1.0f, 0.25f, 0.16f, 1.0f);
		const FLinearColor CoreCol = (Team == ETeamType::Blue)
			? FLinearColor(0.85f, 0.96f, 1.0f, 1.0f)
			: FLinearColor(1.0f, 0.88f, 0.78f, 1.0f);

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ABulletTracer* Beam = GetWorld()->SpawnActor<ABulletTracer>(ABulletTracer::StaticClass(), MuzzleLoc, FRotator::ZeroRotator, SpawnParams))
		{
			const bool bSiege = (MinionType == EMinionType::Siege);
			Beam->InitTracer(
				MuzzleLoc,
				EndLoc,
				TeamBeamCol,
				CoreCol,
				45000.f,
				800.f,
				bSiege ? 4.2f : 2.0f,
				bSiege ? 52.f : 32.f,
				bSiege ? 0.18f : 0.12f,
				false,
				bSiege
			);
		}

		const bool bSiege = (MinionType == EMinionType::Siege);
		if (bSiege)
		{
			TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/MuzzleFlash/MuzzleFlash/Niagara/NS_MuzzleFlash.NS_MuzzleFlash"), MuzzleLoc, (EndLoc - MuzzleLoc).Rotation(), FVector(0.95f));
			TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Asset/SniperGun/Rifle.Rifle"), MuzzleLoc, ETPSAudioRange::Weapon, 0.62f, 0.72f, 0.82f);
		}
		else
		{
			TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/MuzzleFlash/Demo/FPWeapon/Cue/FirstPersonTemplateWeaponFire02_Cue.FirstPersonTemplateWeaponFire02_Cue"), MuzzleLoc, ETPSAudioRange::Short, 0.42f, 1.25f, 1.42f);
		}
	}
	else
	{
		TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_ThinRattle_01_Cue.MetalPanel_ThinRattle_01_Cue"), GetActorLocation(), ETPSAudioRange::Short, 0.36f, 1.05f, 1.25f);
	}
}

float ARobotMinion::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                               AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bIsDead || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	if (const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		if (GS->IsCombatDisabled())
		{
			return 0.f;
		}
	}
	if (DamageCauser != nullptr && !TPSAOSTeamUtils::AreEnemies(this, DamageCauser))
	{
		return 0.f;
	}

	if (DamageCauser != nullptr && DamageCauser->IsA<ATPS_Player>() && GetWorld() != nullptr)
	{
		AggroAttacker = DamageCauser;
		AggroExpireTime = GetWorld()->GetTimeSeconds() + 3.0f;
	}

	const float ActualDamage = FMath::Min(CurrentHP, DamageAmount);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
		if (ATPS_Player* KillerPlayer = Cast<ATPS_Player>(EventInstigator ? EventInstigator->GetPawn() : DamageCauser))
		{
			if (TPSAOSTeamUtils::AreEnemies(this, KillerPlayer))
			{
				if (ATPSAOSPlayerState* KillerPS = KillerPlayer->GetPlayerState<ATPSAOSPlayerState>())
				{
					int32 CrReward = 20;
					if (const ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
					{
						CrReward = (MinionType == EMinionType::RangedSupport) ? GM->CreditRewards.RangedMinionKill
							: ((MinionType == EMinionType::Siege) ? GM->CreditRewards.SiegeMinionKill : GM->CreditRewards.MeleeMinionKill);
					}
					KillerPS->AddCredits(CrReward);
				}
			}
			FKillConfirmData Confirm;
			Confirm.TargetType = EKillTargetType::Minion;
			Confirm.VictimName = (MinionType == EMinionType::Siege) ? TEXT("SIEGE MINION") : TEXT("MINION");
			Confirm.XPReward = XPReward;
			KillerPlayer->Client_NotifyKillConfirmed(Confirm);
		}
		HandleDeath();
	}

	return ActualDamage;
}

void ARobotMinion::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;

	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		AICon->StopMovement();
	}
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (HeadHitboxSphere != nullptr)
	{
		HeadHitboxSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (BulletHitboxCapsule != nullptr)
	{
		BulletHitboxCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->DisableMovement();
	}

	// Stage 1: Collapse onto ground first
	Multicast_OnDeathCollapse();

	if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->DistributeMinionXP(GetActorLocation(), Team, XPReward);
	}

	// Stage 2: Detonate after collapse finishes (0.85s)
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().SetTimer(
			DeathExplosionTimerHandle,
			this,
			&ARobotMinion::TriggerDeathExplosion,
			0.85f,
			false
		);
	}
	else
	{
		TriggerDeathExplosion();
	}
}

void ARobotMinion::Multicast_OnDeathCollapse_Implementation()
{
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
	}

	if (TeamMID != nullptr)
	{
		// Dim team rim glow as the robot powers down
		TeamMID->SetScalarParameterValue(TEXT("TeamRimIntensity"), 0.25f);
	}

	if (USkeletalMeshComponent* SkMeshComp = GetMesh())
	{
		SkMeshComp->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		if (DeathAnim != nullptr)
		{
			SkMeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			SkMeshComp->PlayAnimation(DeathAnim, false);
			SkMeshComp->SetPlayRate(1.0f);
		}
		else
		{
			SkMeshComp->Stop();
		}
	}
}

void ARobotMinion::TriggerDeathExplosion()
{
	if (!HasAuthority())
	{
		return;
	}

	Multicast_OnDeathExplosion();
	SetLifeSpan(2.15f);
}

void ARobotMinion::ApplyEMPStun(float DurationSeconds)
{
	if (!HasAuthority() || bIsDead || DurationSeconds <= 0.f) return;
	EMPStunRemaining = FMath::Max(EMPStunRemaining, DurationSeconds);
	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		AICon->StopMovement();
	}
	Multicast_OnEMPStunned(DurationSeconds);
}

void ARobotMinion::Multicast_OnEMPStunned_Implementation(float DurationSeconds)
{
	EMPVisualRemaining = FMath::Max(EMPVisualRemaining, DurationSeconds);
	NextEMPSparkTime = 0.45f;
	TPSAOSFeel::PlayEMPStunShock(GetWorld(), GetActorLocation());
}

void ARobotMinion::Multicast_OnDeathExplosion_Implementation()
{
	if (USkeletalMeshComponent* SkMeshComp = GetMesh())
	{
		SkMeshComp->Stop();
		SkMeshComp->SetRenderCustomDepth(false);
		DeathMeshStartLoc = SkMeshComp->GetRelativeLocation();
		DeathMeshStartRot = SkMeshComp->GetRelativeRotation();
		bDeathDissolveActive = true;
		bDissolveMaterialApplied = false;
		DeathDissolveElapsed = 0.f;
	}
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
	}

	if (GetWorld() == nullptr)
	{
		return;
	}

	// Spawn explosion slightly behind & lower where the robot collapsed onto the ground
	const FVector BoomLoc = GetActorLocation() - GetActorForwardVector() * 45.f + FVector(0.f, 0.f, 25.f);
	const float FxScale = (MinionType == EMinionType::Siege) ? 2.6f : ((MinionType == EMinionType::RangedSupport) ? 1.35f : 1.65f);

	if (DeathExplosionEffect != nullptr)
	{
		UGameplayStatics::SpawnEmitterAtLocation(
			GetWorld(),
			DeathExplosionEffect,
			FTransform(FRotator::ZeroRotator, BoomLoc, FVector(FxScale)),
			true,
			EPSCPoolMethod::AutoRelease
		);
	}

	if (DeathExplosionSound != nullptr)
	{
		const float Vol = (MinionType == EMinionType::Siege) ? 0.85f : 0.55f;
		const float Pitch = (MinionType == EMinionType::Siege) ? 0.78f : FMath::FRandRange(0.95f, 1.12f);
		UGameplayStatics::PlaySoundAtLocation(this, DeathExplosionSound, BoomLoc, Vol, Pitch);
	}
}

void ARobotMinion::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ARobotMinion::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	const FString TeamLabel = (Team == ETeamType::Blue) ? TEXT("B") : TEXT("R");
	const FString TypeLabel = (MinionType == EMinionType::Siege) ? TEXT("SIEGE") : ((MinionType == EMinionType::RangedSupport) ? TEXT("RNG") : TEXT("MEL"));
	const FString BuffLabel = bIsBossEmpowered ? TEXT("+") : TEXT("");
	StatusText->SetTextRenderColor((Team == ETeamType::Blue) ? FColor::Cyan : FColor::Red);
	StatusText->SetText(FText::FromString(FString::Printf(TEXT("[%s-%s%s] %.0f"), *TeamLabel, *TypeLabel, *BuffLabel, CurrentHP)));
}

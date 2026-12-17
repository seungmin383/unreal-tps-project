#include "CentralBoss.h"

#include "AIController.h"
#include "BulletTracer.h"
#include "MinionSpawner.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "ProductionCore.h"
#include "RobotMinion.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "TurretActor.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ACentralBoss::ACentralBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> TitanSkMesh(
		TEXT("/Script/Engine.SkeletalMesh'/Game/Asset/Boss/TITAN/tripo_convert_6bc06a1a-208c-4dff-b97d-2794059437a1.tripo_convert_6bc06a1a-208c-4dff-b97d-2794059437a1'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> TitanIdleAnim(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/Boss/TITAN/Animations/Anim_TITAN_MechIdle.Anim_TITAN_MechIdle'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> TitanWalkAnim(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/Boss/TITAN/Animations/Anim_TITAN_MechWalk.Anim_TITAN_MechWalk'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> TitanHeavyFireAnim(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/Boss/TITAN/Animations/Anim_TITAN_HeavyFire.Anim_TITAN_HeavyFire'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> TitanGroundSmashAnim(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/Boss/TITAN/Animations/Anim_TITAN_GroundSmash.Anim_TITAN_GroundSmash'"));

	if (TitanIdleAnim.Succeeded())
	{
		IdleAnim = TitanIdleAnim.Object;
	}
	if (TitanWalkAnim.Succeeded())
	{
		WalkAnim = TitanWalkAnim.Object;
	}
	if (TitanHeavyFireAnim.Succeeded())
	{
		HeavyFireAnim = TitanHeavyFireAnim.Object;
	}
	if (TitanGroundSmashAnim.Succeeded())
	{
		GroundSmashAnim = TitanGroundSmashAnim.Object;
	}

	if (GetMesh() != nullptr)
	{
		if (TitanSkMesh.Succeeded())
		{
			GetMesh()->SetSkeletalMesh(TitanSkMesh.Object);
		}
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetRelativeScale3D(FVector(1.85, 1.85, 1.85));
		GetMesh()->SetRenderCustomDepth(true);
		GetMesh()->SetCustomDepthStencilValue(2);

		if (IdleAnim != nullptr)
		{
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			GetMesh()->AnimationData.AnimToPlay = IdleAnim;
			GetMesh()->AnimationData.bSavedLooping = true;
			GetMesh()->AnimationData.bSavedPlaying = true;
		}
	}

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = ChaseWalkSpeed;
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->bUseControllerDesiredRotation = false;
		MoveComp->RotationRate = FRotator(0.f, 200.f, 0.f);
		MoveComp->MaxStepHeight = 60.f;
		MoveComp->bRunPhysicsWithNoController = true;
		MoveComp->bUseRVOAvoidance = true;
		MoveComp->AvoidanceConsiderationRadius = 260.f;
		MoveComp->AvoidanceWeight = 0.9f;
		MoveComp->bRequestedMoveUseAcceleration = true;
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	// Chest orange power-core weakpoint collider
	CoreWeakpointSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CoreWeakpointSphere"));
	if (GetMesh() != nullptr)
	{
		CoreWeakpointSphere->SetupAttachment(GetMesh());
	}
	else
	{
		CoreWeakpointSphere->SetupAttachment(RootComponent);
	}
	CoreWeakpointSphere->SetRelativeLocation(FVector(0.0, 14.0, 62.0));
	CoreWeakpointSphere->InitSphereRadius(16.0f);
	CoreWeakpointSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CoreWeakpointSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CoreWeakpointSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CoreWeakpointSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	CoreWeakpointSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CoreWeakpointSphere->ComponentTags.Add(FName(TEXT("Weakpoint")));

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 115.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(32.f);
	StatusText->SetVisibility(false);
	StatusText->SetHiddenInGame(true);

	// Load custom Blender 3D VFX meshes, Decal materials, and StarterContent explosion FX/SFX
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShockMeshAsset(TEXT("/Game/Asset/Boss/VFX/SM_Boss_ShockwaveRing.SM_Boss_ShockwaveRing"));
	if (ShockMeshAsset.Succeeded()) ShockwaveRingMesh = ShockMeshAsset.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArtMeshAsset(TEXT("/Game/Asset/Boss/VFX/SM_Boss_ArtilleryBlast.SM_Boss_ArtilleryBlast"));
	if (ArtMeshAsset.Succeeded()) ArtilleryBlastMesh = ArtMeshAsset.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMeshAsset(TEXT("/Game/Asset/Boss/VFX/SM_Boss_ConeBarrage.SM_Boss_ConeBarrage"));
	if (ConeMeshAsset.Succeeded()) ConeBarrageMesh = ConeMeshAsset.Object;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CircleDecalMat(TEXT("/Game/Asset/Boss/VFX/M_BossTelegraph_Circle.M_BossTelegraph_Circle"));
	if (CircleDecalMat.Succeeded()) CircleTelegraphMaterial = CircleDecalMat.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ConeDecalMat(TEXT("/Game/Asset/Boss/VFX/M_BossTelegraph_Cone.M_BossTelegraph_Cone"));
	if (ConeDecalMat.Succeeded()) ConeTelegraphMaterial = ConeDecalMat.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> EnergyMat(TEXT("/Game/Asset/Boss/VFX/M_BossVFX_Energy.M_BossVFX_Energy"));
	if (EnergyMat.Succeeded()) PatternEnergyMaterial = EnergyMat.Object;

	static ConstructorHelpers::FObjectFinder<UParticleSystem> ExpFxAsset(TEXT("/Game/Asset/StarterContent/Particles/P_Explosion.P_Explosion"));
	if (ExpFxAsset.Succeeded()) ImpactExplosionFX = ExpFxAsset.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> ExpSfxAsset(TEXT("/Game/Asset/StarterContent/Audio/Explosion_Cue.Explosion_Cue"));
	if (ExpSfxAsset.Succeeded()) ImpactExplosionSound = ExpSfxAsset.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> MuzzleFlashAsset(TEXT("/Game/MuzzleFlash/MuzzleFlash/Niagara/NS_MuzzleFlash.NS_MuzzleFlash"));
	if (MuzzleFlashAsset.Succeeded()) MachineGunMuzzleFlashFX = MuzzleFlashAsset.Object;

	TelegraphDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("TelegraphDecal"));
	TelegraphDecal->SetupAttachment(RootComponent);
	TelegraphDecal->SetUsingAbsoluteLocation(true);
	TelegraphDecal->SetUsingAbsoluteRotation(true);
	TelegraphDecal->SetUsingAbsoluteScale(true);
	TelegraphDecal->SetVisibility(false);

	PatternVFXMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PatternVFXMesh"));
	PatternVFXMesh->SetupAttachment(RootComponent);
	PatternVFXMesh->SetUsingAbsoluteLocation(true);
	PatternVFXMesh->SetUsingAbsoluteRotation(true);
	PatternVFXMesh->SetUsingAbsoluteScale(true);
	PatternVFXMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PatternVFXMesh->SetCastShadow(false);
	PatternVFXMesh->SetReceivesDecals(false);
	PatternVFXMesh->SetVisibility(false);

	PatternFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PatternFlashLight"));
	PatternFlashLight->SetupAttachment(RootComponent);
	PatternFlashLight->SetUsingAbsoluteLocation(true);
	PatternFlashLight->SetIntensityUnits(ELightUnits::Candelas);
	PatternFlashLight->SetIntensity(0.f);
	PatternFlashLight->SetAttenuationRadius(1800.f);
	PatternFlashLight->SetCastShadows(false);
	PatternFlashLight->SetVisibility(false);

	SetActorScale3D(FVector(3.5f));
}

void ACentralBoss::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACentralBoss, Team);
	DOREPLIFETIME(ACentralBoss, BossState);
	DOREPLIFETIME(ACentralBoss, AssignedPushLane);
	DOREPLIFETIME(ACentralBoss, MaxHP);
	DOREPLIFETIME(ACentralBoss, AlliedMaxHP);
	DOREPLIFETIME(ACentralBoss, CurrentHP);
	DOREPLIFETIME(ACentralBoss, bIsAlive);
	DOREPLIFETIME(ACentralBoss, bIsActive);
	DOREPLIFETIME(ACentralBoss, bIsWalking);
}

void ACentralBoss::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();
	NeutralMaxHP = MaxHP;
	BaseNeutralMaxHP = MaxHP;
	BaseAlliedMaxHP = AlliedMaxHP;
	BaseMachineGunDamage = MachineGunDamage;
	BaseShockwaveDamage = ShockwaveDamage;
	BaseArtilleryDamage = ArtilleryDamage;
	BaseLaneAttackDamage = LaneAttackDamage;
	bBaseStatsCached = true;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = ChaseWalkSpeed;
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->bUseControllerDesiredRotation = false;
		MoveComp->RotationRate = FRotator(0.f, 200.f, 0.f);
		MoveComp->MaxStepHeight = 60.f;
		MoveComp->bRunPhysicsWithNoController = true;
		MoveComp->bUseRVOAvoidance = true;
		MoveComp->AvoidanceConsiderationRadius = 260.f;
		MoveComp->AvoidanceWeight = 0.9f;
		MoveComp->bRequestedMoveUseAcceleration = true;
	}

	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}

	if (HasAuthority())
	{
		// Visible in central plaza immediately in Standby mode; activates when attacked
		Team = ETeamType::Neutral;
		BossState = EBossState::NeutralStandby;
		bIsAlive = true;
		bIsActive = false;
		bIsWalking = false;
		CurrentHP = MaxHP;
		if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
		{
			ApplyDayNightScaling(GS->GetMonsterHPMultiplier(), GS->GetMonsterAttackMultiplier());
		}
		Multicast_SetBossActive(true);
		ApplyLocomotionAnim(false);
		UpdateStatusText();
	}
	SyncOutlineStencil();
}

void ACentralBoss::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (FMath::Fmod(NowSec, 0.5f) < DeltaTime)
	{
		SyncOutlineStencil();
	}
	UpdateTelegraphAndVFX(DeltaTime);

	// Resume walk/idle locomotion animation once a one-shot attack animation finishes
	if (bWasLockedForAttackAnim && GetWorld() != nullptr && GetWorld()->GetTimeSeconds() >= AttackAnimLockUntil)
	{
		bWasLockedForAttackAnim = false;
		ApplyLocomotionAnim(bIsWalking);
	}

	if (bBossDeathDissolveActive)
	{
		BossDeathDissolveElapsed += DeltaTime;
		if (USkeletalMeshComponent* SkMesh = GetMesh())
		{
			// 0.0 ~ 1.05s: Heavy mechanical collapse onto the arena floor
			const float FallAlpha = FMath::InterpEaseIn(0.f, 1.f, FMath::Clamp(BossDeathDissolveElapsed / 1.05f, 0.f, 1.f), 2.3f);
			const FRotator FallRot = BossMeshDefaultRelRot + FRotator(-76.f * FallAlpha, 0.f, 12.f * FallAlpha);
			const FVector FallLoc = BossMeshDefaultRelLoc + FVector(0.f, 0.f, -55.f * FallAlpha);
			SkMesh->SetRelativeLocationAndRotation(FallLoc, FallRot);

			// 0.95 ~ 2.45s: Dissolve away with molten gold-orange energy edge
			constexpr float DissolveStart = 0.95f;
			constexpr float DissolveDur = 1.50f;
			if (BossDeathDissolveElapsed >= DissolveStart)
			{
				if (!bBossDissolveApplied)
				{
					bBossDissolveApplied = true;
					BossCachedOriginalMaterials.Reset();
					const int32 NumMats = SkMesh->GetNumMaterials();
					for (int32 i = 0; i < NumMats; ++i)
					{
						BossCachedOriginalMaterials.Add(SkMesh->GetMaterial(i));
					}
					if (UMaterialInterface* DissolveBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Dissolve/M_DeathDissolve.M_DeathDissolve")))
					{
						if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(DissolveBase, this))
						{
							MID->SetVectorParameterValue(TEXT("BaseColorTint"), FLinearColor(0.12f, 0.13f, 0.16f, 1.f));
							MID->SetVectorParameterValue(TEXT("EdgeColor"), FLinearColor(1.0f, 0.45f, 0.10f, 1.f));
							MID->SetScalarParameterValue(TEXT("DissolveAmount"), 0.f);
							for (int32 i = 0; i < NumMats; ++i)
							{
								SkMesh->SetMaterial(i, MID);
							}
							BossDeathDissolveMID = MID;
						}
					}
				}
				const float DissolveAlpha = FMath::Clamp((BossDeathDissolveElapsed - DissolveStart) / DissolveDur, 0.f, 1.f);
				if (BossDeathDissolveMID.IsValid())
				{
					BossDeathDissolveMID->SetScalarParameterValue(TEXT("DissolveAmount"), DissolveAlpha);
				}
				if (DissolveAlpha >= 1.f)
				{
					SkMesh->SetVisibility(false, true);
					bBossDeathDissolveActive = false;
				}
			}
		}
		return;
	}

	if (!HasAuthority() || GetWorld() == nullptr || !bIsAlive)
	{
		return;
	}

	ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>();
	if (GS != nullptr && GS->MatchPhase != EMatchPhase::InProgress)
	{
		if (AAIController* AICon = Cast<AAIController>(GetController()))
		{
			AICon->StopMovement();
		}
		SetWalkingState(false);
		return;
	}

	// Allied minion-like lane push mode
	if (BossState == EBossState::AlliedLanePush)
	{
		TickAlliedLanePush(DeltaTime);
		return;
	}

	// Optional legacy timer-based activation if bActivateOnFirstHit is disabled
	if (!bActivateOnFirstHit && !bInitialActivationDone && GS != nullptr)
	{
		if (GS->MatchElapsedTime >= InitialActivationTime)
		{
			bInitialActivationDone = true;
			ActivateBoss();
		}
		return;
	}

	if (!bIsActive)
	{
		return;
	}

	AActor* Target = FindNearestPlayerInArena();
	if (Target == nullptr)
	{
		// Walk back to central plaza HomeLocation if displaced
		const FVector ToHome = HomeLocation - GetActorLocation();
		const float DistToHome = ToHome.Size2D();
		if (DistToHome > 120.f)
		{
			const FVector HomeDir = ToHome.GetSafeNormal2D();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), HomeDir.Rotation(), DeltaTime, 4.0f));
			AddMovementInput(HomeDir, 1.0f);
			SetWalkingState(true);
		}
		else
		{
			SetWalkingState(false);
		}

		// Regenerate slowly if nobody is fighting the boss, then return to Standby
		if (CurrentHP < MaxHP)
		{
			CurrentHP = FMath::Clamp(CurrentHP + (MaxHP * 0.05f * DeltaTime), 0.f, MaxHP);
			OnHealthChanged.Broadcast(CurrentHP, MaxHP);
			UpdateStatusText();
		}
		else if (bActivateOnFirstHit && DistToHome <= 120.f)
		{
			ReturnToStandby();
		}
		return;
	}

	// Hold position and facing while winding up a telegraphed pattern so telegraph decal == actual impact area
	const bool bIsWindingUpPattern = GetWorld()->GetTimerManager().IsTimerActive(TelegraphTimerHandle);
	if (bIsWindingUpPattern)
	{
		SetWalkingState(false);
		return;
	}

	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const FVector LookDir = ToTarget.GetSafeNormal2D();
	if (!LookDir.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), LookDir.Rotation(), DeltaTime, 5.0f));
	}

	// Chase player up to ChaseStopDistance while staying within MaxLeashDistance of central plaza
	const float DistToTarget = ToTarget.Size2D();
	const float DistFromHome = FVector::Dist2D(GetActorLocation(), HomeLocation);
	const bool bWithinLeash = (DistFromHome < MaxLeashDistance) ||
		(FVector::Dist2D(Target->GetActorLocation(), HomeLocation) < DistFromHome);

	if (DistToTarget > ChaseStopDistance && bWithinLeash && !LookDir.IsNearlyZero())
	{
		AddMovementInput(LookDir, 1.0f);
		SetWalkingState(true);
	}
	else
	{
		SetWalkingState(false);
	}

	PatternCooldown -= DeltaTime;
	if (PatternCooldown <= 0.f)
	{
		StartNextAttackPattern(Target);
		PatternCooldown = PatternInterval;
	}
}

void ACentralBoss::RespawnBossStandby()
{
	if (!HasAuthority())
	{
		return;
	}

	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		AICon->StopMovement();
	}

	SetActorLocation(HomeLocation, false, nullptr, ETeleportType::TeleportPhysics);
	Team = ETeamType::Neutral;
	BossState = EBossState::NeutralStandby;
	bIsAlive = true;
	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		ApplyDayNightScaling(GS->GetMonsterHPMultiplier(), GS->GetMonsterAttackMultiplier());
	}
	MaxHP = NeutralMaxHP;
	CurrentHP = MaxHP;
	bIsActive = false;
	bIsWalking = false;
	LaneWaypoints.Reset();
	CurrentWaypointIndex = 0;
	CurrentLaneTarget = nullptr;
	AggroAttacker = nullptr;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = ChaseWalkSpeed;
		MoveComp->SetMovementMode(MOVE_Walking);
	}

	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	Multicast_SetBossActive(true);
	ApplyLocomotionAnim(false);
	SyncOutlineStencil();
	UpdateStatusText();
}

void ACentralBoss::ApplyDayNightScaling(float HPMultiplier, float AttackMultiplier)
{
	if (!HasAuthority())
	{
		return;
	}

	if (!bBaseStatsCached)
	{
		BaseNeutralMaxHP = MaxHP;
		BaseAlliedMaxHP = AlliedMaxHP;
		BaseMachineGunDamage = MachineGunDamage;
		BaseShockwaveDamage = ShockwaveDamage;
		BaseArtilleryDamage = ArtilleryDamage;
		BaseLaneAttackDamage = LaneAttackDamage;
		bBaseStatsCached = true;
	}

	const float ClampedHPMult = FMath::Max(1.f, HPMultiplier);
	const float ClampedAtkMult = FMath::Max(1.f, AttackMultiplier);
	const float OldEffectiveMaxHP = FMath::Max(1.f, GetMaxHP());
	const float HPRatio = bIsAlive ? FMath::Clamp(CurrentHP / OldEffectiveMaxHP, 0.f, 1.f) : 0.f;

	NeutralMaxHP = FMath::RoundToFloat(BaseNeutralMaxHP * ClampedHPMult);
	MaxHP = NeutralMaxHP;
	AlliedMaxHP = FMath::RoundToFloat(BaseAlliedMaxHP * ClampedHPMult);

	MachineGunDamage = BaseMachineGunDamage * ClampedAtkMult;
	ShockwaveDamage = BaseShockwaveDamage * ClampedAtkMult;
	ArtilleryDamage = BaseArtilleryDamage * ClampedAtkMult;
	LaneAttackDamage = BaseLaneAttackDamage * ClampedAtkMult;

	if (bIsAlive)
	{
		const float NewEffectiveMaxHP = FMath::Max(1.f, GetMaxHP());
		CurrentHP = FMath::Clamp(HPRatio * NewEffectiveMaxHP, 1.f, NewEffectiveMaxHP);
		OnHealthChanged.Broadcast(CurrentHP, NewEffectiveMaxHP);
	}

	UpdateStatusText();
}

void ACentralBoss::ActivateBoss()
{
	if (!HasAuthority() || !bIsAlive || bIsActive || BossState == EBossState::AlliedLanePush)
	{
		return;
	}

	bIsActive = true;
	BossState = EBossState::NeutralActive;
	bInitialActivationDone = true;
	PatternCooldown = 1.5f;
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		GS->bIsBossActive = true;
		GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("SIEGE-01 : TITAN Activated!")));
	}
}

void ACentralBoss::ReturnToStandby()
{
	if (!HasAuthority() || !bIsActive || BossState == EBossState::AlliedLanePush)
	{
		return;
	}

	bIsActive = false;
	BossState = EBossState::NeutralStandby;
	SetWalkingState(false);
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(TelegraphTimerHandle);
	}
	UpdateStatusText();

	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		GS->bIsBossActive = false;
	}
}

void ACentralBoss::ConvertToAlliedTeam(ETeamType NewTeam, AActor* KillerActor)
{
	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(TelegraphTimerHandle);
	GetWorld()->GetTimerManager().ClearTimer(RespawnTimerHandle);

	Team = NewTeam;
	BossState = EBossState::AlliedLanePush;
	bIsAlive = true;
	bIsActive = true;
	CurrentHP = GetMaxHP();
	CurrentLaneTarget = nullptr;
	AggroAttacker = nullptr;
	AggroExpireTime = 0.f;
	LaneAttackCooldown = 0.4f;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = LaneWalkSpeed;
		MoveComp->SetMovementMode(MOVE_Walking);
	}

	if (GetController() == nullptr)
	{
		SpawnDefaultController();
	}

	BuildLanePushPath(NewTeam, KillerActor);

	if (ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
	{
		GS->bIsBossActive = false;
	}

	if (ATPSAOSGameMode* GM = GetWorld()->GetAuthGameMode<ATPSAOSGameMode>())
	{
		GM->GrantBossReward(NewTeam);
	}

	if (ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
	{
		const FString TeamStr = (NewTeam == ETeamType::Blue) ? TEXT("Blue") : TEXT("Red");
		const FString LaneStr = (AssignedPushLane == ELaneType::Bottom) ? TEXT("Bottom") : TEXT("Top");
		GS->Multicast_BroadcastAnnouncement(FText::FromString(
			FString::Printf(TEXT("%s Team Captured TITAN! Marching down %s Lane!"), *TeamStr, *LaneStr)));
	}

	OnHealthChanged.Broadcast(CurrentHP, GetMaxHP());
	OnBossCaptured.Broadcast(NewTeam, AssignedPushLane);
	SyncOutlineStencil();
	UpdateStatusText();
}

void ACentralBoss::BuildLanePushPath(ETeamType PushTeam, AActor* KillerActor)
{
	LaneWaypoints.Reset();
	CurrentWaypointIndex = 0;

	if (GetWorld() == nullptr)
	{
		return;
	}

	const ETeamType EnemyTeam = (PushTeam == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
	const FVector BossLoc = GetActorLocation();

	// Locate enemy core
	FVector EnemyCoreLoc = (EnemyTeam == ETeamType::Red)
		? FVector(7600.f, 7600.f, 50.f)
		: FVector(-7600.f, -7600.f, 50.f);
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (Core->Team == EnemyTeam)
			{
				EnemyCoreLoc = Core->GetActorLocation();
				break;
			}
		}
	}

	// Locate alive enemy turrets per lane
	ATurretActor* EnemyTopTurret = nullptr;
	ATurretActor* EnemyBotTurret = nullptr;
	for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
	{
		if (ATurretActor* Turret = *It)
		{
			if (Turret->Team == EnemyTeam && !Turret->IsDestroyed())
			{
				if (Turret->Lane == ELaneType::Top)
				{
					EnemyTopTurret = Turret;
				}
				else if (Turret->Lane == ELaneType::Bottom)
				{
					EnemyBotTurret = Turret;
				}
			}
		}
	}

	// Build candidate forward waypoints for a given lane from its matching MinionSpawner
	auto BuildForwardWaypointsForLane = [&](ELaneType CandidateLane, ATurretActor* LaneEnemyTurret) -> TArray<FVector>
	{
		TArray<FVector> RawWaypoints;
		for (TActorIterator<AMinionSpawner> It(GetWorld()); It; ++It)
		{
			if (AMinionSpawner* Spawner = *It)
			{
				if (Spawner->Team == PushTeam && Spawner->Lane == CandidateLane)
				{
					for (AActor* WPActor : Spawner->WaypointActors)
					{
						if (WPActor != nullptr)
						{
							RawWaypoints.Add(WPActor->GetActorLocation());
						}
					}
					if (RawWaypoints.Num() == 0)
					{
						RawWaypoints = Spawner->DirectWaypoints;
					}
					break;
				}
			}
		}

		TArray<FVector> Forward;
		const float BossDistToCore = FVector::Dist2D(BossLoc, EnemyCoreLoc);
		for (int32 i = 0; i < RawWaypoints.Num(); ++i)
		{
			const FVector& WP = RawWaypoints[i];
			const bool bIsLast = (i == RawWaypoints.Num() - 1);
			if (bIsLast || FVector::Dist2D(WP, EnemyCoreLoc) < BossDistToCore - 200.f)
			{
				Forward.Add(WP);
			}
		}

		// Ensure we pass through the lane's enemy turret before heading to the core if no mid-lane waypoint was kept
		if (Forward.Num() <= 1 && LaneEnemyTurret != nullptr)
		{
			Forward.Insert(LaneEnemyTurret->GetActorLocation(), 0);
		}

		if (Forward.Num() == 0)
		{
			if (LaneEnemyTurret != nullptr)
			{
				Forward.Add(LaneEnemyTurret->GetActorLocation());
			}
			Forward.Add(EnemyCoreLoc);
		}
		return Forward;
	};

	const TArray<FVector> TopPath = BuildForwardWaypointsForLane(ELaneType::Top, EnemyTopTurret);
	const TArray<FVector> BotPath = BuildForwardWaypointsForLane(ELaneType::Bottom, EnemyBotTurret);

	// Choose lane: explicit designer override, or auto-pick closest lane to killer (tie-breaker: lane with alive enemy turret)
	ELaneType ChosenLane = ELaneType::Top;
	if (PreferredPushLane == ELaneType::Top || PreferredPushLane == ELaneType::Bottom)
	{
		ChosenLane = PreferredPushLane;
	}
	else
	{
		const FVector RefLoc = (KillerActor != nullptr) ? KillerActor->GetActorLocation() : BossLoc;
		const float TopDist = (TopPath.Num() > 0) ? FVector::Dist2D(RefLoc, TopPath[0]) : MAX_flt;
		const float BotDist = (BotPath.Num() > 0) ? FVector::Dist2D(RefLoc, BotPath[0]) : MAX_flt;

		if (FMath::Abs(TopDist - BotDist) > 150.f)
		{
			ChosenLane = (TopDist <= BotDist) ? ELaneType::Top : ELaneType::Bottom;
		}
		else if ((EnemyTopTurret != nullptr) != (EnemyBotTurret != nullptr))
		{
			ChosenLane = (EnemyTopTurret != nullptr) ? ELaneType::Top : ELaneType::Bottom;
		}
		else
		{
			ChosenLane = ELaneType::Top;
		}
	}

	AssignedPushLane = ChosenLane;
	LaneWaypoints = (ChosenLane == ELaneType::Bottom) ? BotPath : TopPath;
}

namespace
{
	float GetBossTargetSurfaceRadius2D(const AActor* Target)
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
		return 0.f;
	}
}

void ACentralBoss::TickAlliedLanePush(float DeltaTime)
{
	LaneAttackCooldown = FMath::Max(0.f, LaneAttackCooldown - DeltaTime);

	// Validate current lane target
	AActor* Target = CurrentLaneTarget.Get();
	if (Target != nullptr)
	{
		const float TargetRadius = GetBossTargetSurfaceRadius2D(Target);
		const float SurfaceDist = FMath::Max(0.f, FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) - TargetRadius);
		bool bStillValid = IsValid(Target) &&
			TPSAOSTeamUtils::IsActorAlive(Target) &&
			TPSAOSTeamUtils::AreEnemies(this, Target) &&
			SurfaceDist <= LaneChaseRange;

		if (const AProductionCore* Core = Cast<AProductionCore>(Target))
		{
			if (Core->IsImmune())
			{
				bStillValid = false;
			}
		}

		if (!bStillValid)
		{
			Target = nullptr;
			CurrentLaneTarget = nullptr;
		}
	}

	LaneTargetScanTimer -= DeltaTime;
	if (Target == nullptr && LaneTargetScanTimer <= 0.f)
	{
		Target = AcquireLaneTarget();
		CurrentLaneTarget = Target;
		LaneTargetScanTimer = 0.28f;
	}

	if (Target != nullptr)
	{
		const float TargetRadius = GetBossTargetSurfaceRadius2D(Target);
		float EffectiveRange = LaneAttackRange + TargetRadius;
		// Always step inside an enemy turret's AttackRange so its out-of-range shield never blocks our shots
		if (const ATurretActor* EnemyTurret = Cast<ATurretActor>(Target))
		{
			EffectiveRange = FMath::Min(EffectiveRange, FMath::Max(250.f, EnemyTurret->AttackRange - 150.f));
		}

		const float Dist2D = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
		if (Dist2D <= EffectiveRange)
		{
			bHasNavMoveGoal = false;
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				AICon->StopMovement();
			}
			SetWalkingState(false);

			const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero())
			{
				const FRotator DesiredRot(0.f, ToTarget.Rotation().Yaw, 0.f);
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredRot, DeltaTime, 6.0f));
			}

			if (LaneAttackCooldown <= 0.f)
			{
				PerformLaneAttack(Target);
				LaneAttackCooldown = LaneAttackInterval;
			}
		}
		else
		{
			MoveTowardsLocation(Target->GetActorLocation(), FMath::Max(120.f, EffectiveRange * 0.75f));
			SetWalkingState(GetVelocity().Size2D() > 25.f);
		}
		return;
	}

	// Advance along lane waypoints just like ARobotMinion
	if (LaneWaypoints.IsValidIndex(CurrentWaypointIndex))
	{
		const FVector Waypoint = LaneWaypoints[CurrentWaypointIndex];
		if (FVector::Dist2D(GetActorLocation(), Waypoint) <= 420.f)
		{
			if (CurrentWaypointIndex + 1 < LaneWaypoints.Num())
			{
				CurrentWaypointIndex++;
			}
			else
			{
				// Reached final waypoint; if enemy core is still immune, seek any alive enemy turret
				for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
				{
					ATurretActor* Turret = *It;
					if (Turret != nullptr && !Turret->IsDestroyed() && TPSAOSTeamUtils::AreEnemies(this, Turret))
					{
						LaneWaypoints.Add(Turret->GetActorLocation());
						CurrentWaypointIndex++;
						break;
					}
				}
			}
		}
		else
		{
			MoveTowardsLocation(Waypoint, 220.f);
		}
	}

	SetWalkingState(GetVelocity().Size2D() > 25.f);
}

AActor* ACentralBoss::AcquireLaneTarget() const
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	const FVector MyLoc = GetActorLocation();
	const float DetectSq = FMath::Square(LaneDetectionRange);

	// Temporarily retaliate against attacking enemy player if within range
	if (AggroAttacker.IsValid() && GetWorld()->GetTimeSeconds() < AggroExpireTime)
	{
		AActor* Attacker = AggroAttacker.Get();
		if (TPSAOSTeamUtils::IsActorAlive(Attacker) && TPSAOSTeamUtils::AreEnemies(this, Attacker) &&
			FVector::DistSquared2D(MyLoc, Attacker->GetActorLocation()) <= DetectSq)
		{
			return Attacker;
		}
	}

	// Priority 1: Enemy Minions
	AActor* BestMinion = nullptr;
	float BestMinionDistSq = DetectSq;
	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Minion = *It;
		if (Minion != nullptr && Minion->Team != ETeamType::Neutral &&
			TPSAOSTeamUtils::IsActorAlive(Minion) && TPSAOSTeamUtils::AreEnemies(this, Minion))
		{
			const float DistSq = FVector::DistSquared2D(MyLoc, Minion->GetActorLocation());
			if (DistSq < BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				BestMinion = Minion;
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
			const float DistSq = FVector::DistSquared2D(MyLoc, Player->GetActorLocation());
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

	// Priority 3: Enemy Turrets & Vulnerable Enemy Cores (use surface distance)
	AActor* BestStruct = nullptr;
	float BestStructDistSq = DetectSq;
	for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
	{
		ATurretActor* Turret = *It;
		if (Turret != nullptr && !Turret->IsDestroyed() && TPSAOSTeamUtils::AreEnemies(this, Turret))
		{
			const float SurfaceDist = FMath::Max(0.f, FVector::Dist2D(MyLoc, Turret->GetActorLocation()) - GetBossTargetSurfaceRadius2D(Turret));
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
			const float SurfaceDist = FMath::Max(0.f, FVector::Dist2D(MyLoc, Core->GetActorLocation()) - GetBossTargetSurfaceRadius2D(Core));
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

void ACentralBoss::MoveTowardsLocation(const FVector& Dest, float AcceptanceRadius)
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
			const bool bDestMoved = FVector::DistSquared2D(LastNavDest, Dest) > FMath::Square(160.f);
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
					if (NavSys->ProjectPointToNavigation(Dest, Projected, FVector(450.f, 450.f, 250.f)))
					{
						NavDest = Projected.Location;
					}
				}
			}

			const EPathFollowingRequestResult::Type Result = AICon->MoveToLocation(NavDest, AcceptanceRadius, true, true, false, true);
			LastNavDest = Dest;
			NextRepathTime = Now + 0.45f;
			bHasNavMoveGoal = (Result != EPathFollowingRequestResult::Failed);
			bMovedByNav = bHasNavMoveGoal;
		}
	}

	if (!bMovedByNav)
	{
		const FVector Dir = (Dest - GetActorLocation()).GetSafeNormal2D();
		if (!Dir.IsNearlyZero())
		{
			AddMovementInput(Dir, 1.0f);
		}
	}
}

void ACentralBoss::PerformLaneAttack(AActor* Target)
{
	if (Target == nullptr)
	{
		return;
	}

	float FinalDamage = LaneAttackDamage;
	if (Target->IsA<ATurretActor>() || Target->IsA<AProductionCore>())
	{
		FinalDamage *= LaneStructureDamageMultiplier;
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
	const float SurfaceDist = FMath::Max(0.f, FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) - GetBossTargetSurfaceRadius2D(Target));
	const bool bCloseRange = SurfaceDist <= 380.f;
	Multicast_OnLaneAttackVisual(VisualTargetLoc, bCloseRange);
}

void ACentralBoss::HandleFinalDeath()
{
	if (!HasAuthority())
	{
		return;
	}

	const ETeamType PreviousTeam = Team;
	const bool bWasAllied = (BossState == EBossState::AlliedLanePush);

	bIsAlive = false;
	bIsActive = false;
	bIsWalking = false;
	BossState = EBossState::DeadRespawning;
	CurrentLaneTarget = nullptr;
	LaneWaypoints.Reset();

	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		AICon->StopMovement();
	}
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(TelegraphTimerHandle);
	}
	Multicast_SetBossActive(false);

	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		GS->bIsBossActive = false;
		if (bWasAllied && (PreviousTeam == ETeamType::Blue || PreviousTeam == ETeamType::Red))
		{
			const FString TeamStr = (PreviousTeam == ETeamType::Blue) ? TEXT("Blue") : TEXT("Red");
			GS->Multicast_BroadcastAnnouncement(FText::FromString(
				FString::Printf(TEXT("%s Team's TITAN Destroyed!"), *TeamStr)));
		}
	}

	if (bWasAllied && (PreviousTeam == ETeamType::Blue || PreviousTeam == ETeamType::Red))
	{
		if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
		{
			GM->DistributeMinionXP(GetActorLocation(), PreviousTeam, AlliedKillXPReward);
		}
	}

	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().SetTimer(RespawnTimerHandle, this, &ACentralBoss::RespawnBossStandby, RespawnTime, false);
	}
}

bool ACentralBoss::IsWeakpointHit(FDamageEvent const& DamageEvent, FVector& OutHitLocation) const
{
	const FVector CoreWorldLoc = (CoreWeakpointSphere != nullptr)
		? CoreWeakpointSphere->GetComponentLocation()
		: (GetActorLocation() + FVector(0.f, 0.f, 100.f));

	OutHitLocation = CoreWorldLoc;

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& PointEvent = static_cast<const FPointDamageEvent&>(DamageEvent);
		const FHitResult& Hit = PointEvent.HitInfo;
		OutHitLocation = Hit.ImpactPoint.IsNearlyZero() ? CoreWorldLoc : FVector(Hit.ImpactPoint);

		// 1. Direct hit on chest CoreWeakpointSphere
		if (Hit.Component.IsValid() && (Hit.Component.Get() == CoreWeakpointSphere || Hit.Component->ComponentHasTag(FName(TEXT("Weakpoint")))))
		{
			return true;
		}

		// 2. Weakpoint bone names (chest core / head / shoulder vents)
		const FString BoneStr = Hit.BoneName.ToString().ToLower();
		if (BoneStr.Contains(TEXT("spine_02")) || BoneStr.Contains(TEXT("spine_03")) ||
			BoneStr.Contains(TEXT("spine_04")) || BoneStr.Contains(TEXT("spine_05")) ||
			BoneStr.Contains(TEXT("head")) || BoneStr.Contains(TEXT("neck")) ||
			BoneStr.Contains(TEXT("clavicle")))
		{
			return true;
		}

		// 3. Proximity to glowing orange chest power core
		if (!Hit.ImpactPoint.IsNearlyZero() && FVector::Dist(FVector(Hit.ImpactPoint), CoreWorldLoc) <= WeakpointCoreWorldRadius)
		{
			return true;
		}
	}

	return false;
}

AActor* ACentralBoss::FindNearestPlayerInArena() const
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	const float RadiusSq = FMath::Square(AggroRadius);
	AActor* Best = nullptr;
	float BestDistSq = RadiusSq;

	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player))
		{
			const float DistSq = FVector::DistSquared(HomeLocation, Player->GetActorLocation());
			if (DistSq <= BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Player;
			}
		}
	}
	return Best;
}

void ACentralBoss::StartNextAttackPattern(AActor* PrimaryTarget)
{
	if (PrimaryTarget == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	PendingPattern = static_cast<EBossAttackPattern>(NextPatternIndex % 3);
	NextPatternIndex++;

	float TelegraphRadius = ShockwaveRadius;
	switch (PendingPattern)
	{
	case EBossAttackPattern::MachineGunCone:
		PendingTargetLoc = PrimaryTarget->GetActorLocation();
		TelegraphRadius = AggroRadius;
		break;
	case EBossAttackPattern::GroundShockwave:
		PendingTargetLoc = GetActorLocation();
		TelegraphRadius = ShockwaveRadius;
		break;
	case EBossAttackPattern::ArtilleryStrike:
		PendingTargetLoc = PrimaryTarget->GetActorLocation();
		TelegraphRadius = ArtilleryRadius;
		break;
	}

	Multicast_NotifyTelegraph(PendingPattern, PendingTargetLoc, TelegraphRadius);

	GetWorld()->GetTimerManager().SetTimer(
		TelegraphTimerHandle,
		this,
		&ACentralBoss::ExecutePendingPattern,
		PatternTelegraphDelay,
		false
	);
}

void ACentralBoss::ExecutePendingPattern()
{
	if (!HasAuthority() || !bIsAlive || !bIsActive || GetWorld() == nullptr)
	{
		return;
	}

	FDamageEvent DmgEvent;

	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player == nullptr || !TPSAOSTeamUtils::IsActorAlive(Player))
		{
			continue;
		}

		const FVector PlayerLoc = Player->GetActorLocation();
		if (PendingPattern == EBossAttackPattern::MachineGunCone)
		{
			const FVector BossToPlayer = PlayerLoc - GetActorLocation();
			const float Dist = BossToPlayer.Size();
			if (Dist <= AggroRadius)
			{
				const FVector Forward = (PendingTargetLoc - GetActorLocation()).GetSafeNormal2D();
				const float CosAngle = FVector::DotProduct(Forward, BossToPlayer.GetSafeNormal2D());
				// ~60 degree cone (half-angle 30 deg -> cos(30) ~= 0.866)
				if (CosAngle >= 0.866f)
				{
					Player->TakeDamage(MachineGunDamage, DmgEvent, GetController(), this);
				}
			}
		}
		else if (PendingPattern == EBossAttackPattern::GroundShockwave)
		{
			if (FVector::Dist(GetActorLocation(), PlayerLoc) <= ShockwaveRadius)
			{
				Player->TakeDamage(ShockwaveDamage, DmgEvent, GetController(), this);
			}
		}
		else if (PendingPattern == EBossAttackPattern::ArtilleryStrike)
		{
			if (FVector::Dist(PendingTargetLoc, PlayerLoc) <= ArtilleryRadius)
			{
				Player->TakeDamage(ArtilleryDamage, DmgEvent, GetController(), this);
			}
		}
	}

	const float ImpactRadius = (PendingPattern == EBossAttackPattern::GroundShockwave)
		? ShockwaveRadius
		: ((PendingPattern == EBossAttackPattern::ArtilleryStrike) ? ArtilleryRadius : AggroRadius);
	Multicast_PlayPatternImpact(PendingPattern, PendingTargetLoc, ImpactRadius);
}

float ACentralBoss::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                               AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || !bIsAlive || DamageAmount <= 0.f)
	{
		return 0.f;
	}

	// Block friendly fire once converted to a team
	AActor* InstigatorPawn = (EventInstigator != nullptr) ? EventInstigator->GetPawn() : nullptr;
	AActor* AttackerActor = (DamageCauser != nullptr) ? DamageCauser : InstigatorPawn;
	if (BossState == EBossState::AlliedLanePush && AttackerActor != nullptr && !TPSAOSTeamUtils::AreEnemies(this, AttackerActor))
	{
		return 0.f;
	}

	// Track retaliating attacker while pushing lane
	if (BossState == EBossState::AlliedLanePush && AttackerActor != nullptr && AttackerActor->IsA<ATPS_Player>() && GetWorld() != nullptr)
	{
		AggroAttacker = AttackerActor;
		AggroExpireTime = GetWorld()->GetTimeSeconds() + 3.0f;
	}

	// Preemptive attack provokes Neutral TITAN from Standby -> Active combat!
	if (BossState == EBossState::NeutralStandby && !bIsActive && bActivateOnFirstHit)
	{
		ActivateBoss();
	}

	FVector HitLoc = GetActorLocation();
	const bool bWeakpoint = bEnableCoreWeakpointDamage && IsWeakpointHit(DamageEvent, HitLoc);
	const float Multiplier = bEnableCoreWeakpointDamage
		? (bWeakpoint ? WeakpointDamageMultiplier : HeavyArmorDamageMultiplier)
		: 1.0f;
	const float ScaledDamage = DamageAmount * Multiplier;

	const float EffectiveMaxHP = GetMaxHP();
	const float ActualDamage = FMath::Min(CurrentHP, ScaledDamage);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, EffectiveMaxHP);
	OnHealthChanged.Broadcast(CurrentHP, EffectiveMaxHP);

	if (bWeakpoint)
	{
		Multicast_NotifyWeakpointHit(HitLoc, ActualDamage);
	}
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
		// When defeated while Neutral, convert to killer's team and push down the lane like a minion!
		if (BossState != EBossState::AlliedLanePush)
		{
			ETeamType KillerTeam = TPSAOSTeamUtils::GetActorTeam(DamageCauser);
			if (KillerTeam == ETeamType::None && InstigatorPawn != nullptr)
			{
				KillerTeam = TPSAOSTeamUtils::GetActorTeam(InstigatorPawn);
			}
			if (KillerTeam == ETeamType::None && EventInstigator != nullptr)
			{
				if (const ATPSAOSPlayerState* PS = EventInstigator->GetPlayerState<ATPSAOSPlayerState>())
				{
					KillerTeam = PS->Team;
				}
			}

			// Notify killer & broadcast Boss elimination to Kill Feed
			ATPS_Player* KillerPlayer = Cast<ATPS_Player>(InstigatorPawn != nullptr ? InstigatorPawn : DamageCauser);
			if (KillerPlayer != nullptr)
			{
				FKillConfirmData Confirm;
				Confirm.TargetType = EKillTargetType::CentralBoss;
				Confirm.VictimName = TEXT("CENTRAL TITAN");
				Confirm.XPReward = 100;
				KillerPlayer->Client_NotifyKillConfirmed(Confirm);
			}
			if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
			{
				FKillFeedEvent FeedEvt;
				const APlayerState* KPS = KillerPlayer ? KillerPlayer->GetPlayerState() : nullptr;
				FeedEvt.KillerName = (KPS != nullptr && !KPS->GetPlayerName().IsEmpty())
					? KPS->GetPlayerName()
					: ((KillerTeam == ETeamType::Blue) ? TEXT("BLUE TEAM") : TEXT("RED TEAM"));
				FeedEvt.KillerTeam = KillerTeam;
				FeedEvt.KillerPlayerId = KPS ? KPS->GetPlayerId() : -1;
				FeedEvt.VictimName = TEXT("CENTRAL TITAN");
				FeedEvt.VictimTeam = ETeamType::None;
				FeedEvt.TargetType = EKillTargetType::CentralBoss;
				FeedEvt.WeaponSource = EKillSourceType::AssaultRifle;
				GS->Multicast_BroadcastKillFeed(FeedEvt);
			}

			if (bConvertToAlliedPushOnDeath && (KillerTeam == ETeamType::Blue || KillerTeam == ETeamType::Red))
			{
				ConvertToAlliedTeam(KillerTeam, (InstigatorPawn != nullptr) ? InstigatorPawn : DamageCauser);
			}
			else
			{
				if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
				{
					GM->GrantBossReward(KillerTeam);
				}
				HandleFinalDeath();
			}
		}
		else
		{
			// Defeated while pushing for a team -> dies and schedules neutral respawn
			HandleFinalDeath();
		}
	}

	return ActualDamage;
}

void ACentralBoss::Multicast_SetBossActive_Implementation(bool bAliveVisible)
{
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(bAliveVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (CoreWeakpointSphere != nullptr)
	{
		CoreWeakpointSphere->SetCollisionEnabled(bAliveVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
	if (GetMesh() != nullptr)
	{
		if (bAliveVisible)
		{
			bBossDeathDissolveActive = false;
			bBossDissolveApplied = false;
			if (bBossDeathTransformCached)
			{
				GetMesh()->SetRelativeLocationAndRotation(BossMeshDefaultRelLoc, BossMeshDefaultRelRot);
			}
			for (int32 i = 0; i < BossCachedOriginalMaterials.Num(); ++i)
			{
				if (BossCachedOriginalMaterials[i].IsValid())
				{
					GetMesh()->SetMaterial(i, BossCachedOriginalMaterials[i].Get());
				}
			}
			BossCachedOriginalMaterials.Reset();
			GetMesh()->SetVisibility(true, true);
		}
		else if (BossState == EBossState::DeadRespawning && GetMesh()->IsVisible())
		{
			GetMesh()->Stop();
			if (!bBossDeathTransformCached)
			{
				bBossDeathTransformCached = true;
				BossMeshDefaultRelLoc = GetMesh()->GetRelativeLocation();
				BossMeshDefaultRelRot = GetMesh()->GetRelativeRotation();
			}
			bBossDeathDissolveActive = true;
			bBossDissolveApplied = false;
			BossDeathDissolveElapsed = 0.f;
		}
		else
		{
			GetMesh()->SetVisibility(false, true);
		}
	}
	SyncOutlineStencil();

	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
}

namespace
{
	void SpawnTimedNiagaraFX(
		UWorld* World,
		UNiagaraSystem* System,
		const FVector& Location,
		const FRotator& Rotation,
		const FVector& Scale,
		float DeactivateAfterSeconds,
		float DestroyAfterSeconds)
	{
		if (World == nullptr || System == nullptr)
		{
			return;
		}

		UNiagaraComponent* NC = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			System,
			Location,
			Rotation,
			Scale,
			true,
			true,
			ENCPoolMethod::None
		);
		if (NC == nullptr)
		{
			return;
		}

		TWeakObjectPtr<UNiagaraComponent> WeakNC(NC);
		FTimerHandle DeactivateHandle;
		World->GetTimerManager().SetTimer(
			DeactivateHandle,
			FTimerDelegate::CreateLambda([WeakNC]()
			{
				if (UNiagaraComponent* Comp = WeakNC.Get())
				{
					Comp->Deactivate();
				}
			}),
			FMath::Max(0.05f, DeactivateAfterSeconds),
			false
		);

		FTimerHandle DestroyHandle;
		World->GetTimerManager().SetTimer(
			DestroyHandle,
			FTimerDelegate::CreateLambda([WeakNC]()
			{
				if (UNiagaraComponent* Comp = WeakNC.Get())
				{
					Comp->DeactivateImmediate();
					Comp->DestroyComponent();
				}
			}),
			FMath::Max(DeactivateAfterSeconds + 0.1f, DestroyAfterSeconds),
			false
		);
	}
}

void ACentralBoss::EnsureVFXComponents()
{
	if (ShockwaveRingMesh == nullptr)
		ShockwaveRingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Asset/Boss/VFX/SM_Boss_ShockwaveRing.SM_Boss_ShockwaveRing"));
	if (ArtilleryBlastMesh == nullptr)
		ArtilleryBlastMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Asset/Boss/VFX/SM_Boss_ArtilleryBlast.SM_Boss_ArtilleryBlast"));
	if (ConeBarrageMesh == nullptr)
		ConeBarrageMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Asset/Boss/VFX/SM_Boss_ConeBarrage.SM_Boss_ConeBarrage"));
	if (CircleTelegraphMaterial == nullptr)
		CircleTelegraphMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Asset/Boss/VFX/M_BossTelegraph_Circle.M_BossTelegraph_Circle"));
	if (ConeTelegraphMaterial == nullptr)
		ConeTelegraphMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Asset/Boss/VFX/M_BossTelegraph_Cone.M_BossTelegraph_Cone"));
	if (PatternEnergyMaterial == nullptr)
		PatternEnergyMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Asset/Boss/VFX/M_BossVFX_Energy.M_BossVFX_Energy"));
	if (ImpactExplosionFX == nullptr)
		ImpactExplosionFX = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/Asset/StarterContent/Particles/P_Explosion.P_Explosion"));
	if (ImpactExplosionSound == nullptr)
		ImpactExplosionSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Asset/StarterContent/Audio/Explosion_Cue.Explosion_Cue"));
	if (MachineGunMuzzleFlashFX == nullptr)
		MachineGunMuzzleFlashFX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/MuzzleFlash/MuzzleFlash/Niagara/NS_MuzzleFlash.NS_MuzzleFlash"));

	if (TelegraphDecal == nullptr && RootComponent != nullptr)
	{
		TelegraphDecal = NewObject<UDecalComponent>(this, TEXT("TelegraphDecal"));
		if (TelegraphDecal != nullptr)
		{
			TelegraphDecal->SetupAttachment(RootComponent);
			TelegraphDecal->RegisterComponent();
			TelegraphDecal->SetUsingAbsoluteLocation(true);
			TelegraphDecal->SetUsingAbsoluteRotation(true);
			TelegraphDecal->SetUsingAbsoluteScale(true);
			TelegraphDecal->SetVisibility(false);
		}
	}

	if (PatternVFXMesh == nullptr && RootComponent != nullptr)
	{
		PatternVFXMesh = NewObject<UStaticMeshComponent>(this, TEXT("PatternVFXMesh"));
		if (PatternVFXMesh != nullptr)
		{
			PatternVFXMesh->SetupAttachment(RootComponent);
			PatternVFXMesh->RegisterComponent();
			PatternVFXMesh->SetUsingAbsoluteLocation(true);
			PatternVFXMesh->SetUsingAbsoluteRotation(true);
			PatternVFXMesh->SetUsingAbsoluteScale(true);
			PatternVFXMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			PatternVFXMesh->SetCastShadow(false);
			PatternVFXMesh->SetReceivesDecals(false);
			PatternVFXMesh->SetVisibility(false);
		}
	}

	if (PatternFlashLight == nullptr && RootComponent != nullptr)
	{
		PatternFlashLight = NewObject<UPointLightComponent>(this, TEXT("PatternFlashLight"));
		if (PatternFlashLight != nullptr)
		{
			PatternFlashLight->SetupAttachment(RootComponent);
			PatternFlashLight->RegisterComponent();
			PatternFlashLight->SetUsingAbsoluteLocation(true);
			PatternFlashLight->SetIntensityUnits(ELightUnits::Candelas);
			PatternFlashLight->SetAttenuationRadius(1800.f);
			PatternFlashLight->SetCastShadows(false);
			PatternFlashLight->SetVisibility(false);
		}
	}
}

void ACentralBoss::TriggerNearbyCameraShake(const FVector& Epicenter, float MaxRadius, float MaxIntensity, float Duration) const
{
	UWorld* World = GetWorld();
	if (World == nullptr || MaxRadius <= 1.f)
	{
		return;
	}
	for (TActorIterator<ATPS_Player> It(World); It; ++It)
	{
		if (ATPS_Player* Player = *It)
		{
			if (Player->IsLocallyControlled())
			{
				const float Dist = FVector::Dist(Epicenter, Player->GetActorLocation());
				if (Dist < MaxRadius)
				{
					const float Falloff = FMath::Square(1.f - FMath::Clamp(Dist / MaxRadius, 0.f, 1.f));
					const float FinalIntensity = MaxIntensity * FMath::Clamp(Falloff * 1.15f, 0.15f, 1.0f);
					Player->TriggerCameraShake(FinalIntensity, Duration);
				}
			}
		}
	}
}

void ACentralBoss::UpdateTelegraphAndVFX(float DeltaTime)
{
	if (bTelegraphVisualActive)
	{
		TelegraphElapsed += DeltaTime;
		const float Progress = FMath::Clamp(TelegraphElapsed / FMath::Max(0.05f, TelegraphDuration), 0.f, 1.f);
		if (TelegraphDecalMID != nullptr)
		{
			TelegraphDecalMID->SetScalarParameterValue(TEXT("Progress"), Progress);
		}
		if (TelegraphElapsed >= TelegraphDuration + 0.08f)
		{
			bTelegraphVisualActive = false;
			if (TelegraphDecal != nullptr)
			{
				TelegraphDecal->SetVisibility(false);
			}
		}
	}

	if (bImpactVFXActive)
	{
		ImpactVFXElapsed += DeltaTime;
		const float T = FMath::Clamp(ImpactVFXElapsed / FMath::Max(0.05f, ImpactVFXDuration), 0.f, 1.f);
		const float EaseOut = 1.f - FMath::Pow(1.f - T, 2.5f);
		const float FadeAlpha = FMath::Clamp(1.f - FMath::Pow(T, 1.4f), 0.f, 1.f);

		if (PatternVFXMesh != nullptr)
		{
			const float CurScale = FMath::Lerp(ImpactVFXStartScale, ImpactVFXEndScale, EaseOut);
			if (ActiveImpactPattern == EBossAttackPattern::GroundShockwave)
			{
				const float HeightScale = FMath::Lerp(ImpactVFXEndScale * 0.48f, ImpactVFXEndScale * 0.22f, T);
				PatternVFXMesh->SetWorldScale3D(FVector(CurScale, CurScale, HeightScale));
			}
			else if (ActiveImpactPattern == EBossAttackPattern::ArtilleryStrike)
			{
				const float HeightScale = FMath::Lerp(ImpactVFXStartScale * 1.3f, ImpactVFXEndScale * 0.95f, EaseOut);
				PatternVFXMesh->SetWorldScale3D(FVector(CurScale, CurScale, HeightScale));
			}
			else
			{
				PatternVFXMesh->SetWorldScale3D(FVector(CurScale, CurScale, CurScale * 0.65f));
			}
		}

		if (PatternVFXMID != nullptr)
		{
			PatternVFXMID->SetScalarParameterValue(TEXT("FadeAlpha"), FadeAlpha);
		}

		if (PatternFlashLight != nullptr)
		{
			PatternFlashLight->SetIntensity(ImpactVFXBaseLightIntensity * FadeAlpha * FadeAlpha);
		}

		if (T >= 1.f)
		{
			bImpactVFXActive = false;
			if (PatternVFXMesh != nullptr) PatternVFXMesh->SetVisibility(false);
			if (PatternFlashLight != nullptr) PatternFlashLight->SetVisibility(false);
		}
	}
}

void ACentralBoss::Multicast_NotifyTelegraph_Implementation(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius)
{
	OnPatternTelegraph.Broadcast(Pattern, TargetLocation, Radius);
	EnsureVFXComponents();

	// Play telegraph / wind-up animation
	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		UAnimSequence* PatternAnim = (Pattern == EBossAttackPattern::GroundShockwave && GroundSmashAnim != nullptr)
			? GroundSmashAnim : HeavyFireAnim;
		if (PatternAnim != nullptr)
		{
			SkMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			SkMesh->SetAnimation(PatternAnim);
			SkMesh->SetPosition(0.f, false);
			SkMesh->SetPlayRate(1.0f);
			SkMesh->Play(false);
			bWasLockedForAttackAnim = true;
			if (GetWorld() != nullptr)
			{
				AttackAnimLockUntil = GetWorld()->GetTimeSeconds() + PatternTelegraphDelay + 0.35f;
			}
		}
	}

	if (TelegraphDecal == nullptr)
	{
		return;
	}

	const bool bIsCone = (Pattern == EBossAttackPattern::MachineGunCone);
	UMaterialInterface* BaseDecalMat = bIsCone ? ConeTelegraphMaterial : CircleTelegraphMaterial;
	if (BaseDecalMat == nullptr)
	{
		return;
	}

	if (TelegraphDecalMID == nullptr || TelegraphDecalMID->Parent != BaseDecalMat)
	{
		TelegraphDecalMID = UMaterialInstanceDynamic::Create(BaseDecalMat, this);
	}

	FLinearColor TelegraphColor(1.0f, 0.36f, 0.05f, 1.0f); // Orange Shockwave
	if (Pattern == EBossAttackPattern::ArtilleryStrike)
	{
		TelegraphColor = FLinearColor(1.0f, 0.08f, 0.04f, 1.0f); // Crimson Red Artillery
	}
	else if (Pattern == EBossAttackPattern::MachineGunCone)
	{
		TelegraphColor = FLinearColor(1.0f, 0.72f, 0.08f, 1.0f); // Amber Gold Cone
	}

	if (TelegraphDecalMID != nullptr)
	{
		TelegraphDecalMID->SetVectorParameterValue(TEXT("PrimaryColor"), TelegraphColor);
		TelegraphDecalMID->SetScalarParameterValue(TEXT("EmissiveBoost"), 9.0f);
		TelegraphDecalMID->SetScalarParameterValue(TEXT("Progress"), 0.0f);
		TelegraphDecal->SetDecalMaterial(TelegraphDecalMID);
	}

	const uint8 PatIdx = (Pattern == EBossAttackPattern::MachineGunCone) ? 0
		: (Pattern == EBossAttackPattern::GroundShockwave ? 1 : 2);
	TPSAOSFeel::PlayBossTelegraph(GetWorld(), GetActorLocation(), PatIdx);
	TriggerNearbyCameraShake(GetActorLocation(), 2000.f, 0.16f, 0.25f);

	const FVector BossLoc = GetActorLocation();
	FVector DecalLoc(TargetLocation.X, TargetLocation.Y, 12.f);
	FRotator DecalRot(-90.f, 0.f, 0.f);
	if (bIsCone)
	{
		DecalLoc = FVector(BossLoc.X, BossLoc.Y, 12.f);
		const FVector AimDir = (FVector(TargetLocation) - BossLoc).GetSafeNormal2D();
		const float AimYaw = AimDir.IsNearlyZero() ? GetActorRotation().Yaw : AimDir.Rotation().Yaw;
		// In UE5 Deferred Decals with Pitch=-90, UV +X aligns directly with Yaw=AimYaw (verified visually!)
		DecalRot = FRotator(-90.f, AimYaw, 0.f);
	}

	TelegraphDecal->SetWorldLocation(DecalLoc);
	TelegraphDecal->SetWorldRotation(DecalRot);
	TelegraphDecal->SetWorldScale3D(FVector::OneVector);
	TelegraphDecal->DecalSize = FVector(320.f, Radius, Radius);
	TelegraphDecal->SetVisibility(true);

	bTelegraphVisualActive = true;
	TelegraphElapsed = 0.f;
	TelegraphDuration = PatternTelegraphDelay;
}

void ACentralBoss::Multicast_PlayPatternImpact_Implementation(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius)
{
	EnsureVFXComponents();

	bTelegraphVisualActive = false;
	if (TelegraphDecal != nullptr)
	{
		TelegraphDecal->SetVisibility(false);
	}

	UWorld* World = GetWorld();
	const FVector BossLoc = GetActorLocation();
	FVector ImpactCenter(TargetLocation.X, TargetLocation.Y, 12.f);
	FRotator MeshRot = FRotator::ZeroRotator;
	UStaticMesh* ChosenMesh = ShockwaveRingMesh;
	FLinearColor EnergyColor(1.0f, 0.36f, 0.06f, 1.0f);
	float EmissiveBoost = 22.f;

	if (Pattern == EBossAttackPattern::GroundShockwave)
	{
		ImpactCenter = FVector(BossLoc.X, BossLoc.Y, 8.f);
		ChosenMesh = nullptr;
		EnergyColor = FLinearColor(1.0f, 0.38f, 0.06f, 1.0f);
		EmissiveBoost = 24.f;
		ImpactVFXStartScale = 1.0f;
		ImpactVFXEndScale = 1.0f;
		ImpactVFXDuration = 0.58f;
		ImpactVFXBaseLightIntensity = 240.f;

		if (World != nullptr)
		{
			TPSAOSFeel::SpawnNiagara(World, TEXT("/Game/Asset/Boss/VFX/NS_Boss_Explosion_Large.NS_Boss_Explosion_Large"), ImpactCenter + FVector(0, 0, 20.f), FRotator::ZeroRotator, FVector::OneVector);
			TPSAOSFeel::PlayBossAttack(World, ImpactCenter, 1);
		}
		TriggerNearbyCameraShake(ImpactCenter, 2400.f, 1.15f, 0.55f);
	}
	else if (Pattern == EBossAttackPattern::ArtilleryStrike)
	{
		ImpactCenter = FVector(TargetLocation.X, TargetLocation.Y, 8.f);
		ChosenMesh = nullptr;
		EnergyColor = FLinearColor(1.0f, 0.14f, 0.04f, 1.0f);
		EmissiveBoost = 28.f;
		ImpactVFXStartScale = 1.0f;
		ImpactVFXEndScale = 1.0f;
		ImpactVFXDuration = 0.62f;
		ImpactVFXBaseLightIntensity = 240.f;

		if (World != nullptr)
		{
			TPSAOSFeel::SpawnNiagara(World, TEXT("/Game/Asset/Boss/VFX/NS_Boss_Explosion_Artillery.NS_Boss_Explosion_Artillery"), ImpactCenter + FVector(0, 0, 15.f), FRotator::ZeroRotator, FVector::OneVector);
			TPSAOSFeel::PlayBossAttack(World, ImpactCenter, 2);
		}
		TriggerNearbyCameraShake(ImpactCenter, 2200.f, 0.95f, 0.48f);
	}
	else // MachineGunCone: Niagara NS_MuzzleFlash burst + 60-deg bullet tracer fan (replaces ConeBarrage mesh)
	{
		const FVector AimDir = (FVector(TargetLocation) - BossLoc).GetSafeNormal2D();
		const float AimYaw = AimDir.IsNearlyZero() ? GetActorRotation().Yaw : AimDir.Rotation().Yaw;
		ImpactCenter = BossLoc + FVector(0.f, 0.f, 105.f);
		MeshRot = FRotator(0.f, AimYaw, 0.f);
		ChosenMesh = nullptr; // Use Niagara NS_MuzzleFlash instead of 3D cone mesh
		EnergyColor = FLinearColor(1.0f, 0.72f, 0.10f, 1.0f);
		EmissiveBoost = 20.f;
		ImpactVFXStartScale = 1.0f;
		ImpactVFXEndScale = 1.0f;
		ImpactVFXDuration = 0.42f;
		ImpactVFXBaseLightIntensity = 150.f;

		if (World != nullptr)
		{
			// Spawn scaled Niagara Muzzle Flash bursts sweeping across the 60-degree firing cone (auto-stops cleanly!)
			if (MachineGunMuzzleFlashFX != nullptr)
			{
				for (int32 k = -1; k <= 1; ++k)
				{
					const FRotator FlashRot(0.f, AimYaw + k * 18.f, 0.f);
					const FVector FlashLoc = ImpactCenter + FlashRot.Vector() * 145.f;
					SpawnTimedNiagaraFX(World, MachineGunMuzzleFlashFX, FlashLoc, FlashRot, FVector(3.4f), 0.35f, 0.85f);
				}
			}

			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			for (int32 i = -2; i <= 2; ++i)
			{
				const FRotator RayRot(0.f, AimYaw + i * 13.f, 0.f);
				const FVector RayStart = ImpactCenter + RayRot.Vector() * 125.f;
				const FVector RayEnd = ImpactCenter + RayRot.Vector() * Radius;
				if (ABulletTracer* Tracer = World->SpawnActor<ABulletTracer>(ABulletTracer::StaticClass(), RayStart, FRotator::ZeroRotator, SP))
				{
					Tracer->InitTracer(RayStart, RayEnd, FLinearColor(1.0f, 0.65f, 0.10f), FLinearColor(1.0f, 0.96f, 0.80f), 22000.f, 700.f, 4.5f, 55.f, 0.22f, true, false);
				}
			}
			TPSAOSFeel::PlayBossAttack(World, ImpactCenter, 0);
		}
		TriggerNearbyCameraShake(ImpactCenter, 2000.f, 0.45f, 0.36f);
	}

	if (PatternVFXMesh != nullptr)
	{
		if (ChosenMesh != nullptr)
		{
			PatternVFXMesh->SetStaticMesh(ChosenMesh);
			if (PatternEnergyMaterial != nullptr)
			{
				if (PatternVFXMID == nullptr || PatternVFXMID->Parent != PatternEnergyMaterial)
				{
					PatternVFXMID = UMaterialInstanceDynamic::Create(PatternEnergyMaterial, this);
				}
				if (PatternVFXMID != nullptr)
				{
					PatternVFXMID->SetVectorParameterValue(TEXT("EnergyColor"), EnergyColor);
					PatternVFXMID->SetScalarParameterValue(TEXT("EmissiveBoost"), EmissiveBoost);
					PatternVFXMID->SetScalarParameterValue(TEXT("FadeAlpha"), 1.0f);
					PatternVFXMesh->SetMaterial(0, PatternVFXMID);
				}
			}
			PatternVFXMesh->SetWorldLocation(ImpactCenter);
			PatternVFXMesh->SetWorldRotation(MeshRot);
			PatternVFXMesh->SetWorldScale3D(FVector(ImpactVFXStartScale));
			PatternVFXMesh->SetVisibility(true);
		}
		else
		{
			PatternVFXMesh->SetVisibility(false);
		}
	}

	if (PatternFlashLight != nullptr)
	{
		PatternFlashLight->SetWorldLocation(ImpactCenter + FVector(0.f, 0.f, 90.f));
		PatternFlashLight->SetLightColor(EnergyColor);
		PatternFlashLight->SetIntensity(ImpactVFXBaseLightIntensity);
		PatternFlashLight->SetVisibility(true);
	}

	ActiveImpactPattern = Pattern;
	bImpactVFXActive = true;
	ImpactVFXElapsed = 0.f;
}

void ACentralBoss::Multicast_NotifyWeakpointHit_Implementation(FVector_NetQuantize HitLocation, float FinalDamage)
{
	OnWeakpointHit.Broadcast(HitLocation, FinalDamage);
	bShowWeakpointFlash = true;
	UpdateStatusText();

	if (UWorld* World = GetWorld())
	{
		if (UNiagaraSystem* BossExp = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Asset/Boss/VFX/NS_Boss_Explosion_Large.NS_Boss_Explosion_Large")))
		{
			SpawnTimedNiagaraFX(World, BossExp, FVector(HitLocation), FRotator::ZeroRotator, FVector(0.75f), 0.7f, 1.6f);
		}
		else if (ImpactExplosionFX != nullptr)
		{
			UGameplayStatics::SpawnEmitterAtLocation(World, ImpactExplosionFX, FVector(HitLocation), FRotator::ZeroRotator, FVector(0.65f), true);
		}
		World->GetTimerManager().SetTimer(
			WeakpointFlashTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				bShowWeakpointFlash = false;
				UpdateStatusText();
			}),
			0.75f,
			false
		);
	}
}

void ACentralBoss::Multicast_OnLaneAttackVisual_Implementation(FVector_NetQuantize TargetLocation, bool bCloseRange)
{
	if (GetWorld() == nullptr || !bIsAlive)
	{
		return;
	}

	EnsureVFXComponents();

	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		UAnimSequence* AttackAnim = (bCloseRange && GroundSmashAnim != nullptr) ? GroundSmashAnim : HeavyFireAnim;
		if (AttackAnim != nullptr)
		{
			const float AnimLen = AttackAnim->GetPlayLength();
			const float DesiredDur = FMath::Max(0.45f, LaneAttackInterval * 0.88f);
			const float PlayRate = (AnimLen > 0.05f) ? FMath::Clamp(AnimLen / DesiredDur, 1.0f, 2.5f) : 1.25f;
			SkMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			SkMesh->SetAnimation(AttackAnim);
			SkMesh->SetPosition(0.0f, false);
			SkMesh->SetPlayRate(PlayRate);
			SkMesh->Play(false);
			bWasLockedForAttackAnim = true;
			AttackAnimLockUntil = GetWorld()->GetTimeSeconds() + DesiredDur;
		}
	}

	// Real team-colored energy beam tracer + explosion spark (no DrawDebug!)
	const FLinearColor BeamCol = (Team == ETeamType::Blue)
		? FLinearColor(0.12f, 0.65f, 1.0f)
		: FLinearColor(1.0f, 0.20f, 0.12f);
	const FVector MuzzleLoc = GetActorLocation() + FVector(0.f, 0.f, 95.f) + GetActorForwardVector() * 140.f;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ABulletTracer* Tracer = GetWorld()->SpawnActor<ABulletTracer>(ABulletTracer::StaticClass(), MuzzleLoc, FRotator::ZeroRotator, SP))
	{
		Tracer->InitTracer(MuzzleLoc, FVector(TargetLocation), BeamCol, FLinearColor::White, 22000.f, 700.f, 5.0f, 55.f, 0.18f, true, false);
	}
	TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/Asset/Boss/VFX/NS_Boss_Explosion_Large.NS_Boss_Explosion_Large"), FVector(TargetLocation), FRotator::ZeroRotator, FVector(1.25f));
	TPSAOSFeel::PlayBossAttack(GetWorld(), MuzzleLoc, 0);
	TriggerNearbyCameraShake(FVector(TargetLocation), 1200.f, 0.22f, 0.22f);
}

void ACentralBoss::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, GetMaxHP());
	UpdateStatusText();
}

void ACentralBoss::OnRep_IsWalking()
{
	if (!bWasLockedForAttackAnim)
	{
		ApplyLocomotionAnim(bIsWalking);
	}
}

void ACentralBoss::OnRep_TeamState()
{
	SyncOutlineStencil();
	UpdateStatusText();
	if (BossState == EBossState::AlliedLanePush)
	{
		TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Mid_002_02.NS_Sub_EXP_Mid_002_02"), GetActorLocation() + FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, FVector(1.6f));
		TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Fab/SoulCity/Sound/Cue/Music/Soul_Music_FlyUp01_Cue.Soul_Music_FlyUp01_Cue"), GetActorLocation(), ETPSAudioRange::BossGlobal, 0.90f, 1.0f, 1.0f);
		TriggerNearbyCameraShake(GetActorLocation(), 2600.f, 0.65f, 0.45f);
	}
	else if (BossState == EBossState::DeadRespawning)
	{
		TPSAOSFeel::PlayRobotDestroyed(GetWorld(), GetActorLocation(), true);
		TriggerNearbyCameraShake(GetActorLocation(), 3000.f, 1.15f, 0.65f);
	}
}

void ACentralBoss::SetWalkingState(bool bNewWalking)
{
	if (bIsWalking == bNewWalking)
	{
		return;
	}
	bIsWalking = bNewWalking;
	if (!bWasLockedForAttackAnim)
	{
		ApplyLocomotionAnim(bIsWalking);
	}
}

void ACentralBoss::ApplyLocomotionAnim(bool bWalking)
{
	if (GetMesh() == nullptr)
	{
		return;
	}
	UAnimSequence* TargetAnim = bWalking ? WalkAnim : IdleAnim;
	if (TargetAnim != nullptr)
	{
		GetMesh()->PlayAnimation(TargetAnim, true);
		GetMesh()->SetPlayRate(1.0f);
	}
}

void ACentralBoss::SyncOutlineStencil()
{
	USkeletalMeshComponent* SkMesh = GetMesh();
	if (SkMesh == nullptr)
	{
		return;
	}

	if (!bIsAlive)
	{
		if (SkMesh->bRenderCustomDepth)
		{
			SkMesh->SetRenderCustomDepth(false);
		}
		return;
	}

	int32 DesiredStencil = 2; // Neutral boss -> Gold/Yellow (2)
	if (Team == ETeamType::Blue || Team == ETeamType::Red)
	{
		ETeamType LocalTeam = ETeamType::None;
		if (UWorld* World = GetWorld())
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
		// Friendly -> Blue (4), Enemy -> Red (3) (matches RobotMinion outline convention)
		DesiredStencil = (Team == LocalTeam) ? 4 : 3;
	}

	if (!SkMesh->bRenderCustomDepth)
	{
		SkMesh->SetRenderCustomDepth(true);
	}
	if (SkMesh->CustomDepthStencilValue != DesiredStencil)
	{
		SkMesh->SetCustomDepthStencilValue(DesiredStencil);
	}
}

void ACentralBoss::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}

	if (BossState == EBossState::AlliedLanePush)
	{
		const FString TeamTag = (Team == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED");
		StatusText->SetTextRenderColor((Team == ETeamType::Blue) ? FColor::Cyan : FColor::Red);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[%s TITAN]\n%.0f / %.0f"), *TeamTag, CurrentHP, GetMaxHP())));
		return;
	}

	if (bShowWeakpointFlash)
	{
		StatusText->SetTextRenderColor(FColor::Red);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[SIEGE-01 : TITAN]\nWEAKPOINT x2!  %.0f / %.0f"), CurrentHP, MaxHP)));
	}
	else if (!bIsActive)
	{
		StatusText->SetTextRenderColor(FColor::Yellow);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[SIEGE-01 : TITAN]\n[STANDBY] %.0f / %.0f"), CurrentHP, MaxHP)));
	}
	else
	{
		StatusText->SetTextRenderColor(FColor::Orange);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[SIEGE-01 : TITAN]\n%.0f / %.0f"), CurrentHP, MaxHP)));
	}
}

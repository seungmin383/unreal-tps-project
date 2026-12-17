#include "LobbyCharacterPreview.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

ALobbyCharacterPreview::ALobbyCharacterPreview()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	CharacterMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh"));
	CharacterMesh->SetupAttachment(RootComponent);
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	AssaultRifleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("AssaultRifleMesh"));
	AssaultRifleMesh->SetupAttachment(CharacterMesh, TEXT("hand_rSocket"));
	AssaultRifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SniperRifleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SniperRifleMesh"));
	SniperRifleMesh->SetupAttachment(CharacterMesh, TEXT("hand_rSocket"));
	SniperRifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	KnifeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KnifeMesh"));
	KnifeMesh->SetupAttachment(CharacterMesh, TEXT("hand_rSocket"));
	KnifeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ALobbyCharacterPreview::BeginPlay()
{
	Super::BeginPlay();

	BaseLocation = GetActorLocation();
	BaseYaw = GetActorRotation().Yaw;

	if (CharacterMesh != nullptr)
	{
		if (USkeletalMesh* CharSkm = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")))
		{
			CharacterMesh->SetSkeletalMeshAsset(CharSkm);
		}
		// Apply custom dark tactical military armor PBR material (no default white mannequin!)
		if (UMaterialInterface* ArmorMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lobby/Materials/M_Lobby_TacticalArmor.M_Lobby_TacticalArmor")))
		{
			const int32 NumMats = CharacterMesh->GetNumMaterials();
			for (int32 i = 0; i < NumMats; ++i)
			{
				CharacterMesh->SetMaterial(i, ArmorMat);
			}
		}
		// Use project's custom rifle-ready Animation Blueprint (ABP_Player) so soldiers hold rifles in tactical two-handed stance!
		if (UClass* AnimBP = LoadObject<UClass>(nullptr, TEXT("/Game/Asset/Animations/ABP_Player.ABP_Player_C")))
		{
			CharacterMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			CharacterMesh->SetAnimInstanceClass(AnimBP);
		}
		else if (UAnimSequence* IdleAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle")))
		{
			CharacterMesh->PlayAnimation(IdleAnim, true);
		}
	}

	if (AssaultRifleMesh != nullptr)
	{
		if (USkeletalMesh* M4 = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Fab/FREE_M4_Assault_Rifle_-_Game_Ready_Rigged_PBR/ar_m4_gameready_pack/SkeletalMeshes/ar_m4_gameready_pack.ar_m4_gameready_pack")))
		{
			AssaultRifleMesh->SetSkeletalMeshAsset(M4);
		}
		AssaultRifleMesh->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_rSocket"));
		AssaultRifleMesh->SetRelativeLocation(FVector(-14.f, 4.f, -2.f));
		AssaultRifleMesh->SetRelativeRotation(FRotator(22.91f, 73.07f, 6.55f));
		AssaultRifleMesh->SetRelativeScale3D(FVector(11.0f, 11.0f, 11.0f));
	}

	if (SniperRifleMesh != nullptr)
	{
		if (UStaticMesh* Sidearm = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Weapons/SM_Weapon_Pistol_M9.SM_Weapon_Pistol_M9")))
		{
			SniperRifleMesh->SetStaticMesh(Sidearm);
		}
		SniperRifleMesh->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_rSocket"));
		SniperRifleMesh->SetRelativeLocation(FVector(-5.f, 3.f, -1.5f));
		SniperRifleMesh->SetRelativeRotation(FRotator(22.91f, 73.07f, 6.55f));
		SniperRifleMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
	}

	if (KnifeMesh != nullptr)
	{
		UStaticMesh* Knife = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Fab/Combat_Knife/knife/StaticMeshes/knife.knife"));
		const bool bUsingFabKnife = (Knife != nullptr);
		if (Knife == nullptr)
		{
			Knife = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Lobby/Meshes/SM_Lobby_CombatKnife.SM_Lobby_CombatKnife"));
		}
		if (Knife != nullptr)
		{
			KnifeMesh->SetStaticMesh(Knife);
		}
		KnifeMesh->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_rSocket"));
		if (bUsingFabKnife)
		{
			KnifeMesh->SetRelativeLocation(FVector(-4.f, 4.f, 0.f));
			KnifeMesh->SetRelativeRotation(FRotator(0.f, 163.f, 0.f));
			KnifeMesh->SetRelativeScale3D(FVector(0.075f, 0.075f, 0.075f));
		}
		else
		{
			// On UE5 Mannequin hand_r: -X is wrist->fingers, +Z is thumb/forward grip axis
			KnifeMesh->SetRelativeLocation(FVector(-8.5f, 3.0f, 1.5f));
			KnifeMesh->SetRelativeRotation(FRotator(85.f, 0.f, 90.f));
			KnifeMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
		}
	}

	SetWeaponSlot(CurrentWeaponSlot);
}

void ALobbyCharacterPreview::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsDeployReady)
	{
		DeployWalkElapsed += DeltaTime;

		const FVector CurLoc = GetActorLocation();
		FVector ToDoor = DeployTargetLocation - CurLoc;
		ToDoor.Z = 0.f;
		const float DistToDoor = ToDoor.Size();

		// Smoothly turn around to face the opening hangar blast door (+X)
		if (DistToDoor > 5.f)
		{
			const float DesiredYaw = ToDoor.Rotation().Yaw;
			FRotator CurRot = GetActorRotation();
			CurRot.Yaw = FMath::RInterpTo(CurRot, FRotator(0.f, DesiredYaw, 0.f), DeltaTime, 5.2f).Yaw;
			SetActorRotation(CurRot);
		}

		// Begin slow natural unarmed walk forward toward the open blast door once doors start parting
		if (DeployWalkElapsed >= 0.35f)
		{
			if (!bWalkAnimStarted && CharacterMesh != nullptr)
			{
				bWalkAnimStarted = true;
				if (AssaultRifleMesh != nullptr) AssaultRifleMesh->SetVisibility(false, true);
				if (SniperRifleMesh != nullptr)  SniperRifleMesh->SetVisibility(false, true);
				if (KnifeMesh != nullptr)        KnifeMesh->SetVisibility(false, true);

				if (UAnimSequence* WalkAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd")))
				{
					CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
					CharacterMesh->PlayAnimation(WalkAnim, true);
					CharacterMesh->SetPlayRate(0.76f);
				}
			}

			if (DistToDoor > 15.f)
			{
				const float Ramp = FMath::Clamp((DeployWalkElapsed - 0.35f) / 0.55f, 0.f, 1.f);
				const float WalkSpeed = 230.f * Ramp;
				const FVector Step = ToDoor.GetSafeNormal() * FMath::Min(WalkSpeed * DeltaTime, DistToDoor);
				FVector NextLoc = CurLoc + Step;
				NextLoc.Z = BaseLocation.Z;
				SetActorLocation(NextLoc);
			}
		}
		return;
	}

	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	const float Phase = SlotId * 1.35f;

	// Subtle organic weight shift & breathing yaw micro-motion
	const float YawSway = FMath::Sin(T * 0.55f + Phase) * 2.2f;
	const float TargetYaw = BaseYaw + YawSway;
	FRotator CurRot = GetActorRotation();
	CurRot.Yaw = FMath::FInterpTo(CurRot.Yaw, TargetYaw, DeltaTime, 4.0f);
	SetActorRotation(CurRot);
}

void ALobbyCharacterPreview::SetWeaponSlot(int32 SlotIndex)
{
	if (bIsDeployReady)
	{
		return;
	}
	const int32 NewSlot = FMath::Clamp(SlotIndex, 0, 2);
	const bool bChanged = (NewSlot != CurrentWeaponSlot);
	CurrentWeaponSlot = NewSlot;

	if (AssaultRifleMesh != nullptr)
	{
		AssaultRifleMesh->SetVisibility(CurrentWeaponSlot == 0, true);
	}
	if (SniperRifleMesh != nullptr)
	{
		SniperRifleMesh->SetVisibility(CurrentWeaponSlot == 1, true);
	}
	if (KnifeMesh != nullptr)
	{
		KnifeMesh->SetVisibility(CurrentWeaponSlot == 2, true);
	}

	// Switch character animation stance: Pistol ADS idle for Sidearm (Slot 1), Unarmed idle for Knife (Slot 2), Rifle ABP for Primary (Slot 0)
	if (CharacterMesh != nullptr && bChanged)
	{
		if (CurrentWeaponSlot == 1)
		{
			if (UAnimSequence* PistolIdle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Pistol/MF_Pistol_Idle_ADS.MF_Pistol_Idle_ADS")))
			{
				CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				CharacterMesh->PlayAnimation(PistolIdle, true);
			}
		}
		else if (CurrentWeaponSlot == 2)
		{
			if (UAnimSequence* MeleeIdle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle")))
			{
				CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				CharacterMesh->PlayAnimation(MeleeIdle, true);
			}
		}
		else
		{
			if (UClass* AnimBP = LoadObject<UClass>(nullptr, TEXT("/Game/Asset/Animations/ABP_Player.ABP_Player_C")))
			{
				CharacterMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
				CharacterMesh->SetAnimInstanceClass(AnimBP);
			}
		}
	}
}

void ALobbyCharacterPreview::SetPreviewActive(bool bActive)
{
	SetActorHiddenInGame(!bActive);
}

void ALobbyCharacterPreview::SetDeployReady(bool bReady)
{
	bIsDeployReady = bReady;
	if (bReady)
	{
		DeployWalkElapsed = 0.f;
		bWalkAnimStarted = false;
		if (AssaultRifleMesh != nullptr) AssaultRifleMesh->SetVisibility(false, true);
		if (SniperRifleMesh != nullptr)  SniperRifleMesh->SetVisibility(false, true);
		if (KnifeMesh != nullptr)        KnifeMesh->SetVisibility(false, true);
		DeployTargetLocation = (SlotId == 0)
			? FVector(1140.f, -22.f, BaseLocation.Z)
			: FVector(1160.f, 92.f, BaseLocation.Z);
	}
}

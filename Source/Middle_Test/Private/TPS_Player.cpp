#include "TPS_Player.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "PlayerAnim.h"
#include "PlayerCombatComp.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPSAOSHUD.h"
#include "TPSAOSPlayerState.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"

ATPS_Player::ATPS_Player()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	JumpMaxCount = 2;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	ConstructorHelpers::FObjectFinder<USkeletalMesh> tempSkMesh(
		TEXT("/Script/Engine.SkeletalMesh'/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple'"));
	if (tempSkMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(tempSkMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -90.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		GetMesh()->SetReceivesDecals(false);
		GetMesh()->SetRenderCustomDepth(true);
		GetMesh()->SetCustomDepthStencilValue(1);
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->GetNavAgentPropertiesRef().bCanCrouch = true;
		MoveComp->SetCrouchedHalfHeight(56.f);
		MoveComp->MaxWalkSpeedCrouched = 320.f;
		MoveComp->bCanWalkOffLedgesWhenCrouching = true;
	}

	springArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	if (springArm != nullptr)
	{
		springArm->SetupAttachment(RootComponent);
		springArm->SetRelativeLocation(FVector(0.0, 0.0, 20.0));
		springArm->SetRelativeRotation(FRotator::ZeroRotator);
		springArm->TargetArmLength = 320.0f;
		springArm->SocketOffset = FVector(0.0, 65.0, 65.0);
		springArm->bUsePawnControlRotation = true;
		springArm->bDoCollisionTest = true;
	}

	camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	if (camera != nullptr && springArm != nullptr)
	{
		camera->SetupAttachment(springArm, USpringArmComponent::SocketName);
		camera->bUsePawnControlRotation = false;
	}

	sniperMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SniperMesh"));
	if (sniperMesh != nullptr)
	{
		sniperMesh->SetupAttachment(GetMesh(), TEXT("hand_rSocket"));
		sniperMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		sniperMesh->SetReceivesDecals(false);
		sniperMesh->SetRenderCustomDepth(true);
		sniperMesh->SetCustomDepthStencilValue(1);

		ConstructorHelpers::FObjectFinder<UStaticMesh> tempSniperMesh(
			TEXT("/Script/Engine.StaticMesh'/Game/Asset/SniperGun/sniper11.sniper11'"));
		if (tempSniperMesh.Succeeded())
		{
			sniperMesh->SetStaticMesh(tempSniperMesh.Object);
			sniperMesh->SetRelativeLocation(FVector::ZeroVector);
			sniperMesh->SetRelativeRotation(FRotator::ZeroRotator);
			sniperMesh->SetRelativeScale3D(FVector(0.1, 0.1, 0.1));
		}
	}

	playerStatComponent = CreateDefaultSubobject<UPlayerStatComp>(TEXT("PlayerStatComponent"));
	playerMovementComponent = CreateDefaultSubobject<UPlayerMovementComp>(TEXT("PlayerMovementComponent"));
	playerCombatComponent = CreateDefaultSubobject<UPlayerCombatComp>(TEXT("PlayerCombatComponent"));

	// Buff visual aura components (Red = Overload, Blue = Barrier)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> AuraSphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> OverloadAuraMatFinder(TEXT("/Game/Asset/NeutralRobots/Effects/M_BuffAura_Overload.M_BuffAura_Overload"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BarrierAuraMatFinder(TEXT("/Game/Asset/NeutralRobots/Effects/M_BuffAura_Barrier.M_BuffAura_Barrier"));

	OverloadAuraLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("OverloadAuraLight"));
	if (OverloadAuraLight != nullptr)
	{
		OverloadAuraLight->SetupAttachment(RootComponent);
		OverloadAuraLight->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
		OverloadAuraLight->SetLightColor(FLinearColor(1.0f, 0.14f, 0.08f));
		OverloadAuraLight->SetIntensity(2600.f);
		OverloadAuraLight->SetAttenuationRadius(340.f);
		OverloadAuraLight->SetCastShadows(false);
		OverloadAuraLight->SetVisibility(false);
	}

	OverloadAuraRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OverloadAuraRingMesh"));
	if (OverloadAuraRingMesh != nullptr)
	{
		OverloadAuraRingMesh->SetupAttachment(RootComponent);
		OverloadAuraRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
		OverloadAuraRingMesh->SetRelativeScale3D(FVector(1.30f, 1.30f, 2.05f));
		OverloadAuraRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		OverloadAuraRingMesh->SetCastShadow(false);
		OverloadAuraRingMesh->SetReceivesDecals(false);
		if (AuraSphereMeshFinder.Succeeded())
		{
			OverloadAuraRingMesh->SetStaticMesh(AuraSphereMeshFinder.Object);
		}
		if (OverloadAuraMatFinder.Succeeded())
		{
			OverloadAuraRingMesh->SetMaterial(0, OverloadAuraMatFinder.Object);
		}
		OverloadAuraRingMesh->SetVisibility(false);
	}

	BarrierAuraLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BarrierAuraLight"));
	if (BarrierAuraLight != nullptr)
	{
		BarrierAuraLight->SetupAttachment(RootComponent);
		BarrierAuraLight->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
		BarrierAuraLight->SetLightColor(FLinearColor(0.12f, 0.65f, 1.0f));
		BarrierAuraLight->SetIntensity(2600.f);
		BarrierAuraLight->SetAttenuationRadius(340.f);
		BarrierAuraLight->SetCastShadows(false);
		BarrierAuraLight->SetVisibility(false);
	}

	BarrierAuraRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrierAuraRingMesh"));
	if (BarrierAuraRingMesh != nullptr)
	{
		BarrierAuraRingMesh->SetupAttachment(RootComponent);
		BarrierAuraRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
		BarrierAuraRingMesh->SetRelativeScale3D(FVector(1.45f, 1.45f, 2.20f));
		BarrierAuraRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BarrierAuraRingMesh->SetCastShadow(false);
		BarrierAuraRingMesh->SetReceivesDecals(false);
		if (AuraSphereMeshFinder.Succeeded())
		{
			BarrierAuraRingMesh->SetStaticMesh(AuraSphereMeshFinder.Object);
		}
		if (BarrierAuraMatFinder.Succeeded())
		{
			BarrierAuraRingMesh->SetMaterial(0, BarrierAuraMatFinder.Object);
		}
		BarrierAuraRingMesh->SetVisibility(false);
	}

	// Dynamic self-ambient fill light for dark/shadowed/indoor zones
	DarkZoneAmbientLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DarkZoneAmbientLight"));
	if (DarkZoneAmbientLight != nullptr)
	{
		DarkZoneAmbientLight->SetupAttachment(RootComponent);
		DarkZoneAmbientLight->SetRelativeLocation(FVector(0.f, 0.f, 48.f));
		DarkZoneAmbientLight->SetLightColor(DarkZoneLightColor);
		DarkZoneAmbientLight->SetUseInverseSquaredFalloff(false);
		DarkZoneAmbientLight->SetLightFalloffExponent(2.0f);
		DarkZoneAmbientLight->SetIntensity(0.f);
		DarkZoneAmbientLight->SetAttenuationRadius(DarkZoneLightRadius);
		DarkZoneAmbientLight->SetSourceRadius(45.f);
		DarkZoneAmbientLight->SetCastShadows(false);
		DarkZoneAmbientLight->SetVisibility(false);
	}

	// Auto-load default Enhanced Input assets so WASD/MouseLook/Jump work out of the box
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> IMCDefaultFinder(TEXT("/Game/Input/IMC_Default.IMC_Default"));
	if (IMCDefaultFinder.Succeeded())
	{
		defaultMappingContext = IMCDefaultFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> IMCMouseFinder(TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"));
	if (IMCMouseFinder.Succeeded())
	{
		mouseLookMappingContext = IMCMouseFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UInputAction> IAMoveFinder(TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	if (IAMoveFinder.Succeeded())
	{
		moveAction = IAMoveFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UInputAction> IALookFinder(TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	if (IALookFinder.Succeeded())
	{
		lookAction = IALookFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UInputAction> IAJumpFinder(TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
	if (IAJumpFinder.Succeeded())
	{
		jumpAction = IAJumpFinder.Object;
	}
}

void ATPS_Player::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATPS_Player, Team);
	DOREPLIFETIME(ATPS_Player, TargetLeanAlpha);
}

void ATPS_Player::BeginPlay()
{
	Super::BeginPlay();

	// Self-heal component pointers in case Blueprint CDO reinstancing (Live Coding) cleared serialized references
	if (playerStatComponent == nullptr)
	{
		playerStatComponent = FindComponentByClass<UPlayerStatComp>();
	}
	if (playerMovementComponent == nullptr)
	{
		playerMovementComponent = FindComponentByClass<UPlayerMovementComp>();
	}
	if (playerCombatComponent == nullptr)
	{
		playerCombatComponent = FindComponentByClass<UPlayerCombatComp>();
	}

	if (playerCombatComponent != nullptr)
	{
		playerCombatComponent->InitCombatReferences(camera, sniperMesh);
		if (playerCombatComponent->ImpactEffect == nullptr && explosionEffect != nullptr)
		{
			playerCombatComponent->ImpactEffect = explosionEffect;
		}
		playerCombatComponent->OnWeaponSwitched.AddDynamic(this, &ATPS_Player::HandleWeaponSwitched);
	}

	if (playerStatComponent != nullptr && HasAuthority())
	{
		playerStatComponent->OnDied.AddDynamic(this, &ATPS_Player::HandlePlayerDied);
	}

	if (GetCapsuleComponent() != nullptr)
	{
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	if (GetMesh() != nullptr)
	{
		DefaultMeshRelLoc = GetMesh()->GetRelativeLocation();
		DefaultMeshRelRot = GetMesh()->GetRelativeRotation();
		GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}

	// Smoothly walk up steep/scaled stairs and ledges just by holding Forward (W)
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxStepHeight = 68.f;
		MoveComp->SetWalkableFloorAngle(58.f);
		MoveComp->bUseFlatBaseForFloorChecks = true;
		MoveComp->PerchRadiusThreshold = 15.f;
		MoveComp->PerchAdditionalHeight = 40.f;
		MoveComp->bMaintainHorizontalGroundVelocity = true;
	}

	if (springArm != nullptr)
	{
		springArm->SetRelativeLocation(FVector(0.0, 0.0, 50.0));
		springArm->SetRelativeRotation(FRotator::ZeroRotator);
		springArm->TargetArmLength = 320.0f;
		springArm->SocketOffset = FVector(0.0, 65.0, 45.0);
		springArm->bUsePawnControlRotation = true;
		springArm->bDoCollisionTest = true;
		springArm->ProbeChannel = ECC_Camera;
	}
	if (camera != nullptr)
	{
		if (springArm != nullptr)
		{
			camera->AttachToComponent(springArm, FAttachmentTransformRules::SnapToTargetNotIncludingScale, USpringArmComponent::SocketName);
		}
		camera->SetRelativeLocation(FVector::ZeroVector);
		camera->SetRelativeRotation(FRotator::ZeroRotator);
		camera->bUsePawnControlRotation = false;
	}

	// Ensure Enhanced Input assets are loaded even if Blueprint CDO serialized them as null
	if (defaultMappingContext == nullptr)
	{
		defaultMappingContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Default.IMC_Default"));
	}
	if (mouseLookMappingContext == nullptr)
	{
		mouseLookMappingContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"));
	}
	if (moveAction == nullptr)
	{
		moveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	}
	if (lookAction == nullptr)
	{
		lookAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	}
	if (jumpAction == nullptr)
	{
		jumpAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
	}

	// Prevent turret range decals from painting onto player body or weapon,
	// and mark player body/weapon in CustomDepth so Deferred Post-Process outlines exclude the player
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetReceivesDecals(false);
		GetMesh()->SetRenderCustomDepth(true);
		GetMesh()->SetCustomDepthStencilValue(1);
	}
	if (sniperMesh != nullptr)
	{
		sniperMesh->SetReceivesDecals(false);
		sniperMesh->SetRenderCustomDepth(true);
		sniperMesh->SetCustomDepthStencilValue(1);
	}

	// Create and attach M4 Assault Rifle (Slot 1) and Combat Knife (Slot 3) to hand_rSocket
	if (GetMesh() != nullptr)
	{
		if (AssaultRifleMesh == nullptr)
		{
			AssaultRifleMesh = NewObject<USkeletalMeshComponent>(this, TEXT("AssaultRifleMesh"));
			if (AssaultRifleMesh != nullptr)
			{
				AssaultRifleMesh->SetupAttachment(GetMesh(), TEXT("hand_rSocket"));
				AssaultRifleMesh->RegisterComponent();
				AssaultRifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				AssaultRifleMesh->SetReceivesDecals(false);
				AssaultRifleMesh->SetRenderCustomDepth(true);
				AssaultRifleMesh->SetCustomDepthStencilValue(1);
				if (USkeletalMesh* M4Skm = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Fab/FREE_M4_Assault_Rifle_-_Game_Ready_Rigged_PBR/ar_m4_gameready_pack/SkeletalMeshes/ar_m4_gameready_pack.ar_m4_gameready_pack")))
				{
					AssaultRifleMesh->SetSkeletalMeshAsset(M4Skm);
				}
				// Align M4 with SniperMesh's Blueprint-tuned hand_rSocket orientation (Pitch=22.91, Yaw=73.07, Roll=6.55)
				const FRotator RifleHandRot = (sniperMesh != nullptr)
					? sniperMesh->GetRelativeRotation()
					: FRotator(22.91f, 73.07f, 6.55f);
				AssaultRifleMesh->SetRelativeLocation(FVector(-14.f, 4.f, -2.f));
				AssaultRifleMesh->SetRelativeRotation(RifleHandRot);
				AssaultRifleMesh->SetRelativeScale3D(FVector(11.0f, 11.0f, 11.0f));
			}
		}

		if (KnifeMesh == nullptr)
		{
			KnifeMesh = NewObject<UStaticMeshComponent>(this, TEXT("KnifeMesh"));
			if (KnifeMesh != nullptr)
			{
				KnifeMesh->SetupAttachment(GetMesh(), TEXT("hand_rSocket"));
				KnifeMesh->RegisterComponent();
				KnifeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				KnifeMesh->SetReceivesDecals(false);
				KnifeMesh->SetRenderCustomDepth(true);
				KnifeMesh->SetCustomDepthStencilValue(1);
				UStaticMesh* KnifeSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Fab/Combat_Knife/knife/StaticMeshes/knife.knife"));
				const bool bUsingFabKnife = (KnifeSM != nullptr);
				if (KnifeSM == nullptr)
				{
					KnifeSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Lobby/Meshes/SM_Lobby_CombatKnife.SM_Lobby_CombatKnife"));
				}
				if (KnifeSM != nullptr)
				{
					KnifeMesh->SetStaticMesh(KnifeSM);
				}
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
				KnifeMesh->SetVisibility(false, true);
			}
		}

		// Custom Armory Weapon StaticMesh (1:1 real-world cm scale for all 9 Tripo weapons)
		if (!ArmoryWeaponMesh.IsValid())
		{
			UStaticMeshComponent* ArmoryComp = NewObject<UStaticMeshComponent>(this, TEXT("ArmoryWeaponMesh"));
			if (ArmoryComp != nullptr)
			{
				ArmoryComp->SetupAttachment(GetMesh(), TEXT("hand_rSocket"));
				ArmoryComp->RegisterComponent();
				ArmoryComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				ArmoryComp->SetReceivesDecals(false);
				ArmoryComp->SetRenderCustomDepth(true);
				ArmoryComp->SetCustomDepthStencilValue(1);
				const FRotator HandRot = (sniperMesh != nullptr)
					? sniperMesh->GetRelativeRotation()
					: FRotator(22.91f, 73.07f, 6.55f);
				ArmoryComp->SetRelativeLocation(FVector(-14.f, 4.f, -2.f));
				ArmoryComp->SetRelativeRotation(HandRot);
				ArmoryComp->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
				ArmoryComp->SetVisibility(false, true);
				ArmoryWeaponMesh = ArmoryComp;
			}
		}

		if (playerCombatComponent != nullptr)
		{
			playerCombatComponent->InitExtraWeaponMeshes(AssaultRifleMesh, KnifeMesh);
			playerCombatComponent->InitArmoryWeaponMesh(ArmoryWeaponMesh.Get());
		}
	}

	// Dual-layer rising flame-like Ki aura (open cylinder via shader cap mask)
	UStaticMesh* AuraCyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* KiAuraMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Asset/NeutralRobots/Effects/M_BuffAura_Ki.M_BuffAura_Ki"));

	if (OverloadAuraRingMesh != nullptr)
	{
		if (AuraCyl != nullptr)
		{
			OverloadAuraRingMesh->SetStaticMesh(AuraCyl);
		}
		if (KiAuraMat != nullptr)
		{
			OverloadAuraRingMesh->SetMaterial(0, KiAuraMat);
			OverloadAuraMID = OverloadAuraRingMesh->CreateAndSetMaterialInstanceDynamic(0);
		}
		OverloadAuraRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
		OverloadAuraRingMesh->SetRelativeRotation(FRotator::ZeroRotator);
		OverloadAuraRingMesh->SetRelativeScale3D(FVector(1.05f, 1.05f, 2.25f));
		OverloadAuraRingMesh->SetVisibility(false);
	}
	if (BarrierAuraRingMesh != nullptr)
	{
		if (AuraCyl != nullptr)
		{
			BarrierAuraRingMesh->SetStaticMesh(AuraCyl);
		}
		if (KiAuraMat != nullptr)
		{
			BarrierAuraRingMesh->SetMaterial(0, KiAuraMat);
			BarrierAuraMID = BarrierAuraRingMesh->CreateAndSetMaterialInstanceDynamic(0);
		}
		BarrierAuraRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 22.f));
		BarrierAuraRingMesh->SetRelativeRotation(FRotator(0.f, 45.f, 0.f));
		BarrierAuraRingMesh->SetRelativeScale3D(FVector(1.45f, 1.45f, 2.75f));
		BarrierAuraRingMesh->SetVisibility(false);
	}
	if (BarrierAuraLight != nullptr)
	{
		BarrierAuraLight->SetVisibility(false);
	}
	if (DarkZoneAmbientLight != nullptr)
	{
		bEnableDarkZoneAmbientLight = false;
		DarkZoneAmbientLight->SetIntensity(0.f);
		DarkZoneAmbientLight->SetVisibility(false);
		DarkZoneAmbientLight->SetActive(false);
	}

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			CachedSunLight = *It;
			break;
		}
	}
	DarkZoneProbeTimer = 0.f;
	TargetDarknessFactor = 0.f;
	CurrentDarknessFactor = 0.f;

	if (IsLocallyControlled())
	{
		if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
		{
			const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr;
			const bool bInLobby = (GS != nullptr && GS->MatchPhase == EMatchPhase::Waiting);
			if (!bInLobby)
			{
				PlayerController->SetInputMode(FInputModeGameOnly());
				PlayerController->bShowMouseCursor = false;
			}

			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
			{
				if (defaultMappingContext != nullptr)
				{
					Subsystem->AddMappingContext(defaultMappingContext, 0);
				}
				if (mouseLookMappingContext != nullptr)
				{
					Subsystem->AddMappingContext(mouseLookMappingContext, 0);
				}
			}
		}

		if (crosshairUIWidget != nullptr)
		{
			crosshairUI = CreateWidget<UUserWidget>(GetWorld(), crosshairUIWidget);
			if (crosshairUI != nullptr)
			{
				crosshairUI->AddToViewport();
			}
		}

		if (sniperUIWidget != nullptr)
		{
			sniperUI = CreateWidget<UUserWidget>(GetWorld(), sniperUIWidget);
		}
	}
}

void ATPS_Player::PawnClientRestart()
{
	Super::PawnClientRestart();

	if (defaultMappingContext == nullptr)
	{
		defaultMappingContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Default.IMC_Default"));
	}
	if (mouseLookMappingContext == nullptr)
	{
		mouseLookMappingContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"));
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr;
		const bool bInLobby = (GS != nullptr && GS->MatchPhase == EMatchPhase::Waiting);
		if (!bInLobby)
		{
			PlayerController->SetInputMode(FInputModeGameOnly());
			PlayerController->bShowMouseCursor = false;
		}

		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (defaultMappingContext != nullptr)
			{
				Subsystem->AddMappingContext(defaultMappingContext, 0);
			}
			if (mouseLookMappingContext != nullptr)
			{
				Subsystem->AddMappingContext(mouseLookMappingContext, 0);
			}
		}
	}
}

void ATPS_Player::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdatePreBattleIntroAnim(DeltaTime);

	// 1-second respawn invulnerability blink feedback (visible to self and all other players)
	if (RespawnBlinkRemaining > 0.f)
	{
		RespawnBlinkRemaining = FMath::Max(0.f, RespawnBlinkRemaining - DeltaTime);
		if (USkeletalMeshComponent* SkelMesh = GetMesh())
		{
			if (RespawnBlinkRemaining <= 0.f)
			{
				SkelMesh->SetVisibility(true, true);
				if (playerCombatComponent != nullptr)
				{
					playerCombatComponent->RefreshActiveWeaponMeshVisibility();
				}
			}
			else
			{
				const bool bBlinkOn = (FMath::Sin(RespawnBlinkRemaining * 36.f) >= 0.f);
				SkelMesh->SetVisibility(bBlinkOn, true);
				if (bBlinkOn && playerCombatComponent != nullptr)
				{
					playerCombatComponent->RefreshActiveWeaponMeshVisibility();
				}
			}
		}
	}

	// Dynamic sprint/dash acceleration intensity, FOV boost, and subtle camera arm pull-back
	float TargetSprintIntensity = 0.f;
	bool bIsDashingNow = false;
	if (playerMovementComponent != nullptr && IsAlive_Implementation() && !isAimming)
	{
		bIsDashingNow = playerMovementComponent->IsDashing();
		if (bIsDashingNow)
		{
			TargetSprintIntensity = 1.35f;
		}
		else if (playerMovementComponent->IsSprinting())
		{
			const float Speed2D = GetVelocity().Size2D();
			if (Speed2D > 180.f)
			{
				const float SprintRef = FMath::Max(1.f, playerMovementComponent->SprintSpeed);
				const float SpeedRatio = FMath::Clamp(Speed2D / SprintRef, 0.f, 1.f);
				// Smooth ease-out curve so acceleration kicks in noticeably as soon as you start sprinting
				TargetSprintIntensity = FMath::Clamp(0.25f + 0.75f * SpeedRatio, 0.f, 1.f);
			}
		}
	}

	const float IntensityRate = (TargetSprintIntensity > SprintEffectIntensity) ? 8.5f : 11.0f;
	SprintEffectIntensity = FMath::FInterpTo(SprintEffectIntensity, TargetSprintIntensity, DeltaTime, IntensityRate);
	if (SprintEffectIntensity < 0.005f && TargetSprintIntensity <= 0.f)
	{
		SprintEffectIntensity = 0.f;
	}

	// Grounded Footsteps synchronized with actual horizontal distance traveled
	if (IsAlive_Implementation() && GetCharacterMovement() != nullptr && !GetCharacterMovement()->IsFalling())
	{
		const float Speed2D = GetVelocity().Size2D();
		const bool bDashingOrSliding = (playerMovementComponent != nullptr) &&
			(playerMovementComponent->IsDashing() || playerMovementComponent->IsSliding());
		if (Speed2D > 120.f && !bDashingOrSliding)
		{
			FootstepDistAccum += Speed2D * DeltaTime;
			const bool bSprintingNow = (playerMovementComponent != nullptr && playerMovementComponent->IsSprinting());
			const float StepStride = bSprintingNow ? 215.f : 165.f;
			if (FootstepDistAccum >= StepStride)
			{
				FootstepDistAccum = 0.f;
				bool bMetalFloor = false;
				if (UWorld* W = GetWorld())
				{
					FHitResult FloorHit;
					FCollisionQueryParams FloorParams;
					FloorParams.AddIgnoredActor(this);
					const FVector FootStart = GetActorLocation();
					if (W->LineTraceSingleByChannel(FloorHit, FootStart, FootStart - FVector(0.f, 0.f, 130.f), ECC_Visibility, FloorParams))
					{
						if (FloorHit.GetActor() != nullptr)
						{
							const FString HitName = FloorHit.GetActor()->GetName();
							bMetalFloor = HitName.Contains(TEXT("Deck")) || HitName.Contains(TEXT("Bridge")) || HitName.Contains(TEXT("Stair")) || HitName.Contains(TEXT("Ramp")) || HitName.Contains(TEXT("Metal")) || HitName.Contains(TEXT("BossRig"));
						}
					}
					TPSAOSFeel::PlayFootstep(W, FootStart - FVector(0.f, 0.f, 85.f), bMetalFloor, bSprintingNow);
				}
			}
		}
		else
		{
			FootstepDistAccum = FMath::Min(FootstepDistAccum, 90.f);
		}
	}

	if (camera != nullptr)
	{
		float DesiredFOV = BaseFOV;
		if (isAimming)
		{
			DesiredFOV = (playerCombatComponent != nullptr) ? playerCombatComponent->GetCurrentAimFOV() : 45.f;
		}
		else if (bIsDashingNow)
		{
			DesiredFOV = BaseFOV + DashFOVBoost;
		}
		else
		{
			DesiredFOV = BaseFOV + SprintFOVBoost * FMath::Clamp(SprintEffectIntensity, 0.f, 1.f);
		}
		const float InterpRate = isAimming ? 16.f : (bIsDashingNow ? 18.f : FOVInterpSpeed);
		const float NewFOV = FMath::FInterpTo(camera->FieldOfView, DesiredFOV, DeltaTime, InterpRate);
		camera->SetFieldOfView(NewFOV);

		// 1) Tactical Sprint Camera Bob (grounded sprint only; zero while idle/aiming/airborne/dashing)
		const bool bGrounded = (GetCharacterMovement() == nullptr) || !GetCharacterMovement()->IsFalling();
		const float BobWeight = (bGrounded && !isAimming && !bIsDashingNow)
			? FMath::Clamp(SprintEffectIntensity, 0.f, 1.f)
			: 0.f;
		FVector TargetCamLoc = FVector::ZeroVector;
		if (BobWeight > 0.02f)
		{
			SprintBobPhase += DeltaTime * SprintBobFrequency;
			TargetCamLoc.Y = FMath::Cos(SprintBobPhase) * SprintBobAmplitudeY * BobWeight;
			TargetCamLoc.Z = FMath::Sin(SprintBobPhase * 2.0f) * SprintBobAmplitudeZ * BobWeight;
		}
		else
		{
			SprintBobPhase = 0.f;
		}
		const FVector SmoothCamLoc = FMath::VInterpTo(camera->GetRelativeLocation(), TargetCamLoc, DeltaTime, 12.f);

		// 1.5) Damped seismic / explosion camera shake (e.g., Central Boss slam, artillery, barrage)
		FVector ShakeLocOffset = FVector::ZeroVector;
		FRotator ShakeRotOffset = FRotator::ZeroRotator;
		if (CameraShakeTimeRemaining > 0.f && CameraShakeDuration > 0.01f)
		{
			CameraShakeTimeRemaining = FMath::Max(0.f, CameraShakeTimeRemaining - DeltaTime);
			const float Alpha = CameraShakeTimeRemaining / CameraShakeDuration;
			const float Decay = Alpha * Alpha;
			const float T = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f) * 34.f + CameraShakeSeed;
			const float Amp = CameraShakeIntensity * Decay;

			ShakeLocOffset.Y = FMath::Sin(T * 1.13f) * 10.f * Amp;
			ShakeLocOffset.Z = FMath::Cos(T * 1.57f) * 14.f * Amp;
			ShakeRotOffset.Pitch = FMath::Sin(T * 1.31f) * 2.4f * Amp;
			ShakeRotOffset.Yaw   = FMath::Cos(T * 0.97f) * 1.8f * Amp;
			ShakeRotOffset.Roll  = FMath::Sin(T * 1.73f) * 2.8f * Amp;
		}
		camera->SetRelativeLocation(SmoothCamLoc + ShakeLocOffset);

		// 2) Subtle Strafe / Dash Roll Tilt + PUBG Q/E Lean Roll (rolling around local X preserves camera forward aim ray)
		const bool bCanLean = IsAlive_Implementation() && !(playerMovementComponent != nullptr && playerMovementComponent->IsSprinting());
		if (IsLocallyControlled())
		{
			float DesiredLean = 0.f;
			if (bCanLean)
			{
				if (bLeanLeftHeld && !bLeanRightHeld)
				{
					DesiredLean = -1.f;
				}
				else if (bLeanRightHeld && !bLeanLeftHeld)
				{
					DesiredLean = 1.f;
				}
			}
			if (!FMath::IsNearlyEqual(TargetLeanAlpha, DesiredLean, 0.001f))
			{
				TargetLeanAlpha = DesiredLean;
				if (!HasAuthority())
				{
					Server_SetLeanTarget(DesiredLean);
				}
			}
		}
		else if (!bCanLean)
		{
			TargetLeanAlpha = 0.f;
		}
		CurrentLeanAlpha = FMath::FInterpTo(CurrentLeanAlpha, TargetLeanAlpha, DeltaTime, LeanInterpSpeed);
		if (FMath::Abs(CurrentLeanAlpha) < 0.001f && FMath::IsNearlyZero(TargetLeanAlpha))
		{
			CurrentLeanAlpha = 0.f;
		}

		float TargetRoll = 0.f;
		if (!isAimming && IsAlive_Implementation())
		{
			const float SprintRef = (playerMovementComponent != nullptr) ? FMath::Max(1.f, playerMovementComponent->SprintSpeed) : 1000.f;
			const float RightSpeed = FVector::DotProduct(GetVelocity(), GetActorRightVector());
			const float LateralFrac = FMath::Clamp(RightSpeed / SprintRef, -1.35f, 1.35f);
			TargetRoll += LateralFrac * MaxStrafeTiltDeg;
		}
		CurrentCameraRoll = FMath::FInterpTo(CurrentCameraRoll, TargetRoll, DeltaTime, 11.f);
		camera->SetRelativeRotation(FRotator(ShakeRotOffset.Pitch, ShakeRotOffset.Yaw, CurrentCameraRoll + ShakeRotOffset.Roll));

		// 3) Subtle Lens Post-Process (Vignette on Sprint, Chromatic Aberration on Dash) + Green Night Vision (N)
		if (bIsDashingNow && !isAimming)
		{
			DashLensPulse = 1.f;
		}
		else
		{
			DashLensPulse = FMath::FInterpTo(DashLensPulse, 0.f, DeltaTime, 7.5f);
			if (DashLensPulse < 0.005f)
			{
				DashLensPulse = 0.f;
			}
		}

		const float TargetNVG = bNightVisionActive ? 1.f : 0.f;
		NightVisionAlpha = FMath::FInterpTo(NightVisionAlpha, TargetNVG, DeltaTime, 9.f);
		if (NightVisionAlpha < 0.005f)
		{
			NightVisionAlpha = 0.f;
		}

		const float SprintLensAlpha = isAimming ? 0.f : FMath::Clamp(SprintEffectIntensity, 0.f, 1.f);
		const float CombinedBlend = FMath::Clamp(FMath::Max3(SprintLensAlpha, DashLensPulse, NightVisionAlpha), 0.f, 1.f);
		camera->PostProcessBlendWeight = CombinedBlend;

		if (CombinedBlend > 0.005f)
		{
			camera->PostProcessSettings.bOverride_VignetteIntensity = true;
			camera->PostProcessSettings.bOverride_SceneFringeIntensity = true;
			const float SprintVig = FMath::Lerp(0.40f, SprintVignetteIntensity, SprintLensAlpha);
			const float DashVig = FMath::Lerp(0.40f, DashVignetteIntensity, DashLensPulse);
			const float NvgVig = FMath::Lerp(0.40f, 0.88f, NightVisionAlpha);
			camera->PostProcessSettings.VignetteIntensity = FMath::Max3(SprintVig, DashVig, NvgVig);

			const float SprintCA = SprintChromaticAberration * SprintLensAlpha;
			const float DashCA = DashChromaticAberration * DashLensPulse;
			camera->PostProcessSettings.SceneFringeIntensity = FMath::Max(SprintCA, DashCA);
		}
		else
		{
			camera->PostProcessSettings.bOverride_VignetteIntensity = false;
			camera->PostProcessSettings.bOverride_SceneFringeIntensity = false;
		}

		if (NightVisionAlpha > 0.005f)
		{
			const float Sat = FMath::Lerp(1.f, 0.15f, NightVisionAlpha);
			camera->PostProcessSettings.bOverride_ColorSaturation = true;
			camera->PostProcessSettings.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);

			// ColorGain & ColorOffset apply AFTER ColorSaturation in UE5 ACES pipeline -> vivid phosphor green!
			camera->PostProcessSettings.bOverride_ColorGain = true;
			camera->PostProcessSettings.ColorGain = FVector4(
				FMath::Lerp(1.f, 0.14f, NightVisionAlpha),
				FMath::Lerp(1.f, 1.38f, NightVisionAlpha),
				FMath::Lerp(1.f, 0.22f, NightVisionAlpha),
				1.f);

			camera->PostProcessSettings.bOverride_ColorOffset = true;
			camera->PostProcessSettings.ColorOffset = FVector4(
				0.f,
				0.022f * NightVisionAlpha,
				0.004f * NightVisionAlpha,
				0.f);

			camera->PostProcessSettings.bOverride_AutoExposureBias = true;
			camera->PostProcessSettings.AutoExposureBias = FMath::Lerp(0.f, 3.2f, NightVisionAlpha);

			camera->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
			camera->PostProcessSettings.AutoExposureMinBrightness = FMath::Lerp(0.75f, 0.03f, NightVisionAlpha);

			camera->PostProcessSettings.bOverride_FilmGrainIntensity = true;
			camera->PostProcessSettings.FilmGrainIntensity = 0.95f * NightVisionAlpha;

			camera->PostProcessSettings.bOverride_FilmGrainTexelSize = true;
			camera->PostProcessSettings.FilmGrainTexelSize = 1.65f;

			camera->PostProcessSettings.bOverride_FilmGrainShadowsMax = true;
			camera->PostProcessSettings.FilmGrainShadowsMax = 0.35f;

			camera->PostProcessSettings.bOverride_BloomIntensity = true;
			camera->PostProcessSettings.BloomIntensity = FMath::Lerp(0.675f, 1.35f, NightVisionAlpha);
		}
		else
		{
			camera->PostProcessSettings.bOverride_ColorSaturation = false;
			camera->PostProcessSettings.bOverride_ColorGain = false;
			camera->PostProcessSettings.bOverride_ColorOffset = false;
			camera->PostProcessSettings.bOverride_AutoExposureBias = false;
			camera->PostProcessSettings.bOverride_AutoExposureMinBrightness = false;
			camera->PostProcessSettings.bOverride_FilmGrainIntensity = false;
			camera->PostProcessSettings.bOverride_FilmGrainTexelSize = false;
			camera->PostProcessSettings.bOverride_FilmGrainShadowsMax = false;
			camera->PostProcessSettings.bOverride_BloomIntensity = false;
		}
	}

	// Smooth third-person camera height (crouch), Q/E lean shoulder offset, and sprint arm pull-back
	if (springArm != nullptr)
	{
		const float TargetSocketZ = (bIsCrouched ? 38.0f : 65.0f) - (FMath::Abs(CurrentLeanAlpha) * LeanSocketDropZ);
		if (!FMath::IsNearlyEqual(springArm->SocketOffset.Z, TargetSocketZ, 0.1f))
		{
			springArm->SocketOffset.Z = FMath::FInterpTo(springArm->SocketOffset.Z, TargetSocketZ, DeltaTime, 12.f);
		}

		const float BaseSocketY = 65.0f;
		const float TargetSocketY = (CurrentLeanAlpha >= 0.f)
			? FMath::Lerp(BaseSocketY, LeanRightSocketOffsetY, CurrentLeanAlpha)
			: FMath::Lerp(BaseSocketY, LeanLeftSocketOffsetY, -CurrentLeanAlpha);
		if (!FMath::IsNearlyEqual(springArm->SocketOffset.Y, TargetSocketY, 0.1f))
		{
			springArm->SocketOffset.Y = FMath::FInterpTo(springArm->SocketOffset.Y, TargetSocketY, DeltaTime, LeanInterpSpeed);
		}

		const float TargetArmLen = isAimming
			? BaseArmLength
			: (BaseArmLength + SprintArmLengthBoost * FMath::Clamp(SprintEffectIntensity, 0.f, 1.25f));
		if (!FMath::IsNearlyEqual(springArm->TargetArmLength, TargetArmLen, 0.25f))
		{
			springArm->TargetArmLength = FMath::FInterpTo(springArm->TargetArmLength, TargetArmLen, DeltaTime, 8.f);
		}
	}

	UpdateBuffAuraEffects(DeltaTime);
	UpdateDarkZoneAmbientLight(DeltaTime);
}

void ATPS_Player::UpdateBuffAuraEffects(float DeltaTime)
{
	if (playerStatComponent == nullptr)
	{
		return;
	}

	const bool bAlive = !playerStatComponent->IsDead();
	const bool bOverload = bAlive && playerStatComponent->HasOverloadBuff();
	const bool bBarrierShield = bAlive && playerStatComponent->HasActiveBarrierShield();
	const bool bAnyAura = bOverload || bBarrierShield;
	const float TimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	// Two-tone Ki flame colors: Blue (Barrier), Red (Overload), Purple+Cyan Core (Both active)
	FLinearColor OuterColor(0.06f, 0.48f, 1.0f, 1.0f);
	FLinearColor CoreColor(0.65f, 0.94f, 1.0f, 1.0f);
	if (bOverload && bBarrierShield)
	{
		OuterColor = FLinearColor(0.58f, 0.12f, 1.0f, 1.0f);
		CoreColor  = FLinearColor(0.45f, 0.85f, 1.0f, 1.0f);
	}
	else if (bOverload)
	{
		OuterColor = FLinearColor(1.0f, 0.08f, 0.04f, 1.0f);
		CoreColor  = FLinearColor(1.0f, 0.62f, 0.22f, 1.0f);
	}

	const float FlameFlicker = 0.85f + 0.20f * FMath::Sin(TimeSec * 14.0f) + 0.10f * FMath::Cos(TimeSec * 23.0f);

	if (OverloadAuraLight != nullptr)
	{
		OverloadAuraLight->SetVisibility(bAnyAura);
		if (bAnyAura)
		{
			OverloadAuraLight->SetLightColor(OuterColor);
			OverloadAuraLight->SetIntensity(1700.f * FlameFlicker);
			OverloadAuraLight->SetAttenuationRadius(320.f);
		}
	}

	// Inner rising Ki layer
	if (OverloadAuraRingMesh != nullptr)
	{
		OverloadAuraRingMesh->SetVisibility(bAnyAura);
		if (bAnyAura)
		{
			const float S = 1.02f + 0.06f * FMath::Sin(TimeSec * 11.0f);
			OverloadAuraRingMesh->SetRelativeScale3D(FVector(S, S, 2.25f));
			OverloadAuraRingMesh->AddLocalRotation(FRotator(0.f, 40.f * DeltaTime, 0.f));
			if (OverloadAuraMID != nullptr)
			{
				OverloadAuraMID->SetVectorParameterValue(TEXT("AuraColor"), OuterColor);
				OverloadAuraMID->SetVectorParameterValue(TEXT("CoreColor"), CoreColor);
				OverloadAuraMID->SetScalarParameterValue(TEXT("AuraIntensity"), 1.65f * FlameFlicker);
			}
		}
	}

	// Outer rising Ki layer (wider, taller, counter-rotating for 3D flame depth)
	if (BarrierAuraRingMesh != nullptr)
	{
		BarrierAuraRingMesh->SetVisibility(bAnyAura);
		if (bAnyAura)
		{
			const float S = 1.42f + 0.09f * FMath::Cos(TimeSec * 9.0f);
			BarrierAuraRingMesh->SetRelativeScale3D(FVector(S, S, 2.75f));
			BarrierAuraRingMesh->AddLocalRotation(FRotator(0.f, -28.f * DeltaTime, 0.f));
			if (BarrierAuraMID != nullptr)
			{
				BarrierAuraMID->SetVectorParameterValue(TEXT("AuraColor"), OuterColor);
				BarrierAuraMID->SetVectorParameterValue(TEXT("CoreColor"), OuterColor);
				BarrierAuraMID->SetScalarParameterValue(TEXT("AuraIntensity"), 1.15f * FlameFlicker);
			}
		}
	}

	if (BarrierAuraLight != nullptr)
	{
		BarrierAuraLight->SetVisibility(false);
	}

	// =========================================================================
	// Tactical Consumable 3D VFX (Medkit emerald heal ring & Shield Battery hex shell)
	// =========================================================================
	const ATPSAOSPlayerState* AOSPS = GetPlayerState<ATPSAOSPlayerState>();
	const bool bMedkitChanneling = bAlive && (AOSPS != nullptr && AOSPS->IsChannelingMedkit());
	const bool bBatteryShieldActive = bAlive && (AOSPS != nullptr && AOSPS->TempBatteryShield > 0.5f && AOSPS->TempBatteryShieldRemaining > 0.f);

	if (ConsumableBurstRemaining > 0.f)
	{
		ConsumableBurstRemaining = FMath::Max(0.f, ConsumableBurstRemaining - DeltaTime);
	}

	// Lazy-create Hex Shield Shell mesh on demand
	if ((bBatteryShieldActive || (ConsumableBurstRemaining > 0.f && bConsumableBurstIsShield)) && ConsumableShieldMesh == nullptr && GetRootComponent() != nullptr)
	{
		ConsumableShieldMesh = NewObject<UStaticMeshComponent>(this, TEXT("ConsumableShieldMesh"));
		if (ConsumableShieldMesh != nullptr)
		{
			ConsumableShieldMesh->SetupAttachment(GetRootComponent());
			ConsumableShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ConsumableShieldMesh->SetCastShadow(false);
			ConsumableShieldMesh->SetReceivesDecals(false);
			if (UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
			{
				ConsumableShieldMesh->SetStaticMesh(SphereMesh);
			}
			if (UMaterialInterface* HexMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Asset/Turret/M_TurretHexShield.M_TurretHexShield")))
			{
				ConsumableShieldMID = UMaterialInstanceDynamic::Create(HexMat, this);
				ConsumableShieldMesh->SetMaterial(0, ConsumableShieldMID);
			}
			ConsumableShieldMesh->SetRelativeLocation(FVector(0.f, 0.f, 8.f));
			ConsumableShieldMesh->RegisterComponent();
		}
	}

	if (ConsumableShieldMesh != nullptr)
	{
		const bool bShowShield = bAlive && (bBatteryShieldActive || (ConsumableBurstRemaining > 0.f && bConsumableBurstIsShield));
		ConsumableShieldMesh->SetVisibility(bShowShield);
		if (bShowShield)
		{
			const float BurstAlpha = (bConsumableBurstIsShield && ConsumableBurstRemaining > 0.f)
				? FMath::Clamp(ConsumableBurstRemaining / 0.55f, 0.f, 1.f)
				: 0.f;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(TimeSec * 4.5f);
			const float ScaleBase = FMath::Lerp(1.62f, 1.88f, BurstAlpha);
			ConsumableShieldMesh->SetRelativeScale3D(FVector(ScaleBase, ScaleBase, ScaleBase * 1.24f));
			ConsumableShieldMesh->AddLocalRotation(FRotator(0.f, 22.f * DeltaTime, 0.f));
			if (ConsumableShieldMID != nullptr)
			{
				ConsumableShieldMID->SetVectorParameterValue(TEXT("ShieldColor"), FLinearColor(0.10f, 0.86f, 1.0f, 1.0f));
				ConsumableShieldMID->SetScalarParameterValue(TEXT("ShieldOpacity"), FMath::Lerp(0.24f + Pulse * 0.08f, 0.82f, BurstAlpha));
				ConsumableShieldMID->SetScalarParameterValue(TEXT("EmissiveBoost"), FMath::Lerp(2.4f + Pulse * 0.8f, 7.5f, BurstAlpha));
			}
		}
	}

	// Lazy-create Shield/Heal Burst Ring mesh on demand (for completion burst wave)
	if (ConsumableBurstRemaining > 0.f && ConsumableHealRingMesh == nullptr && GetRootComponent() != nullptr)
	{
		ConsumableHealRingMesh = NewObject<UStaticMeshComponent>(this, TEXT("ConsumableHealRingMesh"));
		if (ConsumableHealRingMesh != nullptr)
		{
			ConsumableHealRingMesh->SetupAttachment(GetRootComponent());
			ConsumableHealRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ConsumableHealRingMesh->SetCastShadow(false);
			ConsumableHealRingMesh->SetReceivesDecals(false);
			if (UStaticMesh* RingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Asset/Boss/VFX/SM_Boss_ShockwaveRing.SM_Boss_ShockwaveRing")))
			{
				ConsumableHealRingMesh->SetStaticMesh(RingMesh);
				const FVector Ext = RingMesh->GetBoundingBox().GetExtent();
				ConsumableRingBaseRadius = FMath::Max(25.f, FMath::Max(Ext.X, Ext.Y));
			}
			if (UMaterialInterface* PulseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Consumables/M_VFX_ReconPulse.M_VFX_ReconPulse")))
			{
				ConsumableHealRingMID = UMaterialInstanceDynamic::Create(PulseMat, this);
				ConsumableHealRingMesh->SetMaterial(0, ConsumableHealRingMID);
			}
			ConsumableHealRingMesh->RegisterComponent();
		}
	}

	if (ConsumableHealRingMesh != nullptr)
	{
		const bool bShowBurstRing = bAlive && (ConsumableBurstRemaining > 0.f);
		ConsumableHealRingMesh->SetVisibility(bShowBurstRing);
		if (bShowBurstRing && ConsumableHealRingMID != nullptr)
		{
			const float T = 1.f - FMath::Clamp(ConsumableBurstRemaining / 0.55f, 0.f, 1.f);
			const float R = FMath::Lerp(65.f, 220.f, FMath::InterpEaseOut(0.f, 1.f, T, 2.0f));
			const float SXY = R / FMath::Max(25.f, ConsumableRingBaseRadius);
			ConsumableHealRingMesh->SetRelativeLocation(FVector(0.f, 0.f, FMath::Lerp(-78.f, 20.f, T)));
			ConsumableHealRingMesh->SetRelativeScale3D(FVector(SXY, SXY, FMath::Lerp(1.5f, 0.45f, T)));
			ConsumableHealRingMID->SetVectorParameterValue(TEXT("ColorTint"), bConsumableBurstIsShield
				? FLinearColor(0.12f, 0.88f, 1.0f, 1.0f)
				: FLinearColor(0.06f, 1.0f, 0.40f, 1.0f));
			ConsumableHealRingMID->SetScalarParameterValue(TEXT("EmissiveBoost"), 14.f);
			ConsumableHealRingMID->SetScalarParameterValue(TEXT("FadeAlpha"), FMath::Square(1.f - T));
		}
	}

	// =========================================================================
	// Medkit Signature Healing Field:
	//   - Bright neon emerald base glow ring at feet
	//   - Dual concentric vertical cylinder columns with rising '+' crosses & soft light rays
	// =========================================================================
	const bool bMedkitBurst = (!bConsumableBurstIsShield && ConsumableBurstRemaining > 0.f);
	const bool bWantMedkitField = bAlive && (bMedkitChanneling || bMedkitBurst);
	MedkitVisualFade = FMath::FInterpTo(MedkitVisualFade, bWantMedkitField ? 1.f : 0.f, DeltaTime, bWantMedkitField ? 11.f : 8.f);

	if (bWantMedkitField && ConsumableHealBaseRingMesh == nullptr && GetRootComponent() != nullptr)
	{
		auto MakeHealComp = [&](const TCHAR* Name, const TCHAR* MeshPath) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, Name);
			if (Comp != nullptr)
			{
				Comp->SetupAttachment(GetRootComponent());
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Comp->SetCastShadow(false);
				Comp->SetReceivesDecals(false);
				if (UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, MeshPath))
				{
					Comp->SetStaticMesh(SM);
				}
				Comp->RegisterComponent();
			}
			return Comp;
		};

		ConsumableHealBaseRingMesh = MakeHealComp(TEXT("ConsumableHealBaseRingMesh"), TEXT("/Game/VFX/Consumables/SM_VFX_HealBaseRing.SM_VFX_HealBaseRing"));
		ConsumableHealColumnMesh = MakeHealComp(TEXT("ConsumableHealColumnMesh"), TEXT("/Game/VFX/Consumables/SM_VFX_HealCylinder.SM_VFX_HealCylinder"));
		ConsumableHealColumnInnerMesh = MakeHealComp(TEXT("ConsumableHealColumnInnerMesh"), TEXT("/Game/VFX/Consumables/SM_VFX_HealCylinder.SM_VFX_HealCylinder"));

		if (UMaterialInterface* RingMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Consumables/M_VFX_HealBaseRing.M_VFX_HealBaseRing")))
		{
			ConsumableHealBaseRingMID = UMaterialInstanceDynamic::Create(RingMat, this);
			if (ConsumableHealBaseRingMesh != nullptr)
			{
				ConsumableHealBaseRingMesh->SetMaterial(0, ConsumableHealBaseRingMID);
			}
		}
		if (UMaterialInterface* ColMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Consumables/M_VFX_HealColumn.M_VFX_HealColumn")))
		{
			ConsumableHealColumnMID = UMaterialInstanceDynamic::Create(ColMat, this);
			if (ConsumableHealColumnMesh != nullptr)
			{
				ConsumableHealColumnMesh->SetMaterial(0, ConsumableHealColumnMID);
			}
			if (ConsumableHealColumnInnerMesh != nullptr)
			{
				ConsumableHealColumnInnerMesh->SetMaterial(0, ConsumableHealColumnMID);
				ConsumableHealColumnInnerMesh->SetRelativeRotation(FRotator(0.f, 75.f, 0.f));
			}
		}
	}

	const bool bShowHealField = bAlive && (MedkitVisualFade > 0.02f);
	const float BurstAlpha = bMedkitBurst ? FMath::Clamp(ConsumableBurstRemaining / 0.55f, 0.f, 1.f) : 0.f;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(TimeSec * 7.5f);
	const float FootZ = -84.f;
	const float FieldRadiusScale = FMath::Lerp(0.55f, 0.94f, MedkitVisualFade) * (1.0f + 0.22f * BurstAlpha);

	if (ConsumableHealBaseRingMesh != nullptr)
	{
		ConsumableHealBaseRingMesh->SetVisibility(bShowHealField);
		if (bShowHealField)
		{
			const float RingR = FieldRadiusScale * (1.0f + 0.025f * Pulse);
			ConsumableHealBaseRingMesh->SetRelativeLocation(FVector(0.f, 0.f, FootZ));
			ConsumableHealBaseRingMesh->SetRelativeScale3D(FVector(RingR, RingR, 1.15f + 0.25f * BurstAlpha));
			if (ConsumableHealBaseRingMID != nullptr)
			{
				ConsumableHealBaseRingMID->SetScalarParameterValue(TEXT("EmissiveBoost"), FMath::Lerp(16.f + 3.f * Pulse, 28.f, BurstAlpha));
				ConsumableHealBaseRingMID->SetScalarParameterValue(TEXT("FadeAlpha"), bMedkitBurst ? BurstAlpha : MedkitVisualFade);
			}
		}
	}

	if (ConsumableHealColumnMesh != nullptr)
	{
		ConsumableHealColumnMesh->SetVisibility(bShowHealField);
		if (bShowHealField)
		{
			ConsumableHealColumnMesh->SetRelativeLocation(FVector(0.f, 0.f, FootZ));
			ConsumableHealColumnMesh->SetRelativeScale3D(FVector(FieldRadiusScale, FieldRadiusScale, 0.96f + 0.14f * BurstAlpha));
			ConsumableHealColumnMesh->AddLocalRotation(FRotator(0.f, 18.f * DeltaTime, 0.f));
		}
	}

	if (ConsumableHealColumnInnerMesh != nullptr)
	{
		ConsumableHealColumnInnerMesh->SetVisibility(bShowHealField);
		if (bShowHealField)
		{
			ConsumableHealColumnInnerMesh->SetRelativeLocation(FVector(0.f, 0.f, FootZ));
			ConsumableHealColumnInnerMesh->SetRelativeScale3D(FVector(FieldRadiusScale * 0.72f, FieldRadiusScale * 0.72f, 0.86f + 0.12f * BurstAlpha));
			ConsumableHealColumnInnerMesh->AddLocalRotation(FRotator(0.f, -24.f * DeltaTime, 0.f));
		}
	}

	if (ConsumableHealColumnMID != nullptr && bShowHealField)
	{
		ConsumableHealColumnMID->SetScalarParameterValue(TEXT("EmissiveBoost"), FMath::Lerp(6.2f + 1.2f * Pulse, 11.5f, BurstAlpha));
		ConsumableHealColumnMID->SetScalarParameterValue(TEXT("FadeAlpha"), bMedkitBurst ? BurstAlpha : MedkitVisualFade);
	}

	if (BarrierAuraLight != nullptr && (bShowHealField || bBatteryShieldActive || ConsumableBurstRemaining > 0.f))
	{
		BarrierAuraLight->SetVisibility(bAlive);
		const bool bGreenLight = bShowHealField;
		BarrierAuraLight->SetRelativeLocation(bGreenLight ? FVector(0.f, 0.f, -52.f) : FVector(0.f, 0.f, 10.f));
		BarrierAuraLight->SetLightColor(bGreenLight ? FLinearColor(0.06f, 1.0f, 0.38f) : FLinearColor(0.12f, 0.86f, 1.0f));
		BarrierAuraLight->SetIntensity((ConsumableBurstRemaining > 0.f) ? 4500.f : (bGreenLight ? (2600.f * MedkitVisualFade) : 1100.f));
		BarrierAuraLight->SetAttenuationRadius(360.f);
	}
}

float ATPS_Player::ProbeLocalDarknessFactor()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return 0.f;
	}

	// Lazily locate the directional sun light if not cached yet
	if (!CachedSunLight.IsValid())
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			CachedSunLight = *It;
			break;
		}
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(DarkZoneProbe), false, this);
	QueryParams.AddIgnoredActor(this);
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);

	const FVector ProbeOrigin = GetActorLocation() + FVector(0.f, 0.f, 52.f);

	// 1) Direct sunlight shadow test (trace toward the sun)
	bool bSunBlocked = false;
	if (CachedSunLight.IsValid())
	{
		const FVector ToSun = -CachedSunLight->GetActorForwardVector().GetSafeNormal();
		FHitResult SunHit;
		bSunBlocked = World->LineTraceSingleByObjectType(
			SunHit,
			ProbeOrigin,
			ProbeOrigin + ToSun * 14000.f,
			ObjParams,
			QueryParams
		);
	}

	// 2) Sky-dome / ceiling enclosure test (5 upward rays)
	static const FVector SkyDirs[5] = {
		FVector(0.f, 0.f, 1.f),
		FVector(0.45f, 0.f, 0.893f),
		FVector(-0.45f, 0.f, 0.893f),
		FVector(0.f, 0.45f, 0.893f),
		FVector(0.f, -0.45f, 0.893f)
	};

	int32 BlockedSkyRays = 0;
	for (const FVector& Dir : SkyDirs)
	{
		FHitResult SkyHit;
		if (World->LineTraceSingleByObjectType(
			SkyHit,
			ProbeOrigin,
			ProbeOrigin + Dir * 2600.f,
			ObjParams,
			QueryParams))
		{
			BlockedSkyRays++;
		}
	}
	const float SkyEnclosure = static_cast<float>(BlockedSkyRays) / 5.f;

	// Combine sun shadow & indoor enclosure into [0..1] darkness factor
	float Darkness = 0.f;
	if (bSunBlocked)
	{
		// Outdoors in deep wall/building shadow -> 0.65; indoors with full ceiling -> 1.0
		Darkness = 0.65f + 0.35f * SkyEnclosure;
	}
	else if (SkyEnclosure >= 0.4f)
	{
		// Covered interior / under-deck even if low sun grazes in
		Darkness = FMath::Clamp(SkyEnclosure * 0.85f, 0.f, 1.f);
	}

	return FMath::Clamp(Darkness, 0.f, 1.f);
}

void ATPS_Player::UpdateDarkZoneAmbientLight(float DeltaTime)
{
	if (DarkZoneAmbientLight != nullptr)
	{
		if (DarkZoneAmbientLight->IsVisible())
		{
			DarkZoneAmbientLight->SetVisibility(false);
		}
		DarkZoneAmbientLight->SetIntensity(0.f);
	}
	CurrentDarknessFactor = 0.f;
	TargetDarknessFactor = 0.f;
}

void ATPS_Player::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Ensure InputActions are loaded before binding (in case SetupPlayerInputComponent runs before BeginPlay)
	if (moveAction == nullptr)
	{
		moveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	}
	if (lookAction == nullptr)
	{
		lookAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	}
	if (jumpAction == nullptr)
	{
		jumpAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
	}

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent);

	if (EnhancedInputComponent != nullptr && moveAction != nullptr)
	{
		EnhancedInputComponent->BindAction(moveAction, ETriggerEvent::Triggered, this, &ATPS_Player::Move);
		EnhancedInputComponent->BindAction(moveAction, ETriggerEvent::Completed, this, &ATPS_Player::StopMove);
		EnhancedInputComponent->BindAction(moveAction, ETriggerEvent::Canceled, this, &ATPS_Player::StopMove);
	}
	else
	{
		PlayerInputComponent->BindAxis(TEXT("Vertical"), this, &ATPS_Player::MoveForward);
		PlayerInputComponent->BindAxis(TEXT("Horizontal"), this, &ATPS_Player::MoveRight);
	}

	if (EnhancedInputComponent != nullptr && lookAction != nullptr)
	{
		EnhancedInputComponent->BindAction(lookAction, ETriggerEvent::Triggered, this, &ATPS_Player::Look);
	}
	else
	{
		PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ATPS_Player::TurnAtRate);
		PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ATPS_Player::LookUpAtRate);
	}

	if (EnhancedInputComponent != nullptr && jumpAction != nullptr)
	{
		EnhancedInputComponent->BindAction(jumpAction, ETriggerEvent::Started, this, &ATPS_Player::Jump);
		EnhancedInputComponent->BindAction(jumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
	else
	{
		PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ATPS_Player::Jump);
	}

	if (EnhancedInputComponent != nullptr && aimAction != nullptr)
	{
		EnhancedInputComponent->BindAction(aimAction, ETriggerEvent::Started, this, &ATPS_Player::StartAimming);
		EnhancedInputComponent->BindAction(aimAction, ETriggerEvent::Completed, this, &ATPS_Player::StopAimming);
	}
	else
	{
		PlayerInputComponent->BindAction(TEXT("Aimming"), IE_Pressed, this, &ATPS_Player::StartAimming);
		PlayerInputComponent->BindAction(TEXT("Aimming"), IE_Released, this, &ATPS_Player::StopAimming);
	}

	if (EnhancedInputComponent != nullptr && shootAction != nullptr)
	{
		EnhancedInputComponent->BindAction(shootAction, ETriggerEvent::Started, this, &ATPS_Player::Shooting);
		EnhancedInputComponent->BindAction(shootAction, ETriggerEvent::Completed, this, &ATPS_Player::StopShooting);
	}
	else
	{
		PlayerInputComponent->BindAction(TEXT("Shooting"), IE_Pressed, this, &ATPS_Player::Shooting);
		PlayerInputComponent->BindAction(TEXT("Shooting"), IE_Released, this, &ATPS_Player::StopShooting);
	}

	// Helper so Shift / Ctrl / Alt keys fire reliably even when another modifier key is held simultaneously
	auto BindKeyAnyModifiers = [&](FKey Key, EInputEvent Event, void (ATPS_Player::*Func)())
	{
		for (uint8 Mask = 0; Mask < 8; ++Mask)
		{
			const bool bShift = (Mask & 1) != 0;
			const bool bCtrl = (Mask & 2) != 0;
			const bool bAlt = (Mask & 4) != 0;
			FInputKeyBinding& Binding = PlayerInputComponent->BindKey(
				FInputChord(Key, bShift, bCtrl, bAlt, false), Event, this, Func);
			Binding.bConsumeInput = false;
		}
	};

	// Shift = Sprint
	if (EnhancedInputComponent != nullptr && sprintAction != nullptr)
	{
		EnhancedInputComponent->BindAction(sprintAction, ETriggerEvent::Started, this, &ATPS_Player::StartSprinting);
		EnhancedInputComponent->BindAction(sprintAction, ETriggerEvent::Completed, this, &ATPS_Player::StopSprinting);
		EnhancedInputComponent->BindAction(sprintAction, ETriggerEvent::Canceled, this, &ATPS_Player::StopSprinting);
	}
	else
	{
		BindKeyAnyModifiers(EKeys::LeftShift, IE_Pressed, &ATPS_Player::StartSprinting);
		BindKeyAnyModifiers(EKeys::LeftShift, IE_Released, &ATPS_Player::StopSprinting);
		BindKeyAnyModifiers(EKeys::RightShift, IE_Pressed, &ATPS_Player::StartSprinting);
		BindKeyAnyModifiers(EKeys::RightShift, IE_Released, &ATPS_Player::StopSprinting);
	}

	// Ctrl = Crouch
	if (EnhancedInputComponent != nullptr && crouchAction != nullptr)
	{
		EnhancedInputComponent->BindAction(crouchAction, ETriggerEvent::Started, this, &ATPS_Player::StartCrouching);
		EnhancedInputComponent->BindAction(crouchAction, ETriggerEvent::Completed, this, &ATPS_Player::StopCrouching);
		EnhancedInputComponent->BindAction(crouchAction, ETriggerEvent::Canceled, this, &ATPS_Player::StopCrouching);
	}
	else
	{
		BindKeyAnyModifiers(EKeys::LeftControl, IE_Pressed, &ATPS_Player::StartCrouching);
		BindKeyAnyModifiers(EKeys::LeftControl, IE_Released, &ATPS_Player::StopCrouching);
		BindKeyAnyModifiers(EKeys::RightControl, IE_Pressed, &ATPS_Player::StartCrouching);
		BindKeyAnyModifiers(EKeys::RightControl, IE_Released, &ATPS_Player::StopCrouching);
	}

	// Alt = Dash (in movement direction)
	if (EnhancedInputComponent != nullptr && dashAction != nullptr)
	{
		EnhancedInputComponent->BindAction(dashAction, ETriggerEvent::Started, this, &ATPS_Player::TriggerDash);
	}
	else
	{
		BindKeyAnyModifiers(EKeys::LeftAlt, IE_Pressed, &ATPS_Player::TriggerDash);
		BindKeyAnyModifiers(EKeys::RightAlt, IE_Pressed, &ATPS_Player::TriggerDash);
	}

	if (EnhancedInputComponent != nullptr && reloadAction != nullptr)
	{
		EnhancedInputComponent->BindAction(reloadAction, ETriggerEvent::Started, this, &ATPS_Player::TriggerReload);
	}
	else
	{
		PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &ATPS_Player::TriggerReload);
	}

	// Weapon slots: 1 / 2 (Firearms) + 3 (Melee)
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ATPS_Player::SelectWeaponSlot1);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ATPS_Player::SelectWeaponSlot2);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ATPS_Player::SelectWeaponSlot3);

	// Trait selection at Lv.3 and Lv.5
	PlayerInputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ATPS_Player::SelectTraitFirepower);
	PlayerInputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ATPS_Player::SelectTraitMobility);
	PlayerInputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ATPS_Player::SelectTraitSurvival);

	// Night Vision Goggles toggle (N key)
	BindKeyAnyModifiers(EKeys::N, IE_Pressed, &ATPS_Player::ToggleNightVision);

	// Tactical Armory Shop toggle (P key only — consumed so UE Editor NavMesh debug never fires!)
	BindKeyAnyModifiers(EKeys::P, IE_Pressed, &ATPS_Player::ToggleArmory);

	// PUBG-style Left/Right Lean (Q / E hold)
	BindKeyAnyModifiers(EKeys::Q, IE_Pressed, &ATPS_Player::StartLeanLeft);
	BindKeyAnyModifiers(EKeys::Q, IE_Released, &ATPS_Player::StopLeanLeft);
	BindKeyAnyModifiers(EKeys::E, IE_Pressed, &ATPS_Player::StartLeanRight);
	BindKeyAnyModifiers(EKeys::E, IE_Released, &ATPS_Player::StopLeanRight);
}

void ATPS_Player::StartLeanLeft()
{
	bLeanLeftHeld = true;
}

void ATPS_Player::StopLeanLeft()
{
	bLeanLeftHeld = false;
}

void ATPS_Player::StartLeanRight()
{
	bLeanRightHeld = true;
}

void ATPS_Player::StopLeanRight()
{
	bLeanRightHeld = false;
}

void ATPS_Player::Server_SetLeanTarget_Implementation(float NewTargetLean)
{
	TargetLeanAlpha = FMath::Clamp(NewTargetLean, -1.f, 1.f);
}

void ATPS_Player::ToggleNightVision()
{
	if (!IsLocallyControlled() || IsEndCinematicLocked())
	{
		return;
	}
	bNightVisionActive = !bNightVisionActive;
	TPSAOSFeel::PlayUIClick(GetWorld(), bNightVisionActive);
}

void ATPS_Player::ToggleArmory()
{
	if (!IsLocallyControlled())
	{
		return;
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ATPSAOSHUD* Hud = Cast<ATPSAOSHUD>(PC->GetHUD()))
		{
			Hud->ToggleArmoryFromInput();
		}
	}
}

bool ATPS_Player::IsEndCinematicLocked() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>())
		{
			if (GS->IsCombatDisabled())
			{
				return true;
			}
		}
		if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (const ATPSAOSHUD* Hud = Cast<ATPSAOSHUD>(PC->GetHUD()))
			{
				if (Hud->IsArmoryOpen())
				{
					return true;
				}
			}
		}
	}
	return false;
}

void ATPS_Player::UpdatePreBattleIntroAnim(float DeltaTime)
{
	UWorld* World = GetWorld();
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (World == nullptr || SkelMesh == nullptr)
	{
		return;
	}

	const ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>();
	if (GS == nullptr)
	{
		return;
	}

	if (!CachedIntroDefaultAnimClass.IsValid() && SkelMesh->AnimClass != nullptr)
	{
		CachedIntroDefaultAnimClass = SkelMesh->AnimClass;
	}

	// Hide crosshair/scope during Pre-Battle Intro
	if (GS->IsPreBattleIntroActive())
	{
		if (crosshairUI != nullptr) crosshairUI->SetVisibility(ESlateVisibility::Hidden);
		if (sniperUI != nullptr)    sniperUI->SetVisibility(ESlateVisibility::Hidden);

		const float IntroElapsed = GS->GetPreBattleIntroElapsed();
		// Subtle deterministic per-player stagger (0.0s or 0.24s) so squadmates don't move robotically in unison
		const float PlayerStagger = (static_cast<float>(GetUniqueID() % 2)) * 0.24f;
		const float RaiseStart = GS->IntroTiming.WeaponRaiseStart + PlayerStagger;

		// Stage 1: Relaxed Idle (while Loading & during Introduction profile showcase)
		if (IntroElapsed < RaiseStart)
		{
			if (IntroAnimStage != 1)
			{
				IntroAnimStage = 1;
				if (UAnimSequence* RelaxedIdle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle")))
				{
					SkelMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
					SkelMesh->PlayAnimation(RelaxedIdle, true);
					SkelMesh->SetPlayRate(0.92f);
				}
			}
			return;
		}

		// Stage 2: Weapon Raise (MM_Rifle_Equip) -> transitions smoothly into Combat Ready Idle
		if (IntroAnimStage < 2)
		{
			IntroAnimStage = 2;
			float RaiseLen = 0.95f;
			if (UAnimSequence* EquipAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Equip.MM_Rifle_Equip")))
			{
				RaiseLen = FMath::Clamp(EquipAnim->GetPlayLength(), 0.55f, 1.35f);
				SkelMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				SkelMesh->PlayAnimation(EquipAnim, false);
				SkelMesh->SetPlayRate(1.0f);
			}
			IntroWeaponRaiseEndTime = RaiseStart + RaiseLen;

			if (IsLocallyControlled())
			{
				TPSAOSFeel::PlaySound2D(World, TEXT("/Game/Audio/Intro/S_Intro_WeaponRaise.S_Intro_WeaponRaise"), 0.72f, 0.98f, 1.04f);
			}
			else if (const APlayerController* LocalPC = World->GetFirstPlayerController())
			{
				if (const APawn* LocalPawn = LocalPC->GetPawn())
				{
					if (FVector::DistSquared(LocalPawn->GetActorLocation(), GetActorLocation()) < FMath::Square(900.f))
					{
						TPSAOSFeel::PlaySound2D(World, TEXT("/Game/Audio/Intro/S_Intro_WeaponRaise.S_Intro_WeaponRaise"), 0.34f, 0.92f, 1.08f);
					}
				}
			}
			return;
		}

		// Stage 3: Restore normal Combat Ready Animation Blueprint once Weapon Raise finishes
		if (IntroAnimStage == 2 && IntroElapsed >= IntroWeaponRaiseEndTime)
		{
			IntroAnimStage = 3;
			SkelMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			if (CachedIntroDefaultAnimClass.IsValid())
			{
				SkelMesh->SetAnimInstanceClass(CachedIntroDefaultAnimClass.Get());
			}
		}
		return;
	}

	// Match is InProgress (or late joiner): guarantee normal AnimBP & crosshair are restored
	if (IntroAnimStage == 1 || IntroAnimStage == 2)
	{
		IntroAnimStage = 3;
		SkelMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		if (CachedIntroDefaultAnimClass.IsValid())
		{
			SkelMesh->SetAnimInstanceClass(CachedIntroDefaultAnimClass.Get());
		}
		UpdateAimWidgets();
	}
	else if (IntroAnimStage == 3 && GS->MatchPhase == EMatchPhase::InProgress)
	{
		IntroAnimStage = 4;
		UpdateAimWidgets();
	}
}

void ATPS_Player::ForceResetForEndCinematic()
{
	// 1) Immediately stop combat, aiming, movement, lean
	StopShooting();
	isAimming = false;
	bLeanLeftHeld = false;
	bLeanRightHeld = false;
	TargetLeanAlpha = 0.f;
	CurrentLeanAlpha = 0.f;
	CachedMoveInput = FVector2D::ZeroVector;

	if (playerMovementComponent != nullptr)
	{
		playerMovementComponent->SetAiming(false);
		playerMovementComponent->SetSprinting(false);
		playerMovementComponent->SetCrouching(false);
		playerMovementComponent->StopSlide();
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
	}

	// 2) Force Night Vision OFF immediately (zero residual interpolation or blend weight)
	bNightVisionActive = false;
	NightVisionAlpha = 0.f;
	SprintEffectIntensity = 0.f;
	DashLensPulse = 0.f;
	CameraShakeTimeRemaining = 0.f;
	CameraShakeIntensity = 0.f;
	CurrentCameraRoll = 0.f;

	// 3) Reset player camera FOV & clear ALL player-local Post Process overrides (preserving map GlobalPostProcess!)
	if (camera != nullptr)
	{
		camera->SetFieldOfView(BaseFOV);
		camera->SetRelativeLocation(FVector::ZeroVector);
		camera->SetRelativeRotation(FRotator::ZeroRotator);
		camera->PostProcessBlendWeight = 0.f;
		camera->PostProcessSettings.bOverride_VignetteIntensity = false;
		camera->PostProcessSettings.bOverride_SceneFringeIntensity = false;
		camera->PostProcessSettings.bOverride_ColorSaturation = false;
		camera->PostProcessSettings.bOverride_ColorGain = false;
		camera->PostProcessSettings.bOverride_ColorOffset = false;
		camera->PostProcessSettings.bOverride_AutoExposureBias = false;
		camera->PostProcessSettings.WeightedBlendables.Array.Reset();
	}

	// 4) Hide crosshair and sniper scope widgets immediately
	if (crosshairUI != nullptr)
	{
		crosshairUI->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (sniperUI != nullptr)
	{
		sniperUI->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void ATPS_Player::TriggerConsumableBurstVFX(bool bIsShield)
{
	ConsumableBurstRemaining = 0.55f;
	bConsumableBurstIsShield = bIsShield;
}

void ATPS_Player::TriggerCameraShake(float Intensity, float Duration)
{
	if (!IsLocallyControlled() || Intensity <= 0.f || Duration <= 0.f)
	{
		return;
	}
	const float CurrentRemainingRatio = (CameraShakeDuration > 0.f) ? (CameraShakeTimeRemaining / CameraShakeDuration) : 0.f;
	if (Intensity >= CameraShakeIntensity * CurrentRemainingRatio)
	{
		CameraShakeIntensity = FMath::Clamp(Intensity, 0.f, 2.5f);
		CameraShakeDuration = Duration;
		CameraShakeTimeRemaining = Duration;
		CameraShakeSeed = FMath::FRandRange(0.f, 100.f);
	}
}

float ATPS_Player::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                              AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || playerStatComponent == nullptr || IsEndCinematicLocked())
	{
		return 0.f;
	}
	if (GetWorld() != nullptr && GetWorld()->GetTimeSeconds() < RespawnInvulnEndTime)
	{
		return 0.f;
	}
	const float Applied = playerStatComponent->ApplyDamage(DamageAmount, EventInstigator, DamageCauser);
	if (Applied > 0.f)
	{
		FVector Origin = GetActorLocation() + GetActorForwardVector() * 300.f;
		if (DamageCauser != nullptr)
		{
			Origin = DamageCauser->GetActorLocation();
			// Infer non-player kill source when DamageCauser is not a player weapon hit
			if (!DamageCauser->IsA<ATPS_Player>())
			{
				const FString CauserCls = DamageCauser->GetClass()->GetName();
				EKillSourceType Inferred = EKillSourceType::Environment;
				if (CauserCls.Contains(TEXT("Turret"))) Inferred = EKillSourceType::Turret;
				else if (CauserCls.Contains(TEXT("Boss"))) Inferred = EKillSourceType::Boss;
				else if (CauserCls.Contains(TEXT("Minion")) || CauserCls.Contains(TEXT("NeutralRobot"))) Inferred = EKillSourceType::Minion;
				SetLastIncomingHitContext(Inferred, false, (GetActorLocation() - Origin).GetSafeNormal());
			}
		}
		else if (EventInstigator != nullptr && EventInstigator->GetPawn() != nullptr)
		{
			Origin = EventInstigator->GetPawn()->GetActorLocation();
		}
		else
		{
			SetLastIncomingHitContext(EKillSourceType::Environment, false, FVector::UpVector);
		}
		Client_NotifyDamaged(Applied, Origin);
	}
	return Applied;
}

void ATPS_Player::SetLastIncomingHitContext(EKillSourceType InSource, bool bInHeadshot, const FVector& InHitDir)
{
	LastHitWeaponSource = InSource;
	bLastHitWasHeadshot = bInHeadshot;
	LastHitDirection = InHitDir.IsNearlyZero() ? -GetActorForwardVector() : InHitDir.GetSafeNormal();
}

void ATPS_Player::Client_NotifyKillConfirmed_Implementation(const FKillConfirmData& ConfirmData)
{
	OnKillConfirmed.Broadcast(ConfirmData);
}

void ATPS_Player::Multicast_OnRagdollDeath_Implementation(FVector_NetQuantize DeathImpulse, bool bHeadshotKill, bool bMeleeKill)
{
	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		SkMesh->SetVisibility(true, false);
		SkMesh->SetCollisionProfileName(TEXT("Ragdoll"));
		SkMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		SkMesh->SetAllBodiesSimulatePhysics(true);
		SkMesh->SetSimulatePhysics(true);
		SkMesh->WakeAllRigidBodies();

		const FVector ImpulseVec(DeathImpulse);
		if (!ImpulseVec.IsNearlyZero())
		{
			SkMesh->AddImpulseToAllBodiesBelow(ImpulseVec, NAME_None, true);
		}
	}

	// Hide held weapon meshes so they don't float awkwardly during ragdoll collapse
	if (sniperMesh != nullptr) sniperMesh->SetVisibility(false, true);
	if (AssaultRifleMesh != nullptr) AssaultRifleMesh->SetVisibility(false, true);
	if (KnifeMesh != nullptr) KnifeMesh->SetVisibility(false, true);
	if (ArmoryWeaponMesh.IsValid()) ArmoryWeaponMesh->SetVisibility(false, true);

	// Differentiated death VFX by Headshot / Melee / Standard kill
	const FVector FXPos = GetActorLocation() + FVector(0.f, 0.f, bHeadshotKill ? 68.f : 36.f);
	if (bHeadshotKill)
	{
		TPSAOSFeel::SpawnCascade(GetWorld(), TEXT("/Game/Fab/SoulCity/EffectsMobileOpt/Sparks/ParticleSystems/P_WeldSparks.P_WeldSparks"), FXPos, FRotator::ZeroRotator, FVector(1.25f), 0.30f, 0.80f);
		TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), FXPos, FRotator::ZeroRotator, FVector(1.65f), 0.30f, 0.80f);
		TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), FXPos, ETPSAudioRange::Weapon, 0.82f, 1.25f, 1.40f);
	}
	else if (bMeleeKill)
	{
		TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), FXPos, FRotator::ZeroRotator, FVector(1.55f), 0.28f, 0.75f);
		TPSAOSFeel::SpawnCascade(GetWorld(), TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), FXPos, FRotator::ZeroRotator, FVector(1.30f), 0.28f, 0.75f);
		TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), FXPos, ETPSAudioRange::Weapon, 0.85f, 1.05f, 1.20f);
	}
	else
	{
		TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), FXPos, FRotator::ZeroRotator, FVector(1.25f), 0.25f, 0.70f);
		TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), FXPos, ETPSAudioRange::Weapon, 0.72f, 0.88f, 1.00f);
	}
}

void ATPS_Player::Client_NotifyDamaged_Implementation(float DamageAmount, FVector_NetQuantize AttackerLocation)
{
	if (!IsLocallyControlled() || GetWorld() == nullptr)
	{
		return;
	}
	LastDamageClientTime = GetWorld()->GetTimeSeconds();
	LastDamageOrigin = FVector(AttackerLocation);
	LastDamageStrength = FMath::Clamp(DamageAmount / 60.f, 0.25f, 1.0f);

	TriggerCameraShake(FMath::Clamp(0.18f + LastDamageStrength * 0.32f, 0.18f, 0.55f), 0.18f);
	TPSAOSFeel::PlaySound2D(GetWorld(), TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), 0.30f * LastDamageStrength, 1.45f, 1.65f);
}

bool ATPS_Player::IsAlive_Implementation() const
{
	return (playerStatComponent != nullptr) ? !playerStatComponent->IsDead() : true;
}

void ATPS_Player::SetTeam(ETeamType NewTeam)
{
	if (HasAuthority())
	{
		Team = NewTeam;
	}
}

void ATPS_Player::HandlePlayerDied(AActor* Victim, AController* KillerController)
{
	if (!HasAuthority())
	{
		return;
	}

	StopShooting();
	SetAimming(false);
	if (playerMovementComponent != nullptr)
	{
		playerMovementComponent->SetSprinting(false);
		playerMovementComponent->SetCrouching(false);
	}
	Multicast_SetDeadVisuals(true);
	const bool bMeleeKill = (LastHitWeaponSource == EKillSourceType::Melee);
	const float ImpulseStrength = bLastHitWasHeadshot ? 520.f : (bMeleeKill ? 640.f : 360.f);
	const FVector DeathImpulse = LastHitDirection.GetSafeNormal() * ImpulseStrength + FVector(0.f, 0.f, 110.f);
	Multicast_OnRagdollDeath(DeathImpulse, bLastHitWasHeadshot, bMeleeKill);

	if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->NotifyPlayerDied(this, KillerController);
	}
}

void ATPS_Player::RespawnAt(const FTransform& SpawnTransform)
{
	if (!HasAuthority())
	{
		return;
	}

	SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::TeleportPhysics);

	if (playerStatComponent != nullptr)
	{
		playerStatComponent->ResetForRespawn();
	}
	if (playerCombatComponent != nullptr)
	{
		playerCombatComponent->RefillAllAmmo();
	}

	if (GetWorld() != nullptr)
	{
		RespawnInvulnEndTime = GetWorld()->GetTimeSeconds() + 1.0f;
	}

	Multicast_SetDeadVisuals(false);
}

void ATPS_Player::Multicast_SetDeadVisuals_Implementation(bool bDead)
{
	RespawnBlinkRemaining = bDead ? 0.f : 1.0f;

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(bDead ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		if (bDead)
		{
			MoveComp->DisableMovement();
		}
		else
		{
			MoveComp->SetMovementMode(MOVE_Walking);
		}
	}
	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		if (!bDead)
		{
			// Cleanly exit Ragdoll and re-attach SkeletalMesh to Capsule on respawn
			SkMesh->SetAllBodiesSimulatePhysics(false);
			SkMesh->SetSimulatePhysics(false);
			SkMesh->PutAllRigidBodiesToSleep();
			SkMesh->SetCollisionProfileName(TEXT("CharacterMesh"));
			SkMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			SkMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			if (UCapsuleComponent* Cap = GetCapsuleComponent())
			{
				SkMesh->AttachToComponent(Cap, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
				SkMesh->SetRelativeLocationAndRotation(DefaultMeshRelLoc, DefaultMeshRelRot);
			}
			SkMesh->SetVisibility(true, true);
			if (playerCombatComponent != nullptr)
			{
				playerCombatComponent->RefreshActiveWeaponMeshVisibility();
			}
		}
	}
}

void ATPS_Player::HandleWeaponSwitched(int32 SlotIndex, const FWeaponData& WeaponData)
{
	if (isAimming)
	{
		targetFov = WeaponData.AimFOV;
		if (camera != nullptr)
		{
			startFov = camera->FieldOfView;
		}
		timeAcc = 0.f;
		UpdateAimWidgets();
	}
}

void ATPS_Player::UpdateAimWidgets()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	const bool bShowScope = isAimming && (playerCombatComponent != nullptr) && playerCombatComponent->UsesSniperScope();
	if (bShowScope)
	{
		if (sniperUI != nullptr)
		{
			if (!sniperUI->IsInViewport())
			{
				sniperUI->AddToViewport();
			}
			sniperUI->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		if (crosshairUI != nullptr)
		{
			crosshairUI->RemoveFromParent();
		}
	}
	else
	{
		if (crosshairUI != nullptr)
		{
			if (!crosshairUI->IsInViewport())
			{
				crosshairUI->AddToViewport();
			}
			crosshairUI->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		if (sniperUI != nullptr)
		{
			sniperUI->RemoveFromParent();
		}
	}
}

void ATPS_Player::Move(const FInputActionValue& Value)
{
	const FVector2D MovementVector = Value.Get<FVector2D>();
	CachedMoveInput = MovementVector;
	MoveForward(MovementVector.Y);
	MoveRight(MovementVector.X);
}

void ATPS_Player::StopMove(const FInputActionValue& Value)
{
	CachedMoveInput = FVector2D::ZeroVector;
}

void ATPS_Player::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	TurnAtRate(LookAxisVector.X);
	LookUpAtRate(LookAxisVector.Y);
}

void ATPS_Player::MoveForward(float AxisValue)
{
	if (!IsAlive_Implementation() || IsEndCinematicLocked())
	{
		CachedMoveInput.Y = 0.f;
		return;
	}
	CachedMoveInput.Y = AxisValue;
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	AddMovementInput(direction, AxisValue);
}

void ATPS_Player::MoveRight(float AxisValue)
{
	if (!IsAlive_Implementation() || IsEndCinematicLocked())
	{
		CachedMoveInput.X = 0.f;
		return;
	}
	CachedMoveInput.X = AxisValue;
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	AddMovementInput(direction, AxisValue);
}

void ATPS_Player::TurnAtRate(float AxisValue)
{
	if (IsEndCinematicLocked()) return;
	AddControllerYawInput(AxisValue);
}

void ATPS_Player::LookUpAtRate(float AxisValue)
{
	if (IsEndCinematicLocked()) return;
	AddControllerPitchInput(AxisValue);
}

void ATPS_Player::Jump()
{
	if (!IsAlive_Implementation() || IsEndCinematicLocked())
	{
		return;
	}
	if (playerMovementComponent != nullptr)
	{
		playerMovementComponent->NotifyJumpPressed();
	}
	Super::Jump();
}

void ATPS_Player::StartAimming()
{
	if (!IsAlive_Implementation() || IsEndCinematicLocked())
	{
		return;
	}
	SetAimming(true);
}

void ATPS_Player::StopAimming()
{
	SetAimming(false);
}

void ATPS_Player::SetAimming(bool bNewAimming)
{
	if (isAimming == bNewAimming)
	{
		return;
	}

	isAimming = bNewAimming;
	const float AimFOV = (playerCombatComponent != nullptr) ? playerCombatComponent->GetCurrentAimFOV() : 45.f;
	targetFov = isAimming ? AimFOV : 90.f;

	if (playerMovementComponent != nullptr)
	{
		playerMovementComponent->SetAiming(isAimming);
	}

	UpdateAimWidgets();

	if (camera != nullptr)
	{
		startFov = camera->FieldOfView;
	}
	timeAcc = 0.f;
}

void ATPS_Player::Shooting()
{
	if (!IsAlive_Implementation() || playerCombatComponent == nullptr)
	{
		return;
	}
	playerCombatComponent->StartFire();
}

void ATPS_Player::StopShooting()
{
	if (playerCombatComponent != nullptr)
	{
		playerCombatComponent->StopFire();
	}
}

void ATPS_Player::StartSprinting()
{
	if (playerMovementComponent != nullptr && IsAlive_Implementation())
	{
		playerMovementComponent->SetSprinting(true);
	}
}

void ATPS_Player::StopSprinting()
{
	if (playerMovementComponent != nullptr)
	{
		playerMovementComponent->SetSprinting(false);
	}
}

void ATPS_Player::StartCrouching()
{
	if (playerMovementComponent != nullptr && IsAlive_Implementation())
	{
		playerMovementComponent->SetCrouching(true);
	}
}

void ATPS_Player::StopCrouching()
{
	if (playerMovementComponent != nullptr)
	{
		playerMovementComponent->SetCrouching(false);
	}
}

void ATPS_Player::StartSlide()
{
	if (playerMovementComponent != nullptr && IsAlive_Implementation())
	{
		playerMovementComponent->TryStartSlide();
	}
}

void ATPS_Player::StopSlide()
{
	if (playerMovementComponent != nullptr)
	{
		playerMovementComponent->StopSlide();
	}
}

void ATPS_Player::TriggerDash()
{
	if (playerMovementComponent == nullptr || !IsAlive_Implementation() || IsEndCinematicLocked())
	{
		return;
	}

	FVector MoveDir = FVector::ZeroVector;

	// 1) Active movement key input (WASD / Arrow / Gamepad stick)
	if (CachedMoveInput.SizeSquared() > 0.01f)
	{
		const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
		const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		MoveDir = (Forward * CachedMoveInput.Y) + (Right * CachedMoveInput.X);
	}

	// 2) Fallback: pending / last movement input vector
	if (MoveDir.SizeSquared2D() < 0.01f)
	{
		const FVector PendingInput = GetPendingMovementInputVector();
		if (PendingInput.SizeSquared2D() >= 0.01f)
		{
			MoveDir = PendingInput;
		}
		else
		{
			const FVector LastInput = GetLastMovementInputVector();
			if (LastInput.SizeSquared2D() >= 0.01f)
			{
				MoveDir = LastInput;
			}
		}
	}

	// 3) Fallback: current horizontal velocity direction
	if (MoveDir.SizeSquared2D() < 0.01f)
	{
		const FVector Vel = GetVelocity();
		if (Vel.SizeSquared2D() >= 400.f) // > 20 cm/s
		{
			MoveDir = Vel;
		}
	}

	MoveDir.Z = 0.f;
	if (!MoveDir.IsNearlyZero())
	{
		MoveDir.Normalize();
	}

	playerMovementComponent->TryStartDash(MoveDir);
}

void ATPS_Player::TriggerReload()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation() && !IsEndCinematicLocked())
	{
		playerCombatComponent->StartReload();
	}
}

void ATPS_Player::SelectWeaponSlot1()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation() && !IsEndCinematicLocked())
	{
		playerCombatComponent->SwitchWeaponSlot(0);
	}
}

void ATPS_Player::SelectWeaponSlot2()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation() && !IsEndCinematicLocked())
	{
		playerCombatComponent->SwitchWeaponSlot(1);
	}
}

void ATPS_Player::SelectWeaponSlot3()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation() && !IsEndCinematicLocked())
	{
		playerCombatComponent->SwitchWeaponSlot(2);
	}
}

void ATPS_Player::SelectTraitFirepower()
{
	if (playerStatComponent != nullptr)
	{
		playerStatComponent->SelectTrait(ETraitType::Firepower);
	}
}

void ATPS_Player::SelectTraitMobility()
{
	if (playerStatComponent != nullptr)
	{
		playerStatComponent->SelectTrait(ETraitType::Mobility);
	}
}

void ATPS_Player::SelectTraitSurvival()
{
	if (playerStatComponent != nullptr)
	{
		playerStatComponent->SelectTrait(ETraitType::Survival);
	}
}

void ATPS_Player::Server_RequestStartMatchmaking_Implementation()
{
	if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->StartMatchmaking();
	}
}

void ATPS_Player::Server_RequestCancelMatchmaking_Implementation()
{
	if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->CancelMatchmaking();
	}
}

void ATPS_Player::Server_RequestStartPractice_Implementation()
{
	if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->StartPracticeMatch();
	}
}

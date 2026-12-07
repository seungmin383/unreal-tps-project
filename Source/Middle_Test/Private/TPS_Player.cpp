#include "TPS_Player.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "PlayerAnim.h"
#include "PlayerCombatComp.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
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
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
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
}

void ATPS_Player::BeginPlay()
{
	Super::BeginPlay();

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
		GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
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

	// Prevent turret range decals from painting onto player body or weapon
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetReceivesDecals(false);
	}
	if (sniperMesh != nullptr)
	{
		sniperMesh->SetReceivesDecals(false);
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

	if (camera != nullptr && timeAcc < timer)
	{
		timeAcc += DeltaTime;
		const float t = FMath::Clamp(timeAcc / timer, 0.f, 1.f);
		const float currentFov = FMath::Lerp(startFov, targetFov, t);
		camera->SetFieldOfView(currentFov);
	}

	UpdateBuffAuraEffects(DeltaTime);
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

	if (EnhancedInputComponent != nullptr && sprintAction != nullptr)
	{
		EnhancedInputComponent->BindAction(sprintAction, ETriggerEvent::Started, this, &ATPS_Player::StartSprinting);
		EnhancedInputComponent->BindAction(sprintAction, ETriggerEvent::Completed, this, &ATPS_Player::StopSprinting);
	}
	else
	{
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &ATPS_Player::StartSprinting);
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &ATPS_Player::StopSprinting);
	}

	if (EnhancedInputComponent != nullptr && slideAction != nullptr)
	{
		EnhancedInputComponent->BindAction(slideAction, ETriggerEvent::Started, this, &ATPS_Player::StartSlide);
		EnhancedInputComponent->BindAction(slideAction, ETriggerEvent::Completed, this, &ATPS_Player::StopSlide);
	}
	else
	{
		PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ATPS_Player::StartSlide);
		PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Released, this, &ATPS_Player::StopSlide);
	}

	if (EnhancedInputComponent != nullptr && dashAction != nullptr)
	{
		EnhancedInputComponent->BindAction(dashAction, ETriggerEvent::Started, this, &ATPS_Player::TriggerDash);
	}
	else
	{
		PlayerInputComponent->BindKey(EKeys::LeftAlt, IE_Pressed, this, &ATPS_Player::TriggerDash);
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
}

float ATPS_Player::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                              AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || playerStatComponent == nullptr)
	{
		return 0.f;
	}
	return playerStatComponent->ApplyDamage(DamageAmount, EventInstigator, DamageCauser);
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
	Multicast_SetDeadVisuals(true);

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

	Multicast_SetDeadVisuals(false);
}

void ATPS_Player::Multicast_SetDeadVisuals_Implementation(bool bDead)
{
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
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetVisibility(!bDead, true);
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
		if (sniperUI != nullptr && !sniperUI->IsInViewport())
		{
			sniperUI->AddToViewport();
		}
		if (crosshairUI != nullptr)
		{
			crosshairUI->RemoveFromParent();
		}
	}
	else
	{
		if (crosshairUI != nullptr && !crosshairUI->IsInViewport())
		{
			crosshairUI->AddToViewport();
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

void ATPS_Player::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	TurnAtRate(LookAxisVector.X);
	LookUpAtRate(LookAxisVector.Y);
}

void ATPS_Player::MoveForward(float AxisValue)
{
	CachedMoveInput.Y = AxisValue;
	if (!IsAlive_Implementation())
	{
		return;
	}
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	AddMovementInput(direction, AxisValue);
}

void ATPS_Player::MoveRight(float AxisValue)
{
	CachedMoveInput.X = AxisValue;
	if (!IsAlive_Implementation())
	{
		return;
	}
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	AddMovementInput(direction, AxisValue);
}

void ATPS_Player::TurnAtRate(float AxisValue)
{
	AddControllerYawInput(AxisValue);
}

void ATPS_Player::LookUpAtRate(float AxisValue)
{
	AddControllerPitchInput(AxisValue);
}

void ATPS_Player::Jump()
{
	if (!IsAlive_Implementation())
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
	if (!IsAlive_Implementation())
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
	if (playerMovementComponent == nullptr || !IsAlive_Implementation())
	{
		return;
	}

	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	const FVector InputDir = (Forward * CachedMoveInput.Y) + (Right * CachedMoveInput.X);

	playerMovementComponent->TryStartDash(InputDir);
}

void ATPS_Player::TriggerReload()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation())
	{
		playerCombatComponent->StartReload();
	}
}

void ATPS_Player::SelectWeaponSlot1()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation())
	{
		playerCombatComponent->SwitchWeaponSlot(0);
	}
}

void ATPS_Player::SelectWeaponSlot2()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation())
	{
		playerCombatComponent->SwitchWeaponSlot(1);
	}
}

void ATPS_Player::SelectWeaponSlot3()
{
	if (playerCombatComponent != nullptr && IsAlive_Implementation())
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

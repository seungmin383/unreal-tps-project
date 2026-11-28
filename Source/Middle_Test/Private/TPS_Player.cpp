#include "TPS_Player.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "PlayerAnim.h"
#include "PlayerMovementComp.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"

ATPS_Player::ATPS_Player()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	JumpMaxCount = 2;
	
	ConstructorHelpers::FObjectFinder<USkeletalMesh> tempSkMesh (
		TEXT("/Script/Engine.SkeletalMesh'/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple'"));
	if (tempSkMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(tempSkMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.000000,0.000000,-90.000000));
		GetMesh()->SetRelativeRotation(FRotator(0.000000,-90.000000,0.000000));
	}
	
	springArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	if (springArm == nullptr)
		return;
	springArm->SetupAttachment(RootComponent);
	springArm->SetRelativeLocation(FVector(0.000000,80.000000,80.000000));
	springArm->SetRelativeRotation(FRotator(0.000000,0.000000,0.000000));
	
	camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	if (camera == nullptr)
		return;
	camera->SetupAttachment(springArm);
	
	sniperMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SniperMesh"));
	sniperMesh->SetupAttachment(GetMesh(), TEXT("hand_rSocket"));
	
	ConstructorHelpers::FObjectFinder<UStaticMesh> tempSniperMesh (
		TEXT("/Script/Engine.StaticMesh'/Game/Asset/SniperGun/sniper11.sniper11'"));
	if (tempSniperMesh.Succeeded())
	{
		sniperMesh->SetStaticMesh(tempSniperMesh.Object);
		sniperMesh->SetRelativeLocation(FVector::ZeroVector);
		sniperMesh->SetRelativeRotation(FRotator(0.0f,0.0f,0.0f));
		sniperMesh->SetRelativeScale3D(FVector(0.1,0.1,0.1));
	}
	
	playerMovementComponent = CreateDefaultSubobject<UPlayerMovementComp>(TEXT("PlayerMovementComponent"));
}

void ATPS_Player::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (defaultMappingContext != nullptr)
			{
				Subsystem->AddMappingContext(defaultMappingContext, 0);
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

void ATPS_Player::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (camera != nullptr && timeAcc < timer)
	{
		timeAcc += DeltaTime;
		float t = FMath::Clamp(timeAcc / timer, 0.f, 1.f);
		
		float currentFov = FMath::Lerp(startFov, targetFov, t);
		camera->SetFieldOfView(currentFov);
	}
}

void ATPS_Player::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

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
	}
	else
	{
		PlayerInputComponent->BindAction(TEXT("Shooting"), IE_Pressed, this, &ATPS_Player::Shooting);
	}
}

void ATPS_Player::Move(const FInputActionValue& Value)
{
	const FVector2D MovementVector = Value.Get<FVector2D>();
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
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	AddMovementInput(direction, AxisValue);
}

void ATPS_Player::MoveRight(float AxisValue)
{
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
	Super::Jump();
}

void ATPS_Player::StartAimming()
{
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
	targetFov = isAimming ? 45.f : 90.f;

	if (isAimming)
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

	if (camera != nullptr)
	{
		startFov = camera->FieldOfView;
	}
	timeAcc = 0.f;
}

void ATPS_Player::Shooting()
{	
	auto anim = Cast<UPlayerAnim>(GetMesh()->GetAnimInstance());
	if (anim != nullptr)
	{
		anim->PlayFireAnimation();
	}

	if (camera == nullptr)
	{
		return;
	}
	
	FHitResult hitResult;
	FVector startLocation = camera->GetComponentLocation();
	FVector endLocation = startLocation + camera->GetForwardVector() * 50000.f;
	FCollisionQueryParams collisionParams;
	collisionParams.AddIgnoredActor(this);
	
	bool isHit = 
		GetWorld()->LineTraceSingleByChannel(hitResult, startLocation, endLocation, ECC_Visibility, collisionParams);
	if (isHit)
	{
		if (UPrimitiveComponent* hitComp = hitResult.GetComponent())
		{
			if (hitComp->IsSimulatingPhysics())
			{
				hitComp->AddImpulseAtLocation(camera->GetForwardVector() * 500000.f, hitResult.Location);
			}
		}
		
		if (explosionEffect != nullptr)
		{
			UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), explosionEffect, hitResult.Location);
		}
	}
}


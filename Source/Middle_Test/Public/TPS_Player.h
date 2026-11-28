#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "TPS_Player.generated.h"

class UInputMappingContext;
class UInputAction;

UCLASS()
class MIDDLE_TEST_API ATPS_Player : public ACharacter
{
	GENERATED_BODY()

public:
	ATPS_Player();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	class USpringArmComponent* springArm = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	class UCameraComponent* camera = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	class UStaticMeshComponent* sniperMesh = nullptr;
	
	UPROPERTY(EditAnywhere, Category="Effect")
	class UParticleSystem* explosionEffect = nullptr;
	
	UPROPERTY(EditAnywhere, Category="UI")
	TSubclassOf<class UUserWidget> crosshairUIWidget;
	UPROPERTY()
	UUserWidget* crosshairUI = nullptr;
	
	UPROPERTY(EditAnywhere, Category="UI")
	TSubclassOf<class UUserWidget> sniperUIWidget;
	UPROPERTY()
	UUserWidget* sniperUI = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputMappingContext* defaultMappingContext = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputAction* moveAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputAction* lookAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputAction* jumpAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputAction* aimAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputAction* shootAction = nullptr;
	
	bool isAimming = false;
	float startFov = 90.f;
	float targetFov = 90.f;
	float timer = 0.15f;
	float timeAcc = 0.15f;
	
public:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	void MoveForward(float AxisValue);
	void MoveRight(float AxisValue);
	void TurnAtRate(float AxisValue);
	void LookUpAtRate(float AxisValue);
	
	void Jump();
	void StartAimming();
	void StopAimming();
	void SetAimming(bool bNewAimming);
	void Shooting();
	
	/*사용자 컴포넌트*/
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	class UPlayerMovementComp* playerMovementComponent = nullptr;
};

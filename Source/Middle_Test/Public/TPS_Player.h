#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "TPS_Player.generated.h"

class UInputMappingContext;
class UInputAction;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPlayerMovementComp;
class UPlayerCombatComp;
class UPlayerStatComp;

UCLASS()
class MIDDLE_TEST_API ATPS_Player : public ACharacter, public ITeamInterface
{
	GENERATED_BODY()

public:
	ATPS_Player();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         class AController* EventInstigator, AActor* DamageCauser) override;

	/** ITeamInterface */
	virtual ETeamType GetTeam_Implementation() const override { return Team; }
	virtual bool IsAlive_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Team")
	void SetTeam(ETeamType NewTeam);

	UFUNCTION(BlueprintCallable, Category = "Lifecycle")
	void RespawnAt(const FTransform& SpawnTransform);

	/** Lobby RPCs invoked from ULobbyWidget */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Match|Lobby")
	void Server_RequestStartMatchmaking();

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Match|Lobby")
	void Server_RequestCancelMatchmaking();

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Match|Lobby")
	void Server_RequestStartPractice();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class USpringArmComponent* springArm = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UCameraComponent* camera = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UStaticMeshComponent* sniperMesh = nullptr;

	/** Neutral buff visual aura effects (Red = Overload, Blue = Barrier) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UPointLightComponent* OverloadAuraLight = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UStaticMeshComponent* OverloadAuraRingMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UPointLightComponent* BarrierAuraLight = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UStaticMeshComponent* BarrierAuraRingMesh = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* OverloadAuraMID = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* BarrierAuraMID = nullptr;

	UPROPERTY(EditAnywhere, Category = "Effect")
	class UParticleSystem* explosionEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "UI")
	TSubclassOf<class UUserWidget> crosshairUIWidget;

	UPROPERTY()
	UUserWidget* crosshairUI = nullptr;

	UPROPERTY(EditAnywhere, Category = "UI")
	TSubclassOf<class UUserWidget> sniperUIWidget;

	UPROPERTY()
	UUserWidget* sniperUI = nullptr;

	/** Enhanced Input assets (auto-loaded from /Game/Input/ by default) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* defaultMappingContext = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* mouseLookMappingContext = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* moveAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* lookAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* jumpAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* aimAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* shootAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* sprintAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* slideAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* dashAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* reloadAction = nullptr;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "Team")
	ETeamType Team = ETeamType::Blue;

	bool isAimming = false;
	float startFov = 90.f;
	float targetFov = 90.f;
	float timer = 0.15f;
	float timeAcc = 0.15f;

	FVector2D CachedMoveInput = FVector2D::ZeroVector;

protected:
	UFUNCTION()
	void HandlePlayerDied(AActor* Victim, AController* KillerController);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetDeadVisuals(bool bDead);

	UFUNCTION()
	void HandleWeaponSwitched(int32 SlotIndex, const FWeaponData& WeaponData);

	void UpdateAimWidgets();
	void UpdateBuffAuraEffects(float DeltaTime);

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
	void StopShooting();

	void StartSprinting();
	void StopSprinting();
	void StartSlide();
	void StopSlide();
	void TriggerDash();
	void TriggerReload();
	void SelectWeaponSlot1();
	void SelectWeaponSlot2();
	void SelectWeaponSlot3();
	void SelectTraitFirepower();
	void SelectTraitMobility();
	void SelectTraitSurvival();

	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsAiming() const { return isAimming; }

	/*사용자 컴포넌트*/
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UPlayerMovementComp* playerMovementComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UPlayerCombatComp* playerCombatComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UPlayerStatComp* playerStatComponent = nullptr;
};

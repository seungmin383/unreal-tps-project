#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TPSAOSHUD.generated.h"

UCLASS()
class MIDDLE_TEST_API ATPSAOSHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

public:
	virtual void DrawHUD() override;

protected:
	UFUNCTION()
	void HandleMatchAnnouncement(const FText& Message);

	UFUNCTION()
	void HandleHitMarker(float DamageDealt, bool bIsHeadshot);

	void EnsureDelegatesBound();

protected:
	bool bGameStateBound = false;
	bool bPlayerCombatBound = false;

	FText LastAnnouncement;
	float AnnouncementExpireTime = 0.f;

	float HitMarkerExpireTime = 0.f;
	float LastHitDamage = 0.f;
	bool bLastHitHeadshot = false;
};

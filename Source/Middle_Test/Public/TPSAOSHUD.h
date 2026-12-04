#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TPSAOSTypes.h"
#include "TPSAOSHUD.generated.h"

class ULobbyWidget;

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
	void UpdateLobbyUI(EMatchPhase Phase);
	void DrawWorldHealthBars();
	void DrawOverheadHealthBar(const FVector& WorldPos, float Ratio, float BarWidth, float BarHeight,
	                           const FLinearColor& FillColor, const FString& TopLabel = TEXT(""),
	                           int32 SegmentCount = 0, float MaxDrawDist = 8000.f);

protected:
	UPROPERTY()
	ULobbyWidget* LobbyWidget = nullptr;

	bool bLobbyInputActive = false;
	bool bGameStateBound = false;
	bool bPlayerCombatBound = false;

	FText LastAnnouncement;
	float AnnouncementExpireTime = 0.f;

	float HitMarkerExpireTime = 0.f;
	float LastHitDamage = 0.f;
	bool bLastHitHeadshot = false;
};

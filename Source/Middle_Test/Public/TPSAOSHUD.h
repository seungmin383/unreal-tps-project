#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TPSAOSTypes.h"
#include "TPSAOSHUD.generated.h"

class ULobbyWidget;
class UTacticalArmoryWidget;
class UTexture2D;
class UTextureRenderTarget2D;
class ASceneCapture2D;
class SWidget;
class STextBlock;
class SBorder;

UCLASS()
class MIDDLE_TEST_API ATPSAOSHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	virtual void DrawHUD() override;

	/** Allows blueprint/debug override in addition to holding Tab */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Scoreboard")
	bool bForceShowScoreboard = false;

	/** Optional radial speed lines (disabled by default for tactical SF shooter aesthetic) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|SprintEffect")
	bool bEnableSprintSpeedLines = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|SprintEffect")
	int32 SpeedLineCount = 24;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|SprintEffect")
	float SpeedLineMaxAlpha = 0.11f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|SprintEffect")
	float SpeedLineBaseHalfWidth = 1.6f;

	/** Configurable Kill Feed parameters */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|KillFeed")
	int32 MaxKillFeedEntries = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|KillFeed")
	float KillFeedDuration = 5.0f;

	UFUNCTION(BlueprintPure, Category = "HUD|Scoreboard")
	bool IsScoreboardVisible() const { return bScoreboardVisibleThisFrame; }

	UFUNCTION(BlueprintPure, Category = "HUD|Armory")
	bool IsArmoryOpen() const;

	void ToggleArmoryFromInput();
	void CloseArmoryFromInput();

protected:
	UFUNCTION()
	void HandleMatchAnnouncement(const FText& Message);

	UFUNCTION()
	void HandleHitMarker(float DamageDealt, bool bIsHeadshot);

	UFUNCTION()
	void HandleKillConfirmed(const FKillConfirmData& ConfirmData);

	UFUNCTION()
	void HandleKillFeedReceived(const FKillFeedEvent& KillEvent);

	UFUNCTION()
	void HandleSpecialKillBroadcast(const FString& KillerName, ETeamType KillerTeam, ESpecialKillEvent SpecialEvent);

	void EnsureDelegatesBound();
	void UpdateLobbyUI(EMatchPhase Phase);
	void UpdateNightVisionPromptUI();
	void DrawSprintSpeedLines();
	void DrawWorldHealthBars();
	void DrawOverheadHealthBar(const FVector& WorldPos, float Ratio, float BarWidth, float BarHeight,
	                           const FLinearColor& FillColor, const FString& TopLabel = TEXT(""),
	                           int32 SegmentCount = 0, float MaxDrawDist = 8000.f);
	void DrawTabScoreboard();
	void DrawTacticalMinimap();
	void DrawBossHealthBar();
	void DrawDamageFeedback();
	void DrawCombatFeed();
	void DrawKillConfirmation();
	void DrawSpecialKillBanner();
	void DrawBorderedBox(float X, float Y, float Width, float Height,
	                     const FLinearColor& FillColor, const FLinearColor& BorderColor, float Thickness = 1.5f);
	void EnsureUIGraphicsLoaded();
	void CaptureMinimapRenderTargetOnce();
	void DrawIconCentered(UTexture2D* Tex, float CX, float CY, float Size, const FLinearColor& Tint = FLinearColor::White);
	void DrawRotatedIcon(UTexture2D* Tex, float CX, float CY, float Size, float AngleDeg, const FLinearColor& Tint = FLinearColor::White);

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
	bool bScoreboardVisibleThisFrame = false;

	TSharedPtr<SWidget> NightVisionPromptRoot;
	TSharedPtr<SBorder> NightVisionPromptBox;
	TSharedPtr<STextBlock> NightVisionPromptText;

	struct FFeedEntry
	{
		FString Text;
		float ExpireTime = 0.f;
	};
	TArray<FFeedEntry> CombatFeed;
	bool bPlayedMatchEndSting = false;

	UPROPERTY(Transient)
	UTexture2D* MinimapTexture = nullptr;

	UPROPERTY(Transient)
	UTextureRenderTarget2D* MinimapRenderTarget = nullptr;

	TWeakObjectPtr<ASceneCapture2D> PendingMinimapCaptureActor;
	bool bMinimapRTCaptured = false;
	float MinimapCaptureReadyTime = 0.f;

	bool bUIGraphicsLoaded = false;
	UPROPERTY(Transient) UTexture2D* TexMinimapFrame = nullptr;
	UPROPERTY(Transient) UTexture2D* TexPanelHUD = nullptr;
	UPROPERTY(Transient) UTexture2D* TexPanelCompact = nullptr;
	UPROPERTY(Transient) UTexture2D* TexPanelBanner = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconCore = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconTurret = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconBoss = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconNeutral = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconPlayerArrow = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconKillSkull = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconHeadshot = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconOverload = nullptr;
	UPROPERTY(Transient) UTexture2D* TexIconBarrier = nullptr;
	UPROPERTY(Transient) UTexture2D* TexWeaponAR = nullptr;
	UPROPERTY(Transient) UTexture2D* TexWeaponSniper = nullptr;
	UPROPERTY(Transient) UTexture2D* TexWeaponKnife = nullptr;

	// Structured Kill Feed, Kill Confirmation, and Special Kill Queue (appended at end)
	bool bPlayerKillBound = false;

	struct FStructuredKillFeedItem
	{
		FKillFeedEvent Event;
		float SpawnTime = 0.f;
		float ExpireTime = 0.f;
	};
	TArray<FStructuredKillFeedItem> StructuredKillFeed;

	// Kill Hitmarker & ELIMINATED + XP Popup
	float KillHitmarkerExpireTime = 0.f;
	float KillHitmarkerDuration = 0.55f;
	bool bKillHitmarkerHeadshot = false;
	bool bKillHitmarkerMinion = false;

	FKillConfirmData ActiveKillConfirm;
	float KillConfirmSpawnTime = -10.f;
	float KillConfirmExpireTime = -10.f;

	struct FQueuedSpecialBanner
	{
		FString KillerName;
		ETeamType KillerTeam = ETeamType::None;
		ESpecialKillEvent Event = ESpecialKillEvent::None;
		bool bIsLocalKiller = false;
	};
	TArray<FQueuedSpecialBanner> SpecialBannerQueue;
	FQueuedSpecialBanner ActiveSpecialBanner;
	float SpecialBannerSpawnTime = -10.f;
	float SpecialBannerExpireTime = -10.f;

	// Tactical Armory Overlay, Credit HUD & 4-Slot Consumables (appended at end)
	void HandleArmoryAndConsumableInputs(class ATPS_Player* Player, class ATPSAOSGameState* GS);
	void DrawArmoryCreditAndConsumableHUD(class ATPS_Player* Player, class ATPSAOSGameState* GS, UFont* Font, float W, float H);
	void DrawReconSensorMinimapOverlays(const FVector& MapMin, const FVector& MapMax, float MapX, float MapY, float MapSize, ETeamType LocalTeam);

	UPROPERTY(Transient) UTacticalArmoryWidget* ArmoryWidget = nullptr;
	UPROPERTY(Transient) UTexture2D* TexArmorySlotFrame = nullptr;
	UPROPERTY(Transient) UTexture2D* TexArmoryCreditIcon = nullptr;
	bool bWasInSupplyZone = false;
	bool bOpenedArmoryInSupplyZone = false;
	float DisplayedCreditsSmooth = 500.f;
};

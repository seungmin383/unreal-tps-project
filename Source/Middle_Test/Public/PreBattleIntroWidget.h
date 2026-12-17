#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TPSAOSTypes.h"
#include "PreBattleIntroWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UImage;
class UMaterialInstanceDynamic;
class UTextBlock;
class UTexture2D;

/**
 * Fullscreen Pre-Battle Introduction Cinematic & 2v2 Matchup UI.
 * Driven strictly by ATPSAOSGameState replicated server time & real IntroRoster.
 */
UCLASS()
class MIDDLE_TEST_API UPreBattleIntroWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SyncWithGameState(float IntroElapsed, const FPreBattleIntroTiming& Timing,
	                       const TArray<FIntroPlayerProfile>& Roster, const FString& MapTitle,
	                       int32 LocalPlayerId, bool bStillLoading);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UTexture2D* GetWeaponIcon(EWeaponType WeaponType) const;
	static FString GetWeaponLabel(EWeaponType WeaponType);

	struct FCardSlotWidgets
	{
		UBorder* RootBorder = nullptr;
		UImage* PortraitImg = nullptr;
		UTextBlock* NameText = nullptr;
		UTextBlock* RoleTagText = nullptr;
		UImage* PrimaryWeaponImg = nullptr;
		UTextBlock* PrimaryWeaponText = nullptr;
		UTextBlock* SecondaryWeaponText = nullptr;
		bool bPopulated = false;
	};

	UPROPERTY(Transient) UCanvasPanel* RootCanvas = nullptr;
	UPROPERTY(Transient) UImage* ImgNoiseOverlay = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* NoiseMID = nullptr;

	// Header
	UPROPERTY(Transient) UBorder* HeaderBorder = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtOperationSub = nullptr;

	// Team headers
	UPROPERTY(Transient) UTextBlock* TxtBlueHeader = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtRedHeader = nullptr;

	// VS Emblem
	UPROPERTY(Transient) UImage* ImgVSEmblem = nullptr;

	// Countdown / Prepare banner
	UPROPERTY(Transient) UBorder* CountdownContainer = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtPrepareLabel = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtCountdownMain = nullptr;

	FCardSlotWidgets BlueCards[2];
	FCardSlotWidgets RedCards[2];

	// Cached textures
	UPROPERTY(Transient) UTexture2D* TexCardBlue = nullptr;
	UPROPERTY(Transient) UTexture2D* TexCardRed = nullptr;
	UPROPERTY(Transient) UTexture2D* TexHeaderBg = nullptr;
	UPROPERTY(Transient) UTexture2D* TexVSEmblem = nullptr;
	UPROPERTY(Transient) UTexture2D* TexPortraitBlue = nullptr;
	UPROPERTY(Transient) UTexture2D* TexPortraitRed = nullptr;
	UPROPERTY(Transient) UTexture2D* TexWepAR = nullptr;
	UPROPERTY(Transient) UTexture2D* TexWepSniper = nullptr;
	UPROPERTY(Transient) UTexture2D* TexWepKnife = nullptr;

	bool bRosterApplied = false;
	bool bPlayedBlueSfx = false;
	bool bPlayedRedSfx = false;
	bool bPlayedVSSfx = false;
	int32 LastCountdownStage = -1; // 0=Prepare, 3,2,1, 4=BattleStart
};

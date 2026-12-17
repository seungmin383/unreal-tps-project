#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyTypes.h"
#include "LobbyMainWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UEditableTextBox;
class UImage;
class UMaterialInstanceDynamic;
class UTextBlock;
class UTexture2D;
class UVerticalBox;

UCLASS()
class MIDDLE_TEST_API ULobbyMainWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void TriggerDeployTransition();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void RefreshMenuStyles();
	void RefreshSquadAndMatchUI();
	void PlayHoverSfx();
	void PlayClickSfx();
	static FString DetectLocalIPv4();
	static FString EncodeRoomCodeFromIP(const FString& IpStr);
	static bool DecodeRoomCodeToIP(const FString& InputCodeOrIp, FString& OutIp);

	// Menu & Nav callbacks
	UFUNCTION() void OnClickPlay();
	UFUNCTION() void OnClickLoadout();
	UFUNCTION() void OnClickTraining();
	UFUNCTION() void OnClickHowToPlay();
	UFUNCTION() void OnClickSettings();
	UFUNCTION() void OnClickQuit();
	UFUNCTION() void OnHoverAnyButton();

	// Match & Squad callbacks
	UFUNCTION() void OnClickFindMatch();
	UFUNCTION() void OnClickToggleMultiplayer();
	UFUNCTION() void OnClickHostLan();
	UFUNCTION() void OnClickCopyRoomCode();
	UFUNCTION() void OnClickJoinLan();

	// Loadout / Training / Settings callbacks
	UFUNCTION() void OnClickWeaponAR();
	UFUNCTION() void OnClickWeaponSniper();
	UFUNCTION() void OnClickWeaponKnife();
	UFUNCTION() void OnClickLaunchTraining();
	UFUNCTION() void OnClickQualityMed();
	UFUNCTION() void OnClickQualityHigh();
	UFUNCTION() void OnClickQualityEpic();

protected:
	ELobbyMenuTab ActiveTab = ELobbyMenuTab::Play;
	int32 SelectedWeaponSlot = 0;
	bool bShowMultiplayerDrawer = false;
	FString CachedLocalIP;

	// Left menu buttons & backgrounds
	UPROPERTY() UButton* BtnMenuPlay = nullptr;
	UPROPERTY() UButton* BtnMenuLoadout = nullptr;
	UPROPERTY() UButton* BtnMenuTraining = nullptr;
	UPROPERTY() UButton* BtnMenuGuide = nullptr;
	UPROPERTY() UButton* BtnMenuSettings = nullptr;

	UPROPERTY() UImage* BgMenuPlay = nullptr;
	UPROPERTY() UImage* BgMenuLoadout = nullptr;
	UPROPERTY() UImage* BgMenuTraining = nullptr;
	UPROPERTY() UImage* BgMenuGuide = nullptr;
	UPROPERTY() UImage* BgMenuSettings = nullptr;

	// Top nav buttons & underlines
	UPROPERTY() UButton* BtnNavLobby = nullptr;
	UPROPERTY() UButton* BtnNavArmory = nullptr;
	UPROPERTY() UButton* BtnNavGuide = nullptr;
	UPROPERTY() UButton* BtnNavSettings = nullptr;
	UPROPERTY() UButton* BtnNavQuit = nullptr;

	UPROPERTY() UBorder* LineNavLobby = nullptr;
	UPROPERTY() UBorder* LineNavArmory = nullptr;
	UPROPERTY() UBorder* LineNavGuide = nullptr;
	UPROPERTY() UBorder* LineNavSettings = nullptr;

	// Squad panel widgets
	UPROPERTY() UTextBlock* TxtSquadHeader = nullptr;
	UPROPERTY() UTextBlock* TxtPlayer01Row = nullptr;
	UPROPERTY() UTextBlock* TxtPlayer02Row = nullptr;
	UPROPERTY() UTextBlock* TxtPlayer02Floor = nullptr;
	UPROPERTY() UButton* BtnInviteToggle = nullptr;
	UPROPERTY() UBorder* MultiplayerDrawer = nullptr;
	UPROPERTY() UTextBlock* TxtLocalIpInfo = nullptr;
	UPROPERTY() UTextBlock* TxtJoinFeedback = nullptr;
	UPROPERTY() UButton* BtnHostLan = nullptr;
	UPROPERTY() UButton* BtnCopyCode = nullptr;
	UPROPERTY() UEditableTextBox* EditJoinIp = nullptr;
	UPROPERTY() UButton* BtnJoinLan = nullptr;

	FString CachedRoomCode;

	// Match panel widgets
	UPROPERTY() UButton* BtnFindMatch = nullptr;
	UPROPERTY() UTextBlock* TxtFindMatch = nullptr;
	UPROPERTY() UTextBlock* TxtMatchStatus = nullptr;

	// Contextual center-left/right sub-panels (Loadout, Training, Guide, Settings)
	UPROPERTY() UBorder* SubPanelLoadout = nullptr;
	UPROPERTY() UButton* BtnWepAR = nullptr;
	UPROPERTY() UButton* BtnWepSniper = nullptr;
	UPROPERTY() UButton* BtnWepKnife = nullptr;
	UPROPERTY() UTextBlock* TxtWeaponStats = nullptr;

	UPROPERTY() UBorder* SubPanelTraining = nullptr;
	UPROPERTY() UButton* BtnLaunchTraining = nullptr;

	UPROPERTY() UBorder* SubPanelGuide = nullptr;

	UPROPERTY() UBorder* SubPanelSettings = nullptr;
	UPROPERTY() UButton* BtnQualMed = nullptr;
	UPROPERTY() UButton* BtnQualHigh = nullptr;
	UPROPERTY() UButton* BtnQualEpic = nullptr;
	UPROPERTY() UTextBlock* TxtSettingsStatus = nullptr;

	// Cached UI textures
	UPROPERTY(Transient) UTexture2D* TexMenuActive = nullptr;
	UPROPERTY(Transient) UTexture2D* TexMenuNormal = nullptr;

	// Deploy walkout HUD fade & fullscreen static-noise transition overlay
	UPROPERTY(Transient) UCanvasPanel* RootCanvas = nullptr;
	UPROPERTY(Transient) UImage* ImgNoiseOverlay = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* NoiseMID = nullptr;
	bool bDeployTransitionActive = false;
	bool bNoiseSfxPlayed = false;
	float DeployTransitionElapsed = 0.f;
};

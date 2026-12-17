#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArmoryTypes.h"
#include "TacticalArmoryWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UUniformGridPanel;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnArmoryClosed);

/**
 * TACTICAL ARMORY translucent in-game shop overlay (opened with P, closed with P / ESC / leaving Supply Zone).
 * Displays Primary Weapons, Secondary Weapons, and 6 Consumables with live stat comparison,
 * 70% trade-in pricing, explicit failure reasons, and server-authoritative RPC transactions.
 */
UCLASS()
class MIDDLE_TEST_API UTacticalArmoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Armory")
	FOnArmoryClosed OnArmoryClosed;

	void OpenArmory();
	void CloseArmory();
	bool IsArmoryOpen() const { return bIsOpen; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void RefreshCategoryGrid();
	void RefreshDetailsPanel();
	void RefreshHeaderAndFooter();
	void SelectItemById(FName ItemId);
	void EvaluatePurchaseState(const FArmoryCatalogItem& Item, bool& bOutCanBuy, int32& OutNetCost, int32& OutTradeIn, FString& OutReason) const;

	UFUNCTION() void OnClickTabPrimary();
	UFUNCTION() void OnClickTabSecondary();
	UFUNCTION() void OnClickTabConsumables();
	UFUNCTION() void OnClickClose();
	UFUNCTION() void OnClickPurchase();
	UFUNCTION() void OnClickSellEquipped();
	UFUNCTION() void HandleArmoryServerResult(bool bSuccess, const FString& Message);

	// Card click handlers (up to 8 visible items per category tab)
	UFUNCTION() void OnClickCard0();
	UFUNCTION() void OnClickCard1();
	UFUNCTION() void OnClickCard2();
	UFUNCTION() void OnClickCard3();
	UFUNCTION() void OnClickCard4();
	UFUNCTION() void OnClickCard5();
	UFUNCTION() void OnClickCard6();
	UFUNCTION() void OnClickCard7();

	bool bIsOpen = false;
	bool bPlayerStateBound = false;
	float OpenAnimAlpha = 0.f;
	float FeedbackExpireTime = 0.f;
	bool bLastFeedbackSuccess = true;
	EArmoryCategory ActiveCategory = EArmoryCategory::PrimaryWeapon;
	FName SelectedItemId = TEXT("W_AR_STD");
	TArray<FName> DisplayedItemIds;

	struct FCardWidgets
	{
		UButton* Btn = nullptr;
		UImage* FrameImg = nullptr;
		USizeBox* IconSB = nullptr;
		UImage* IconImg = nullptr;
		UTextBlock* NameTxt = nullptr;
		UTextBlock* PriceTxt = nullptr;
		UTextBlock* BadgeTxt = nullptr;
	};
	FCardWidgets Cards[8];

	UPROPERTY(Transient) UBorder* RootDim = nullptr;
	UPROPERTY(Transient) UBorder* MainFrame = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtCredits = nullptr;
	UPROPERTY(Transient) UButton* BtnClose = nullptr;
	UPROPERTY(Transient) UButton* BtnTabPrimary = nullptr;
	UPROPERTY(Transient) UButton* BtnTabSecondary = nullptr;
	UPROPERTY(Transient) UButton* BtnTabConsumables = nullptr;

	// Right Detail Inspector
	UPROPERTY(Transient) USizeBox* DetIconSB = nullptr;
	UPROPERTY(Transient) UImage* ImgDetailIcon = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtDetailName = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtDetailDesc = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtDetailStats = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtDetailPricing = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtDetailStatus = nullptr;
	UPROPERTY(Transient) UButton* BtnPurchase = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtPurchaseBtn = nullptr;
	UPROPERTY(Transient) UButton* BtnSell = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtSellBtn = nullptr;

	// Footer
	UPROPERTY(Transient) UTextBlock* TxtFooterLoadout = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtSupplyStatus = nullptr;
	UPROPERTY(Transient) UTextBlock* TxtFeedbackBanner = nullptr;

	// Cached textures
	UPROPERTY(Transient) UTexture2D* TexBgFrame = nullptr;
	UPROPERTY(Transient) UTexture2D* TexCardNormal = nullptr;
	UPROPERTY(Transient) UTexture2D* TexCardSelected = nullptr;
	UPROPERTY(Transient) UTexture2D* TexCardDisabled = nullptr;
	UPROPERTY(Transient) UTexture2D* TexCreditIcon = nullptr;
};

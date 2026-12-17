#include "TacticalArmoryWidget.h"

#include "ArmoryCatalog.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"

namespace ArmoryUIStyle
{
	static const FLinearColor CyanAccent(0.525f, 0.851f, 1.000f, 1.0f);
	static const FLinearColor GoldCredit(0.960f, 0.776f, 0.290f, 1.0f);
	static const FLinearColor TextLight(0.875f, 0.914f, 0.941f, 1.0f);
	static const FLinearColor TextMuted(0.560f, 0.655f, 0.725f, 1.0f);
	static const FLinearColor AlertRed(0.920f, 0.315f, 0.315f, 1.0f);
	static const FLinearColor GoodGreen(0.380f, 0.920f, 0.580f, 1.0f);
	static const FLinearColor PanelDark(0.055f, 0.086f, 0.118f, 0.92f);
	static const FLinearColor TabIdle(0.110f, 0.165f, 0.215f, 0.90f);
	static const FLinearColor TabActive(0.180f, 0.440f, 0.620f, 0.96f);

	static UTexture2D* LoadTex(const FString& Path)
	{
		return Path.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Path);
	}
}

TSharedRef<SWidget> UTacticalArmoryWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		TexBgFrame      = ArmoryUIStyle::LoadTex(TEXT("/Game/UI/Armory/T_Armory_BgFrame.T_Armory_BgFrame"));
		TexCardNormal   = ArmoryUIStyle::LoadTex(TEXT("/Game/UI/Armory/T_Armory_CardNormal.T_Armory_CardNormal"));
		TexCardSelected = ArmoryUIStyle::LoadTex(TEXT("/Game/UI/Armory/T_Armory_CardSelected.T_Armory_CardSelected"));
		TexCardDisabled = ArmoryUIStyle::LoadTex(TEXT("/Game/UI/Armory/T_Armory_CardDisabled.T_Armory_CardDisabled"));
		TexCreditIcon   = ArmoryUIStyle::LoadTex(TEXT("/Game/UI/Armory/T_Armory_Icon_Credit.T_Armory_Icon_Credit"));

		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ArmoryRootCanvas"));
		WidgetTree->RootWidget = Root;

		auto MakeText = [&](const TCHAR* Name, const FString& Str, int32 Size, const FLinearColor& Col) -> UTextBlock*
		{
			UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
			T->SetText(FText::FromString(Str));
			T->SetColorAndOpacity(FSlateColor(Col));
			FSlateFontInfo F = T->GetFont();
			F.Size = Size;
			T->SetFont(F);
			return T;
		};

		// Fullscreen subtle dim backdrop
		RootDim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ArmoryDim"));
		RootDim->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.62f));
		if (UCanvasPanelSlot* DS = Root->AddChildToCanvas(RootDim))
		{
			DS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			DS->SetOffsets(FMargin(0.f));
		}

		// Main centered Armory Window (1180 x 720) — sleek dark translucent military SF frame (no harsh stripes!)
		UBorder* OuterRim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ArmoryOuterRim"));
		OuterRim->SetBrushColor(FLinearColor(0.32f, 0.74f, 0.94f, 0.85f));
		OuterRim->SetPadding(FMargin(2.f));
		if (UCanvasPanelSlot* MS = Root->AddChildToCanvas(OuterRim))
		{
			MS->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			MS->SetAlignment(FVector2D(0.5f, 0.5f));
			MS->SetPosition(FVector2D(0.f, -6.f));
			MS->SetSize(FVector2D(1180.f, 720.f));
		}

		MainFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ArmoryMainFrame"));
		MainFrame->SetBrushColor(FLinearColor(0.042f, 0.068f, 0.098f, 0.95f));
		MainFrame->SetPadding(FMargin(28.f, 22.f));
		OuterRim->AddChild(MainFrame);

		UVerticalBox* MainV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ArmoryMainV"));
		MainFrame->AddChild(MainV);

		// 1. TOP HEADER BAR
		UHorizontalBox* HeaderH = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ArmoryHeaderH"));
		MainV->AddChildToVerticalBox(HeaderH);

		UVerticalBox* TitleV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TitleV"));
		TitleV->AddChildToVerticalBox(MakeText(TEXT("TxtSysSub"), TEXT("SECTOR-09 // 전술 보급 시스템"), 11, ArmoryUIStyle::TextMuted));
		TitleV->AddChildToVerticalBox(MakeText(TEXT("TxtArmoryTitle"), TEXT("전술 무기고"), 24, ArmoryUIStyle::CyanAccent));
		if (UHorizontalBoxSlot* TS = HeaderH->AddChildToHorizontalBox(TitleV))
		{
			TS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		// Gold Credit Badge
		UHorizontalBox* CrH = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CrH"));
		if (UHorizontalBoxSlot* CS = HeaderH->AddChildToHorizontalBox(CrH))
		{
			CS->SetVerticalAlignment(VAlign_Center);
			CS->SetPadding(FMargin(0.f, 0.f, 22.f, 0.f));
		}
		UImage* CrIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgCrHeader"));
		if (TexCreditIcon != nullptr) CrIcon->SetBrushFromTexture(TexCreditIcon, false);
		CrIcon->SetDesiredSizeOverride(FVector2D(28.f, 28.f));
		if (UHorizontalBoxSlot* IS = CrH->AddChildToHorizontalBox(CrIcon))
		{
			IS->SetVerticalAlignment(VAlign_Center);
			IS->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}
		TxtCredits = MakeText(TEXT("TxtArmoryCredits"), TEXT("CR 1,000"), 22, ArmoryUIStyle::GoldCredit);
		if (UHorizontalBoxSlot* TS = CrH->AddChildToHorizontalBox(TxtCredits)) { TS->SetVerticalAlignment(VAlign_Center); }

		BtnClose = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnArmoryClose"));
		BtnClose->SetBackgroundColor(FLinearColor(0.32f, 0.12f, 0.14f, 0.92f));
		BtnClose->AddChild(MakeText(TEXT("TxtCloseBtn"), TEXT("  닫기 [P / ESC]  "), 13, ArmoryUIStyle::TextLight));
		if (UHorizontalBoxSlot* BS = HeaderH->AddChildToHorizontalBox(BtnClose)) { BS->SetVerticalAlignment(VAlign_Center); }

		// 2. CATEGORY TABS
		UHorizontalBox* TabH = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ArmoryTabH"));
		if (UVerticalBoxSlot* VS = MainV->AddChildToVerticalBox(TabH)) { VS->SetPadding(FMargin(0.f, 14.f, 0.f, 14.f)); }

		auto AddTab = [&](const TCHAR* Name, const FString& Label, UButton*& OutBtn)
		{
			OutBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
			OutBtn->SetBackgroundColor(ArmoryUIStyle::TabIdle);
			OutBtn->AddChild(MakeText(FName(*FString::Printf(TEXT("T_%s"), Name)).ToString().GetCharArray().GetData(), Label, 14, ArmoryUIStyle::TextLight));
			if (UHorizontalBoxSlot* HS = TabH->AddChildToHorizontalBox(OutBtn))
			{
				HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				HS->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
			}
		};
		AddTab(TEXT("BtnTabPrimary"),     TEXT("주무기 [1]"),   BtnTabPrimary);
		AddTab(TEXT("BtnTabSecondary"),   TEXT("보조무기 [2]"), BtnTabSecondary);
		AddTab(TEXT("BtnTabConsumables"), TEXT("소모품 [4-7]"), BtnTabConsumables);

		// 3. BODY: LEFT SCROLLABLE PRODUCT GRID (up to 8 cards) + RIGHT DETAIL INSPECTOR
		UHorizontalBox* BodyH = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ArmoryBodyH"));
		if (UVerticalBoxSlot* VS = MainV->AddChildToVerticalBox(BodyH))
		{
			VS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UScrollBox* GridScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ArmoryGridScroll"));
		if (UHorizontalBoxSlot* GS = BodyH->AddChildToHorizontalBox(GridScroll))
		{
			GS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			GS->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
		}

		UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("ArmoryItemGrid"));
		Grid->SetSlotPadding(FMargin(6.f));
		GridScroll->AddChild(Grid);

		for (int32 i = 0; i < 8; ++i)
		{
			const FString Pfx = FString::Printf(TEXT("ArmoryCard_%d"), i);
			UButton* CardBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), FName(*Pfx));
			CardBtn->SetBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
			Cards[i].Btn = CardBtn;

			USizeBox* CardBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*(Pfx + TEXT("_SB"))));
			CardBox->SetWidthOverride(325.f);
			CardBox->SetHeightOverride(154.f);
			CardBtn->AddChild(CardBox);

			UOverlay* Ov = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), FName(*(Pfx + TEXT("_Ov"))));
			CardBox->AddChild(Ov);

			Cards[i].FrameImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*(Pfx + TEXT("_Bg"))));
			if (TexCardNormal != nullptr) Cards[i].FrameImg->SetBrushFromTexture(TexCardNormal, false);
			if (UOverlaySlot* OS = Ov->AddChildToOverlay(Cards[i].FrameImg))
			{
				OS->SetHorizontalAlignment(HAlign_Fill);
				OS->SetVerticalAlignment(VAlign_Fill);
			}

			UVerticalBox* CV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(*(Pfx + TEXT("_V"))));
			if (UOverlaySlot* OS = Ov->AddChildToOverlay(CV))
			{
				OS->SetHorizontalAlignment(HAlign_Fill);
				OS->SetVerticalAlignment(VAlign_Fill);
				OS->SetPadding(FMargin(16.f, 12.f));
			}

			// Top row: Item Name ONLY (zero overlap!)
			Cards[i].NameTxt = MakeText(*(Pfx + TEXT("_N")), TEXT("ITEM"), 15, ArmoryUIStyle::TextLight);
			CV->AddChildToVerticalBox(Cards[i].NameTxt);

			// Middle: Crisp large weapon / consumable icon (width adapts per category so 1:1 consumables never stretch!)
			USizeBox* IconSB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*(Pfx + TEXT("_ISB"))));
			IconSB->SetWidthOverride(164.f);
			IconSB->SetHeightOverride(64.f);
			Cards[i].IconSB = IconSB;
			Cards[i].IconImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*(Pfx + TEXT("_I"))));
			IconSB->AddChild(Cards[i].IconImg);
			if (UVerticalBoxSlot* IS = CV->AddChildToVerticalBox(IconSB))
			{
				IS->SetHorizontalAlignment(HAlign_Center);
				IS->SetVerticalAlignment(VAlign_Center);
				IS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}

			// Bottom row: Price (left) + EQUIPPED / Owned Stack Badge (right)
			UHorizontalBox* BotRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*(Pfx + TEXT("_BR"))));
			CV->AddChildToVerticalBox(BotRow);

			Cards[i].PriceTxt = MakeText(*(Pfx + TEXT("_P")), TEXT("FREE"), 14, ArmoryUIStyle::GoldCredit);
			if (UHorizontalBoxSlot* PS = BotRow->AddChildToHorizontalBox(Cards[i].PriceTxt)) { PS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }

			Cards[i].BadgeTxt = MakeText(*(Pfx + TEXT("_B")), TEXT(""), 12, ArmoryUIStyle::CyanAccent);
			BotRow->AddChildToHorizontalBox(Cards[i].BadgeTxt);

			if (UUniformGridSlot* US = Grid->AddChildToUniformGrid(CardBtn, i / 2, i % 2))
			{
				US->SetHorizontalAlignment(HAlign_Fill);
				US->SetVerticalAlignment(VAlign_Fill);
			}
		}

		// Right Detail Inspector Panel (410px wide, dark military card with showcase box)
		USizeBox* DetailSB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DetailSB"));
		DetailSB->SetWidthOverride(410.f);
		if (UHorizontalBoxSlot* DS = BodyH->AddChildToHorizontalBox(DetailSB))
		{
			DS->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		}

		UBorder* DetailPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ArmoryDetailPanel"));
		DetailPanel->SetBrushColor(FLinearColor(0.068f, 0.105f, 0.148f, 0.94f));
		DetailPanel->SetPadding(FMargin(20.f, 18.f));
		DetailSB->AddChild(DetailPanel);

		UVerticalBox* DetV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DetV"));
		DetailPanel->AddChild(DetV);

		// Dedicated dark weapon/consumable showcase frame
		UBorder* PreviewBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DetailPreviewBox"));
		PreviewBox->SetBrushColor(FLinearColor(0.032f, 0.052f, 0.078f, 0.92f));
		PreviewBox->SetPadding(FMargin(16.f, 14.f));
		PreviewBox->SetHorizontalAlignment(HAlign_Center);
		PreviewBox->SetVerticalAlignment(VAlign_Center);
		if (UVerticalBoxSlot* PBS = DetV->AddChildToVerticalBox(PreviewBox))
		{
			PBS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		}

		DetIconSB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DetIconSB"));
		DetIconSB->SetWidthOverride(250.f);
		DetIconSB->SetHeightOverride(102.f);
		ImgDetailIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgDetailIcon"));
		DetIconSB->AddChild(ImgDetailIcon);
		PreviewBox->AddChild(DetIconSB);

		TxtDetailName = MakeText(TEXT("TxtDetailName"), TEXT("M4 STANDARD AR"), 19, ArmoryUIStyle::CyanAccent);
		DetV->AddChildToVerticalBox(TxtDetailName);

		TxtDetailDesc = MakeText(TEXT("TxtDetailDesc"), TEXT(""), 12, ArmoryUIStyle::TextMuted);
		TxtDetailDesc->SetAutoWrapText(true);
		if (UVerticalBoxSlot* DS = DetV->AddChildToVerticalBox(TxtDetailDesc)) { DS->SetPadding(FMargin(0.f, 4.f, 0.f, 10.f)); }

		TxtDetailStats = MakeText(TEXT("TxtDetailStats"), TEXT(""), 12, ArmoryUIStyle::TextLight);
		TxtDetailStats->SetAutoWrapText(true);
		if (UVerticalBoxSlot* SS = DetV->AddChildToVerticalBox(TxtDetailStats))
		{
			SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		TxtDetailPricing = MakeText(TEXT("TxtDetailPricing"), TEXT(""), 13, ArmoryUIStyle::GoldCredit);
		if (UVerticalBoxSlot* PS = DetV->AddChildToVerticalBox(TxtDetailPricing)) { PS->SetPadding(FMargin(0.f, 8.f, 0.f, 4.f)); }

		TxtDetailStatus = MakeText(TEXT("TxtDetailStatus"), TEXT(""), 12, ArmoryUIStyle::AlertRed);
		if (UVerticalBoxSlot* STS = DetV->AddChildToVerticalBox(TxtDetailStatus)) { STS->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f)); }

		BtnPurchase = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnArmoryPurchase"));
		BtnPurchase->SetBackgroundColor(FLinearColor(0.16f, 0.56f, 0.78f, 0.96f));
		TxtPurchaseBtn = MakeText(TEXT("TxtPurchaseBtn"), TEXT("PURCHASE"), 15, ArmoryUIStyle::TextLight);
		TxtPurchaseBtn->SetJustification(ETextJustify::Center);
		BtnPurchase->AddChild(TxtPurchaseBtn);
		if (UVerticalBoxSlot* BS = DetV->AddChildToVerticalBox(BtnPurchase)) { BS->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f)); }

		BtnSell = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnArmorySell"));
		BtnSell->SetBackgroundColor(FLinearColor(0.28f, 0.22f, 0.12f, 0.90f));
		TxtSellBtn = MakeText(TEXT("TxtSellBtn"), TEXT("SELL EQUIPPED (+0 CR)"), 12, ArmoryUIStyle::GoldCredit);
		TxtSellBtn->SetJustification(ETextJustify::Center);
		BtnSell->AddChild(TxtSellBtn);
		DetV->AddChildToVerticalBox(BtnSell);

		// 4. BOTTOM FOOTER BAR
		UHorizontalBox* FootH = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ArmoryFootH"));
		if (UVerticalBoxSlot* FS = MainV->AddChildToVerticalBox(FootH)) { FS->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f)); }

		TxtFooterLoadout = MakeText(TEXT("TxtFooterLoadout"), TEXT("장착 중: [1] M4 기본 돌격소총  |  [2] M9 전술 권총  |  [3] 컴뱃 나이프"), 12, ArmoryUIStyle::TextLight);
		if (UHorizontalBoxSlot* LS = FootH->AddChildToHorizontalBox(TxtFooterLoadout)) { LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }

		TxtFeedbackBanner = MakeText(TEXT("TxtFeedbackBanner"), TEXT(""), 13, ArmoryUIStyle::GoodGreen);
		if (UHorizontalBoxSlot* FBS = FootH->AddChildToHorizontalBox(TxtFeedbackBanner)) { FBS->SetPadding(FMargin(12.f, 0.f, 16.f, 0.f)); }

		TxtSupplyStatus = MakeText(TEXT("TxtSupplyStatus"), TEXT("보급 구역 연결됨"), 12, ArmoryUIStyle::CyanAccent);
		FootH->AddChildToHorizontalBox(TxtSupplyStatus);
	}

	return Super::RebuildWidget();
}

void UTacticalArmoryWidget::NativeConstruct()
{
	Super::NativeConstruct();

	auto BindClick = [&](UButton* B, FName Fn)
	{
		if (B == nullptr) return;
		B->OnClicked.Clear();
		FScriptDelegate D;
		D.BindUFunction(this, Fn);
		B->OnClicked.Add(D);
	};

	BindClick(BtnClose,          TEXT("OnClickClose"));
	BindClick(BtnTabPrimary,     TEXT("OnClickTabPrimary"));
	BindClick(BtnTabSecondary,   TEXT("OnClickTabSecondary"));
	BindClick(BtnTabConsumables, TEXT("OnClickTabConsumables"));
	BindClick(BtnPurchase,       TEXT("OnClickPurchase"));
	BindClick(BtnSell,           TEXT("OnClickSellEquipped"));

	BindClick(Cards[0].Btn, TEXT("OnClickCard0"));
	BindClick(Cards[1].Btn, TEXT("OnClickCard1"));
	BindClick(Cards[2].Btn, TEXT("OnClickCard2"));
	BindClick(Cards[3].Btn, TEXT("OnClickCard3"));
	BindClick(Cards[4].Btn, TEXT("OnClickCard4"));
	BindClick(Cards[5].Btn, TEXT("OnClickCard5"));
	BindClick(Cards[6].Btn, TEXT("OnClickCard6"));
	BindClick(Cards[7].Btn, TEXT("OnClickCard7"));

	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Collapsed);
	RefreshCategoryGrid();
}

FReply UTacticalArmoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (bIsOpen && (Key == EKeys::P || Key == EKeys::Escape))
	{
		CloseArmory();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UTacticalArmoryWidget::OpenArmory()
{
	if (bIsOpen) return;
	bIsOpen = true;
	OpenAnimAlpha = 0.f;
	SetVisibility(ESlateVisibility::Visible);

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (!bPlayerStateBound)
		{
			if (ATPSAOSPlayerState* PS = PC->GetPlayerState<ATPSAOSPlayerState>())
			{
				PS->OnArmoryResult.AddDynamic(this, &UTacticalArmoryWidget::HandleArmoryServerResult);
				bPlayerStateBound = true;
			}
		}
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}

	TPSAOSFeel::PlaySound2D(GetWorld(), TEXT("/Game/Audio/Armory/S_Armory_Open.S_Armory_Open"), 0.70f, 0.98f, 1.02f);
	RefreshCategoryGrid();
	RefreshDetailsPanel();
	RefreshHeaderAndFooter();
}

void UTacticalArmoryWidget::CloseArmory()
{
	if (!bIsOpen) return;
	bIsOpen = false;
	SetVisibility(ESlateVisibility::Collapsed);

	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly GameModeInput;
		PC->SetInputMode(GameModeInput);
	}
	OnArmoryClosed.Broadcast();
}

void UTacticalArmoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bIsOpen) return;

	OpenAnimAlpha = FMath::Clamp(OpenAnimAlpha + InDeltaTime * 7.5f, 0.f, 1.f);
	if (MainFrame != nullptr)
	{
		MainFrame->SetRenderOpacity(OpenAnimAlpha);
		const float Sc = FMath::Lerp(0.96f, 1.0f, OpenAnimAlpha);
		MainFrame->SetRenderScale(FVector2D(Sc, Sc));
	}

	// Auto-close on death, match end, or leaving Supply Zone (if opened inside Supply Zone? Always enforce dead/match-end!)
	if (const UWorld* World = GetWorld())
	{
		const ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>();
		const APlayerController* PC = GetOwningPlayer();
		const ATPS_Player* Pawn = PC ? Cast<ATPS_Player>(PC->GetPawn()) : nullptr;
		if (GS == nullptr || GS->MatchPhase != EMatchPhase::InProgress || GS->bEndCinematicActive || Pawn == nullptr || !Pawn->IsAlive_Implementation())
		{
			CloseArmory();
			return;
		}
	}

	RefreshHeaderAndFooter();
	RefreshDetailsPanel();
}

void UTacticalArmoryWidget::EvaluatePurchaseState(const FArmoryCatalogItem& Item, bool& bOutCanBuy, int32& OutNetCost, int32& OutTradeIn, FString& OutReason) const
{
	bOutCanBuy = false;
	OutNetCost = Item.Price;
	OutTradeIn = 0;
	OutReason = TEXT("PURCHASE UNAVAILABLE");

	const UWorld* World = GetWorld();
	const APlayerController* PC = GetOwningPlayer();
	const ATPS_Player* Pawn = PC ? Cast<ATPS_Player>(PC->GetPawn()) : nullptr;
	const ATPSAOSPlayerState* PS = PC ? PC->GetPlayerState<ATPSAOSPlayerState>() : nullptr;
	const ATPSAOSGameState* GS = World ? World->GetGameState<ATPSAOSGameState>() : nullptr;
	if (Pawn == nullptr || PS == nullptr || GS == nullptr || GS->MatchPhase != EMatchPhase::InProgress)
	{
		return;
	}

	const bool bInZone = GS->IsPlayerInFriendlySupplyZone(Pawn);

	if (Item.Category == EArmoryCategory::PrimaryWeapon || Item.Category == EArmoryCategory::SecondaryWeapon)
	{
		const FName CurId = (Item.CompatibleSlot == 1) ? PS->EquippedSecondaryItemId : PS->EquippedPrimaryItemId;
		const FName DefaultId = FArmoryCatalog::GetDefaultWeaponIdForSlot(Item.CompatibleSlot == 1 ? 1 : 0);
		const bool bOwned = PS->OwnsWeapon(Item.ItemId);

		if (CurId == Item.ItemId)
		{
			if (Item.ItemId == DefaultId)
			{
				OutReason = TEXT("ALREADY EQUIPPED");
				return;
			}
			OutNetCost = 0;
			if (!bInZone)
			{
				OutReason = TEXT("OUTSIDE SUPPLY ZONE");
				return;
			}
			bOutCanBuy = true;
			OutReason = TEXT("UNEQUIP");
			return;
		}

		if (bOwned)
		{
			OutNetCost = 0;
			if (!bInZone)
			{
				OutReason = TEXT("OUTSIDE SUPPLY ZONE");
				return;
			}
			bOutCanBuy = true;
			OutReason = TEXT("EQUIP");
			return;
		}

		OutNetCost = Item.Price;
		if (!bInZone)
		{
			OutReason = TEXT("OUTSIDE SUPPLY ZONE");
			return;
		}
		if (OutNetCost > 0 && PS->Credits < OutNetCost)
		{
			OutReason = TEXT("INSUFFICIENT CREDIT");
			return;
		}
		bOutCanBuy = true;
		OutReason = TEXT("");
		return;
	}

	// Consumable
	const int32 CurCount = PS->GetConsumableCount(Item.ConsumableType);
	if (CurCount >= Item.MaxStack)
	{
		OutReason = TEXT("MAXIMUM QUANTITY");
		return;
	}
	bool bHasSlot = (CurCount > 0);
	if (!bHasSlot)
	{
		for (const FConsumableSlotData& S : PS->ConsumableSlots)
		{
			if (S.IsEmpty()) { bHasSlot = true; break; }
		}
	}
	if (!bHasSlot)
	{
		OutReason = TEXT("INVENTORY FULL");
		return;
	}
	if (!bInZone)
	{
		OutReason = TEXT("OUTSIDE SUPPLY ZONE");
		return;
	}
	if (PS->Credits < Item.Price)
	{
		OutReason = TEXT("INSUFFICIENT CREDIT");
		return;
	}
	bOutCanBuy = true;
	OutReason = TEXT("");
}

void UTacticalArmoryWidget::RefreshCategoryGrid()
{
	if (BtnTabPrimary != nullptr)     BtnTabPrimary->SetBackgroundColor(ActiveCategory == EArmoryCategory::PrimaryWeapon ? ArmoryUIStyle::TabActive : ArmoryUIStyle::TabIdle);
	if (BtnTabSecondary != nullptr)   BtnTabSecondary->SetBackgroundColor(ActiveCategory == EArmoryCategory::SecondaryWeapon ? ArmoryUIStyle::TabActive : ArmoryUIStyle::TabIdle);
	if (BtnTabConsumables != nullptr) BtnTabConsumables->SetBackgroundColor(ActiveCategory == EArmoryCategory::Consumable ? ArmoryUIStyle::TabActive : ArmoryUIStyle::TabIdle);

	DisplayedItemIds.Reset();
	for (const FArmoryCatalogItem& It : FArmoryCatalog::GetAllItems())
	{
		if (It.Category == ActiveCategory)
		{
			DisplayedItemIds.Add(It.ItemId);
		}
	}

	if (DisplayedItemIds.Num() > 0 && !DisplayedItemIds.Contains(SelectedItemId))
	{
		SelectedItemId = DisplayedItemIds[0];
	}

	const ATPSAOSPlayerState* PS = GetOwningPlayer() ? GetOwningPlayer()->GetPlayerState<ATPSAOSPlayerState>() : nullptr;

	for (int32 i = 0; i < 8; ++i)
	{
		if (Cards[i].Btn == nullptr) continue;
		if (!DisplayedItemIds.IsValidIndex(i))
		{
			Cards[i].Btn->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		Cards[i].Btn->SetVisibility(ESlateVisibility::Visible);

		const FArmoryCatalogItem* Item = FArmoryCatalog::FindItemById(DisplayedItemIds[i]);
		if (Item == nullptr) continue;

		const bool bSelected = (Item->ItemId == SelectedItemId);
		bool bCanBuy = false; int32 NetCost = 0; int32 TradeIn = 0; FString Reason;
		EvaluatePurchaseState(*Item, bCanBuy, NetCost, TradeIn, Reason);

		if (Cards[i].FrameImg != nullptr)
		{
			UTexture2D* Frame = bSelected ? TexCardSelected : ((bCanBuy || Reason == TEXT("ALREADY EQUIPPED")) ? TexCardNormal : TexCardDisabled);
			if (Frame != nullptr) Cards[i].FrameImg->SetBrushFromTexture(Frame, false);
		}
		if (Cards[i].IconSB != nullptr)
		{
			const bool bSquareIcon = (Item->Category == EArmoryCategory::Consumable);
			Cards[i].IconSB->SetWidthOverride(bSquareIcon ? 64.f : 164.f);
			Cards[i].IconSB->SetHeightOverride(64.f);
		}
		if (Cards[i].IconImg != nullptr)
		{
			if (UTexture2D* IconTex = ArmoryUIStyle::LoadTex(Item->IconPath))
			{
				Cards[i].IconImg->SetBrushFromTexture(IconTex, false);
			}
		}
		if (Cards[i].NameTxt != nullptr) Cards[i].NameTxt->SetText(FText::FromString(Item->DisplayName));
		if (Cards[i].PriceTxt != nullptr)
		{
			Cards[i].PriceTxt->SetText(FText::FromString(Item->Price <= 0 ? TEXT("무료") : FString::Printf(TEXT("%d CR"), Item->Price)));
		}
		if (Cards[i].BadgeTxt != nullptr)
		{
			if (PS != nullptr && Item->Category == EArmoryCategory::Consumable)
			{
				const int32 Cnt = PS->GetConsumableCount(Item->ConsumableType);
				Cards[i].BadgeTxt->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Cnt, Item->MaxStack)));
				Cards[i].BadgeTxt->SetColorAndOpacity(FSlateColor(ArmoryUIStyle::CyanAccent));
			}
			else if (PS != nullptr && (Item->ItemId == PS->EquippedPrimaryItemId || Item->ItemId == PS->EquippedSecondaryItemId))
			{
				Cards[i].BadgeTxt->SetText(FText::FromString(TEXT("장착 중")));
				Cards[i].BadgeTxt->SetColorAndOpacity(FSlateColor(ArmoryUIStyle::CyanAccent));
			}
			else if (PS != nullptr && PS->OwnsWeapon(Item->ItemId))
			{
				Cards[i].BadgeTxt->SetText(FText::FromString(TEXT("보유 중")));
				Cards[i].BadgeTxt->SetColorAndOpacity(FSlateColor(ArmoryUIStyle::GoodGreen));
			}
			else
			{
				Cards[i].BadgeTxt->SetText(FText::GetEmpty());
			}
		}
	}
}

void UTacticalArmoryWidget::RefreshDetailsPanel()
{
	const FArmoryCatalogItem* Item = FArmoryCatalog::FindItemById(SelectedItemId);
	if (Item == nullptr) return;

	if (DetIconSB != nullptr)
	{
		const bool bSquareIcon = (Item->Category == EArmoryCategory::Consumable);
		DetIconSB->SetWidthOverride(bSquareIcon ? 102.f : 250.f);
		DetIconSB->SetHeightOverride(102.f);
	}
	if (ImgDetailIcon != nullptr)
	{
		if (UTexture2D* Tex = ArmoryUIStyle::LoadTex(Item->IconPath))
		{
			ImgDetailIcon->SetBrushFromTexture(Tex, false);
		}
	}
	if (TxtDetailName != nullptr) TxtDetailName->SetText(FText::FromString(Item->DisplayName));
	if (TxtDetailDesc != nullptr) TxtDetailDesc->SetText(FText::FromString(Item->Description));

	const ATPSAOSPlayerState* PS = GetOwningPlayer() ? GetOwningPlayer()->GetPlayerState<ATPSAOSPlayerState>() : nullptr;

	if (TxtDetailStats != nullptr)
	{
		if (Item->Category == EArmoryCategory::Consumable)
		{
			const int32 CurCnt = PS ? PS->GetConsumableCount(Item->ConsumableType) : 0;
			TxtDetailStats->SetText(FText::FromString(FString::Printf(
				TEXT("분류: 전술 소모품\n보유 수량: %d / %d\n지속 시간: %.1f초   |   사용 시간: %.1f초"),
				CurCnt, Item->MaxStack, Item->Duration, Item->UseTime)));
		}
		else
		{
			const FWeaponData& W = Item->WeaponStats;
			FString CmpStr;
			if (PS != nullptr)
			{
				const FName CurId = (Item->CompatibleSlot == 1) ? PS->EquippedSecondaryItemId : PS->EquippedPrimaryItemId;
				if (const FArmoryCatalogItem* CurIt = FArmoryCatalog::FindItemById(CurId))
				{
					const float DmgDiff = (W.BaseDamage * W.PelletCount) - (CurIt->WeaponStats.BaseDamage * CurIt->WeaponStats.PelletCount);
					const float RpmDiff = W.RPM - CurIt->WeaponStats.RPM;
					CmpStr = FString::Printf(TEXT("\n장착 무기 비교: 피해 %+.0f  |  연사 %+.0f"), DmgDiff, RpmDiff);
				}
			}
			TxtDetailStats->SetText(FText::FromString(FString::Printf(
				TEXT("피해량: %.0f%s\n연사 속도: %.0f RPM\n유효 사거리: %.0fm\n탄창: %d발   |   재장전: %.1f초%s"),
				W.BaseDamage, (W.PelletCount > 1) ? *FString::Printf(TEXT(" x%d"), W.PelletCount) : TEXT(""),
				W.RPM, W.EffectiveRange / 100.f, W.MaxAmmo, W.ReloadTime, *CmpStr)));
		}
	}

	bool bCanBuy = false; int32 NetCost = 0; int32 TradeIn = 0; FString Reason;
	EvaluatePurchaseState(*Item, bCanBuy, NetCost, TradeIn, Reason);

	auto LocalizeReason = [](const FString& Raw) -> FString
	{
		if (Raw == TEXT("ALREADY EQUIPPED"))    return TEXT("이미 장착 중입니다");
		if (Raw == TEXT("OUTSIDE SUPPLY ZONE")) return TEXT("아군 본진 보급 구역 밖입니다");
		if (Raw == TEXT("INSUFFICIENT CREDIT")) return TEXT("크레딧이 부족합니다");
		if (Raw == TEXT("MAXIMUM QUANTITY"))    return TEXT("최대 보유 수량에 도달했습니다");
		if (Raw == TEXT("INVENTORY FULL"))      return TEXT("소모품 슬롯이 가득 찼습니다");
		if (Raw == TEXT("PURCHASE UNAVAILABLE")) return TEXT("현재 구매할 수 없습니다");
		return Raw;
	};

	if (TxtDetailPricing != nullptr)
	{
		if (Reason == TEXT("EQUIP") || Reason == TEXT("UNEQUIP"))
		{
			TxtDetailPricing->SetText(FText::FromString(TEXT("상태: 보유 중인 무기 (무료 장착 / 해제 가능)")));
		}
		else
		{
			TxtDetailPricing->SetText(FText::FromString(Item->Price <= 0 ? TEXT("가격: 무료 (기본 지급)") : FString::Printf(TEXT("가격: %d CR"), Item->Price)));
		}
	}
	if (TxtDetailStatus != nullptr)
	{
		const bool bActionTag = (Reason == TEXT("EQUIP") || Reason == TEXT("UNEQUIP"));
		TxtDetailStatus->SetText(bActionTag ? FText::GetEmpty() : FText::FromString(LocalizeReason(Reason)));
	}
	if (BtnPurchase != nullptr && TxtPurchaseBtn != nullptr)
	{
		BtnPurchase->SetIsEnabled(bCanBuy);
		if (!bCanBuy)
		{
			BtnPurchase->SetBackgroundColor(FLinearColor(0.18f, 0.20f, 0.24f, 0.72f));
			TxtPurchaseBtn->SetText(FText::FromString(TEXT("구매 불가")));
		}
		else if (Reason == TEXT("UNEQUIP"))
		{
			BtnPurchase->SetBackgroundColor(FLinearColor(0.46f, 0.28f, 0.14f, 0.96f));
			TxtPurchaseBtn->SetText(FText::FromString(TEXT("장착 해제")));
		}
		else if (Reason == TEXT("EQUIP"))
		{
			BtnPurchase->SetBackgroundColor(FLinearColor(0.14f, 0.56f, 0.42f, 0.96f));
			TxtPurchaseBtn->SetText(FText::FromString(TEXT("장착")));
		}
		else
		{
			BtnPurchase->SetBackgroundColor(FLinearColor(0.16f, 0.58f, 0.80f, 0.96f));
			TxtPurchaseBtn->SetText(FText::FromString(FString::Printf(TEXT("구매 (%d CR)"), FMath::Max(0, NetCost))));
		}
	}

	// Sell button for paid weapon in current category
	if (BtnSell != nullptr && TxtSellBtn != nullptr)
	{
		const bool bIsWeaponTab = (Item->Category == EArmoryCategory::PrimaryWeapon || Item->Category == EArmoryCategory::SecondaryWeapon);
		int32 SellRefund = 0;
		bool bCanSell = false;
		if (bIsWeaponTab && PS != nullptr)
		{
			const int32 SlotIdx = (Item->CompatibleSlot == 1) ? 1 : 0;
			const FName CurId = (SlotIdx == 1) ? PS->EquippedSecondaryItemId : PS->EquippedPrimaryItemId;
			if (const FArmoryCatalogItem* CurIt = FArmoryCatalog::FindItemById(CurId))
			{
				SellRefund = CurIt->GetSellValue();
				const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr;
				const ATPS_Player* Pawn = GetOwningPlayer() ? Cast<ATPS_Player>(GetOwningPlayer()->GetPawn()) : nullptr;
				bCanSell = (SellRefund > 0) && (GS != nullptr && GS->IsPlayerInFriendlySupplyZone(Pawn));
			}
		}
		BtnSell->SetVisibility(bIsWeaponTab ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		BtnSell->SetIsEnabled(bCanSell);
		TxtSellBtn->SetText(FText::FromString(SellRefund > 0 ? FString::Printf(TEXT("장착 무기 판매 (+%d CR)"), SellRefund) : TEXT("기본 지급 무기 (0 CR)")));
	}
}

void UTacticalArmoryWidget::RefreshHeaderAndFooter()
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = GetOwningPlayer();
	const ATPSAOSPlayerState* PS = PC ? PC->GetPlayerState<ATPSAOSPlayerState>() : nullptr;
	const ATPS_Player* Pawn = PC ? Cast<ATPS_Player>(PC->GetPawn()) : nullptr;
	const ATPSAOSGameState* GS = World ? World->GetGameState<ATPSAOSGameState>() : nullptr;

	if (TxtCredits != nullptr && PS != nullptr)
	{
		TxtCredits->SetText(FText::FromString(FString::Printf(TEXT("CR %d"), PS->Credits)));
	}
	if (TxtFooterLoadout != nullptr && PS != nullptr)
	{
		const FArmoryCatalogItem* P1 = FArmoryCatalog::FindItemById(PS->EquippedPrimaryItemId);
		const FArmoryCatalogItem* P2 = FArmoryCatalog::FindItemById(PS->EquippedSecondaryItemId);
		TxtFooterLoadout->SetText(FText::FromString(FString::Printf(
			TEXT("[1] %s   |   [2] %s"),
			P1 ? *P1->DisplayName : TEXT("없음"),
			P2 ? *P2->DisplayName : TEXT("M9 전술 권총"))));
	}
	if (TxtSupplyStatus != nullptr)
	{
		const bool bInZone = (GS != nullptr && GS->IsPlayerInFriendlySupplyZone(Pawn));
		TxtSupplyStatus->SetText(FText::FromString(bInZone ? TEXT("보급 구역 연결됨") : TEXT("보급 구역 외부 (열람 전용)")));
		TxtSupplyStatus->SetColorAndOpacity(FSlateColor(bInZone ? ArmoryUIStyle::CyanAccent : ArmoryUIStyle::AlertRed));
	}
	if (TxtFeedbackBanner != nullptr && World != nullptr)
	{
		if (World->GetTimeSeconds() > FeedbackExpireTime)
		{
			TxtFeedbackBanner->SetText(FText::GetEmpty());
		}
	}
}

void UTacticalArmoryWidget::SelectItemById(FName ItemId)
{
	SelectedItemId = ItemId;
	TPSAOSFeel::PlayUIClick(GetWorld(), true);
	RefreshCategoryGrid();
	RefreshDetailsPanel();
}

void UTacticalArmoryWidget::OnClickTabPrimary()     { ActiveCategory = EArmoryCategory::PrimaryWeapon;   TPSAOSFeel::PlayUIClick(GetWorld(), true); RefreshCategoryGrid(); RefreshDetailsPanel(); }
void UTacticalArmoryWidget::OnClickTabSecondary()   { ActiveCategory = EArmoryCategory::SecondaryWeapon; TPSAOSFeel::PlayUIClick(GetWorld(), true); RefreshCategoryGrid(); RefreshDetailsPanel(); }
void UTacticalArmoryWidget::OnClickTabConsumables() { ActiveCategory = EArmoryCategory::Consumable;      TPSAOSFeel::PlayUIClick(GetWorld(), true); RefreshCategoryGrid(); RefreshDetailsPanel(); }
void UTacticalArmoryWidget::OnClickClose()          { CloseArmory(); }

void UTacticalArmoryWidget::OnClickCard0() { if (DisplayedItemIds.IsValidIndex(0)) SelectItemById(DisplayedItemIds[0]); }
void UTacticalArmoryWidget::OnClickCard1() { if (DisplayedItemIds.IsValidIndex(1)) SelectItemById(DisplayedItemIds[1]); }
void UTacticalArmoryWidget::OnClickCard2() { if (DisplayedItemIds.IsValidIndex(2)) SelectItemById(DisplayedItemIds[2]); }
void UTacticalArmoryWidget::OnClickCard3() { if (DisplayedItemIds.IsValidIndex(3)) SelectItemById(DisplayedItemIds[3]); }
void UTacticalArmoryWidget::OnClickCard4() { if (DisplayedItemIds.IsValidIndex(4)) SelectItemById(DisplayedItemIds[4]); }
void UTacticalArmoryWidget::OnClickCard5() { if (DisplayedItemIds.IsValidIndex(5)) SelectItemById(DisplayedItemIds[5]); }
void UTacticalArmoryWidget::OnClickCard6() { if (DisplayedItemIds.IsValidIndex(6)) SelectItemById(DisplayedItemIds[6]); }
void UTacticalArmoryWidget::OnClickCard7() { if (DisplayedItemIds.IsValidIndex(7)) SelectItemById(DisplayedItemIds[7]); }

void UTacticalArmoryWidget::OnClickPurchase()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ATPSAOSPlayerState* PS = PC->GetPlayerState<ATPSAOSPlayerState>())
		{
			PS->Server_RequestArmoryPurchase(SelectedItemId);
		}
	}
}

void UTacticalArmoryWidget::OnClickSellEquipped()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ATPSAOSPlayerState* PS = PC->GetPlayerState<ATPSAOSPlayerState>())
		{
			const int32 SlotIdx = (ActiveCategory == EArmoryCategory::SecondaryWeapon) ? 1 : 0;
			PS->Server_RequestArmorySell(SlotIdx);
		}
	}
}

void UTacticalArmoryWidget::HandleArmoryServerResult(bool bSuccess, const FString& Message)
{
	bLastFeedbackSuccess = bSuccess;
	if (const UWorld* World = GetWorld())
	{
		FeedbackExpireTime = World->GetTimeSeconds() + 2.4f;
	}
	if (TxtFeedbackBanner != nullptr)
	{
		TxtFeedbackBanner->SetText(FText::FromString(Message));
		TxtFeedbackBanner->SetColorAndOpacity(FSlateColor(bSuccess ? ArmoryUIStyle::GoodGreen : ArmoryUIStyle::AlertRed));
	}
	RefreshCategoryGrid();
	RefreshDetailsPanel();
	RefreshHeaderAndFooter();
}

#include "LobbyWidget.h"

#include "TPSAOSFeel.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPS_Player.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"

TSharedRef<SWidget> ULobbyWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RootOverlay"));
		WidgetTree->RootWidget = RootOverlay;

		// Fullscreen translucent dark backdrop
		UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
		Backdrop->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.06f, 0.72f));
		if (UOverlaySlot* BgSlot = RootOverlay->AddChildToOverlay(Backdrop))
		{
			BgSlot->SetHorizontalAlignment(HAlign_Fill);
			BgSlot->SetVerticalAlignment(VAlign_Fill);
		}

		// Center card container
		USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CardSize"));
		CardSize->SetWidthOverride(520.f);
		if (UOverlaySlot* CardSlot = RootOverlay->AddChildToOverlay(CardSize))
		{
			CardSlot->SetHorizontalAlignment(HAlign_Center);
			CardSlot->SetVerticalAlignment(VAlign_Center);
		}

		UBorder* CardBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CardBg"));
		CardBg->SetBrushColor(FLinearColor(0.06f, 0.08f, 0.13f, 0.92f));
		CardBg->SetPadding(FMargin(36.f, 32.f));
		CardSize->AddChild(CardBg);

		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LobbyVBox"));
		CardBg->AddChild(VBox);

		// Title
		UTextBlock* TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
		TitleText->SetText(FText::FromString(TEXT("SECTOR-09")));
		TitleText->SetJustification(ETextJustify::Center);
		TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.97f, 1.0f, 1.0f)));
		{
			FSlateFontInfo FontInfo = TitleText->GetFont();
			FontInfo.Size = 36;
			TitleText->SetFont(FontInfo);
		}
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(TitleText))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		}

		// Subtitle
		UTextBlock* SubText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SubText"));
		SubText->SetText(FText::FromString(TEXT("TACTICAL TPS · AOS BATTLEGROUND")));
		SubText->SetJustification(ETextJustify::Center);
		SubText->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.75f, 0.95f, 1.0f)));
		{
			FSlateFontInfo FontInfo = SubText->GetFont();
			FontInfo.Size = 14;
			SubText->SetFont(FontInfo);
		}
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(SubText))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));
		}

		// Status text
		StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusText"));
		StatusText->SetText(FText::FromString(TEXT("모드를 선택하세요")));
		StatusText->SetJustification(ETextJustify::Center);
		StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.35f, 1.0f)));
		{
			FSlateFontInfo FontInfo = StatusText->GetFont();
			FontInfo.Size = 16;
			StatusText->SetFont(FontInfo);
		}
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(StatusText))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));
		}

		// Button 1: Find Match (매칭 찾기)
		USizeBox* FindSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FindMatchSize"));
		FindSize->SetHeightOverride(58.f);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(FindSize))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
		}

		FindMatchButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("FindMatchButton"));
		FindMatchButton->SetBackgroundColor(FLinearColor(0.10f, 0.48f, 0.88f, 1.0f));
		FindSize->AddChild(FindMatchButton);

		FindMatchButtonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FindMatchButtonText"));
		FindMatchButtonText->SetText(FText::FromString(TEXT("매칭 찾기")));
		FindMatchButtonText->SetJustification(ETextJustify::Center);
		FindMatchButtonText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo FontInfo = FindMatchButtonText->GetFont();
			FontInfo.Size = 20;
			FindMatchButtonText->SetFont(FontInfo);
		}
		FindMatchButton->AddChild(FindMatchButtonText);

		// Button 2: Practice Game (연습 게임)
		USizeBox* PracSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PracticeSize"));
		PracSize->SetHeightOverride(58.f);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(PracSize))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		}

		PracticeButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PracticeButton"));
		PracticeButton->SetBackgroundColor(FLinearColor(0.85f, 0.45f, 0.12f, 1.0f));
		PracSize->AddChild(PracticeButton);

		UTextBlock* PracText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PracticeButtonText"));
		PracText->SetText(FText::FromString(TEXT("연습 게임 (바로 시작)")));
		PracText->SetJustification(ETextJustify::Center);
		PracText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo FontInfo = PracText->GetFont();
			FontInfo.Size = 20;
			PracText->SetFont(FontInfo);
		}
		PracticeButton->AddChild(PracText);
	}

	return Super::RebuildWidget();
}

void ULobbyWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (FindMatchButton != nullptr)
	{
		FindMatchButton->OnClicked.RemoveDynamic(this, &ULobbyWidget::HandleFindMatchClicked);
		FindMatchButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleFindMatchClicked);
	}
	if (PracticeButton != nullptr)
	{
		PracticeButton->OnClicked.RemoveDynamic(this, &ULobbyWidget::HandlePracticeClicked);
		PracticeButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandlePracticeClicked);
	}
}

void ULobbyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const UWorld* World = GetWorld();
	const ATPSAOSGameState* GS = World ? World->GetGameState<ATPSAOSGameState>() : nullptr;
	if (GS == nullptr)
	{
		return;
	}

	if (GS->bIsMatchmaking)
	{
		const float Rem = FMath::Max(0.f, GS->MatchmakingTimeout - GS->MatchmakingElapsedTime);
		if (StatusText != nullptr)
		{
			StatusText->SetText(FText::FromString(FString::Printf(
				TEXT("매칭 찾는 중... %.1f초 후 AI 봇 자동 참가"), Rem)));
			StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(0.35f, 0.90f, 1.0f, 1.0f)));
		}
		if (FindMatchButtonText != nullptr)
		{
			FindMatchButtonText->SetText(FText::FromString(TEXT("매칭 취소")));
		}
		if (FindMatchButton != nullptr)
		{
			FindMatchButton->SetBackgroundColor(FLinearColor(0.78f, 0.18f, 0.18f, 1.0f));
		}
		if (PracticeButton != nullptr)
		{
			PracticeButton->SetIsEnabled(false);
		}
	}
	else
	{
		if (StatusText != nullptr)
		{
			StatusText->SetText(FText::FromString(TEXT("모드를 선택하세요")));
			StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.35f, 1.0f)));
		}
		if (FindMatchButtonText != nullptr)
		{
			FindMatchButtonText->SetText(FText::FromString(TEXT("매칭 찾기")));
		}
		if (FindMatchButton != nullptr)
		{
			FindMatchButton->SetBackgroundColor(FLinearColor(0.10f, 0.48f, 0.88f, 1.0f));
		}
		if (PracticeButton != nullptr)
		{
			PracticeButton->SetIsEnabled(true);
		}
	}
}

void ULobbyWidget::HandleFindMatchClicked()
{
	TPSAOSFeel::PlayUIClick(GetWorld(), true);
	const UWorld* World = GetWorld();
	const ATPSAOSGameState* GS = World ? World->GetGameState<ATPSAOSGameState>() : nullptr;
	const bool bCurrentlySearching = (GS != nullptr) && GS->bIsMatchmaking;

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ATPS_Player* Player = Cast<ATPS_Player>(PC->GetPawn()))
		{
			if (bCurrentlySearching)
			{
				Player->Server_RequestCancelMatchmaking();
			}
			else
			{
				Player->Server_RequestStartMatchmaking();
			}
			return;
		}
	}

	// Standalone fallback if pawn not possessed yet
	if (ATPSAOSGameMode* GM = World ? World->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		if (bCurrentlySearching)
		{
			GM->CancelMatchmaking();
		}
		else
		{
			GM->StartMatchmaking();
		}
	}
}

void ULobbyWidget::HandlePracticeClicked()
{
	TPSAOSFeel::PlayUIClick(GetWorld(), true);
	const UWorld* World = GetWorld();
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ATPS_Player* Player = Cast<ATPS_Player>(PC->GetPawn()))
		{
			Player->Server_RequestStartPractice();
			return;
		}
	}

	if (ATPSAOSGameMode* GM = World ? World->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->StartPracticeMatch();
	}
}

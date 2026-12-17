#include "LobbyWidget.h"

#include "TPSAOSFeel.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPS_Player.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "SocketSubsystem.h"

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
		CardSize->SetWidthOverride(560.f);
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
		PracText->SetText(FText::FromString(TEXT("바로 시작 (1v1 / 연습)")));
		PracText->SetJustification(ETextJustify::Center);
		PracText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo FontInfo = PracText->GetFont();
			FontInfo.Size = 20;
			PracText->SetFont(FontInfo);
		}
		PracticeButton->AddChild(PracText);

		// Divider / Multiplayer Section Header
		UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NetDivider"));
		Divider->SetBrushColor(FLinearColor(0.25f, 0.35f, 0.50f, 0.45f));
		USizeBox* DividerSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("NetDividerSize"));
		DividerSize->SetHeightOverride(2.f);
		DividerSize->AddChild(Divider);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(DividerSize))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 14.f, 0.f, 12.f));
		}

		// Network status / Host IP info
		NetworkInfoText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NetworkInfoText"));
		NetworkInfoText->SetText(FText::FromString(TEXT("멀티플레이 (Wi-Fi / LAN)")));
		NetworkInfoText->SetJustification(ETextJustify::Center);
		NetworkInfoText->SetColorAndOpacity(FSlateColor(FLinearColor(0.65f, 0.88f, 1.0f, 1.0f)));
		{
			FSlateFontInfo FontInfo = NetworkInfoText->GetFont();
			FontInfo.Size = 14;
			NetworkInfoText->SetFont(FontInfo);
		}
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(NetworkInfoText))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		}

		// Button 3: Host Listen Server (방 만들기 / 호스트 열기)
		USizeBox* HostSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HostMatchSize"));
		HostSize->SetHeightOverride(48.f);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(HostSize))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		}

		HostMatchButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HostMatchButton"));
		HostMatchButton->SetBackgroundColor(FLinearColor(0.12f, 0.58f, 0.40f, 1.0f));
		HostSize->AddChild(HostMatchButton);

		HostMatchButtonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HostMatchButtonText"));
		HostMatchButtonText->SetText(FText::FromString(TEXT("방 만들기 (호스트 열기)")));
		HostMatchButtonText->SetJustification(ETextJustify::Center);
		HostMatchButtonText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo FontInfo = HostMatchButtonText->GetFont();
			FontInfo.Size = 17;
			HostMatchButtonText->SetFont(FontInfo);
		}
		HostMatchButton->AddChild(HostMatchButtonText);

		// Join row: IP input + Join button
		USizeBox* JoinRowSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("JoinRowSize"));
		JoinRowSize->SetHeightOverride(46.f);
		if (UVerticalBoxSlot* S = VBox->AddChildToVerticalBox(JoinRowSize))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
		}

		UHorizontalBox* JoinRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("JoinRow"));
		JoinRowSize->AddChild(JoinRow);

		JoinIpTextBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("JoinIpTextBox"));
		JoinIpTextBox->SetText(FText::FromString(TEXT("127.0.0.1")));
		JoinIpTextBox->SetHintText(FText::FromString(TEXT("호스트 IP 입력 (예: 192.168.0.15)")));
		if (UHorizontalBoxSlot* S = JoinRow->AddChildToHorizontalBox(JoinIpTextBox))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			S->SetVerticalAlignment(VAlign_Fill);
			S->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}

		USizeBox* JoinBtnSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("JoinBtnSize"));
		JoinBtnSize->SetWidthOverride(130.f);
		if (UHorizontalBoxSlot* S = JoinRow->AddChildToHorizontalBox(JoinBtnSize))
		{
			S->SetVerticalAlignment(VAlign_Fill);
		}

		JoinMatchButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("JoinMatchButton"));
		JoinMatchButton->SetBackgroundColor(FLinearColor(0.28f, 0.36f, 0.62f, 1.0f));
		JoinBtnSize->AddChild(JoinMatchButton);

		UTextBlock* JoinBtnText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("JoinBtnText"));
		JoinBtnText->SetText(FText::FromString(TEXT("방 참가")));
		JoinBtnText->SetJustification(ETextJustify::Center);
		JoinBtnText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo FontInfo = JoinBtnText->GetFont();
			FontInfo.Size = 16;
			JoinBtnText->SetFont(FontInfo);
		}
		JoinMatchButton->AddChild(JoinBtnText);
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
	if (HostMatchButton != nullptr)
	{
		HostMatchButton->OnClicked.RemoveDynamic(this, &ULobbyWidget::HandleHostMatchClicked);
		HostMatchButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleHostMatchClicked);
	}
	if (JoinMatchButton != nullptr)
	{
		JoinMatchButton->OnClicked.RemoveDynamic(this, &ULobbyWidget::HandleJoinMatchClicked);
		JoinMatchButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleJoinMatchClicked);
	}

	CachedLocalIP = DetectLocalIPv4();
	bJoiningInProgress = false;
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

	const ENetMode NetMode = World->GetNetMode();
	const int32 PlayerCount = GS->PlayerArray.Num();
	if (NetworkInfoText != nullptr)
	{
		if (bJoiningInProgress)
		{
			NetworkInfoText->SetText(FText::FromString(TEXT("호스트에 접속 시도 중... (방화벽 허용 필요)")));
			NetworkInfoText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.35f, 1.0f)));
		}
		else if (NetMode == NM_ListenServer)
		{
			NetworkInfoText->SetText(FText::FromString(FString::Printf(
				TEXT("호스트 실행 중 · 내 IP: %s (포트 7777) · 접속 인원: %d명"),
				*CachedLocalIP, PlayerCount)));
			NetworkInfoText->SetColorAndOpacity(FSlateColor(FLinearColor(0.35f, 1.0f, 0.65f, 1.0f)));
		}
		else if (NetMode == NM_Client)
		{
			NetworkInfoText->SetText(FText::FromString(FString::Printf(
				TEXT("호스트에 접속 완료 · 현재 인원: %d명 (호스트 시작 대기)"),
				PlayerCount)));
			NetworkInfoText->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 0.85f, 1.0f, 1.0f)));
		}
		else
		{
			NetworkInfoText->SetText(FText::FromString(FString::Printf(
				TEXT("멀티플레이 (Wi-Fi/LAN) · 내 IP: %s"),
				*CachedLocalIP)));
			NetworkInfoText->SetColorAndOpacity(FSlateColor(FLinearColor(0.65f, 0.88f, 1.0f, 1.0f)));
		}
	}

	if (HostMatchButton != nullptr)
	{
		const bool bCanHost = (NetMode == NM_Standalone) && !GS->bIsMatchmaking;
		HostMatchButton->SetIsEnabled(bCanHost);
		if (HostMatchButtonText != nullptr)
		{
			HostMatchButtonText->SetText(FText::FromString(
				NetMode == NM_ListenServer ? TEXT("호스트 실행 중 (상대방 접속 대기)") : TEXT("방 만들기 (호스트 열기)")));
		}
	}
	if (JoinMatchButton != nullptr)
	{
		JoinMatchButton->SetIsEnabled(NetMode != NM_ListenServer && !GS->bIsMatchmaking);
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

void ULobbyWidget::HandleHostMatchClicked()
{
	TPSAOSFeel::PlayUIClick(GetWorld(), true);
	if (UWorld* World = GetWorld())
	{
		if (World->GetNetMode() == NM_ListenServer)
		{
			return;
		}
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/BattleGround")), true, TEXT("listen"));
	}
}

void ULobbyWidget::HandleJoinMatchClicked()
{
	TPSAOSFeel::PlayUIClick(GetWorld(), true);
	if (JoinIpTextBox == nullptr)
	{
		return;
	}

	FString TargetIP = JoinIpTextBox->GetText().ToString().TrimStartAndEnd();
	if (TargetIP.IsEmpty())
	{
		TargetIP = TEXT("127.0.0.1");
	}
	if (!TargetIP.Contains(TEXT(":")))
	{
		TargetIP += TEXT(":7777");
	}

	bJoiningInProgress = true;
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->ClientTravel(TargetIP, ETravelType::TRAVEL_Absolute);
	}
}

FString ULobbyWidget::DetectLocalIPv4()
{
	ISocketSubsystem* SocketSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (SocketSub == nullptr)
	{
		return TEXT("127.0.0.1");
	}

	TArray<TSharedPtr<FInternetAddr>> LocalAddrs;
	if (SocketSub->GetLocalAdapterAddresses(LocalAddrs))
	{
		FString FallbackIP;
		for (const TSharedPtr<FInternetAddr>& Addr : LocalAddrs)
		{
			if (!Addr.IsValid())
			{
				continue;
			}
			const FString IpStr = Addr->ToString(false);
			if (IpStr.IsEmpty() || IpStr == TEXT("127.0.0.1") || IpStr.StartsWith(TEXT("169.254.")))
			{
				continue;
			}
			// Prefer standard private LAN/Wi-Fi IPv4 ranges (192.168.x.x, 10.x.x.x, 172.16-31.x.x)
			if (IpStr.StartsWith(TEXT("192.168.")) || IpStr.StartsWith(TEXT("10.")) || IpStr.StartsWith(TEXT("172.")))
			{
				return IpStr;
			}
			if (FallbackIP.IsEmpty())
			{
				FallbackIP = IpStr;
			}
		}
		if (!FallbackIP.IsEmpty())
		{
			return FallbackIP;
		}
	}

	bool bCanBindAll = false;
	const TSharedRef<FInternetAddr> LocalAddr = SocketSub->GetLocalHostAddr(*GLog, bCanBindAll);
	return LocalAddr->ToString(false);
}

#include "LobbyMainWidget.h"

#include "LobbyGameState.h"
#include "LobbyPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SocketSubsystem.h"
#include "Sound/SoundBase.h"

namespace LobbyStyle
{
	static const FLinearColor BgDark(0.063f, 0.094f, 0.125f, 0.90f);      // #101820
	static const FLinearColor PanelSlate(0.149f, 0.216f, 0.275f, 0.90f);  // #263746
	static const FLinearColor AccentCyan(0.525f, 0.851f, 1.000f, 1.00f);  // #86D9FF
	static const FLinearColor TextLight(0.863f, 0.898f, 0.922f, 1.00f);   // #DCE5EB
	static const FLinearColor TextMuted(0.560f, 0.650f, 0.720f, 1.00f);
	static const FLinearColor AlertRed(0.851f, 0.314f, 0.314f, 1.00f);    // #D95050
	static const FLinearColor AmberGold(0.950f, 0.760f, 0.280f, 1.00f);
	static const FLinearColor Transparent(0.f, 0.f, 0.f, 0.f);

	static UTexture2D* LoadUITex(const TCHAR* Path)
	{
		return LoadObject<UTexture2D>(nullptr, Path);
	}
}

TSharedRef<SWidget> ULobbyMainWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		TexMenuActive = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Btn_MenuActive.T_Lobby_Btn_MenuActive"));
		TexMenuNormal = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Btn_MenuNormal.T_Lobby_Btn_MenuNormal"));
		UTexture2D* TexLogo      = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Logo_Sector09.T_Lobby_Logo_Sector09"));
		UTexture2D* TexCard      = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Panel_Card.T_Lobby_Panel_Card"));
		UTexture2D* TexFindBtn   = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Btn_FindMatch.T_Lobby_Btn_FindMatch"));
		UTexture2D* TexMapThumb  = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_MapThumb_BattleGround.T_Lobby_MapThumb_BattleGround"));
		UTexture2D* TexIntelMap  = LobbyStyle::LoadUITex(TEXT("/Game/UI/Graphics/T_UI_Minimap_Tactical.T_UI_Minimap_Tactical"));
		UTexture2D* TexPower     = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Icon_Power.T_Lobby_Icon_Power"));
		UTexture2D* TexCrown     = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Icon_Crown.T_Lobby_Icon_Crown"));
		UTexture2D* TexCheck     = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Icon_Check.T_Lobby_Icon_Check"));
		UTexture2D* TexSignal    = LobbyStyle::LoadUITex(TEXT("/Game/Lobby/UI/T_Lobby_Icon_Signal.T_Lobby_Icon_Signal"));

		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LobbyRootCanvas"));
		RootCanvas = Root;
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

		auto MakeIconImg = [&](const TCHAR* Name, UTexture2D* Tex, float W, float H) -> UImage*
		{
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
			if (Tex != nullptr)
			{
				Img->SetBrushFromTexture(Tex, false);
			}
			Img->SetDesiredSizeOverride(FVector2D(W, H));
			return Img;
		};

		// =========================================================================
		// 1. TOP NAVIGATION BAR (1920x70, full-width anchored top)
		// =========================================================================
		UBorder* TopBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TopNavBar"));
		TopBar->SetBrushColor(FLinearColor(0.045f, 0.070f, 0.098f, 0.86f));
		TopBar->SetPadding(FMargin(28.f, 0.f, 28.f, 0.f));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TopBar))
		{
			S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
			S->SetOffsets(FMargin(0.f, 0.f, 0.f, 68.f));
		}

		UHorizontalBox* TopHBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TopNavHBox"));
		TopBar->AddChild(TopHBox);

		// Game Logo + SECTOR-09 Title
		UImage* LogoImg = MakeIconImg(TEXT("ImgLogo"), TexLogo, 40.f, 40.f);
		if (UHorizontalBoxSlot* S = TopHBox->AddChildToHorizontalBox(LogoImg))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		}
		UTextBlock* TitleTxt = MakeText(TEXT("TxtGameTitle"), TEXT("SECTOR-09"), 22, LobbyStyle::TextLight);
		if (UHorizontalBoxSlot* S = TopHBox->AddChildToHorizontalBox(TitleTxt))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 120.f, 0.f));
		}

		// Center Navigation Tabs: LOBBY | ARMORY | GUIDE | SETTINGS
		auto AddNavTab = [&](const TCHAR* Name, const FString& Label, UButton*& OutBtn, UBorder*& OutLine)
		{
			UVerticalBox* TabV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(*FString::Printf(TEXT("NavV_%s"), Name)));
			OutBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), FName(*FString::Printf(TEXT("NavBtn_%s"), Name)));
			OutBtn->SetBackgroundColor(LobbyStyle::Transparent);
			UTextBlock* LT = MakeText(FName(*FString::Printf(TEXT("NavTxt_%s"), Name)).ToString().GetCharArray().GetData(), Label, 15, LobbyStyle::TextLight);
			OutBtn->AddChild(LT);
			if (UVerticalBoxSlot* VS = TabV->AddChildToVerticalBox(OutBtn))
			{
				VS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				VS->SetVerticalAlignment(VAlign_Center);
				VS->SetHorizontalAlignment(HAlign_Center);
			}
			USizeBox* LineSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("NavLineSz_%s"), Name)));
			LineSz->SetHeightOverride(3.f);
			LineSz->SetWidthOverride(110.f);
			OutLine = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(*FString::Printf(TEXT("NavLine_%s"), Name)));
			OutLine->SetBrushColor(LobbyStyle::AccentCyan);
			LineSz->AddChild(OutLine);
			TabV->AddChildToVerticalBox(LineSz);

			if (UHorizontalBoxSlot* HS = TopHBox->AddChildToHorizontalBox(TabV))
			{
				HS->SetVerticalAlignment(VAlign_Fill);
				HS->SetPadding(FMargin(18.f, 0.f, 18.f, 0.f));
			}
		};

		AddNavTab(TEXT("Lobby"),    TEXT("로비"),   BtnNavLobby,    LineNavLobby);
		AddNavTab(TEXT("Armory"),   TEXT("무기고"), BtnNavArmory,   LineNavArmory);
		AddNavTab(TEXT("Guide"),    TEXT("가이드"), BtnNavGuide,    LineNavGuide);
		AddNavTab(TEXT("Settings"), TEXT("설정"),   BtnNavSettings, LineNavSettings);

		USpacer* TopSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("TopSpacer"));
		if (UHorizontalBoxSlot* S = TopHBox->AddChildToHorizontalBox(TopSpacer))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		// Right-side Quit button
		BtnNavQuit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnNavQuit"));
		BtnNavQuit->SetBackgroundColor(LobbyStyle::Transparent);
		BtnNavQuit->AddChild(MakeIconImg(TEXT("ImgQuit"), TexPower, 24.f, 24.f));
		if (UHorizontalBoxSlot* S = TopHBox->AddChildToHorizontalBox(BtnNavQuit))
		{
			S->SetVerticalAlignment(VAlign_Center);
		}

		// =========================================================================
		// 2. LEFT VERTICAL MENU (PLAY / LOADOUT / TRAINING / HOW TO PLAY / SETTINGS)
		// =========================================================================
		UVerticalBox* LeftMenu = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LeftMenuVBox"));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(LeftMenu))
		{
			S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			S->SetPosition(FVector2D(28.f, 148.f));
			S->SetSize(FVector2D(310.f, 340.f));
		}

		auto AddLeftMenuBtn = [&](const TCHAR* Id, const FString& Label, const TCHAR* IconPath, bool bPrimary, UButton*& OutBtn, UImage*& OutBg)
		{
			USizeBox* Sz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("LM_Sz_%s"), Id)));
			Sz->SetHeightOverride(bPrimary ? 62.f : 50.f);

			UOverlay* Ov = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), FName(*FString::Printf(TEXT("LM_Ov_%s"), Id)));
			Sz->AddChild(Ov);

			OutBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*FString::Printf(TEXT("LM_Bg_%s"), Id)));
			if (TexMenuNormal != nullptr) OutBg->SetBrushFromTexture(TexMenuNormal, false);
			if (UOverlaySlot* OS = Ov->AddChildToOverlay(OutBg))
			{
				OS->SetHorizontalAlignment(HAlign_Fill);
				OS->SetVerticalAlignment(VAlign_Fill);
			}

			OutBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), FName(*FString::Printf(TEXT("LM_Btn_%s"), Id)));
			OutBtn->SetBackgroundColor(LobbyStyle::Transparent);
			if (UOverlaySlot* OS = Ov->AddChildToOverlay(OutBtn))
			{
				OS->SetHorizontalAlignment(HAlign_Fill);
				OS->SetVerticalAlignment(VAlign_Fill);
			}

			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*FString::Printf(TEXT("LM_Row_%s"), Id)));
			if (UButtonSlot* BS = Cast<UButtonSlot>(OutBtn->AddChild(Row)))
			{
				BS->SetHorizontalAlignment(HAlign_Left);
				BS->SetVerticalAlignment(VAlign_Center);
				BS->SetPadding(FMargin(8.f, 0.f, 8.f, 0.f));
			}

			UImage* Icon = MakeIconImg(FName(*FString::Printf(TEXT("LM_Ico_%s"), Id)).ToString().GetCharArray().GetData(), LobbyStyle::LoadUITex(IconPath), 22.f, 22.f);
			if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(Icon))
			{
				HS->SetVerticalAlignment(VAlign_Center);
				HS->SetPadding(FMargin(18.f, 0.f, 14.f, 0.f));
			}
			UTextBlock* Txt = MakeText(FName(*FString::Printf(TEXT("LM_Txt_%s"), Id)).ToString().GetCharArray().GetData(), Label, bPrimary ? 20 : 15, LobbyStyle::TextLight);
			if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(Txt))
			{
				HS->SetVerticalAlignment(VAlign_Center);
			}

			if (UVerticalBoxSlot* VS = LeftMenu->AddChildToVerticalBox(Sz))
			{
				VS->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
			}
		};

		AddLeftMenuBtn(TEXT("Play"),     TEXT("플레이"),       TEXT("/Game/Lobby/UI/T_Lobby_Icon_Play.T_Lobby_Icon_Play"),         true,  BtnMenuPlay,     BgMenuPlay);
		AddLeftMenuBtn(TEXT("Loadout"),  TEXT("무기 로드아웃"), TEXT("/Game/Lobby/UI/T_Lobby_Icon_Loadout.T_Lobby_Icon_Loadout"),   false, BtnMenuLoadout,  BgMenuLoadout);
		AddLeftMenuBtn(TEXT("Training"), TEXT("훈련장"),       TEXT("/Game/Lobby/UI/T_Lobby_Icon_Training.T_Lobby_Icon_Training"), false, BtnMenuTraining, BgMenuTraining);
		AddLeftMenuBtn(TEXT("Guide"),    TEXT("게임 가이드"),   TEXT("/Game/Lobby/UI/T_Lobby_Icon_Guide.T_Lobby_Icon_Guide"),       false, BtnMenuGuide,    BgMenuGuide);
		AddLeftMenuBtn(TEXT("Settings"), TEXT("설정"),         TEXT("/Game/Lobby/UI/T_Lobby_Icon_Settings.T_Lobby_Icon_Settings"), false, BtnMenuSettings, BgMenuSettings);

		// =========================================================================
		// 3. BOTTOM-LEFT: BATTLEFIELD INTEL (Real BattleGround Tactical Map)
		// =========================================================================
		UOverlay* IntelOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("IntelOverlay"));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(IntelOverlay))
		{
			S->SetAnchors(FAnchors(0.f, 1.f, 0.f, 1.f));
			S->SetAlignment(FVector2D(0.f, 1.f));
			S->SetPosition(FVector2D(28.f, -26.f));
			S->SetSize(FVector2D(405.f, 224.f));
		}

		UImage* IntelBg = MakeIconImg(TEXT("IntelBg"), TexCard, 405.f, 224.f);
		if (UOverlaySlot* OS = IntelOverlay->AddChildToOverlay(IntelBg))
		{
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
		}

		UVerticalBox* IntelV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("IntelVBox"));
		if (UOverlaySlot* OS = IntelOverlay->AddChildToOverlay(IntelV))
		{
			OS->SetPadding(FMargin(18.f, 14.f, 18.f, 14.f));
		}

		IntelV->AddChildToVerticalBox(MakeText(TEXT("TxtIntelHdr"), TEXT("전장 정보  //  배틀그라운드"), 13, LobbyStyle::AccentCyan));

		UHorizontalBox* IntelRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("IntelRow"));
		if (UVerticalBoxSlot* VS = IntelV->AddChildToVerticalBox(IntelRow))
		{
			VS->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		}

		USizeBox* MapSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("IntelMapSizeBox"));
		MapSz->SetWidthOverride(162.f);
		MapSz->SetHeightOverride(162.f);
		UImage* MapImg = MakeIconImg(TEXT("ImgIntelMap"), TexIntelMap, 162.f, 162.f);
		MapSz->AddChild(MapImg);
		if (UHorizontalBoxSlot* HS = IntelRow->AddChildToHorizontalBox(MapSz))
		{
			HS->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
			HS->SetVerticalAlignment(VAlign_Center);
		}

		UVerticalBox* LegendV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LegendVBox"));
		IntelRow->AddChildToHorizontalBox(LegendV);
		LegendV->AddChildToVerticalBox(MakeText(TEXT("Leg1"), TEXT("• 2개 라인 + 중앙"), 12, LobbyStyle::TextLight));
		LegendV->AddChildToVerticalBox(MakeText(TEXT("Leg2"), TEXT("• 블루 / 레드 본부"), 12, LobbyStyle::AccentCyan));
		LegendV->AddChildToVerticalBox(MakeText(TEXT("Leg3"), TEXT("• 과부하 / 방벽 로봇"), 12, LobbyStyle::AmberGold));
		LegendV->AddChildToVerticalBox(MakeText(TEXT("Leg4"), TEXT("• 중앙 타이탄 보스"), 12, LobbyStyle::AlertRed));

		// =========================================================================
		// 4. TOP-RIGHT: SQUAD PANEL + REAL WI-FI/LAN MULTIPLAYER DRAWER
		// =========================================================================
		UVerticalBox* RightTopStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RightTopStack"));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(RightTopStack))
		{
			S->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
			S->SetAlignment(FVector2D(1.f, 0.f));
			S->SetPosition(FVector2D(-28.f, 118.f));
			S->SetSize(FVector2D(340.f, 380.f));
		}

		UOverlay* SquadOv = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SquadOv"));
		RightTopStack->AddChildToVerticalBox(SquadOv);

		UImage* SquadBg = MakeIconImg(TEXT("SquadBg"), TexCard, 340.f, 198.f);
		if (UOverlaySlot* OS = SquadOv->AddChildToOverlay(SquadBg))
		{
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
		}

		UVerticalBox* SquadV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SquadV"));
		if (UOverlaySlot* OS = SquadOv->AddChildToOverlay(SquadV))
		{
			OS->SetPadding(FMargin(18.f, 14.f, 18.f, 14.f));
		}

		TxtSquadHeader = MakeText(TEXT("TxtSquadHdr"), TEXT("분대  1 / 2"), 14, LobbyStyle::AccentCyan);
		SquadV->AddChildToVerticalBox(TxtSquadHeader);

		// Player 01 Row
		UHorizontalBox* P1Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("P1Row"));
		if (UVerticalBoxSlot* VS = SquadV->AddChildToVerticalBox(P1Row)) { VS->SetPadding(FMargin(0.f, 10.f, 0.f, 6.f)); }
		P1Row->AddChildToHorizontalBox(MakeIconImg(TEXT("P1Crown"), TexCrown, 18.f, 18.f));
		TxtPlayer01Row = MakeText(TEXT("TxtP1Row"), TEXT("  플레이어 01  (방장)"), 13, LobbyStyle::TextLight);
		if (UHorizontalBoxSlot* HS = P1Row->AddChildToHorizontalBox(TxtPlayer01Row)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetVerticalAlignment(VAlign_Center); }
		P1Row->AddChildToHorizontalBox(MakeIconImg(TEXT("P1Sig"), TexSignal, 18.f, 18.f));

		// Player 02 Row
		UHorizontalBox* P2Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("P2Row"));
		if (UVerticalBoxSlot* VS = SquadV->AddChildToVerticalBox(P2Row)) { VS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f)); }
		P2Row->AddChildToHorizontalBox(MakeIconImg(TEXT("P2Chk"), TexCheck, 18.f, 18.f));
		TxtPlayer02Row = MakeText(TEXT("TxtP2Row"), TEXT("  빈 슬롯  (대기 중)"), 13, LobbyStyle::TextMuted);
		if (UHorizontalBoxSlot* HS = P2Row->AddChildToHorizontalBox(TxtPlayer02Row)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetVerticalAlignment(VAlign_Center); }
		P2Row->AddChildToHorizontalBox(MakeIconImg(TEXT("P2Sig"), TexSignal, 18.f, 18.f));

		// + INVITE FRIEND / MULTIPLAYER Button
		BtnInviteToggle = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnInviteToggle"));
		BtnInviteToggle->SetBackgroundColor(FLinearColor(0.14f, 0.22f, 0.30f, 0.90f));
		BtnInviteToggle->AddChild(MakeText(TEXT("TxtInviteBtn"), TEXT("+ 친구 초대 / LAN 멀티"), 13, LobbyStyle::AccentCyan));
		SquadV->AddChildToVerticalBox(BtnInviteToggle);

		// Collapsible Real LAN/Wi-Fi Multiplayer Drawer
		MultiplayerDrawer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MultiplayerDrawer"));
		MultiplayerDrawer->SetBrushColor(FLinearColor(0.06f, 0.095f, 0.135f, 0.94f));
		MultiplayerDrawer->SetPadding(FMargin(14.f, 12.f));
		MultiplayerDrawer->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* VS = RightTopStack->AddChildToVerticalBox(MultiplayerDrawer))
		{
			VS->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		}

		UVerticalBox* NetV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("NetDrawerV"));
		MultiplayerDrawer->AddChild(NetV);

		UHorizontalBox* CodeRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CodeRow"));
		NetV->AddChildToVerticalBox(CodeRow);
		TxtLocalIpInfo = MakeText(TEXT("TxtLocalIpInfo"), TEXT("방 코드:  ------"), 14, LobbyStyle::AccentCyan);
		if (UHorizontalBoxSlot* HS = CodeRow->AddChildToHorizontalBox(TxtLocalIpInfo)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetVerticalAlignment(VAlign_Center); }
		BtnCopyCode = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnCopyCode"));
		BtnCopyCode->SetBackgroundColor(LobbyStyle::PanelSlate);
		BtnCopyCode->AddChild(MakeText(TEXT("TxtCopyCode"), TEXT("복사"), 11, LobbyStyle::TextLight));
		CodeRow->AddChildToHorizontalBox(BtnCopyCode);

		BtnHostLan = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnHostLan"));
		BtnHostLan->SetBackgroundColor(FLinearColor(0.10f, 0.42f, 0.32f, 0.95f));
		BtnHostLan->AddChild(MakeText(TEXT("TxtHostLan"), TEXT("방 생성 (호스트)"), 12, LobbyStyle::TextLight));
		if (UVerticalBoxSlot* VS = NetV->AddChildToVerticalBox(BtnHostLan)) { VS->SetPadding(FMargin(0.f, 8.f, 0.f, 8.f)); }

		UHorizontalBox* JoinRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("NetJoinRow"));
		NetV->AddChildToVerticalBox(JoinRow);
		EditJoinIp = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("EditJoinIp"));
		EditJoinIp->SetHintText(FText::FromString(TEXT("6자리 방 코드 입력")));
		if (UHorizontalBoxSlot* HS = JoinRow->AddChildToHorizontalBox(EditJoinIp)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f)); }
		BtnJoinLan = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnJoinLan"));
		BtnJoinLan->SetBackgroundColor(FLinearColor(0.18f, 0.36f, 0.56f, 0.95f));
		BtnJoinLan->AddChild(MakeText(TEXT("TxtJoinLan"), TEXT("참가"), 12, LobbyStyle::TextLight));
		JoinRow->AddChildToHorizontalBox(BtnJoinLan);

		TxtJoinFeedback = MakeText(TEXT("TxtJoinFeedback"), TEXT("6자리 방 코드 또는 IP를 입력하세요"), 11, LobbyStyle::TextMuted);
		TxtJoinFeedback->SetAutoWrapText(true);
		if (UVerticalBoxSlot* VS = NetV->AddChildToVerticalBox(TxtJoinFeedback)) { VS->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f)); }

		// =========================================================================
		// 5. BOTTOM-RIGHT: GAME MODE + MAP THUMBNAIL + FIND MATCH CTA
		// =========================================================================
		UOverlay* MatchOv = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("MatchOv"));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(MatchOv))
		{
			S->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
			S->SetAlignment(FVector2D(1.f, 1.f));
			S->SetPosition(FVector2D(-28.f, -26.f));
			S->SetSize(FVector2D(382.f, 232.f));
		}

		UImage* MatchBg = MakeIconImg(TEXT("MatchBg"), TexCard, 382.f, 232.f);
		if (UOverlaySlot* OS = MatchOv->AddChildToOverlay(MatchBg))
		{
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
		}

		UVerticalBox* MatchV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MatchV"));
		if (UOverlaySlot* OS = MatchOv->AddChildToOverlay(MatchV))
		{
			OS->SetPadding(FMargin(18.f, 12.f, 18.f, 14.f));
		}

		MatchV->AddChildToVerticalBox(MakeText(TEXT("TxtModeLbl"), TEXT("게임 모드"), 11, LobbyStyle::TextMuted));
		MatchV->AddChildToVerticalBox(MakeText(TEXT("TxtModeVal"), TEXT("2 VS 2  /  AOS  —  배틀그라운드"), 16, LobbyStyle::TextLight));

		USizeBox* ThumbSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MapThumbSizeBox"));
		ThumbSz->SetWidthOverride(344.f);
		ThumbSz->SetHeightOverride(82.f);
		UImage* ThumbImg = MakeIconImg(TEXT("ImgMapThumb"), TexMapThumb, 344.f, 82.f);
		ThumbSz->AddChild(ThumbImg);
		if (UVerticalBoxSlot* VS = MatchV->AddChildToVerticalBox(ThumbSz))
		{
			VS->SetPadding(FMargin(0.f, 6.f, 0.f, 8.f));
		}

		// Primary FIND MATCH CTA Button
		USizeBox* FindSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FindMatchSz"));
		FindSz->SetHeightOverride(58.f);
		UOverlay* FindOv = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("FindMatchOv"));
		FindSz->AddChild(FindOv);

		UImage* FindBg = MakeIconImg(TEXT("FindBgImg"), TexFindBtn, 344.f, 58.f);
		if (UOverlaySlot* OS = FindOv->AddChildToOverlay(FindBg))
		{
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
		}

		BtnFindMatch = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnFindMatch"));
		BtnFindMatch->SetBackgroundColor(LobbyStyle::Transparent);
		TxtFindMatch = MakeText(TEXT("TxtFindMatch"), TEXT("매칭 찾기   >>"), 20, FLinearColor(0.04f, 0.08f, 0.12f, 1.f));
		TxtFindMatch->SetJustification(ETextJustify::Center);
		BtnFindMatch->AddChild(TxtFindMatch);
		if (UOverlaySlot* OS = FindOv->AddChildToOverlay(BtnFindMatch))
		{
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
		}
		MatchV->AddChildToVerticalBox(FindSz);

		TxtMatchStatus = MakeText(TEXT("TxtMatchStatus"), TEXT("출격 준비 완료"), 11, LobbyStyle::AccentCyan);
		TxtMatchStatus->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* VS = MatchV->AddChildToVerticalBox(TxtMatchStatus))
		{
			VS->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		}

		// =========================================================================
		// 6. CENTER FLOOR CHARACTER NAMEPLATES (matching concept art)
		// =========================================================================
		UBorder* P1Plate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("P1FloorPlate"));
		P1Plate->SetBrushColor(FLinearColor(0.05f, 0.08f, 0.12f, 0.72f));
		P1Plate->SetPadding(FMargin(14.f, 6.f));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(P1Plate))
		{
			S->SetAnchors(FAnchors(0.5f, 0.80f, 0.5f, 0.80f));
			S->SetAlignment(FVector2D(0.5f, 0.5f));
			S->SetAutoSize(true);
		}
		UVerticalBox* P1PlateV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("P1PlateV"));
		P1Plate->AddChild(P1PlateV);
		P1PlateV->AddChildToVerticalBox(MakeText(TEXT("TxtP1FloorName"), TEXT("플레이어 01"), 15, LobbyStyle::TextLight));
		P1PlateV->AddChildToVerticalBox(MakeText(TEXT("TxtP1FloorRole"), TEXT("분대장"), 10, LobbyStyle::AccentCyan));

		UBorder* P2Plate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("P2FloorPlate"));
		P2Plate->SetBrushColor(FLinearColor(0.05f, 0.08f, 0.12f, 0.65f));
		P2Plate->SetPadding(FMargin(12.f, 5.f));
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(P2Plate))
		{
			S->SetAnchors(FAnchors(0.67f, 0.73f, 0.67f, 0.73f));
			S->SetAlignment(FVector2D(0.5f, 0.5f));
			S->SetAutoSize(true);
		}
		TxtPlayer02Floor = MakeText(TEXT("TxtP2Floor"), TEXT("빈 슬롯  //  + 초대"), 12, LobbyStyle::TextMuted);
		P2Plate->AddChild(TxtPlayer02Floor);

		// =========================================================================
		// 7. CONTEXTUAL SUB-PANELS (Auto-fitted height, sleek cyan rim, strict auto-wrap!)
		// =========================================================================
		auto MakeSubPanel = [&](const TCHAR* Name, float PosX, float PosY, float W, UVerticalBox*& OutVBox) -> UBorder*
		{
			UBorder* Rim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
			Rim->SetBrushColor(FLinearColor(0.32f, 0.72f, 0.92f, 0.78f));
			Rim->SetPadding(FMargin(1.5f));
			Rim->SetVisibility(ESlateVisibility::Collapsed);
			if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Rim))
			{
				S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
				S->SetPosition(FVector2D(PosX, PosY));
				S->SetAutoSize(true);
			}

			USizeBox* SB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("%s_SB"), Name)));
			SB->SetWidthOverride(W);
			Rim->AddChild(SB);

			UBorder* Inner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(*FString::Printf(TEXT("%s_In"), Name)));
			Inner->SetBrushColor(FLinearColor(0.048f, 0.078f, 0.112f, 0.94f));
			Inner->SetPadding(FMargin(24.f, 20.f));
			SB->AddChild(Inner);

			OutVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(*FString::Printf(TEXT("%s_V"), Name)));
			Inner->AddChild(OutVBox);
			return Rim;
		};

		auto MakeWrappedText = [&](const TCHAR* N, const FString& Str, int32 Sz, const FLinearColor& Col) -> UTextBlock*
		{
			UTextBlock* T = MakeText(N, Str, Sz, Col);
			T->SetAutoWrapText(true);
			return T;
		};

		// 7A) LOADOUT Sub-Panel
		UVerticalBox* LoadV = nullptr;
		SubPanelLoadout = MakeSubPanel(TEXT("SubPanelLoadout"), 370.f, 148.f, 400.f, LoadV);
		LoadV->AddChildToVerticalBox(MakeText(TEXT("TxtLoadHdr"), TEXT("무기고  //  기본 무기 로드아웃"), 16, LobbyStyle::AccentCyan));

		auto AddWepBtn = [&](const TCHAR* N, const FString& Lbl, UButton*& OutB)
		{
			OutB = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), N);
			OutB->SetBackgroundColor(LobbyStyle::PanelSlate);
			if (UButtonSlot* BS = Cast<UButtonSlot>(OutB->AddChild(MakeText(FName(*FString::Printf(TEXT("Txt_%s"), N)).ToString().GetCharArray().GetData(), Lbl, 14, LobbyStyle::TextLight))))
			{
				BS->SetHorizontalAlignment(HAlign_Left);
				BS->SetVerticalAlignment(VAlign_Center);
				BS->SetPadding(FMargin(14.f, 6.f, 14.f, 6.f));
			}
			if (UVerticalBoxSlot* VS = LoadV->AddChildToVerticalBox(OutB)) { VS->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f)); }
		};
		AddWepBtn(TEXT("BtnWepAR"),     TEXT("[1]  M4 기본 돌격소총"), BtnWepAR);
		AddWepBtn(TEXT("BtnWepSniper"), TEXT("[2]  M9 전술 권총"),     BtnWepSniper);
		AddWepBtn(TEXT("BtnWepKnife"),  TEXT("[3]  컴뱃 나이프"),      BtnWepKnife);
		TxtWeaponStats = MakeWrappedText(TEXT("TxtWeaponStats"), TEXT("M4 기본 돌격소총  |  피해 18  |  연사 600 RPM  |  탄창 30발"), 12, LobbyStyle::TextMuted);
		if (UVerticalBoxSlot* VS = LoadV->AddChildToVerticalBox(TxtWeaponStats)) { VS->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f)); }

		// 7B) TRAINING Sub-Panel
		UVerticalBox* TrainV = nullptr;
		SubPanelTraining = MakeSubPanel(TEXT("SubPanelTraining"), 370.f, 148.f, 420.f, TrainV);
		TrainV->AddChildToVerticalBox(MakeText(TEXT("TxtTrainHdr"), TEXT("전투 훈련  //  시뮬레이션"), 16, LobbyStyle::AccentCyan));
		if (UVerticalBoxSlot* VS = TrainV->AddChildToVerticalBox(MakeWrappedText(TEXT("TxtTrainDesc"), TEXT("배틀그라운드 전장에 즉시 투입되어 무기, 이동, 상점, 포탑, 중립 로봇 및 중앙 타이탄 보스를 자유롭게 테스트할 수 있습니다."), 13, LobbyStyle::TextLight)))
		{
			VS->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		}
		BtnLaunchTraining = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnLaunchTraining"));
		BtnLaunchTraining->SetBackgroundColor(FLinearColor(0.20f, 0.56f, 0.78f, 0.96f));
		BtnLaunchTraining->AddChild(MakeText(TEXT("TxtLaunchTrain"), TEXT("훈련장 출격  >>"), 15, LobbyStyle::TextLight));
		if (UVerticalBoxSlot* VS = TrainV->AddChildToVerticalBox(BtnLaunchTraining)) { VS->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f)); }

		// 7C) HOW TO PLAY Sub-Panel
		UVerticalBox* GuideV = nullptr;
		SubPanelGuide = MakeSubPanel(TEXT("SubPanelGuide"), 370.f, 148.f, 520.f, GuideV);
		GuideV->AddChildToVerticalBox(MakeText(TEXT("TxtGuideHdr"), TEXT("전술 브리핑  //  게임 가이드"), 16, LobbyStyle::AccentCyan));
		auto AddGuideLine = [&](const TCHAR* N, const FString& Str, int32 Sz, const FLinearColor& Col, float TopPad)
		{
			if (UVerticalBoxSlot* VS = GuideV->AddChildToVerticalBox(MakeWrappedText(N, Str, Sz, Col)))
			{
				VS->SetPadding(FMargin(0.f, TopPad, 0.f, 0.f));
			}
		};
		AddGuideLine(TEXT("G1"), TEXT("1. 적 포탑을 파괴하면 적 본진의 무적 보호막이 해제됩니다."), 13, LobbyStyle::TextLight, 12.f);
		AddGuideLine(TEXT("G2"), TEXT("2. 중립 로봇을 처치해 과부하(공격 속도 +30%) 및 방벽 보호막 버프를 획득하세요."), 13, LobbyStyle::AmberGold, 8.f);
		AddGuideLine(TEXT("G3"), TEXT("3. 중앙 타이탄 보스를 처치하면 라인을 압박하는 아군 타이탄이 소환됩니다."), 13, LobbyStyle::AlertRed, 8.f);
		AddGuideLine(TEXT("G4"), TEXT("4. 조작키: WASD 이동 | Shift 질주 | Alt 대시 | 1·2·3 무기 | 4~7 소모품 | P 상점 | 우클릭 조준 | N 야간투시경 | TAB 전적"), 12, LobbyStyle::TextMuted, 12.f);

		// 7D) SETTINGS Sub-Panel
		UVerticalBox* SetV = nullptr;
		SubPanelSettings = MakeSubPanel(TEXT("SubPanelSettings"), 370.f, 148.f, 400.f, SetV);
		SetV->AddChildToVerticalBox(MakeText(TEXT("TxtSetHdr"), TEXT("시스템 설정  //  그래픽"), 16, LobbyStyle::AccentCyan));
		UHorizontalBox* QualRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("QualRow"));
		if (UVerticalBoxSlot* VS = SetV->AddChildToVerticalBox(QualRow)) { VS->SetPadding(FMargin(0.f, 14.f, 0.f, 12.f)); }

		auto AddQualBtn = [&](const TCHAR* N, const FString& L, UButton*& OutB)
		{
			OutB = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), N);
			OutB->SetBackgroundColor(LobbyStyle::PanelSlate);
			OutB->AddChild(MakeText(FName(*FString::Printf(TEXT("QT_%s"), N)).ToString().GetCharArray().GetData(), L, 13, LobbyStyle::TextLight));
			if (UHorizontalBoxSlot* HS = QualRow->AddChildToHorizontalBox(OutB)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f)); }
		};
		AddQualBtn(TEXT("BtnQualMed"),  TEXT("중간"), BtnQualMed);
		AddQualBtn(TEXT("BtnQualHigh"), TEXT("높음"), BtnQualHigh);
		AddQualBtn(TEXT("BtnQualEpic"), TEXT("최상"), BtnQualEpic);
		TxtSettingsStatus = MakeWrappedText(TEXT("TxtSetStat"), TEXT("그래픽 프리셋: 준비 완료"), 12, LobbyStyle::TextMuted);
		SetV->AddChildToVerticalBox(TxtSettingsStatus);

		// =========================================================================
		// 8. FULLSCREEN STATIC NOISE / GLITCH TRANSITION OVERLAY (Hidden until deploy walkout nears blast door)
		// =========================================================================
		ImgNoiseOverlay = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgNoiseOverlay"));
		ImgNoiseOverlay->SetVisibility(ESlateVisibility::Collapsed);
		ImgNoiseOverlay->SetColorAndOpacity(FLinearColor::White);
		if (UMaterialInterface* NoiseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lobby/Materials/M_Lobby_NoiseTransition.M_Lobby_NoiseTransition")))
		{
			NoiseMID = UMaterialInstanceDynamic::Create(NoiseMat, this);
			if (NoiseMID != nullptr)
			{
				NoiseMID->SetScalarParameterValue(TEXT("NoiseIntensity"), 0.f);
				ImgNoiseOverlay->SetBrushFromMaterial(NoiseMID);
			}
		}
		if (UCanvasPanelSlot* NS = Root->AddChildToCanvas(ImgNoiseOverlay))
		{
			NS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			NS->SetOffsets(FMargin(0.f, 0.f, 0.f, 0.f));
			NS->SetZOrder(999);
		}
	}

	return Super::RebuildWidget();
}

void ULobbyMainWidget::NativeConstruct()
{
	Super::NativeConstruct();

	CachedLocalIP = DetectLocalIPv4();
	CachedRoomCode = EncodeRoomCodeFromIP(CachedLocalIP);
	if (TxtLocalIpInfo != nullptr)
	{
		TxtLocalIpInfo->SetText(FText::FromString(FString::Printf(TEXT("방 코드:  %s"), *CachedRoomCode)));
	}
	// Auto-open room code drawer if we are currently hosting a Listen Server so host immediately sees their 6-char code!
	if (const UWorld* World = GetWorld())
	{
		if (World->GetNetMode() == NM_ListenServer)
		{
			bShowMultiplayerDrawer = true;
			if (MultiplayerDrawer != nullptr)
			{
				MultiplayerDrawer->SetVisibility(ESlateVisibility::Visible);
			}
			if (TxtJoinFeedback != nullptr)
			{
				TxtJoinFeedback->SetText(FText::FromString(FString::Printf(TEXT("방 개설 완료 — 코드 공유: %s (%s)"), *CachedRoomCode, *CachedLocalIP)));
				TxtJoinFeedback->SetColorAndOpacity(FSlateColor(LobbyStyle::AccentCyan));
			}
		}
	}

	auto Bind = [&](UButton* B, FName ClickFn)
	{
		if (B == nullptr) return;
		B->OnClicked.Clear();
		B->OnHovered.Clear();
		FScriptDelegate ClickDel;
		ClickDel.BindUFunction(this, ClickFn);
		B->OnClicked.Add(ClickDel);
		B->OnHovered.AddDynamic(this, &ULobbyMainWidget::OnHoverAnyButton);
	};

	Bind(BtnMenuPlay,       TEXT("OnClickPlay"));
	Bind(BtnMenuLoadout,    TEXT("OnClickLoadout"));
	Bind(BtnMenuTraining,   TEXT("OnClickTraining"));
	Bind(BtnMenuGuide,      TEXT("OnClickHowToPlay"));
	Bind(BtnMenuSettings,   TEXT("OnClickSettings"));

	Bind(BtnNavLobby,       TEXT("OnClickPlay"));
	Bind(BtnNavArmory,      TEXT("OnClickLoadout"));
	Bind(BtnNavGuide,       TEXT("OnClickHowToPlay"));
	Bind(BtnNavSettings,    TEXT("OnClickSettings"));
	Bind(BtnNavQuit,        TEXT("OnClickQuit"));

	Bind(BtnFindMatch,      TEXT("OnClickFindMatch"));
	Bind(BtnInviteToggle,   TEXT("OnClickToggleMultiplayer"));
	Bind(BtnHostLan,        TEXT("OnClickHostLan"));
	Bind(BtnCopyCode,       TEXT("OnClickCopyRoomCode"));
	Bind(BtnJoinLan,        TEXT("OnClickJoinLan"));

	Bind(BtnWepAR,          TEXT("OnClickWeaponAR"));
	Bind(BtnWepSniper,      TEXT("OnClickWeaponSniper"));
	Bind(BtnWepKnife,       TEXT("OnClickWeaponKnife"));
	Bind(BtnLaunchTraining, TEXT("OnClickLaunchTraining"));

	Bind(BtnQualMed,        TEXT("OnClickQualityMed"));
	Bind(BtnQualHigh,       TEXT("OnClickQualityHigh"));
	Bind(BtnQualEpic,       TEXT("OnClickQualityEpic"));

	RefreshMenuStyles();
	RefreshSquadAndMatchUI();
}

void ULobbyMainWidget::TriggerDeployTransition()
{
	if (bDeployTransitionActive)
	{
		return;
	}
	bDeployTransitionActive = true;
	bNoiseSfxPlayed = false;
	DeployTransitionElapsed = 0.f;

	if (RootCanvas != nullptr)
	{
		const int32 NumChildren = RootCanvas->GetChildrenCount();
		for (int32 i = 0; i < NumChildren; ++i)
		{
			if (UWidget* Child = RootCanvas->GetChildAt(i))
			{
				if (Child != ImgNoiseOverlay)
				{
					Child->SetVisibility(ESlateVisibility::HitTestInvisible);
				}
			}
		}
	}
}

void ULobbyMainWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (bDeployTransitionActive)
	{
		DeployTransitionElapsed += InDeltaTime;

		// 1) 0.0s ~ 0.65s: Smoothly fade out Lobby HUD so player watches soldier walk toward the open hangar doors
		const float HudOpacity = 1.f - FMath::Clamp(DeployTransitionElapsed / 0.65f, 0.f, 1.f);
		if (RootCanvas != nullptr)
		{
			const int32 NumChildren = RootCanvas->GetChildrenCount();
			for (int32 i = 0; i < NumChildren; ++i)
			{
				if (UWidget* Child = RootCanvas->GetChildAt(i))
				{
					if (Child != ImgNoiseOverlay)
					{
						Child->SetRenderOpacity(HudOpacity);
					}
				}
			}
		}

		// 2) 3.65s ~ 5.25s: As soldier nearly reaches the open blast door, ramp fullscreen static noise + SFX
		constexpr float NoiseStartTime = 3.65f;
		constexpr float NoiseDuration = 1.60f;
		if (DeployTransitionElapsed >= NoiseStartTime)
		{
			if (!bNoiseSfxPlayed)
			{
				bNoiseSfxPlayed = true;
				if (USoundBase* NoiseSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_NoiseTransition.S_Lobby_SFX_NoiseTransition")))
				{
					UGameplayStatics::PlaySound2D(this, NoiseSfx, 0.78f);
				}
			}

			const float RawAlpha = FMath::Clamp((DeployTransitionElapsed - NoiseStartTime) / NoiseDuration, 0.f, 1.f);
			// Punchy glitch ramp with subtle signal-drop spikes before full opaque noise coverage
			const float Flicker = (RawAlpha < 0.85f) ? (FMath::Sin(DeployTransitionElapsed * 47.f) * 0.06f * (1.f - RawAlpha)) : 0.f;
			const float Intensity = FMath::Clamp(FMath::Pow(RawAlpha, 1.2f) + Flicker, 0.f, 1.f);

			if (ImgNoiseOverlay != nullptr)
			{
				ImgNoiseOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			if (NoiseMID != nullptr)
			{
				NoiseMID->SetScalarParameterValue(TEXT("NoiseIntensity"), Intensity);
			}
		}
		return;
	}

	RefreshSquadAndMatchUI();
}

void ULobbyMainWidget::RefreshMenuStyles()
{
	auto SetMenuImg = [&](UImage* Img, bool bActive)
	{
		if (Img == nullptr) return;
		if (UTexture2D* T = bActive ? TexMenuActive : TexMenuNormal)
		{
			Img->SetBrushFromTexture(T, false);
		}
	};
	SetMenuImg(BgMenuPlay,     ActiveTab == ELobbyMenuTab::Play);
	SetMenuImg(BgMenuLoadout,  ActiveTab == ELobbyMenuTab::Loadout);
	SetMenuImg(BgMenuTraining, ActiveTab == ELobbyMenuTab::Training);
	SetMenuImg(BgMenuGuide,    ActiveTab == ELobbyMenuTab::HowToPlay);
	SetMenuImg(BgMenuSettings, ActiveTab == ELobbyMenuTab::Settings);

	auto SetLine = [&](UBorder* L, bool bActive)
	{
		if (L != nullptr) L->SetVisibility(bActive ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	};
	SetLine(LineNavLobby,    ActiveTab == ELobbyMenuTab::Play || ActiveTab == ELobbyMenuTab::Training);
	SetLine(LineNavArmory,   ActiveTab == ELobbyMenuTab::Loadout);
	SetLine(LineNavGuide,    ActiveTab == ELobbyMenuTab::HowToPlay);
	SetLine(LineNavSettings, ActiveTab == ELobbyMenuTab::Settings);

	if (SubPanelLoadout  != nullptr) SubPanelLoadout->SetVisibility(ActiveTab == ELobbyMenuTab::Loadout ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (SubPanelTraining != nullptr) SubPanelTraining->SetVisibility(ActiveTab == ELobbyMenuTab::Training ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (SubPanelGuide    != nullptr) SubPanelGuide->SetVisibility(ActiveTab == ELobbyMenuTab::HowToPlay ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (SubPanelSettings != nullptr) SubPanelSettings->SetVisibility(ActiveTab == ELobbyMenuTab::Settings ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULobbyMainWidget::RefreshSquadAndMatchUI()
{
	const UWorld* World = GetWorld();
	const ALobbyGameState* LGS = World ? World->GetGameState<ALobbyGameState>() : nullptr;
	if (LGS == nullptr) return;

	const int32 Num = FMath::Max(1, LGS->SquadMembers.Num());
	if (TxtSquadHeader != nullptr)
	{
		TxtSquadHeader->SetText(FText::FromString(FString::Printf(TEXT("분대  %d / 2"), Num)));
	}
	if (TxtPlayer02Row != nullptr)
	{
		if (LGS->SquadMembers.Num() >= 2)
		{
			TxtPlayer02Row->SetText(FText::FromString(FString::Printf(TEXT("  %s  (준비 완료)"), *LGS->SquadMembers[1].PlayerName)));
			TxtPlayer02Row->SetColorAndOpacity(FSlateColor(LobbyStyle::TextLight));
		}
		else
		{
			TxtPlayer02Row->SetText(FText::FromString(TEXT("  빈 슬롯  (대기 중)")));
			TxtPlayer02Row->SetColorAndOpacity(FSlateColor(LobbyStyle::TextMuted));
		}
	}
	if (TxtPlayer02Floor != nullptr)
	{
		TxtPlayer02Floor->SetText(FText::FromString(LGS->SquadMembers.Num() >= 2 ? TEXT("플레이어 02  //  준비 완료") : TEXT("빈 슬롯  //  + 초대")));
	}

	if (TxtFindMatch != nullptr && TxtMatchStatus != nullptr)
	{
		if (LGS->DeployState == ELobbyDeployState::Deploying)
		{
			TxtFindMatch->SetText(FText::FromString(TEXT("출격 중...")));
			TxtMatchStatus->SetText(FText::FromString(TEXT("격납고 문 개방 중  //  전장으로 이동합니다")));
			TxtMatchStatus->SetColorAndOpacity(FSlateColor(LobbyStyle::AmberGold));
		}
		else if (LGS->DeployState == ELobbyDeployState::Searching)
		{
			TxtFindMatch->SetText(FText::FromString(TEXT("매칭 취소")));
			TxtMatchStatus->SetText(FText::FromString(FString::Printf(TEXT("매칭 탐색 중...  %.1f초"), LGS->SearchElapsedSeconds)));
			TxtMatchStatus->SetColorAndOpacity(FSlateColor(LobbyStyle::AccentCyan));
		}
		else
		{
			TxtFindMatch->SetText(FText::FromString(TEXT("매칭 찾기   >>")));
			const ENetMode NM = World->GetNetMode();
			TxtMatchStatus->SetText(FText::FromString(
				NM == NM_ListenServer ? FString::Printf(TEXT("방 코드: %s  (호스트 대기 중)"), *CachedRoomCode) :
				NM == NM_Client       ? TEXT("분대장 방에 연결됨") :
				TEXT("출격 준비 완료")));
			TxtMatchStatus->SetColorAndOpacity(FSlateColor(LobbyStyle::AccentCyan));
		}
	}
}

void ULobbyMainWidget::PlayHoverSfx()
{
	if (USoundBase* Sfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_UIHover.S_Lobby_SFX_UIHover")))
	{
		UGameplayStatics::PlaySound2D(this, Sfx, 0.35f);
	}
}

void ULobbyMainWidget::PlayClickSfx()
{
	if (USoundBase* Sfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_UIClick.S_Lobby_SFX_UIClick")))
	{
		UGameplayStatics::PlaySound2D(this, Sfx, 0.55f);
	}
}

void ULobbyMainWidget::OnHoverAnyButton() { PlayHoverSfx(); }

void ULobbyMainWidget::OnClickPlay()
{
	PlayClickSfx();
	ActiveTab = ELobbyMenuTab::Play;
	RefreshMenuStyles();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectMenuTab(ActiveTab);
}

void ULobbyMainWidget::OnClickLoadout()
{
	PlayClickSfx();
	ActiveTab = ELobbyMenuTab::Loadout;
	RefreshMenuStyles();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectMenuTab(ActiveTab);
}

void ULobbyMainWidget::OnClickTraining()
{
	PlayClickSfx();
	ActiveTab = ELobbyMenuTab::Training;
	RefreshMenuStyles();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectMenuTab(ActiveTab);
}

void ULobbyMainWidget::OnClickHowToPlay()
{
	PlayClickSfx();
	ActiveTab = ELobbyMenuTab::HowToPlay;
	RefreshMenuStyles();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectMenuTab(ActiveTab);
}

void ULobbyMainWidget::OnClickSettings()
{
	PlayClickSfx();
	ActiveTab = ELobbyMenuTab::Settings;
	RefreshMenuStyles();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectMenuTab(ActiveTab);
}

void ULobbyMainWidget::OnClickQuit()
{
	PlayClickSfx();
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void ULobbyMainWidget::OnClickFindMatch()
{
	PlayClickSfx();
	ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer());
	const ALobbyGameState* LGS = GetWorld() ? GetWorld()->GetGameState<ALobbyGameState>() : nullptr;
	if (LPC == nullptr || LGS == nullptr) return;

	if (LGS->DeployState == ELobbyDeployState::Searching)
	{
		LPC->ClickCancelMatch();
	}
	else if (LGS->DeployState == ELobbyDeployState::Idle)
	{
		LPC->ClickFindMatch();
	}
}

void ULobbyMainWidget::OnClickToggleMultiplayer()
{
	PlayClickSfx();
	bShowMultiplayerDrawer = !bShowMultiplayerDrawer;
	if (MultiplayerDrawer != nullptr)
	{
		MultiplayerDrawer->SetVisibility(bShowMultiplayerDrawer ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void ULobbyMainWidget::OnClickHostLan()
{
	PlayClickSfx();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->HostLanLobby();
}

void ULobbyMainWidget::OnClickCopyRoomCode()
{
	PlayClickSfx();
	if (!CachedRoomCode.IsEmpty())
	{
		FPlatformApplicationMisc::ClipboardCopy(*CachedRoomCode);
		if (TxtJoinFeedback != nullptr)
		{
			TxtJoinFeedback->SetText(FText::FromString(FString::Printf(TEXT("방 코드 복사 완료: %s"), *CachedRoomCode)));
			TxtJoinFeedback->SetColorAndOpacity(FSlateColor(LobbyStyle::AccentCyan));
		}
	}
}

void ULobbyMainWidget::OnClickJoinLan()
{
	PlayClickSfx();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer()))
	{
		const FString RawInput = EditJoinIp ? EditJoinIp->GetText().ToString() : TEXT("");
		FString ResolvedIp;
		if (DecodeRoomCodeToIP(RawInput, ResolvedIp))
		{
			if (TxtJoinFeedback != nullptr)
			{
				TxtJoinFeedback->SetText(FText::FromString(FString::Printf(TEXT("방 접속 중 (%s)..."), *ResolvedIp)));
				TxtJoinFeedback->SetColorAndOpacity(FSlateColor(LobbyStyle::AmberGold));
			}
			LPC->JoinLanLobby(ResolvedIp);
		}
		else
		{
			if (TxtJoinFeedback != nullptr)
			{
				TxtJoinFeedback->SetText(FText::FromString(TEXT("잘못된 방 코드입니다 — 6자리를 확인하세요")));
				TxtJoinFeedback->SetColorAndOpacity(FSlateColor(LobbyStyle::AlertRed));
			}
		}
	}
}

void ULobbyMainWidget::OnClickWeaponAR()
{
	PlayClickSfx();
	SelectedWeaponSlot = 0;
	if (TxtWeaponStats) TxtWeaponStats->SetText(FText::FromString(TEXT("M4 기본 돌격소총  |  피해 18  |  연사 600 RPM  |  탄창 30발")));
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectLoadoutWeapon(0);
}

void ULobbyMainWidget::OnClickWeaponSniper()
{
	PlayClickSfx();
	SelectedWeaponSlot = 1;
	if (TxtWeaponStats) TxtWeaponStats->SetText(FText::FromString(TEXT("M9 전술 권총  |  피해 22  |  반자동  |  탄창 15발")));
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectLoadoutWeapon(1);
}

void ULobbyMainWidget::OnClickWeaponKnife()
{
	PlayClickSfx();
	SelectedWeaponSlot = 2;
	if (TxtWeaponStats) TxtWeaponStats->SetText(FText::FromString(TEXT("컴뱃 나이프  |  피해 45  |  근접 2연타 콤보")));
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->SelectLoadoutWeapon(2);
}

void ULobbyMainWidget::OnClickLaunchTraining()
{
	PlayClickSfx();
	if (ALobbyPlayerController* LPC = Cast<ALobbyPlayerController>(GetOwningPlayer())) LPC->ClickStartTraining();
}

void ULobbyMainWidget::OnClickQualityMed()
{
	PlayClickSfx();
	if (UGameUserSettings* UGS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UGS->SetOverallScalabilityLevel(1);
		UGS->ApplySettings(false);
	}
	if (TxtSettingsStatus) TxtSettingsStatus->SetText(FText::FromString(TEXT("그래픽 프리셋: 중간 적용됨")));
}

void ULobbyMainWidget::OnClickQualityHigh()
{
	PlayClickSfx();
	if (UGameUserSettings* UGS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UGS->SetOverallScalabilityLevel(2);
		UGS->ApplySettings(false);
	}
	if (TxtSettingsStatus) TxtSettingsStatus->SetText(FText::FromString(TEXT("그래픽 프리셋: 높음 적용됨")));
}

void ULobbyMainWidget::OnClickQualityEpic()
{
	PlayClickSfx();
	if (UGameUserSettings* UGS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UGS->SetOverallScalabilityLevel(3);
		UGS->ApplySettings(false);
	}
	if (TxtSettingsStatus) TxtSettingsStatus->SetText(FText::FromString(TEXT("그래픽 프리셋: 최상 적용됨")));
}

FString ULobbyMainWidget::DetectLocalIPv4()
{
	ISocketSubsystem* SocketSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (SocketSub == nullptr) return TEXT("127.0.0.1");
	TArray<TSharedPtr<FInternetAddr>> LocalAddrs;
	if (SocketSub->GetLocalAdapterAddresses(LocalAddrs))
	{
		for (const TSharedPtr<FInternetAddr>& Addr : LocalAddrs)
		{
			if (!Addr.IsValid()) continue;
			const FString Ip = Addr->ToString(false);
			if (Ip.StartsWith(TEXT("192.168.")) || Ip.StartsWith(TEXT("10.")) || Ip.StartsWith(TEXT("172.")))
			{
				return Ip;
			}
		}
	}
	return TEXT("127.0.0.1");
}

namespace RoomCodeCodec
{
	// 32-char unambiguous alphabet (no 0/O/1/I confusion)
	static const TCHAR Alphabet[33] = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
	static constexpr uint32 ScrambleMask = 0x2B5A3C7Du; // 30-bit mask
}

FString ULobbyMainWidget::EncodeRoomCodeFromIP(const FString& IpStr)
{
	TArray<FString> Parts;
	IpStr.ParseIntoArray(Parts, TEXT("."), true);
	uint32 A = 127, B = 0, C = 0, D = 1;
	if (Parts.Num() == 4)
	{
		A = static_cast<uint32>(FCString::Atoi(*Parts[0])) & 0xFFu;
		B = static_cast<uint32>(FCString::Atoi(*Parts[1])) & 0xFFu;
		C = static_cast<uint32>(FCString::Atoi(*Parts[2])) & 0xFFu;
		D = static_cast<uint32>(FCString::Atoi(*Parts[3])) & 0xFFu;
	}

	uint32 NetClass = 3; // localhost default
	uint32 Payload = 0;
	if (A == 192 && B == 168)
	{
		NetClass = 0;
		Payload = (C << 8) | D;
	}
	else if (A == 10)
	{
		NetClass = 1;
		Payload = (B << 16) | (C << 8) | D;
	}
	else if (A == 172 && B >= 16 && B <= 31)
	{
		NetClass = 2;
		Payload = ((B - 16u) << 16) | (C << 8) | D;
	}
	else
	{
		NetClass = 3;
		Payload = 1u;
	}

	const uint32 Check = (NetClass ^ (Payload & 0xFFu) ^ ((Payload >> 8) & 0xFFu) ^ ((Payload >> 16) & 0xFFu) ^ 0x5Au) & 0x0Fu;
	uint32 Packed = ((NetClass & 0x03u) << 28) | (Check << 24) | (Payload & 0x00FFFFFFu);
	Packed ^= RoomCodeCodec::ScrambleMask;

	FString Code;
	Code.Reserve(6);
	for (int32 i = 5; i >= 0; --i)
	{
		const uint32 Idx = (Packed >> (i * 5)) & 0x1Fu;
		Code.AppendChar(RoomCodeCodec::Alphabet[Idx]);
	}
	return Code;
}

bool ULobbyMainWidget::DecodeRoomCodeToIP(const FString& InputCodeOrIp, FString& OutIp)
{
	FString Clean = InputCodeOrIp.TrimStartAndEnd().ToUpper();
	Clean.ReplaceInline(TEXT(" "), TEXT(""));
	Clean.ReplaceInline(TEXT("-"), TEXT(""));

	if (Clean.IsEmpty())
	{
		OutIp = TEXT("127.0.0.1");
		return true;
	}

	// Direct IP fallback (e.g. 192.168.0.15 or 127.0.0.1)
	if (Clean.Contains(TEXT(".")))
	{
		OutIp = Clean;
		return true;
	}

	if (Clean.Len() != 6)
	{
		return false;
	}

	uint32 Packed = 0;
	for (int32 i = 0; i < 6; ++i)
	{
		TCHAR Ch = Clean[i];
		if (Ch == TEXT('0')) Ch = TEXT('O'); // auto-forgive common lookalikes? Alphabet has neither 0 nor O
		const TCHAR* Found = FCString::Strchr(RoomCodeCodec::Alphabet, Ch);
		if (Found == nullptr)
		{
			return false;
		}
		const uint32 Val = static_cast<uint32>(Found - RoomCodeCodec::Alphabet);
		Packed = (Packed << 5) | (Val & 0x1Fu);
	}

	Packed ^= RoomCodeCodec::ScrambleMask;
	const uint32 NetClass = (Packed >> 28) & 0x03u;
	const uint32 Check    = (Packed >> 24) & 0x0Fu;
	const uint32 Payload  = Packed & 0x00FFFFFFu;

	const uint32 ExpectedCheck = (NetClass ^ (Payload & 0xFFu) ^ ((Payload >> 8) & 0xFFu) ^ ((Payload >> 16) & 0xFFu) ^ 0x5Au) & 0x0Fu;
	if (Check != ExpectedCheck)
	{
		return false;
	}

	const uint32 B = (Payload >> 16) & 0xFFu;
	const uint32 C = (Payload >> 8) & 0xFFu;
	const uint32 D = Payload & 0xFFu;

	switch (NetClass)
	{
	case 0: OutIp = FString::Printf(TEXT("192.168.%u.%u"), C, D); return true;
	case 1: OutIp = FString::Printf(TEXT("10.%u.%u.%u"), B, C, D); return true;
	case 2: OutIp = FString::Printf(TEXT("172.%u.%u.%u"), 16u + (B & 0x0Fu), C, D); return true;
	case 3: OutIp = TEXT("127.0.0.1"); return true;
	default: return false;
	}
}

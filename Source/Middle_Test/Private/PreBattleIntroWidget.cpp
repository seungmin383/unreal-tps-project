#include "PreBattleIntroWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

namespace IntroUIStyle
{
	static const FLinearColor BlueAccent(0.431f, 0.831f, 1.000f, 1.0f);   // #6ED4FF
	static const FLinearColor RedAccent(0.922f, 0.322f, 0.322f, 1.0f);    // #EB5252
	static const FLinearColor TextLight(0.875f, 0.914f, 0.941f, 1.0f);
	static const FLinearColor TextMuted(0.580f, 0.675f, 0.750f, 1.0f);
	static const FLinearColor GoldYou(0.980f, 0.800f, 0.280f, 1.0f);
	static const FLinearColor Transparent(0.f, 0.f, 0.f, 0.f);

	static UTexture2D* LoadTex(const TCHAR* Path)
	{
		return LoadObject<UTexture2D>(nullptr, Path);
	}
}

TSharedRef<SWidget> UPreBattleIntroWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		TexCardBlue     = IntroUIStyle::LoadTex(TEXT("/Game/UI/Intro/T_Intro_CardFrame_Blue.T_Intro_CardFrame_Blue"));
		TexCardRed      = IntroUIStyle::LoadTex(TEXT("/Game/UI/Intro/T_Intro_CardFrame_Red.T_Intro_CardFrame_Red"));
		TexHeaderBg     = IntroUIStyle::LoadTex(TEXT("/Game/UI/Intro/T_Intro_Banner_Header.T_Intro_Banner_Header"));
		TexVSEmblem     = IntroUIStyle::LoadTex(TEXT("/Game/UI/Intro/T_Intro_VS_Emblem.T_Intro_VS_Emblem"));
		TexPortraitBlue = IntroUIStyle::LoadTex(TEXT("/Game/UI/Intro/T_Intro_Portrait_Blue.T_Intro_Portrait_Blue"));
		TexPortraitRed  = IntroUIStyle::LoadTex(TEXT("/Game/UI/Intro/T_Intro_Portrait_Red.T_Intro_Portrait_Red"));
		TexWepAR        = IntroUIStyle::LoadTex(TEXT("/Game/UI/Graphics/T_UI_Weapon_AR.T_UI_Weapon_AR"));
		TexWepSniper    = IntroUIStyle::LoadTex(TEXT("/Game/UI/Graphics/T_UI_Weapon_Sniper.T_UI_Weapon_Sniper"));
		TexWepKnife     = IntroUIStyle::LoadTex(TEXT("/Game/UI/Graphics/T_UI_Weapon_Knife.T_UI_Weapon_Knife"));

		RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("IntroRootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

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

		// =====================================================================
		// 1. TOP CENTER OPERATION HEADER
		// =====================================================================
		HeaderBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("IntroHeaderBorder"));
		if (TexHeaderBg != nullptr)
		{
			HeaderBorder->SetBrushFromTexture(TexHeaderBg);
		}
		else
		{
			HeaderBorder->SetBrushColor(FLinearColor(0.05f, 0.08f, 0.11f, 0.88f));
		}
		HeaderBorder->SetPadding(FMargin(24.f, 12.f));
		HeaderBorder->SetRenderOpacity(0.f);
		if (UCanvasPanelSlot* HS = RootCanvas->AddChildToCanvas(HeaderBorder))
		{
			HS->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
			HS->SetAlignment(FVector2D(0.5f, 0.0f));
			HS->SetPosition(FVector2D(0.f, 36.f));
			HS->SetSize(FVector2D(660.f, 92.f));
		}

		UVerticalBox* HeaderV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HeaderV"));
		HeaderBorder->AddChild(HeaderV);
		UTextBlock* TxtOpTitle = MakeText(TEXT("TxtOpTitle"), TEXT("전투 작전 개시"), 24, IntroUIStyle::BlueAccent);
		TxtOpTitle->SetJustification(ETextJustify::Center);
		HeaderV->AddChildToVerticalBox(TxtOpTitle);

		TxtOperationSub = MakeText(TEXT("TxtOpSub"), TEXT("2 VS 2   //   SECTOR-09 // 폐허 시가지"), 14, IntroUIStyle::TextLight);
		TxtOperationSub->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* VS = HeaderV->AddChildToVerticalBox(TxtOperationSub))
		{
			VS->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		}

		// =====================================================================
		// 2. TEAM HEADERS (BLUE TEAM left / RED TEAM right)
		// =====================================================================
		TxtBlueHeader = MakeText(TEXT("TxtBlueHeader"), TEXT("블루팀  //  알파 분대"), 18, IntroUIStyle::BlueAccent);
		TxtBlueHeader->SetRenderOpacity(0.f);
		if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(TxtBlueHeader))
		{
			S->SetAnchors(FAnchors(0.0f, 0.5f, 0.0f, 0.5f));
			S->SetAlignment(FVector2D(0.0f, 0.5f));
			S->SetPosition(FVector2D(68.f, -210.f));
			S->SetAutoSize(true);
		}

		TxtRedHeader = MakeText(TEXT("TxtRedHeader"), TEXT("오메가 분대  //  레드팀"), 18, IntroUIStyle::RedAccent);
		TxtRedHeader->SetJustification(ETextJustify::Right);
		TxtRedHeader->SetRenderOpacity(0.f);
		if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(TxtRedHeader))
		{
			S->SetAnchors(FAnchors(1.0f, 0.5f, 1.0f, 0.5f));
			S->SetAlignment(FVector2D(1.0f, 0.5f));
			S->SetPosition(FVector2D(-68.f, -210.f));
			S->SetAutoSize(true);
		}

		// =====================================================================
		// 3. PROFILE CARDS (2 Blue Left, 2 Red Right)
		// =====================================================================
		auto BuildCard = [&](bool bIsBlue, int32 Idx, FCardSlotWidgets& OutCard)
		{
			const FString Prefix = FString::Printf(TEXT("%sCard_%d"), bIsBlue ? TEXT("Blue") : TEXT("Red"), Idx);
			OutCard.RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(*Prefix));
			if (UTexture2D* FrameTex = bIsBlue ? TexCardBlue : TexCardRed)
			{
				OutCard.RootBorder->SetBrushFromTexture(FrameTex);
			}
			else
			{
				OutCard.RootBorder->SetBrushColor(FLinearColor(0.06f, 0.09f, 0.12f, 0.90f));
			}
			OutCard.RootBorder->SetPadding(FMargin(22.f, 16.f));
			OutCard.RootBorder->SetRenderOpacity(0.f);
			OutCard.RootBorder->SetVisibility(ESlateVisibility::Collapsed);

			if (UCanvasPanelSlot* CS = RootCanvas->AddChildToCanvas(OutCard.RootBorder))
			{
				CS->SetAnchors(bIsBlue ? FAnchors(0.0f, 0.5f, 0.0f, 0.5f) : FAnchors(1.0f, 0.5f, 1.0f, 0.5f));
				CS->SetAlignment(bIsBlue ? FVector2D(0.0f, 0.5f) : FVector2D(1.0f, 0.5f));
				const float PosX = bIsBlue ? 64.f : -64.f;
				const float PosY = (Idx == 0) ? -88.f : 112.f;
				CS->SetPosition(FVector2D(PosX, PosY));
				CS->SetSize(FVector2D(540.f, 172.f));
			}

			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*(Prefix + TEXT("_Row"))));
			OutCard.RootBorder->AddChild(Row);

			// Portrait image
			OutCard.PortraitImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*(Prefix + TEXT("_Port"))));
			if (UTexture2D* PTex = bIsBlue ? TexPortraitBlue : TexPortraitRed)
			{
				OutCard.PortraitImg->SetBrushFromTexture(PTex, false);
			}
			OutCard.PortraitImg->SetDesiredSizeOverride(FVector2D(124.f, 124.f));

			// Info column
			UVerticalBox* InfoCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(*(Prefix + TEXT("_Info"))));
			UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*(Prefix + TEXT("_NameRow"))));
			InfoCol->AddChildToVerticalBox(NameRow);

			OutCard.NameText = MakeText(*(Prefix + TEXT("_Name")), TEXT("OPERATOR"), 20, IntroUIStyle::TextLight);
			NameRow->AddChildToHorizontalBox(OutCard.NameText);

			OutCard.RoleTagText = MakeText(*(Prefix + TEXT("_Tag")), TEXT(""), 13, IntroUIStyle::GoldYou);
			if (UHorizontalBoxSlot* TS = NameRow->AddChildToHorizontalBox(OutCard.RoleTagText))
			{
				TS->SetVerticalAlignment(VAlign_Center);
				TS->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
			}

			// Primary weapon row (icon + name)
			UHorizontalBox* WepRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*(Prefix + TEXT("_WepRow"))));
			if (UVerticalBoxSlot* WS = InfoCol->AddChildToVerticalBox(WepRow))
			{
				WS->SetPadding(FMargin(0.f, 10.f, 0.f, 4.f));
			}

			OutCard.PrimaryWeaponImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*(Prefix + TEXT("_WepImg"))));
			if (TexWepAR != nullptr)
			{
				OutCard.PrimaryWeaponImg->SetBrushFromTexture(TexWepAR, false);
			}
			OutCard.PrimaryWeaponImg->SetDesiredSizeOverride(FVector2D(68.f, 28.f));
			if (UHorizontalBoxSlot* IS = WepRow->AddChildToHorizontalBox(OutCard.PrimaryWeaponImg))
			{
				IS->SetVerticalAlignment(VAlign_Center);
				IS->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
			}

			OutCard.PrimaryWeaponText = MakeText(*(Prefix + TEXT("_WepTxt")), TEXT("M4 기본 돌격소총"), 14, bIsBlue ? IntroUIStyle::BlueAccent : IntroUIStyle::RedAccent);
			if (UHorizontalBoxSlot* WT = WepRow->AddChildToHorizontalBox(OutCard.PrimaryWeaponText))
			{
				WT->SetVerticalAlignment(VAlign_Center);
			}

			OutCard.SecondaryWeaponText = MakeText(*(Prefix + TEXT("_SecTxt")), TEXT("보조무기: M9 전술 권총"), 12, IntroUIStyle::TextMuted);
			InfoCol->AddChildToVerticalBox(OutCard.SecondaryWeaponText);

			// Arrange Portrait | Info (Blue) or Info | Portrait (Red)
			if (bIsBlue)
			{
				if (UHorizontalBoxSlot* PS = Row->AddChildToHorizontalBox(OutCard.PortraitImg))
				{
					PS->SetVerticalAlignment(VAlign_Center);
					PS->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
				}
				if (UHorizontalBoxSlot* IS = Row->AddChildToHorizontalBox(InfoCol))
				{
					IS->SetVerticalAlignment(VAlign_Center);
					IS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				}
			}
			else
			{
				if (UHorizontalBoxSlot* IS = Row->AddChildToHorizontalBox(InfoCol))
				{
					IS->SetVerticalAlignment(VAlign_Center);
					IS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				}
				if (UHorizontalBoxSlot* PS = Row->AddChildToHorizontalBox(OutCard.PortraitImg))
				{
					PS->SetVerticalAlignment(VAlign_Center);
					PS->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));
				}
			}
		};

		for (int32 i = 0; i < 2; ++i)
		{
			BuildCard(true, i, BlueCards[i]);
			BuildCard(false, i, RedCards[i]);
		}

		// =====================================================================
		// 4. CENTER VS EMBLEM
		// =====================================================================
		ImgVSEmblem = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgVSEmblem"));
		if (TexVSEmblem != nullptr)
		{
			ImgVSEmblem->SetBrushFromTexture(TexVSEmblem, false);
		}
		ImgVSEmblem->SetRenderOpacity(0.f);
		if (UCanvasPanelSlot* VS = RootCanvas->AddChildToCanvas(ImgVSEmblem))
		{
			VS->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			VS->SetAlignment(FVector2D(0.5f, 0.5f));
			VS->SetPosition(FVector2D(0.f, 12.f));
			VS->SetSize(FVector2D(176.f, 176.f));
		}

		// =====================================================================
		// 5. PREPARE FOR COMBAT & 3 -> 2 -> 1 -> BATTLE START COUNTDOWN
		// =====================================================================
		CountdownContainer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CountdownContainer"));
		CountdownContainer->SetBrushColor(IntroUIStyle::Transparent);
		CountdownContainer->SetRenderOpacity(0.f);
		CountdownContainer->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* CS = RootCanvas->AddChildToCanvas(CountdownContainer))
		{
			CS->SetAnchors(FAnchors(0.5f, 0.38f, 0.5f, 0.38f));
			CS->SetAlignment(FVector2D(0.5f, 0.5f));
			CS->SetPosition(FVector2D(0.f, 0.f));
			CS->SetSize(FVector2D(760.f, 180.f));
		}

		UVerticalBox* CountV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CountV"));
		CountdownContainer->AddChild(CountV);

		TxtPrepareLabel = MakeText(TEXT("TxtPrepareLabel"), TEXT("PREPARE FOR COMBAT"), 24, IntroUIStyle::BlueAccent);
		TxtPrepareLabel->SetJustification(ETextJustify::Center);
		CountV->AddChildToVerticalBox(TxtPrepareLabel);

		TxtCountdownMain = MakeText(TEXT("TxtCountdownMain"), TEXT(""), 72, IntroUIStyle::TextLight);
		TxtCountdownMain->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* MS = CountV->AddChildToVerticalBox(TxtCountdownMain))
		{
			MS->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		}

		// =====================================================================
		// 6. FULLSCREEN STATIC NOISE REVEAL OVERLAY (Same Material as Lobby!)
		// =====================================================================
		ImgNoiseOverlay = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgIntroNoiseOverlay"));
		ImgNoiseOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		ImgNoiseOverlay->SetColorAndOpacity(FLinearColor::White);
		if (UMaterialInterface* NoiseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lobby/Materials/M_Lobby_NoiseTransition.M_Lobby_NoiseTransition")))
		{
			NoiseMID = UMaterialInstanceDynamic::Create(NoiseMat, this);
			if (NoiseMID != nullptr)
			{
				NoiseMID->SetScalarParameterValue(TEXT("NoiseIntensity"), 1.0f);
				ImgNoiseOverlay->SetBrushFromMaterial(NoiseMID);
			}
		}
		if (UCanvasPanelSlot* NS = RootCanvas->AddChildToCanvas(ImgNoiseOverlay))
		{
			NS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			NS->SetOffsets(FMargin(0.f, 0.f, 0.f, 0.f));
			NS->SetZOrder(1000);
		}
	}

	return Super::RebuildWidget();
}

UTexture2D* UPreBattleIntroWidget::GetWeaponIcon(EWeaponType WeaponType) const
{
	switch (WeaponType)
	{
	case EWeaponType::SniperRifle: return TexWepSniper;
	case EWeaponType::Melee:       return TexWepKnife;
	default:                       return TexWepAR;
	}
}

FString UPreBattleIntroWidget::GetWeaponLabel(EWeaponType WeaponType)
{
	switch (WeaponType)
	{
	case EWeaponType::SniperRifle: return TEXT("M24 정밀 저격소총");
	case EWeaponType::Shotgun:     return TEXT("M88 브리처 산탄총");
	case EWeaponType::Melee:       return TEXT("컴뱃 나이프");
	default:                       return TEXT("M4 기본 돌격소총");
	}
}

void UPreBattleIntroWidget::SyncWithGameState(float IntroElapsed, const FPreBattleIntroTiming& T,
                                              const TArray<FIntroPlayerProfile>& Roster, const FString& MapTitle,
                                              int32 LocalPlayerId, bool bStillLoading)
{
	// 1) Populate real player profile cards once roster arrives
	if (!bRosterApplied && Roster.Num() > 0)
	{
		bRosterApplied = true;
		if (TxtOperationSub != nullptr)
		{
			TxtOperationSub->SetText(FText::FromString(FString::Printf(TEXT("2 VS 2   //   %s"), *MapTitle)));
		}

		int32 BIdx = 0;
		int32 RIdx = 0;
		for (const FIntroPlayerProfile& P : Roster)
		{
			FCardSlotWidgets* CardSlot = nullptr;
			if (P.Team == ETeamType::Blue && BIdx < 2)      CardSlot = &BlueCards[BIdx++];
			else if (P.Team == ETeamType::Red && RIdx < 2)  CardSlot = &RedCards[RIdx++];
			if (CardSlot == nullptr || CardSlot->RootBorder == nullptr) continue;

			CardSlot->bPopulated = true;
			CardSlot->RootBorder->SetVisibility(ESlateVisibility::HitTestInvisible);

			if (CardSlot->NameText != nullptr)
			{
				CardSlot->NameText->SetText(FText::FromString(P.PlayerName.ToUpper()));
			}
			if (CardSlot->RoleTagText != nullptr)
			{
				const bool bIsLocal = (LocalPlayerId >= 0 && P.PlayerId == LocalPlayerId && !P.bIsBot);
				if (bIsLocal)
				{
					CardSlot->RoleTagText->SetText(FText::FromString(TEXT("[나]")));
					CardSlot->RoleTagText->SetColorAndOpacity(FSlateColor(IntroUIStyle::GoldYou));
				}
				else if (P.bIsBot)
				{
					CardSlot->RoleTagText->SetText(FText::FromString(TEXT("[AI]")));
					CardSlot->RoleTagText->SetColorAndOpacity(FSlateColor(IntroUIStyle::TextMuted));
				}
				else
				{
					CardSlot->RoleTagText->SetText(FText::GetEmpty());
				}
			}
			if (CardSlot->PrimaryWeaponImg != nullptr)
			{
				if (UTexture2D* WIcon = GetWeaponIcon(P.PrimaryWeapon))
				{
					CardSlot->PrimaryWeaponImg->SetBrushFromTexture(WIcon, false);
				}
			}
			if (CardSlot->PrimaryWeaponText != nullptr)
			{
				CardSlot->PrimaryWeaponText->SetText(FText::FromString(GetWeaponLabel(P.PrimaryWeapon)));
			}
			if (CardSlot->SecondaryWeaponText != nullptr)
			{
				CardSlot->SecondaryWeaponText->SetText(FText::FromString(TEXT("보조무기: M9 전술 권총")));
			}
		}
	}

	// 2) Phase 01 & 02: Fullscreen Noise Reveal (1.0 during Loading -> 0.0 by NoiseRevealEnd)
	if (ImgNoiseOverlay != nullptr && NoiseMID != nullptr)
	{
		if (bStillLoading || IntroElapsed < 0.f)
		{
			ImgNoiseOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
			NoiseMID->SetScalarParameterValue(TEXT("NoiseIntensity"), 1.0f);
			return;
		}
		else if (IntroElapsed < T.NoiseRevealEnd)
		{
			const float RevealAlpha = 1.f - FMath::Clamp(IntroElapsed / FMath::Max(0.1f, T.NoiseRevealEnd), 0.f, 1.f);
			ImgNoiseOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
			NoiseMID->SetScalarParameterValue(TEXT("NoiseIntensity"), FMath::Pow(RevealAlpha, 1.2f));
		}
		else
		{
			NoiseMID->SetScalarParameterValue(TEXT("NoiseIntensity"), 0.f);
			ImgNoiseOverlay->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// 3) Phase 03 & 04: Profile Cards Slide-In, Hold, and Slide-Out
	const float ExitAlpha = FMath::Clamp((IntroElapsed - T.ProfileExitStart) / FMath::Max(0.1f, T.ProfileExitEnd - T.ProfileExitStart), 0.f, 1.f);
	const float ExitEased = FMath::InterpEaseIn(0.f, 1.f, ExitAlpha, 2.2f);

	// Top header opacity
	if (HeaderBorder != nullptr)
	{
		const float HdrIn = FMath::Clamp((IntroElapsed - (T.BlueProfileStart - 0.15f)) / 0.35f, 0.f, 1.f);
		HeaderBorder->SetRenderOpacity(HdrIn * (1.f - ExitEased));
		HeaderBorder->SetRenderTranslation(FVector2D(0.f, -35.f * (1.f - HdrIn) - 45.f * ExitEased));
	}

	// Blue Team cards (slide in from left -460 -> 0 with 0.15s stagger)
	if (IntroElapsed >= T.BlueProfileStart && !bPlayedBlueSfx)
	{
		bPlayedBlueSfx = true;
		if (USoundBase* Sfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Intro/S_Intro_ProfileSlide.S_Intro_ProfileSlide")))
		{
			UGameplayStatics::PlaySound2D(this, Sfx, 0.68f);
		}
	}
	if (TxtBlueHeader != nullptr)
	{
		const float A = FMath::Clamp((IntroElapsed - T.BlueProfileStart) / 0.28f, 0.f, 1.f) * (1.f - ExitEased);
		TxtBlueHeader->SetRenderOpacity(A);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		if (!BlueCards[i].bPopulated || BlueCards[i].RootBorder == nullptr) continue;
		const float StartT = T.BlueProfileStart + i * 0.16f;
		const float InA = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((IntroElapsed - StartT) / 0.34f, 0.f, 1.f), 2.4f);
		const float SlideX = -460.f * (1.f - InA) - 480.f * ExitEased;
		BlueCards[i].RootBorder->SetRenderTranslation(FVector2D(SlideX, 0.f));
		BlueCards[i].RootBorder->SetRenderOpacity(InA * (1.f - ExitEased));
	}

	// Red Team cards (slide in from right +460 -> 0 with 0.15s stagger)
	if (IntroElapsed >= T.RedProfileStart && !bPlayedRedSfx)
	{
		bPlayedRedSfx = true;
		if (USoundBase* Sfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Intro/S_Intro_ProfileSlide.S_Intro_ProfileSlide")))
		{
			UGameplayStatics::PlaySound2D(this, Sfx, 0.68f, 1.08f);
		}
	}
	if (TxtRedHeader != nullptr)
	{
		const float A = FMath::Clamp((IntroElapsed - T.RedProfileStart) / 0.28f, 0.f, 1.f) * (1.f - ExitEased);
		TxtRedHeader->SetRenderOpacity(A);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		if (!RedCards[i].bPopulated || RedCards[i].RootBorder == nullptr) continue;
		const float StartT = T.RedProfileStart + i * 0.16f;
		const float InA = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((IntroElapsed - StartT) / 0.34f, 0.f, 1.f), 2.4f);
		const float SlideX = 460.f * (1.f - InA) + 480.f * ExitEased;
		RedCards[i].RootBorder->SetRenderTranslation(FVector2D(SlideX, 0.f));
		RedCards[i].RootBorder->SetRenderOpacity(InA * (1.f - ExitEased));
	}

	// Center VS Emblem (slams in right after Red Team appears)
	const float VSStart = T.RedProfileStart + 0.32f;
	if (IntroElapsed >= VSStart && !bPlayedVSSfx)
	{
		bPlayedVSSfx = true;
		if (USoundBase* Sfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Intro/S_Intro_VSImpact.S_Intro_VSImpact")))
		{
			UGameplayStatics::PlaySound2D(this, Sfx, 0.72f);
		}
	}
	if (ImgVSEmblem != nullptr)
	{
		const float VsIn = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((IntroElapsed - VSStart) / 0.26f, 0.f, 1.f), 2.6f);
		const float Scale = FMath::Lerp(1.85f, 1.0f, VsIn) * FMath::Lerp(1.0f, 0.75f, ExitEased);
		ImgVSEmblem->SetRenderScale(FVector2D(Scale, Scale));
		ImgVSEmblem->SetRenderOpacity(VsIn * (1.f - ExitEased));
	}

	// 4) Phase 07: PREPARE FOR COMBAT -> 3 -> 2 -> 1 -> BATTLE START
	if (CountdownContainer != nullptr && TxtPrepareLabel != nullptr && TxtCountdownMain != nullptr)
	{
		if (IntroElapsed < T.PrepareTextStart || IntroElapsed > T.HudFadeEnd + 0.35f)
		{
			CountdownContainer->SetVisibility(ESlateVisibility::Collapsed);
			return;
		}

		CountdownContainer->SetVisibility(ESlateVisibility::HitTestInvisible);

		int32 Stage = 0; // 0=Prepare, 3,2,1, 4=BattleStart
		float StageElapsed = 0.f;
		if (IntroElapsed >= T.BattleStartTime)
		{
			Stage = 4;
			StageElapsed = IntroElapsed - T.BattleStartTime;
		}
		else if (IntroElapsed >= T.CountdownStart)
		{
			const float Remaining = T.BattleStartTime - IntroElapsed;
			Stage = FMath::Clamp(FMath::CeilToInt(Remaining), 1, 3);
			StageElapsed = FMath::Fmod(IntroElapsed - T.CountdownStart, 1.0f);
		}
		else
		{
			Stage = 0;
			StageElapsed = IntroElapsed - T.PrepareTextStart;
		}

		if (Stage != LastCountdownStage)
		{
			LastCountdownStage = Stage;
			if (Stage == 0)
			{
				TxtPrepareLabel->SetText(FText::FromString(TEXT("전투 준비")));
				TxtCountdownMain->SetText(FText::GetEmpty());
			}
			else if (Stage >= 1 && Stage <= 3)
			{
				TxtPrepareLabel->SetText(FText::FromString(TEXT("전투 준비")));
				TxtCountdownMain->SetText(FText::FromString(FString::FromInt(Stage)));
				TxtCountdownMain->SetColorAndOpacity(FSlateColor(IntroUIStyle::TextLight));
				if (USoundBase* TickSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Intro/S_Intro_CountdownTick.S_Intro_CountdownTick")))
				{
					UGameplayStatics::PlaySound2D(this, TickSfx, 0.78f, (Stage == 1) ? 1.12f : 1.0f);
				}
			}
			else if (Stage == 4)
			{
				TxtPrepareLabel->SetText(FText::FromString(TEXT("적군 교전 개시")));
				TxtCountdownMain->SetText(FText::FromString(TEXT("전투 시작")));
				TxtCountdownMain->SetColorAndOpacity(FSlateColor(IntroUIStyle::BlueAccent));
				if (USoundBase* StartSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Intro/S_Intro_BattleStart.S_Intro_BattleStart")))
				{
					UGameplayStatics::PlaySound2D(this, StartSfx, 0.88f);
				}
			}
		}

		const float Punch = FMath::InterpEaseOut(1.55f, 1.0f, FMath::Clamp(StageElapsed / 0.24f, 0.f, 1.f), 2.5f);
		TxtCountdownMain->SetRenderScale(FVector2D(Punch, Punch));

		float ContainerAlpha = 1.f;
		if (Stage == 4)
		{
			const float FadeStart = FMath::Max(0.25f, (T.HudFadeEnd - T.BattleStartTime) * 0.55f);
			ContainerAlpha = 1.f - FMath::Clamp((StageElapsed - FadeStart) / 0.40f, 0.f, 1.f);
		}
		else if (Stage == 0)
		{
			ContainerAlpha = FMath::Clamp(StageElapsed / 0.22f, 0.f, 1.f);
		}
		CountdownContainer->SetRenderOpacity(ContainerAlpha);
	}
}

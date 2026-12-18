#include "TPSAOSHUD.h"

#include "ArmoryCatalog.h"
#include "CentralBoss.h"
#include "LobbyWidget.h"
#include "NeutralRobot.h"
#include "PlayerCombatComp.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "ProductionCore.h"
#include "RobotMinion.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "TacticalArmoryWidget.h"
#include "TacticalConsumableActor.h"
#include "TurretActor.h"
#include "Blueprint/UserWidget.h"
#include "CanvasItem.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void ATPSAOSHUD::BeginPlay()
{
	Super::BeginPlay();
	EnsureDelegatesBound();
	EnsureUIGraphicsLoaded();
	if (UWorld* World = GetWorld())
	{
		MinimapCaptureReadyTime = World->GetTimeSeconds() + 0.45f;
	}
}

void ATPSAOSHUD::CaptureMinimapRenderTargetOnce()
{
	UWorld* World = GetWorld();
	if (bMinimapRTCaptured || World == nullptr)
	{
		return;
	}
	if (World->GetTimeSeconds() < MinimapCaptureReadyTime)
	{
		return;
	}

	bMinimapRTCaptured = true;

	if (MinimapRenderTarget == nullptr)
	{
		MinimapRenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("RT_RuntimeMinimap"));
		if (MinimapRenderTarget != nullptr)
		{
			MinimapRenderTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
			MinimapRenderTarget->ClearColor = FLinearColor(0.03f, 0.05f, 0.08f, 1.f);
			MinimapRenderTarget->bAutoGenerateMips = false;
			MinimapRenderTarget->InitAutoFormat(1024, 1024);
			MinimapRenderTarget->UpdateResourceImmediate(true);
		}
	}

	if (MinimapRenderTarget == nullptr)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASceneCapture2D* CapActor = World->SpawnActor<ASceneCapture2D>(
		ASceneCapture2D::StaticClass(),
		FVector(0.f, 0.f, 14000.f),
		FRotator(-90.f, 0.f, 0.f),
		SpawnParams);

	if (CapActor != nullptr)
	{
		if (USceneCaptureComponent2D* CapComp = CapActor->GetCaptureComponent2D())
		{
			CapComp->ProjectionType = ECameraProjectionMode::Orthographic;
			CapComp->OrthoWidth = 18600.f;
			CapComp->TextureTarget = MinimapRenderTarget;
			CapComp->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
			CapComp->bCaptureEveryFrame = false;
			CapComp->bCaptureOnMovement = false;
			CapComp->bAlwaysPersistRenderingState = false;
			CapComp->ShowFlags.SetFog(false);
			CapComp->ShowFlags.SetAtmosphere(false);
			CapComp->ShowFlags.SetBloom(false);
			CapComp->ShowFlags.SetMotionBlur(false);
			CapComp->ShowFlags.SetVignette(false);

			// Hide dynamic gameplay actors so only static map terrain/roads/buildings are captured
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* Act = *It;
				if (Act == nullptr || Act == CapActor) continue;
				if (Act->IsA<ATPS_Player>() ||
					Act->IsA<ARobotMinion>() ||
					Act->IsA<ATurretActor>() ||
					Act->IsA<AProductionCore>() ||
					Act->IsA<ACentralBoss>() ||
					Act->IsA<ANeutralRobot>() ||
					Act->IsA<AExponentialHeightFog>())
				{
					CapComp->HideActorComponents(Act);
				}
			}

			CapComp->CaptureScene();
		}
		PendingMinimapCaptureActor = CapActor;
	}
}

void ATPSAOSHUD::EnsureUIGraphicsLoaded()
{
	if (bUIGraphicsLoaded)
	{
		return;
	}
	bUIGraphicsLoaded = true;

	auto LoadTex = [](const TCHAR* Path) -> UTexture2D*
	{
		return LoadObject<UTexture2D>(nullptr, Path);
	};

	MinimapTexture     = LoadTex(TEXT("/Game/UI/Minimap/T_BattleGround_Minimap.T_BattleGround_Minimap"));
	if (MinimapTexture == nullptr)
	{
		MinimapTexture = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Minimap_Tactical.T_UI_Minimap_Tactical"));
	}
	TexMinimapFrame    = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Minimap_Frame.T_UI_Minimap_Frame"));
	TexPanelHUD        = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Panel_HUD.T_UI_Panel_HUD"));
	TexPanelCompact    = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Panel_Compact.T_UI_Panel_Compact"));
	TexPanelBanner     = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Panel_Banner.T_UI_Panel_Banner"));
	TexIconCore        = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_Core.T_UI_Icon_Core"));
	TexIconTurret      = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_Turret.T_UI_Icon_Turret"));
	TexIconBoss        = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_Boss.T_UI_Icon_Boss"));
	TexIconNeutral     = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_Neutral.T_UI_Icon_Neutral"));
	TexIconPlayerArrow = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_PlayerArrow.T_UI_Icon_PlayerArrow"));
	TexIconKillSkull   = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_KillSkull.T_UI_Icon_KillSkull"));
	TexIconHeadshot    = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_Headshot.T_UI_Icon_Headshot"));
	TexIconOverload    = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_Overload.T_UI_Icon_Overload"));
	TexIconBarrier     = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Icon_Barrier.T_UI_Icon_Barrier"));
	TexWeaponAR        = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Weapon_AR.T_UI_Weapon_AR"));
	TexWeaponSniper    = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Weapon_Sniper.T_UI_Weapon_Sniper"));
	TexWeaponKnife     = LoadTex(TEXT("/Game/UI/Graphics/T_UI_Weapon_Knife.T_UI_Weapon_Knife"));
}

void ATPSAOSHUD::DrawIconCentered(UTexture2D* Tex, float CX, float CY, float Size, const FLinearColor& Tint)
{
	if (Canvas == nullptr || Tex == nullptr)
	{
		return;
	}
	DrawTexture(Tex, CX - Size * 0.5f, CY - Size * 0.5f, Size, Size, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent);
}

void ATPSAOSHUD::DrawRotatedIcon(UTexture2D* Tex, float CX, float CY, float Size, float AngleDeg, const FLinearColor& Tint)
{
	if (Canvas == nullptr || Tex == nullptr || Tex->GetResource() == nullptr)
	{
		return;
	}
	FCanvasTileItem Tile(FVector2D(CX - Size * 0.5f, CY - Size * 0.5f), Tex->GetResource(), FVector2D(Size, Size), Tint);
	Tile.BlendMode = SE_BLEND_Translucent;
	Tile.PivotPoint = FVector2D(0.5f, 0.5f);
	Tile.Rotation = FRotator(0.f, AngleDeg, 0.f);
	Canvas->DrawItem(Tile);
}

void ATPSAOSHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (NightVisionPromptRoot.IsValid() && GEngine != nullptr && GEngine->GameViewport != nullptr)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(NightVisionPromptRoot.ToSharedRef());
	}
	NightVisionPromptRoot.Reset();
	NightVisionPromptBox.Reset();
	NightVisionPromptText.Reset();
	Super::EndPlay(EndPlayReason);
}

void ATPSAOSHUD::EnsureDelegatesBound()
{
	if (!bGameStateBound && GetWorld() != nullptr)
	{
		if (ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
		{
			GS->OnMatchAnnouncement.AddDynamic(this, &ATPSAOSHUD::HandleMatchAnnouncement);
			GS->OnKillFeedReceived.AddDynamic(this, &ATPSAOSHUD::HandleKillFeedReceived);
			GS->OnSpecialKillBroadcast.AddDynamic(this, &ATPSAOSHUD::HandleSpecialKillBroadcast);
			bGameStateBound = true;
		}
	}

	if (GetOwningPawn() != nullptr)
	{
		if (ATPS_Player* Player = Cast<ATPS_Player>(GetOwningPawn()))
		{
			if (!bPlayerCombatBound && Player->playerCombatComponent != nullptr)
			{
				Player->playerCombatComponent->OnHitMarker.AddDynamic(this, &ATPSAOSHUD::HandleHitMarker);
				bPlayerCombatBound = true;
			}
			if (!bPlayerKillBound)
			{
				Player->OnKillConfirmed.AddDynamic(this, &ATPSAOSHUD::HandleKillConfirmed);
				bPlayerKillBound = true;
			}
		}
	}
}

void ATPSAOSHUD::HandleMatchAnnouncement(const FText& Message)
{
	LastAnnouncement = Message;
	if (GetWorld() != nullptr)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		AnnouncementExpireTime = Now + 4.5f;

		FFeedEntry Entry;
		Entry.Text = Message.ToString();
		Entry.ExpireTime = Now + 8.0f;
		CombatFeed.Add(Entry);
		if (CombatFeed.Num() > 4)
		{
			CombatFeed.RemoveAt(0);
		}
	}
}

void ATPSAOSHUD::HandleHitMarker(float DamageDealt, bool bIsHeadshot)
{
	LastHitDamage = DamageDealt;
	bLastHitHeadshot = bIsHeadshot;
	if (GetWorld() != nullptr)
	{
		HitMarkerExpireTime = GetWorld()->GetTimeSeconds() + (bIsHeadshot ? 0.48f : 0.32f);
	}
}

void ATPSAOSHUD::UpdateLobbyUI(EMatchPhase Phase)
{
	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr)
	{
		return;
	}

	if (Phase == EMatchPhase::Waiting)
	{
		if (LobbyWidget == nullptr)
		{
			LobbyWidget = CreateWidget<ULobbyWidget>(PC, ULobbyWidget::StaticClass());
			if (LobbyWidget != nullptr)
			{
				LobbyWidget->AddToViewport(100);
			}
		}

		if (!bLobbyInputActive && LobbyWidget != nullptr)
		{
			FInputModeUIOnly InputMode;
			InputMode.SetWidgetToFocus(LobbyWidget->TakeWidget());
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PC->SetInputMode(InputMode);
			PC->bShowMouseCursor = true;
			bLobbyInputActive = true;
		}
	}
	else
	{
		if (LobbyWidget != nullptr)
		{
			LobbyWidget->RemoveFromParent();
			LobbyWidget = nullptr;
		}

		if (bLobbyInputActive)
		{
			PC->SetInputMode(FInputModeGameOnly());
			PC->bShowMouseCursor = false;
			bLobbyInputActive = false;
		}
	}
}

void ATPSAOSHUD::UpdateNightVisionPromptUI()
{
	if (GetWorld() == nullptr || GEngine == nullptr || GEngine->GameViewport == nullptr)
	{
		return;
	}

	const ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>();
	const ATPS_Player* LocalPlayer = Cast<ATPS_Player>(GetOwningPawn());
	const bool bNightRecommended = (GS != nullptr) && GS->IsNightVisionRecommended();
	const bool bNVGActive = (LocalPlayer != nullptr) && LocalPlayer->IsNightVisionActive();

	if (!bNightRecommended && !bNVGActive)
	{
		if (NightVisionPromptBox.IsValid())
		{
			NightVisionPromptBox->SetVisibility(EVisibility::Collapsed);
		}
		return;
	}

	if (!NightVisionPromptRoot.IsValid())
	{
		SAssignNew(NightVisionPromptRoot, SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 74.f, 0.f, 0.f))
		[
			SAssignNew(NightVisionPromptBox, SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.02f, 0.08f, 0.03f, 0.84f))
			.Padding(FMargin(22.f, 10.f))
			[
				SAssignNew(NightVisionPromptText, STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
				.ColorAndOpacity(FLinearColor(0.28f, 1.0f, 0.42f, 1.0f))
				.Justification(ETextJustify::Center)
			]
		];

		GEngine->GameViewport->AddViewportWidgetContent(NightVisionPromptRoot.ToSharedRef(), 50);
	}

	if (NightVisionPromptBox.IsValid() && NightVisionPromptText.IsValid())
	{
		NightVisionPromptBox->SetVisibility(EVisibility::HitTestInvisible);
		if (bNVGActive)
		{
			NightVisionPromptBox->SetBorderBackgroundColor(FLinearColor(0.02f, 0.12f, 0.04f, 0.65f));
			NightVisionPromptText->SetColorAndOpacity(FLinearColor(0.35f, 1.0f, 0.45f, 0.92f));
			NightVisionPromptText->SetText(FText::FromString(TEXT("야간·열화상 투시경 활성화됨  [N] 해제")));
		}
		else
		{
			const float Pulse = 0.72f + 0.28f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.5f);
			NightVisionPromptBox->SetBorderBackgroundColor(FLinearColor(0.02f, 0.08f, 0.03f, 0.84f * Pulse));
			NightVisionPromptText->SetColorAndOpacity(FLinearColor(0.30f, 1.0f, 0.45f, 1.0f));
			NightVisionPromptText->SetText(FText::FromString(TEXT("N을 눌러서 야간·열화상 투시경을 활성화하세요")));
		}
	}
}

void ATPSAOSHUD::DrawHUD()
{
	Super::DrawHUD();

	if (Canvas == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	EnsureDelegatesBound();

	if (ATPSAOSGameState* GSCheck = GetWorld()->GetGameState<ATPSAOSGameState>())
	{
		UpdateLobbyUI(GSCheck->MatchPhase);
		if (GSCheck->MatchPhase == EMatchPhase::Waiting || GSCheck->IsPreBattleIntroActive())
		{
			bScoreboardVisibleThisFrame = false;
			if (NightVisionPromptBox.IsValid())
			{
				NightVisionPromptBox->SetVisibility(EVisibility::Collapsed);
			}
			return;
		}

		// Match-End Core Destruction Cinematic HUD mode:
		// Hide ALL combat UI cleanly and reveal un-inverted VICTORY/DEFEAT only after full-screen inversion completes!
		if (GSCheck->bEndCinematicActive)
		{
			// Clear any active kill popups / banners so they never obstruct the match-end cinematic
			KillHitmarkerExpireTime = -10.f;
			KillConfirmExpireTime = -10.f;
			SpecialBannerExpireTime = -10.f;
			SpecialBannerQueue.Empty();
			if (NightVisionPromptBox.IsValid())
			{
				NightVisionPromptBox->SetVisibility(EVisibility::Collapsed);
			}

			const float W = Canvas->SizeX;
			const float H = Canvas->SizeY;
			const float Elapsed = GSCheck->GetEndCinematicElapsed();
			UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

			// Smooth cinematic letterbox bars during 0.0 .. 0.85s
			const float BarAlpha = FMath::Clamp(Elapsed / 0.85f, 0.f, 1.f);
			const float BarH = 54.f * BarAlpha;
			DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.92f * BarAlpha), 0.f, 0.f, W, BarH);
			DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.92f * BarAlpha), 0.f, H - BarH, W, BarH);

			// Delay VICTORY / DEFEAT reveal until full-screen color inversion finishes
			if (GSCheck->IsEndCinematicResultReady())
			{
				ETeamType LocalTeam = ETeamType::Blue;
				if (const APawn* P = GetOwningPawn())
				{
					LocalTeam = TPSAOSTeamUtils::GetActorTeam(P);
				}
				else if (const APlayerController* PC = GetOwningPlayerController())
				{
					if (const ATPSAOSPlayerState* PS = PC->GetPlayerState<ATPSAOSPlayerState>())
					{
						LocalTeam = PS->Team;
					}
				}

				const bool bIsDraw = (GSCheck->WinningTeam != ETeamType::Blue && GSCheck->WinningTeam != ETeamType::Red);
				const bool bLocalWon = (!bIsDraw && GSCheck->WinningTeam == LocalTeam);

				if (!bPlayedMatchEndSting)
				{
					bPlayedMatchEndSting = true;
					TPSAOSFeel::PlayMatchOutcomeSting(GetWorld(), bLocalWon);
				}

				const float SinceReveal = FMath::Max(0.f, Elapsed - GSCheck->ResultUIDelay);
				const float AnimT = FMath::Clamp(SinceReveal / 0.28f, 0.f, 1.f);
				const float EaseAlpha = FMath::SmoothStep(0.f, 1.f, AnimT);
				const float UIAlpha = FMath::Lerp(0.45f, 1.0f, EaseAlpha);
				const float TextScale = FMath::Lerp(1.20f, 1.0f, EaseAlpha);

				const FString MainTitle = bIsDraw ? TEXT("무승부") : (bLocalWon ? TEXT("승리") : TEXT("패배"));
				const FString SubTitle = (GSCheck->WinningTeam == ETeamType::Blue)
					? TEXT("블루팀이 적 본진을 제압했습니다")
					: ((GSCheck->WinningTeam == ETeamType::Red) ? TEXT("레드팀이 적 본진을 제압했습니다") : TEXT("전투가 종료되었습니다"));

				const FLinearColor AccentCol = bIsDraw
					? FLinearColor(1.0f, 0.84f, 0.28f, UIAlpha)
					: (bLocalWon ? FLinearColor(0.20f, 0.82f, 1.0f, UIAlpha) : FLinearColor(1.0f, 0.24f, 0.20f, UIAlpha));

				const float BoxW = 580.f * FMath::Lerp(0.92f, 1.0f, EaseAlpha);
				const float BoxH = 156.f * FMath::Lerp(0.92f, 1.0f, EaseAlpha);
				const float BoxX = W * 0.5f - BoxW * 0.5f;
				const float BoxY = H * 0.34f;

				DrawBorderedBox(BoxX, BoxY, BoxW, BoxH, FLinearColor(0.02f, 0.04f, 0.08f, 0.90f * UIAlpha), AccentCol, 2.8f);
				DrawRect(AccentCol, BoxX + 18.f, BoxY + 12.f, BoxW - 36.f, 3.f);

				float TW = 0.f, TH = 0.f;
				GetTextSize(MainTitle, TW, TH, Font, 2.5f * TextScale);
				DrawText(MainTitle, AccentCol, W * 0.5f - TW * 0.5f, BoxY + 26.f, Font, 2.5f * TextScale);

				float SW = 0.f, SH = 0.f;
				GetTextSize(SubTitle, SW, SH, Font, 1.05f);
				DrawText(SubTitle, FLinearColor(0.92f, 0.95f, 1.0f, 0.96f * UIAlpha), W * 0.5f - SW * 0.5f, BoxY + 86.f, Font, 1.05f);

				const FString ScoreLine = FString::Printf(TEXT("최종 킬 스코어   블루 %d  -  %d 레드"), GSCheck->BlueKills, GSCheck->RedKills);
				float KW = 0.f, KH = 0.f;
				GetTextSize(ScoreLine, KW, KH, Font, 1.0f);
				DrawText(ScoreLine, FLinearColor(0.80f, 0.88f, 0.96f, 0.92f * UIAlpha), W * 0.5f - KW * 0.5f, BoxY + 116.f, Font, 1.0f);

				// Enable Hold-[TAB] scoreboard after 5.0s
				if (Elapsed >= 5.0f)
				{
					APlayerController* PC = GetOwningPlayerController();
					const bool bTabHeld = (PC != nullptr && PC->IsInputKeyDown(EKeys::Tab));
					bScoreboardVisibleThisFrame = bForceShowScoreboard || bTabHeld;
					if (bScoreboardVisibleThisFrame)
					{
						DrawTabScoreboard();
					}
					else
					{
						const FString TabHint = TEXT("[TAB] 키를 길게 눌러 상세 전적 확인");
						float HW = 0.f, HH = 0.f;
						GetTextSize(TabHint, HW, HH, Font, 0.92f);
						DrawText(TabHint, FLinearColor(0.75f, 0.84f, 0.94f, 0.85f), W * 0.5f - HW * 0.5f, BoxY + BoxH + 16.f, Font, 0.92f);
					}
				}
			}
			else
			{
				bScoreboardVisibleThisFrame = false;
			}
			return;
		}
	}

	UpdateNightVisionPromptUI();

	// 0) World-space projected overhead Health Bars (Minions on damage, Turrets/Boss/Players/Cores always)
	DrawWorldHealthBars();

	// 0.5) Radial sprint / dash speed lines around viewport edges (drawn behind HUD panels)
	DrawSprintSpeedLines();

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float Now = GetWorld()->GetTimeSeconds();
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

	// 1) Top Center: Core HP, Timer, Kills, Buffs
	if (ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
	{
		const float ElapsedTime = FMath::Max(0.f, GS->MatchElapsedTime);
		const int32 Mins = FMath::FloorToInt(ElapsedTime / 60.f);
		const int32 Secs = FMath::FloorToInt(FMath::Fmod(ElapsedTime, 60.f));

		const FString TopBar = FString::Printf(
			TEXT("블루 본부 %.0f%%  [%d]   |   %02d:%02d   |   [%d]  레드 본부 %.0f%%"),
			GS->BlueCoreHPRatio * 100.f,
			GS->BlueKills,
			Mins,
			Secs,
			GS->RedKills,
			GS->RedCoreHPRatio * 100.f
		);

		DrawBorderedBox(W * 0.5f - 285.f, 14.f, 570.f, 38.f, FLinearColor(0.03f, 0.05f, 0.09f, 0.78f), FLinearColor(0.28f, 0.58f, 0.85f, 0.85f), 1.5f);
		DrawText(TopBar, FLinearColor::White, W * 0.5f - 252.f, 24.f, Font, 1.15f);

		DrawBossHealthBar();

		if (GS->BlueWaveBuffRemaining > 0.f || GS->RedWaveBuffRemaining > 0.f)
		{
			const FString BuffStr = (GS->BlueWaveBuffRemaining > 0.f)
				? FString::Printf(TEXT("블루팀 타이탄 버프: %.0f초"), GS->BlueWaveBuffRemaining)
				: FString::Printf(TEXT("레드팀 타이탄 버프: %.0f초"), GS->RedWaveBuffRemaining);
			DrawText(BuffStr, FLinearColor::Yellow, W * 0.5f - 95.f, 94.f, Font, 1.05f);
		}

		if (GS->MatchPhase == EMatchPhase::Ended)
		{
			const ATPS_Player* LocalPlayer = Cast<ATPS_Player>(GetOwningPawn());
			const ETeamType LocalTeam = LocalPlayer ? TPSAOSTeamUtils::GetActorTeam(LocalPlayer) : ETeamType::Blue;
			const bool bLocalWon = (GS->WinningTeam == LocalTeam);
			if (!bPlayedMatchEndSting)
			{
				bPlayedMatchEndSting = true;
				TPSAOSFeel::PlayMatchOutcomeSting(GetWorld(), bLocalWon);
			}

			const FString WinStr = (GS->WinningTeam == ETeamType::Blue)
				? TEXT("블루팀 승리")
				: ((GS->WinningTeam == ETeamType::Red) ? TEXT("레드팀 승리") : TEXT("무승부"));
			const FLinearColor AccentCol = (GS->WinningTeam == ETeamType::Blue)
				? FLinearColor(0.18f, 0.72f, 1.0f, 1.f)
				: ((GS->WinningTeam == ETeamType::Red) ? FLinearColor(1.0f, 0.28f, 0.22f, 1.f) : FLinearColor(1.0f, 0.82f, 0.25f, 1.f));
			DrawBorderedBox(W * 0.5f - 260.f, H * 0.32f, 520.f, 108.f, FLinearColor(0.03f, 0.05f, 0.09f, 0.88f), AccentCol, 2.5f);
			DrawText(WinStr, AccentCol, W * 0.5f - 115.f, H * 0.32f + 18.f, Font, 1.85f);
			const FString ScoreLine = FString::Printf(TEXT("최종 킬 스코어  블루 %d  -  %d 레드   |   [TAB] 전적 확인"), GS->BlueKills, GS->RedKills);
			DrawText(ScoreLine, FLinearColor(0.85f, 0.90f, 0.96f, 0.95f), W * 0.5f - 210.f, H * 0.32f + 70.f, Font, 0.98f);
		}
		else
		{
			bPlayedMatchEndSting = false;
		}
	}

	// Directional damage indicator & low-HP vignette
	DrawDamageFeedback();

	// Dedicated Kill Confirmation (Crimson Kill Hitmarker + ELIMINATED + XP) & Special Kill Banner Queue
	DrawKillConfirmation();
	DrawSpecialKillBanner();

	// Announcement banner
	if (Now < AnnouncementExpireTime && !LastAnnouncement.IsEmpty())
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), W * 0.5f - 260.f, 88.f, 520.f, 32.f);
		DrawText(LastAnnouncement.ToString(), FLinearColor::Yellow, W * 0.5f - 240.f, 94.f, Font, 1.05f);
	}

	// 2) Hitmarker at screen center (Overwatch-style bold double-X red pop for headshots)
	if (Now < HitMarkerExpireTime)
	{
		const float CX = W * 0.5f;
		const float CY = H * 0.5f;
		const float TotalDur = bLastHitHeadshot ? 0.48f : 0.32f;
		const float LifeFrac = FMath::Clamp((HitMarkerExpireTime - Now) / TotalDur, 0.f, 1.f);
		const float Alpha = FMath::Clamp(LifeFrac * 1.4f, 0.f, 1.f);

		if (bLastHitHeadshot)
		{
			const float Pop = 1.0f + 0.38f * (LifeFrac * LifeFrac);
			const float In1 = 7.f * Pop;
			const float Out1 = 22.f * Pop;
			const float In2 = 25.f * Pop;
			const float Out2 = 31.f * Pop;

			const FLinearColor ShadowCol(0.f, 0.f, 0.f, 0.75f * Alpha);
			const FLinearColor MainRed(1.0f, 0.08f, 0.06f, Alpha);
			const FLinearColor OuterRed(1.0f, 0.28f, 0.12f, 0.92f * Alpha);

			// Bold primary red X with dark drop shadow
			const float Dirs[4][2] = { { -1.f, -1.f }, { 1.f, -1.f }, { -1.f, 1.f }, { 1.f, 1.f } };
			for (int32 i = 0; i < 4; ++i)
			{
				const float DX = Dirs[i][0];
				const float DY = Dirs[i][1];
				DrawLine(CX + DX * Out1 + 1.5f, CY + DY * Out1 + 1.5f, CX + DX * In1 + 1.5f, CY + DY * In1 + 1.5f, ShadowCol, 5.0f);
				DrawLine(CX + DX * Out1, CY + DY * Out1, CX + DX * In1, CY + DY * In1, MainRed, 4.0f);
				// Overwatch-style outer accent ticks
				DrawLine(CX + DX * Out2, CY + DY * Out2, CX + DX * In2, CY + DY * In2, OuterRed, 2.6f);
			}

			// Large bold red damage readout with shadow
			const FString DmgStr = FString::Printf(TEXT("%.0f!"), LastHitDamage);
			const float TextScale = 1.65f * (0.95f + 0.18f * LifeFrac);
			DrawText(DmgStr, ShadowCol, CX + 28.f + 1.5f, CY - 24.f + 1.5f, Font, TextScale);
			DrawText(DmgStr, MainRed, CX + 28.f, CY - 24.f, Font, TextScale);
		}
		else
		{
			const FLinearColor WhiteCol(1.f, 1.f, 1.f, Alpha);
			DrawLine(CX - 11.f, CY - 11.f, CX - 4.f, CY - 4.f, WhiteCol, 2.2f);
			DrawLine(CX + 11.f, CY - 11.f, CX + 4.f, CY - 4.f, WhiteCol, 2.2f);
			DrawLine(CX - 11.f, CY + 11.f, CX - 4.f, CY + 4.f, WhiteCol, 2.2f);
			DrawLine(CX + 11.f, CY + 11.f, CX + 4.f, CY + 4.f, WhiteCol, 2.2f);
			DrawText(FString::Printf(TEXT("%.0f"), LastHitDamage), WhiteCol, CX + 15.f, CY - 12.f, Font, 1.1f);
		}
	}

	ATPS_Player* Player = Cast<ATPS_Player>(GetOwningPawn());
	if (Player == nullptr)
	{
		return;
	}

	// 3) Bottom Left: Level, HP, XP, Trait Selection
	if (UPlayerStatComp* Stat = Player->playerStatComponent)
	{
		const float BoxX = 28.f;
		const float BoxY = H - 122.f;
		if (TexPanelHUD != nullptr)
		{
			DrawTexture(TexPanelHUD, BoxX - 4.f, BoxY - 4.f, 286.f, 102.f, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.94f), BLEND_Translucent);
		}
		else
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), BoxX, BoxY, 270.f, 92.f);
		}

		const FString TeamTag = (TPSAOSTeamUtils::GetActorTeam(Player) == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED");
		const float CurShield = Stat->GetCurrentShield();
		const FString HPHeader = (CurShield > 0.1f)
			? FString::Printf(TEXT("[%s] Lv.%d   HP %.0f / %.0f  (+%.0f)"), *TeamTag, Stat->GetLevel(), Stat->GetCurrentHP(), Stat->GetMaxHP(), CurShield)
			: FString::Printf(TEXT("[%s] Lv.%d   HP %.0f / %.0f"), *TeamTag, Stat->GetLevel(), Stat->GetCurrentHP(), Stat->GetMaxHP());
		DrawText(HPHeader, FLinearColor::White, BoxX + 14.f, BoxY + 10.f, Font, 1.05f);

		// HP bar + Barrier shield bar overlay
		DrawRect(FLinearColor(0.10f, 0.14f, 0.20f, 0.92f), BoxX + 14.f, BoxY + 34.f, 248.f, 14.f);
		DrawRect(FLinearColor(0.15f, 0.88f, 0.34f, 0.96f), BoxX + 14.f, BoxY + 34.f, 248.f * Stat->GetHealthRatio(), 14.f);
		if (CurShield > 0.1f && Stat->GetMaxHP() > 0.f)
		{
			const float ShieldBarW = FMath::Clamp(248.f * (CurShield / Stat->GetMaxHP()), 0.f, 248.f);
			DrawRect(FLinearColor(0.20f, 0.82f, 1.0f, 0.95f), BoxX + 14.f, BoxY + 34.f, ShieldBarW, 5.f);
		}

		// Active Neutral Robot Buffs above HP box (with SF UI panel + buff icons)
		float BuffY = BoxY - 34.f;
		if (Stat->GetPendingTraitPoints() > 0)
		{
			BuffY -= 44.f;
		}
		if (Stat->HasOverloadBuff())
		{
			if (TexPanelCompact != nullptr)
			{
				DrawTexture(TexPanelCompact, BoxX - 2.f, BuffY - 2.f, 280.f, 30.f, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.0f, 0.55f, 0.25f, 0.92f), BLEND_Translucent);
			}
			else
			{
				DrawRect(FLinearColor(0.35f, 0.06f, 0.04f, 0.78f), BoxX, BuffY, 270.f, 24.f);
			}
			DrawIconCentered(TexIconOverload, BoxX + 16.f, BuffY + 13.f, 20.f, FLinearColor(1.0f, 0.72f, 0.25f, 1.f));
			DrawText(FString::Printf(TEXT("OVERLOAD  +30%% AS   (%.1fs)"), Stat->GetOverloadBuffRemaining()),
			         FLinearColor(1.0f, 0.65f, 0.30f, 1.f), BoxX + 30.f, BuffY + 5.f, Font, 0.92f);
			BuffY -= 32.f;
		}
		if (Stat->HasBarrierBuff())
		{
			if (TexPanelCompact != nullptr)
			{
				DrawTexture(TexPanelCompact, BoxX - 2.f, BuffY - 2.f, 280.f, 30.f, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.35f, 0.88f, 1.0f, 0.92f), BLEND_Translucent);
			}
			else
			{
				DrawRect(FLinearColor(0.04f, 0.18f, 0.35f, 0.78f), BoxX, BuffY, 270.f, 24.f);
			}
			DrawIconCentered(TexIconBarrier, BoxX + 16.f, BuffY + 13.f, 20.f, FLinearColor(0.38f, 0.92f, 1.0f, 1.f));
			const FString BarrierStr = Stat->HasActiveBarrierShield()
				? FString::Printf(TEXT("BARRIER  SHIELD %.0f/%.0f  (%.1fs)"), Stat->GetCurrentShield(), Stat->GetMaxShield(), Stat->GetBarrierBuffRemaining())
				: FString::Printf(TEXT("BARRIER  RECHARGE %.1fs  (%.1fs)"), Stat->GetBarrierRechargeRemaining(), Stat->GetBarrierBuffRemaining());
			DrawText(BarrierStr, FLinearColor(0.45f, 0.90f, 1.0f, 1.f), BoxX + 30.f, BuffY + 5.f, Font, 0.90f);
		}

		// XP bar (per-level progress + current ATK/AS stat bonus)
		const int32 LevelStartXP = Stat->GetCurrentLevelStartXP();
		const int32 NextXP = Stat->GetNextLevelXP();
		const bool bIsMaxLevel = (Stat->GetLevel() >= Stat->MaxLevel);
		const int32 LevelXPProgress = FMath::Max(0, Stat->GetCurrentXP() - LevelStartXP);
		const int32 LevelXPRequired = FMath::Max(1, NextXP - LevelStartXP);
		const float XPRatio = bIsMaxLevel ? 1.f : FMath::Clamp(static_cast<float>(LevelXPProgress) / LevelXPRequired, 0.f, 1.f);
		const int32 AtkBonusPct = FMath::RoundToInt((Stat->GetDamageMultiplier() - 1.f) * 100.f);
		const FString XPLabel = bIsMaxLevel
			? FString::Printf(TEXT("MAX LEVEL   (ATK +%d%%)"), AtkBonusPct)
			: FString::Printf(TEXT("XP %d / %d   (ATK +%d%%)"), LevelXPProgress, LevelXPRequired, AtkBonusPct);
		DrawText(XPLabel, FLinearColor(0.75f, 0.9f, 1.f, 1.f), BoxX + 12.f, BoxY + 54.f, Font, 0.92f);
		DrawRect(FLinearColor(0.2f, 0.2f, 0.2f, 0.9f), BoxX + 12.f, BoxY + 74.f, 246.f, 8.f);
		DrawRect(FLinearColor(0.2f, 0.65f, 1.f, 0.95f), BoxX + 12.f, BoxY + 74.f, 246.f * XPRatio, 8.f);

		// Trait selection prompt
		if (Stat->GetPendingTraitPoints() > 0)
		{
			DrawRect(FLinearColor(0.1f, 0.1f, 0.2f, 0.8f), BoxX, BoxY - 42.f, 430.f, 34.f);
			DrawText(TEXT("TRAIT READY!  [F1] Firepower +10%  [F2] Dash CD -20%  [F3] MaxHP +15%"),
			         FLinearColor::Yellow, BoxX + 10.f, BoxY - 33.f, Font, 0.95f);
		}

		// Respawn overlay if dead
		if (Stat->IsDead())
		{
			float RespawnRem = 0.f;
			if (ATPSAOSPlayerState* PS = Player->GetPlayerState<ATPSAOSPlayerState>())
			{
				RespawnRem = PS->RespawnTimeRemaining;
			}
			DrawRect(FLinearColor(0.3f, 0.f, 0.f, 0.65f), W * 0.5f - 160.f, H * 0.5f - 30.f, 320.f, 60.f);
			DrawText(FString::Printf(TEXT("RESPAWNING IN %.1fs"), RespawnRem), FLinearColor::White, W * 0.5f - 110.f, H * 0.5f - 10.f, Font, 1.3f);
		}
	}

	// 4) Bottom Center: Dash Cooldown & Move State
	if (UPlayerMovementComp* Move = Player->playerMovementComponent)
	{
		const float CX = W * 0.5f - 102.f;
		const float CY = H - 74.f;
		const float DashRem = Move->GetDashCooldownRemaining();
		if (TexPanelCompact != nullptr)
		{
			const FLinearColor PanelTint = (DashRem <= 0.01f)
				? FLinearColor(0.85f, 1.0f, 1.0f, 0.94f)
				: FLinearColor(0.65f, 0.72f, 0.82f, 0.85f);
			DrawTexture(TexPanelCompact, CX, CY, 204.f, 52.f, 0.f, 0.f, 1.f, 1.f, PanelTint, BLEND_Translucent);
		}
		else
		{
			const FLinearColor DashBorder = (DashRem <= 0.01f)
				? FLinearColor(0.22f, 0.88f, 0.92f, 0.85f)
				: FLinearColor(0.35f, 0.42f, 0.52f, 0.70f);
			DrawBorderedBox(CX, CY, 204.f, 52.f, FLinearColor(0.03f, 0.05f, 0.09f, 0.74f), DashBorder, 1.4f);
		}

		const FString DashStr = (DashRem <= 0.01f) ? TEXT("대시 [ALT]  준비됨") : FString::Printf(TEXT("대시 [ALT]  %.1f초"), DashRem);
		DrawText(DashStr, (DashRem <= 0.01f) ? FLinearColor(0.35f, 0.98f, 0.82f, 1.f) : FLinearColor(1.0f, 0.82f, 0.28f, 1.f), CX + 18.f, CY + 9.f, Font, 0.95f);
		DrawRect(FLinearColor(0.10f, 0.15f, 0.22f, 0.92f), CX + 18.f, CY + 33.f, 168.f, 8.f);
		DrawRect(FLinearColor(0.22f, 0.88f, 0.95f, 0.95f), CX + 18.f, CY + 33.f, 168.f * (1.f - Move->GetDashCooldownRatio()), 8.f);
	}

	// 5) Bottom Right: 3-Slot Weapon Strip + Active Weapon Silhouette & Ammo
	if (UPlayerCombatComp* Combat = Player->playerCombatComponent)
	{
		const float RX = W - 284.f;
		const float RY = H - 114.f;
		const int32 ActiveSlot = Combat->GetActiveSlotIndex();

		// 3-slot quick strip with dynamically resolved weapon silhouette mini-icons
		auto ResolveSlotIcon = [](const FString& Path) -> UTexture2D*
		{
			return Path.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Path);
		};
		UTexture2D* PrimaryIcon = Combat->IsWeaponSlotEmpty(0) ? nullptr : TexWeaponAR;
		UTexture2D* SecondaryIcon = ResolveSlotIcon(TEXT("/Game/UI/Armory/T_Armory_Wep_Pistol.T_Armory_Wep_Pistol"));
		if (SecondaryIcon == nullptr) SecondaryIcon = TexWeaponAR;
		if (const ATPSAOSPlayerState* PS = Player->GetPlayerState<ATPSAOSPlayerState>())
		{
			if (!PS->EquippedPrimaryItemId.IsNone())
			{
				if (const FArmoryCatalogItem* PrimItem = FArmoryCatalog::FindItemById(PS->EquippedPrimaryItemId))
				{
					if (UTexture2D* DynTex = ResolveSlotIcon(PrimItem->IconPath)) PrimaryIcon = DynTex;
				}
			}
			else
			{
				PrimaryIcon = nullptr;
			}
			if (const FArmoryCatalogItem* SecItem = FArmoryCatalog::FindItemById(PS->EquippedSecondaryItemId))
			{
				if (UTexture2D* DynTex = ResolveSlotIcon(SecItem->IconPath)) SecondaryIcon = DynTex;
			}
		}
		UTexture2D* SlotIcons[3] = { PrimaryIcon, SecondaryIcon, TexWeaponKnife };
		static const TCHAR* SlotNums[3] = { TEXT("1"), TEXT("2"), TEXT("3") };
		for (int32 s = 0; s < 3; ++s)
		{
			const float ChipW = 82.f;
			const float ChipH = 28.f;
			const float ChipX = RX + s * (ChipW + 5.f);
			const float ChipY = RY - 33.f;
			const bool bSel = (s == ActiveSlot);
			if (TexPanelCompact != nullptr)
			{
				DrawTexture(TexPanelCompact, ChipX, ChipY, ChipW, ChipH, 0.f, 0.f, 1.f, 1.f,
				            bSel ? FLinearColor(0.45f, 0.92f, 1.0f, 0.98f) : FLinearColor(0.55f, 0.62f, 0.72f, 0.72f), BLEND_Translucent);
			}
			else
			{
				DrawBorderedBox(ChipX, ChipY, ChipW, ChipH,
				                bSel ? FLinearColor(0.10f, 0.32f, 0.50f, 0.92f) : FLinearColor(0.03f, 0.05f, 0.09f, 0.68f),
				                bSel ? FLinearColor(0.32f, 0.88f, 1.0f, 0.95f) : FLinearColor(0.24f, 0.30f, 0.40f, 0.65f),
				                bSel ? 1.6f : 1.0f);
			}
			DrawText(SlotNums[s], bSel ? FLinearColor(0.40f, 0.95f, 1.0f, 1.f) : FLinearColor(0.65f, 0.72f, 0.82f, 0.85f), ChipX + 7.f, ChipY + 5.f, Font, 0.86f);
			if (SlotIcons[s] != nullptr)
			{
				DrawTexture(SlotIcons[s], ChipX + 20.f, ChipY + 3.f, 56.f, 21.f, 0.f, 0.f, 1.f, 1.f,
				            bSel ? FLinearColor(1.f, 1.f, 1.f, 0.98f) : FLinearColor(0.75f, 0.82f, 0.90f, 0.65f), BLEND_Translucent);
			}
		}

		if (TexPanelHUD != nullptr)
		{
			DrawTexture(TexPanelHUD, RX - 4.f, RY - 4.f, 266.f, 94.f, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.94f), BLEND_Translucent);
		}
		else
		{
			DrawBorderedBox(RX, RY, 258.f, 86.f, FLinearColor(0.03f, 0.05f, 0.09f, 0.76f), FLinearColor(0.28f, 0.58f, 0.85f, 0.82f), 1.5f);
		}

		const FWeaponData Weapon = Combat->GetActiveWeaponData();
		const int32 SlotNum = ActiveSlot + 1;
		DrawText(FString::Printf(TEXT("[%d] %s"), SlotNum, *Weapon.WeaponName.ToString()), FLinearColor::White, RX + 14.f, RY + 8.f, Font, 1.02f);

		UTexture2D* ActiveWeaponTex = (ActiveSlot >= 0 && ActiveSlot < 3) ? SlotIcons[ActiveSlot] : TexWeaponAR;
		if (ActiveWeaponTex != nullptr)
		{
			DrawTexture(ActiveWeaponTex, RX + 142.f, RY + 18.f, 106.f, 40.f, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.82f, 0.95f, 1.0f, 0.92f), BLEND_Translucent);
		}

		FString AmmoStr;
		if (Weapon.bIsMelee)
		{
			AmmoStr = TEXT("MELEE // READY");
		}
		else if (Combat->IsReloading())
		{
			AmmoStr = TEXT("RELOADING...");
		}
		else
		{
			AmmoStr = FString::Printf(TEXT("%d / %d  [R]"), Combat->GetCurrentAmmo(), Combat->GetMaxAmmo());
		}
		DrawText(AmmoStr, Combat->IsReloading() ? FLinearColor(1.0f, 0.82f, 0.25f, 1.f) : FLinearColor(0.45f, 0.94f, 1.f, 1.f), RX + 14.f, RY + 54.f, Font, 1.10f);
	}

	// 6) Top-right Tactical Minimap, Combat Feed & Hold-[TAB] Scoreboard overlay
	APlayerController* PC = GetOwningPlayerController();
	const bool bTabHeld = (PC != nullptr && PC->IsInputKeyDown(EKeys::Tab));
	bScoreboardVisibleThisFrame = bForceShowScoreboard || bTabHeld;

	if (!bScoreboardVisibleThisFrame)
	{
		DrawBorderedBox(W - 242.f, 14.f, 224.f, 26.f, FLinearColor(0.03f, 0.05f, 0.09f, 0.78f), FLinearColor(0.26f, 0.56f, 0.84f, 0.85f), 1.2f);
		DrawText(TEXT("SECTOR-09  //  [TAB] STATS"), FLinearColor(0.84f, 0.92f, 1.0f, 0.95f), W - 228.f, 19.f, Font, 0.86f);
		DrawTacticalMinimap();
		DrawCombatFeed();
		if (ATPSAOSGameState* ArmoryGS = GetWorld()->GetGameState<ATPSAOSGameState>())
		{
			HandleArmoryAndConsumableInputs(Player, ArmoryGS);
			DrawArmoryCreditAndConsumableHUD(Player, ArmoryGS, Font, W, H);
		}
	}
	else
	{
		DrawTabScoreboard();
	}
}

void ATPSAOSHUD::DrawSprintSpeedLines()
{
	if (!bEnableSprintSpeedLines || Canvas == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	const ATPS_Player* Player = Cast<ATPS_Player>(GetOwningPawn());
	if (Player == nullptr)
	{
		return;
	}

	const float Intensity = Player->GetSprintEffectIntensity();
	if (Intensity <= 0.02f)
	{
		return;
	}

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float CX = W * 0.5f;
	const float CY = H * 0.5f;
	const float RX = W * 0.54f;
	const float RY = H * 0.54f;
	const float Now = GetWorld()->GetTimeSeconds();

	const float ClampedAlphaScale = FMath::Clamp(Intensity, 0.f, 1.35f);
	const bool bDashSurge = (Intensity > 1.02f);
	const int32 NumLines = FMath::Clamp(SpeedLineCount, 8, 96);

	TArray<FCanvasUVTri> Triangles;
	Triangles.Reserve(NumLines);

	for (int32 i = 0; i < NumLines; ++i)
	{
		// Deterministic pseudo-random variation per ray (zero per-ray heap allocations)
		const float HashA = FMath::Frac(FMath::Sin(static_cast<float>(i) * 12.9898f + 1.23f) * 43758.5453f);
		const float HashB = FMath::Frac(FMath::Sin(static_cast<float>(i) * 78.233f + 4.56f) * 24634.6345f);
		const float HashC = FMath::Frac(FMath::Sin(static_cast<float>(i) * 39.425f + 7.89f) * 19341.7321f);

		// Gentle outward streaming cycle along the far viewport perimeter
		const float StreamRate = (bDashSurge ? 5.0f : 3.4f) + HashA * 1.6f;
		const float Cycle = FMath::Frac(Now * StreamRate + HashB);
		const float Pulse = FMath::Sin(Cycle * PI); // 0 -> 1 -> 0 smooth fade in/out
		if (Pulse <= 0.12f)
		{
			continue;
		}

		const float BaseAngle = (static_cast<float>(i) / static_cast<float>(NumLines)) * TWO_PI;
		const float AngleJitter = (HashC - 0.5f) * (TWO_PI / static_cast<float>(NumLines)) * 0.55f;
		const float Angle = BaseAngle + AngleJitter;
		const float CosA = FMath::Cos(Angle);
		const float SinA = FMath::Sin(Angle);

		// Keep center ~78-88% completely clear; sharp triangular needle pointing inward from outer border
		const float BaseInnerFrac = (bDashSurge ? 0.72f : 0.79f) + HashA * 0.09f;
		const float InnerFrac = BaseInnerFrac + Cycle * 0.07f;
		const float OuterFrac = FMath::Max(InnerFrac + 0.14f + HashB * 0.10f, 1.05f);

		const FVector2D TipPos(CX + CosA * RX * InnerFrac, CY + SinA * RY * InnerFrac);
		const FVector2D BaseCenter(CX + CosA * RX * OuterFrac, CY + SinA * RY * OuterFrac);

		// Perpendicular unit vector in screen space for the razor-thin triangle base
		FVector2D Dir2D = BaseCenter - TipPos;
		const float Len = Dir2D.Size();
		if (Len < 1.f)
		{
			continue;
		}
		Dir2D /= Len;
		const FVector2D Perp(-Dir2D.Y, Dir2D.X);

		const float HalfBaseW = SpeedLineBaseHalfWidth * (0.65f + 0.70f * HashB) * (bDashSurge ? 1.25f : 1.0f);
		const FVector2D BaseLeft = BaseCenter + Perp * HalfBaseW;
		const FVector2D BaseRight = BaseCenter - Perp * HalfBaseW;

		const float LineAlpha = FMath::Clamp(SpeedLineMaxAlpha * ClampedAlphaScale * Pulse * (0.50f + 0.50f * HashC), 0.f, 0.22f);
		const FLinearColor TipCol(1.0f, 1.0f, 1.0f, 0.0f);
		const FLinearColor BaseCol = bDashSurge
			? FLinearColor(0.72f, 0.94f, 1.0f, LineAlpha)
			: FLinearColor(0.94f, 0.98f, 1.0f, LineAlpha);

		FCanvasUVTri Tri;
		Tri.V0_Pos = TipPos;
		Tri.V1_Pos = BaseLeft;
		Tri.V2_Pos = BaseRight;
		Tri.V0_UV = FVector2D::ZeroVector;
		Tri.V1_UV = FVector2D::ZeroVector;
		Tri.V2_UV = FVector2D::ZeroVector;
		Tri.V0_Color = TipCol;
		Tri.V1_Color = BaseCol;
		Tri.V2_Color = BaseCol;
		Triangles.Add(Tri);
	}

	if (Triangles.Num() > 0)
	{
		Canvas->K2_DrawTriangle(nullptr, Triangles);
	}
}

void ATPSAOSHUD::DrawBorderedBox(float X, float Y, float Width, float Height,
                                 const FLinearColor& FillColor, const FLinearColor& BorderColor, float Thickness)
{
	DrawRect(FillColor, X, Y, Width, Height);
	DrawLine(X, Y, X + Width, Y, BorderColor, Thickness);
	DrawLine(X, Y + Height, X + Width, Y + Height, BorderColor, Thickness);
	DrawLine(X, Y, X, Y + Height, BorderColor, Thickness);
	DrawLine(X + Width, Y, X + Width, Y + Height, BorderColor, Thickness);
}

void ATPSAOSHUD::DrawTabScoreboard()
{
	UWorld* World = GetWorld();
	if (Canvas == nullptr || World == nullptr)
	{
		return;
	}

	ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>();
	APlayerController* LocalPC = GetOwningPlayerController();
	APlayerState* LocalPS = (LocalPC != nullptr) ? LocalPC->PlayerState : nullptr;
	APawn* LocalPawn = GetOwningPawn();

	UFont* MedFont = GEngine ? GEngine->GetMediumFont() : nullptr;
	UFont* SmallFont = GEngine ? GEngine->GetSmallFont() : MedFont;

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;

	// Build map from PlayerState -> live ATPS_Player pawn so client & server rows have full live stats
	TMap<const APlayerState*, ATPS_Player*> PawnByPS;
	TArray<ATPS_Player*> LoosePawns;
	for (TActorIterator<ATPS_Player> It(World); It; ++It)
	{
		ATPS_Player* P = *It;
		if (P == nullptr)
		{
			continue;
		}
		if (const APlayerState* PS = P->GetPlayerState())
		{
			PawnByPS.Add(PS, P);
		}
		else
		{
			LoosePawns.Add(P);
		}
	}

	struct FScoreboardEntry
	{
		FString Name;
		ETeamType Team = ETeamType::Blue;
		int32 Level = 1;
		int32 Kills = 0;
		int32 Deaths = 0;
		int32 Assists = 0;
		float CurrentHP = 200.f;
		float MaxHP = 200.f;
		float CurrentShield = 0.f;
		bool bIsDead = false;
		float RespawnRem = 0.f;
		bool bIsLocal = false;
		bool bIsBot = false;
		FString WeaponLabel = TEXT("RIFLE");
		int32 FPStacks = 0;
		int32 MobStacks = 0;
		int32 SurvStacks = 0;
		float OverloadRem = 0.f;
		float BarrierRem = 0.f;
	};

	TArray<FScoreboardEntry> BlueEntries;
	TArray<FScoreboardEntry> RedEntries;

	auto PopulateFromPawn = [](FScoreboardEntry& Entry, ATPS_Player* Pawn)
	{
		if (Pawn == nullptr)
		{
			return;
		}
		if (Entry.Team == ETeamType::None)
		{
			Entry.Team = TPSAOSTeamUtils::GetActorTeam(Pawn);
		}
		if (const UPlayerStatComp* Stat = Pawn->playerStatComponent)
		{
			Entry.Level = Stat->GetLevel();
			Entry.CurrentHP = Stat->GetCurrentHP();
			Entry.MaxHP = FMath::Max(1.f, Stat->GetMaxHP());
			Entry.CurrentShield = Stat->GetCurrentShield();
			Entry.bIsDead = Stat->IsDead();
			Entry.FPStacks = Stat->GetFirepowerStacks();
			Entry.MobStacks = Stat->GetMobilityStacks();
			Entry.SurvStacks = Stat->GetSurvivalStacks();
			Entry.OverloadRem = Stat->GetOverloadBuffRemaining();
			Entry.BarrierRem = Stat->GetBarrierBuffRemaining();
		}
		if (const UPlayerCombatComp* Combat = Pawn->playerCombatComponent)
		{
			const FWeaponData Wep = Combat->GetActiveWeaponData();
			FString WName = Wep.WeaponName.ToString().ToUpper();
			if (WName.Contains(TEXT("ASSAULT")) || WName.Contains(TEXT("RIFLE")) && !WName.Contains(TEXT("SNIPER")))
			{
				WName = TEXT("AR RIFLE");
			}
			else if (WName.Contains(TEXT("SNIPER")))
			{
				WName = TEXT("SNIPER");
			}
			else if (WName.Contains(TEXT("PISTOL")) || WName.Contains(TEXT("SUB")) || WName.Contains(TEXT("SMG")))
			{
				WName = TEXT("SIDEARM");
			}
			else if (Wep.bIsMelee || WName.Contains(TEXT("MELEE")) || WName.Contains(TEXT("BLADE")) || WName.Contains(TEXT("KNIFE")))
			{
				WName = TEXT("MELEE");
			}
			else if (WName.IsEmpty())
			{
				WName = TEXT("FIREARM");
			}
			else if (WName.Len() > 9)
			{
				WName = WName.Left(9);
			}
			Entry.WeaponLabel = WName;
		}
	};

	if (GS != nullptr)
	{
		for (APlayerState* RawPS : GS->PlayerArray)
		{
			if (RawPS == nullptr)
			{
				continue;
			}
			FScoreboardEntry Entry;
			Entry.Name = RawPS->GetPlayerName();
			if (Entry.Name.IsEmpty())
			{
				Entry.Name = TEXT("PLAYER");
			}
			Entry.bIsLocal = (RawPS == LocalPS);
			Entry.bIsBot = RawPS->IsABot() || Entry.Name.StartsWith(TEXT("BOT_"));

			if (const ATPSAOSPlayerState* TPSPS = Cast<ATPSAOSPlayerState>(RawPS))
			{
				Entry.Team = TPSPS->Team;
				Entry.Kills = TPSPS->Kills;
				Entry.Deaths = TPSPS->Deaths;
				Entry.Assists = TPSPS->Assists;
				Entry.RespawnRem = TPSPS->RespawnTimeRemaining;
			}

			ATPS_Player* Pawn = Cast<ATPS_Player>(RawPS->GetPawn());
			if (Pawn == nullptr)
			{
				if (ATPS_Player** Found = PawnByPS.Find(RawPS))
				{
					Pawn = *Found;
				}
			}
			if (Pawn != nullptr && Pawn == LocalPawn)
			{
				Entry.bIsLocal = true;
			}
			PopulateFromPawn(Entry, Pawn);

			if (Entry.Team == ETeamType::Red)
			{
				RedEntries.Add(Entry);
			}
			else
			{
				Entry.Team = ETeamType::Blue;
				BlueEntries.Add(Entry);
			}
		}
	}

	// Include any live ATPS_Player pawns that don't have a PlayerState replicated yet
	for (ATPS_Player* Loose : LoosePawns)
	{
		FScoreboardEntry Entry;
		Entry.Team = TPSAOSTeamUtils::GetActorTeam(Loose);
		Entry.bIsLocal = (Loose == LocalPawn);
		Entry.Name = Entry.bIsLocal ? TEXT("PLAYER (YOU)") : TEXT("UNIT");
		PopulateFromPawn(Entry, Loose);
		if (Entry.Team == ETeamType::Red)
		{
			RedEntries.Add(Entry);
		}
		else
		{
			BlueEntries.Add(Entry);
		}
	}

	// Sort each team: Local player first, then by Kills desc, Assists desc, Name asc
	auto SortTeam = [](const FScoreboardEntry& A, const FScoreboardEntry& B)
	{
		if (A.bIsLocal != B.bIsLocal) return A.bIsLocal;
		if (A.Kills != B.Kills) return A.Kills > B.Kills;
		if (A.Assists != B.Assists) return A.Assists > B.Assists;
		return A.Name < B.Name;
	};
	BlueEntries.Sort(SortTeam);
	RedEntries.Sort(SortTeam);

	// Count live structures & neutral objectives for LoL-style header/footer
	int32 BlueTurretsAlive = 0, BlueTurretsTotal = 0;
	int32 RedTurretsAlive = 0, RedTurretsTotal = 0;
	for (TActorIterator<ATurretActor> It(World); It; ++It)
	{
		if (ATurretActor* T = *It)
		{
			if (T->Team == ETeamType::Blue)
			{
				BlueTurretsTotal++;
				if (!T->IsDestroyed()) BlueTurretsAlive++;
			}
			else if (T->Team == ETeamType::Red)
			{
				RedTurretsTotal++;
				if (!T->IsDestroyed()) RedTurretsAlive++;
			}
		}
	}

	int32 OverloadAlive = 0, OverloadTotal = 0;
	int32 BarrierAlive = 0, BarrierTotal = 0;
	for (TActorIterator<ANeutralRobot> It(World); It; ++It)
	{
		if (ANeutralRobot* R = *It)
		{
			if (R->GetRobotType() == ENeutralRobotType::Overload)
			{
				OverloadTotal++;
				if (!R->IsRobotDead()) OverloadAlive++;
			}
			else
			{
				BarrierTotal++;
				if (!R->IsRobotDead()) BarrierAlive++;
			}
		}
	}

	FString BossStatusStr = TEXT("TITAN: STANDBY");
	FLinearColor BossStatusCol(0.92f, 0.72f, 0.28f, 1.f);
	for (TActorIterator<ACentralBoss> It(World); It; ++It)
	{
		if (ACentralBoss* Boss = *It)
		{
			if (!TPSAOSTeamUtils::IsActorAlive(Boss))
			{
				BossStatusStr = TEXT("TITAN: DEFEATED");
				BossStatusCol = FLinearColor(0.60f, 0.64f, 0.70f, 1.f);
			}
			else if (Boss->IsAlliedLanePush())
			{
				const ETeamType BossTeam = TPSAOSTeamUtils::GetActorTeam(Boss);
				const float Pct = (Boss->GetMaxHP() > 0.f) ? (Boss->GetCurrentHP() / Boss->GetMaxHP() * 100.f) : 0.f;
				BossStatusStr = FString::Printf(TEXT("TITAN: %s PUSH (%.0f%%)"),
					(BossTeam == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED"), Pct);
				BossStatusCol = (BossTeam == ETeamType::Blue)
					? FLinearColor(0.24f, 0.76f, 1.0f, 1.f)
					: FLinearColor(1.0f, 0.30f, 0.24f, 1.f);
			}
			else if (Boss->IsBossActive())
			{
				const float Pct = (Boss->GetMaxHP() > 0.f) ? (Boss->GetCurrentHP() / Boss->GetMaxHP() * 100.f) : 0.f;
				BossStatusStr = FString::Printf(TEXT("TITAN: ENGAGED (%.0f%%)"), Pct);
				BossStatusCol = FLinearColor(1.0f, 0.36f, 0.14f, 1.f);
			}
			else
			{
				BossStatusStr = TEXT("TITAN: STANDBY");
				BossStatusCol = FLinearColor(0.95f, 0.74f, 0.25f, 1.f);
			}
			break;
		}
	}

	// Responsive uniform scaling so the scoreboard fits cleanly from 640x480 PIE windows up to 4K
	const float BasePanelW = 1040.f;
	const float S = FMath::Clamp((W - 20.f) / BasePanelW, 0.56f, 1.15f);

	const int32 MaxRows = FMath::Max(2, FMath::Max(BlueEntries.Num(), RedEntries.Num()));
	const float RowH = 68.f * S;
	const float HeaderH = 74.f * S;
	const float ColHeaderH = 26.f * S;
	const float FooterH = 42.f * S;
	const float BodyPadY = 10.f * S;

	const float PanelW = BasePanelW * S;
	const float PanelH = HeaderH + ColHeaderH + BodyPadY * 2.f + (MaxRows * RowH) + FooterH;
	const float PX = (W - PanelW) * 0.5f;
	const float PY = FMath::Max(52.f * FMath::Min(1.f, S + 0.15f), (H - PanelH) * 0.5f - 6.f * S);

	const FLinearColor GoldBorder(0.77f, 0.61f, 0.22f, 0.92f);
	const FLinearColor SubBorder(0.24f, 0.30f, 0.39f, 0.80f);
	const FLinearColor BlueAccent(0.20f, 0.62f, 0.94f, 1.f);
	const FLinearColor RedAccent(0.92f, 0.25f, 0.21f, 1.f);

	// 1) Subtle backdrop dim + Main Hextech/Tactical Panel
	DrawRect(FLinearColor(0.01f, 0.02f, 0.04f, 0.42f), 0.f, 0.f, W, H);
	DrawBorderedBox(PX, PY, PanelW, PanelH, FLinearColor(0.04f, 0.06f, 0.10f, 0.94f), GoldBorder, FMath::Max(1.5f, 2.0f * S));

	// 2) Top Match Summary Header (Blue Left | Center Emblem & Clock | Red Right)
	const float HalfW = PanelW * 0.5f;
	const float CenterW = 248.f * S;
	const float SideW = (PanelW - CenterW) * 0.5f;

	DrawRect(FLinearColor(0.06f, 0.18f, 0.34f, 0.78f), PX + 2.f, PY + 2.f, SideW - 2.f, HeaderH - 2.f);
	DrawRect(FLinearColor(0.34f, 0.08f, 0.08f, 0.78f), PX + SideW + CenterW, PY + 2.f, SideW - 2.f, HeaderH - 2.f);
	DrawRect(FLinearColor(0.06f, 0.08f, 0.13f, 0.96f), PX + SideW, PY + 2.f, CenterW, HeaderH - 2.f);
	DrawLine(PX, PY + HeaderH, PX + PanelW, PY + HeaderH, GoldBorder, 1.5f);

	const int32 BlueKills = GS ? GS->BlueKills : 0;
	const int32 RedKills = GS ? GS->RedKills : 0;
	const float BlueCorePct = GS ? (GS->BlueCoreHPRatio * 100.f) : 100.f;
	const float RedCorePct = GS ? (GS->RedCoreHPRatio * 100.f) : 100.f;

	auto DrawCenteredText = [&](const FString& Txt, const FLinearColor& Col, float CenterX, float Y, UFont* Fnt, float Scale)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(Txt, TW, TH, Fnt, Scale);
		DrawText(Txt, Col, CenterX - TW * 0.5f, Y, Fnt, Scale);
	};
	auto DrawRightText = [&](const FString& Txt, const FLinearColor& Col, float RightX, float Y, UFont* Fnt, float Scale)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(Txt, TW, TH, Fnt, Scale);
		DrawText(Txt, Col, RightX - TW, Y, Fnt, Scale);
	};

	// Blue header text
	DrawText(TEXT("BLUE TEAM"), BlueAccent, PX + 16.f * S, PY + 11.f * S, MedFont, 1.25f * S);
	DrawText(FString::Printf(TEXT("CORE %.0f%%  |  TURRETS %d/%d"), BlueCorePct, BlueTurretsAlive, FMath::Max(BlueTurretsTotal, 2)),
	         FLinearColor(0.76f, 0.88f, 0.98f, 0.92f), PX + 16.f * S, PY + 42.f * S, SmallFont, 0.98f * S);
	DrawRightText(FString::Printf(TEXT("%d"), BlueKills), FLinearColor::White, PX + SideW - 18.f * S, PY + 14.f * S, MedFont, 2.15f * S);

	// Center title, clock & boss badge (centered cleanly)
	const float Elapsed = GS ? GS->MatchElapsedTime : 0.f;
	const float RemTime = GS ? GS->GetRemainingMatchTime() : 720.f;
	const int32 ElMin = FMath::FloorToInt(Elapsed / 60.f);
	const int32 ElSec = FMath::FloorToInt(FMath::Fmod(Elapsed, 60.f));
	const int32 RemMin = FMath::FloorToInt(RemTime / 60.f);
	const int32 RemSec = FMath::FloorToInt(FMath::Fmod(RemTime, 60.f));

	const float CX = PX + HalfW;
	DrawCenteredText(TEXT("SECTOR-09"), FLinearColor(0.92f, 0.77f, 0.36f, 1.f), CX, PY + 8.f * S, MedFont, 1.15f * S);
	DrawCenteredText(FString::Printf(TEXT("%02d:%02d  (LEFT %02d:%02d)"), ElMin, ElSec, RemMin, RemSec),
	                 FLinearColor(0.86f, 0.90f, 0.95f, 0.95f), CX, PY + 32.f * S, SmallFont, 0.98f * S);
	DrawCenteredText(BossStatusStr, BossStatusCol, CX, PY + 50.f * S, SmallFont, 0.94f * S);

	// Red header text
	DrawText(FString::Printf(TEXT("%d"), RedKills), FLinearColor::White, PX + SideW + CenterW + 18.f * S, PY + 14.f * S, MedFont, 2.15f * S);
	DrawRightText(TEXT("RED TEAM"), RedAccent, PX + PanelW - 16.f * S, PY + 11.f * S, MedFont, 1.25f * S);
	DrawRightText(FString::Printf(TEXT("TURRETS %d/%d  |  CORE %.0f%%"), RedTurretsAlive, FMath::Max(RedTurretsTotal, 2), RedCorePct),
	              FLinearColor(0.98f, 0.78f, 0.78f, 0.92f), PX + PanelW - 16.f * S, PY + 42.f * S, SmallFont, 0.98f * S);

	// 3) Column Headers (clean non-overlapping offsets inside 520*S half width)
	const float ColY = PY + HeaderH;
	DrawRect(FLinearColor(0.07f, 0.09f, 0.14f, 0.95f), PX + 2.f, ColY + 1.f, PanelW - 4.f, ColHeaderH);
	DrawLine(PX, ColY + ColHeaderH, PX + PanelW, ColY + ColHeaderH, SubBorder, 1.f);
	DrawLine(PX + HalfW, ColY, PX + HalfW, PY + PanelH - FooterH, GoldBorder, 1.5f);

	const float OffLv = 14.f * S;
	const float OffName = 56.f * S;
	const float OffKda = 216.f * S;
	const float OffLoad = 304.f * S;
	const float OffBuff = 428.f * S;

	const FLinearColor ColTxt(0.62f, 0.68f, 0.78f, 0.95f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float SX = PX + Side * HalfW;
		DrawText(TEXT("LV"), ColTxt, SX + OffLv, ColY + 6.f * S, SmallFont, 0.90f * S);
		DrawText(TEXT("PLAYER"), ColTxt, SX + OffName, ColY + 6.f * S, SmallFont, 0.90f * S);
		DrawText(TEXT("K / D / A"), ColTxt, SX + OffKda, ColY + 6.f * S, SmallFont, 0.90f * S);
		DrawText(TEXT("LOADOUT"), ColTxt, SX + OffLoad, ColY + 6.f * S, SmallFont, 0.90f * S);
		DrawText(TEXT("BUFFS"), ColTxt, SX + OffBuff, ColY + 6.f * S, SmallFont, 0.90f * S);
	}

	// 4) Player Rows Helper
	auto DrawTeamColumn = [&](const TArray<FScoreboardEntry>& Entries, float ColStartX, const FLinearColor& TeamCol)
	{
		const float StartY = ColY + ColHeaderH + BodyPadY;
		for (int32 i = 0; i < MaxRows; ++i)
		{
			const float RY = StartY + i * RowH;
			const float RowW = HalfW - 14.f * S;
			const float RX = ColStartX + 7.f * S;

			if (i >= Entries.Num())
			{
				DrawBorderedBox(RX, RY + 3.f * S, RowW, RowH - 6.f * S,
				                FLinearColor(0.05f, 0.07f, 0.11f, 0.48f),
				                FLinearColor(0.18f, 0.22f, 0.29f, 0.45f), 1.f);
				DrawCenteredText(TEXT("-- OPEN SLOT --"), FLinearColor(0.40f, 0.45f, 0.52f, 0.70f),
				                 RX + RowW * 0.5f, RY + 24.f * S, SmallFont, 0.90f * S);
				continue;
			}

			const FScoreboardEntry& E = Entries[i];
			FLinearColor RowBg = (i % 2 == 0)
				? FLinearColor(0.07f, 0.10f, 0.15f, 0.88f)
				: FLinearColor(0.05f, 0.08f, 0.13f, 0.88f);
			FLinearColor RowBorder = SubBorder;

			if (E.bIsDead)
			{
				RowBg = FLinearColor(0.12f, 0.06f, 0.07f, 0.88f);
				RowBorder = FLinearColor(0.55f, 0.18f, 0.18f, 0.85f);
			}
			else if (E.bIsLocal)
			{
				RowBg = FLinearColor(0.11f, 0.16f, 0.24f, 0.95f);
				RowBorder = GoldBorder;
			}

			DrawBorderedBox(RX, RY + 3.f * S, RowW, RowH - 6.f * S, RowBg, RowBorder, E.bIsLocal ? 1.8f : 1.0f);
			DrawRect(E.bIsDead ? FLinearColor(0.45f, 0.16f, 0.16f, 0.9f) : TeamCol, RX + 1.f, RY + 4.f * S, 4.f * S, RowH - 8.f * S);

			// Level Badge
			const float LvX = ColStartX + OffLv;
			const float LvY = RY + 16.f * S;
			const float LvBox = 32.f * S;
			DrawBorderedBox(LvX, LvY, LvBox, LvBox, FLinearColor(0.09f, 0.11f, 0.16f, 1.f), GoldBorder, 1.2f);
			DrawCenteredText(FString::Printf(TEXT("%d"), E.Level), FLinearColor(0.97f, 0.85f, 0.46f, 1.f),
			                 LvX + LvBox * 0.5f, LvY + 6.f * S, MedFont, 1.05f * S);

			// Player Name (cleanly truncated to never collide with K/D/A) + Live HP / Respawn Bar
			FString DisplayName = E.Name;
			const int32 MaxNameChars = E.bIsLocal ? 10 : 12;
			if (DisplayName.Len() > MaxNameChars)
			{
				DisplayName = DisplayName.Left(MaxNameChars);
			}
			if (E.bIsLocal)
			{
				DisplayName += TEXT(" [YOU]");
			}
			else if (E.bIsBot && !DisplayName.StartsWith(TEXT("BOT")))
			{
				DisplayName += TEXT(" [BOT]");
			}

			const float NameX = ColStartX + OffName;
			const FLinearColor NameCol = E.bIsDead
				? FLinearColor(0.65f, 0.55f, 0.55f, 1.f)
				: (E.bIsLocal ? FLinearColor(1.0f, 0.92f, 0.55f, 1.f) : FLinearColor::White);
			DrawText(DisplayName, NameCol, NameX, RY + 11.f * S, MedFont, 0.92f * S);

			const float BarW = 136.f * S;
			const float BarY = RY + 35.f * S;
			if (E.bIsDead)
			{
				DrawRect(FLinearColor(0.28f, 0.06f, 0.06f, 0.95f), NameX, BarY, BarW, 14.f * S);
				DrawText(FString::Printf(TEXT("RESPAWN %.0fs"), FMath::Max(0.f, E.RespawnRem)),
				         FLinearColor(1.0f, 0.42f, 0.36f, 1.f), NameX + 6.f * S, BarY + 1.f * S, SmallFont, 0.86f * S);
			}
			else
			{
				const float HPRatio = FMath::Clamp(E.CurrentHP / FMath::Max(1.f, E.MaxHP), 0.f, 1.f);
				DrawRect(FLinearColor(0.14f, 0.16f, 0.20f, 0.95f), NameX, BarY, BarW, 10.f * S);
				const FLinearColor HPCol = (E.Team == ETeamType::Blue)
					? FLinearColor(0.18f, 0.82f, 0.42f, 0.95f)
					: FLinearColor(0.92f, 0.28f, 0.24f, 0.95f);
				DrawRect(HPCol, NameX, BarY, BarW * HPRatio, 10.f * S);
				if (E.CurrentShield > 0.5f)
				{
					const float ShieldW = FMath::Clamp(BarW * (E.CurrentShield / FMath::Max(1.f, E.MaxHP)), 0.f, BarW);
					DrawRect(FLinearColor(0.24f, 0.82f, 1.0f, 0.95f), NameX, BarY, ShieldW, 4.f * S);
				}
				DrawText(FString::Printf(TEXT("%.0f / %.0f"), E.CurrentHP, E.MaxHP),
				         FLinearColor(0.76f, 0.82f, 0.88f, 0.90f), NameX + 1.f, BarY + 11.f * S, SmallFont, 0.78f * S);
			}

			// K / D / A Column
			const float KdaX = ColStartX + OffKda;
			DrawText(FString::Printf(TEXT("%d / %d / %d"), E.Kills, E.Deaths, E.Assists),
			         FLinearColor::White, KdaX, RY + 13.f * S, MedFont, 1.02f * S);
			const FString RatioStr = (E.Deaths == 0)
				? ((E.Kills + E.Assists > 0) ? TEXT("PERFECT") : TEXT("0.0 KDA"))
				: FString::Printf(TEXT("%.1f KDA"), static_cast<float>(E.Kills + E.Assists) / static_cast<float>(E.Deaths));
			DrawText(RatioStr, FLinearColor(0.65f, 0.74f, 0.85f, 0.90f), KdaX, RY + 37.f * S, SmallFont, 0.84f * S);

			// Loadout & Trait Chips Column (LoL Items/Runes style)
			const float LoadX = ColStartX + OffLoad;
			DrawBorderedBox(LoadX, RY + 11.f * S, 108.f * S, 20.f * S,
			                FLinearColor(0.11f, 0.14f, 0.20f, 0.95f), SubBorder, 1.f);
			DrawCenteredText(E.WeaponLabel, FLinearColor(0.90f, 0.94f, 1.0f, 0.96f), LoadX + 54.f * S, RY + 14.f * S, SmallFont, 0.84f * S);

			auto DrawTraitChip = [&](float TX, const TCHAR* Code, int32 Stacks, const FLinearColor& ActiveCol)
			{
				const bool bActive = (Stacks > 0);
				DrawBorderedBox(TX, RY + 35.f * S, 33.f * S, 18.f * S,
				                bActive ? FLinearColor(ActiveCol.R * 0.25f, ActiveCol.G * 0.25f, ActiveCol.B * 0.25f, 0.95f)
				                        : FLinearColor(0.08f, 0.10f, 0.14f, 0.80f),
				                bActive ? ActiveCol : FLinearColor(0.22f, 0.26f, 0.34f, 0.65f), 1.f);
				const FString Txt = bActive ? FString::Printf(TEXT("%s%d"), Code, Stacks) : FString(Code);
				DrawCenteredText(Txt, bActive ? ActiveCol : FLinearColor(0.42f, 0.46f, 0.54f, 0.75f),
				                 TX + 16.5f * S, RY + 37.f * S, SmallFont, 0.78f * S);
			};
			DrawTraitChip(LoadX, TEXT("FP"), E.FPStacks, FLinearColor(1.0f, 0.45f, 0.22f, 1.f));
			DrawTraitChip(LoadX + 37.f * S, TEXT("MB"), E.MobStacks, FLinearColor(0.25f, 0.88f, 0.96f, 1.f));
			DrawTraitChip(LoadX + 74.f * S, TEXT("HP"), E.SurvStacks, FLinearColor(0.32f, 0.92f, 0.45f, 1.f));

			// Active Neutral Buff Chips (LoL Red/Blue Buff equivalent)
			const float BuffX = ColStartX + OffBuff;
			const float BuffW = 74.f * S;
			float CurBuffY = RY + 12.f * S;
			bool bDrewBuff = false;
			if (E.OverloadRem > 0.1f)
			{
				DrawBorderedBox(BuffX, CurBuffY, BuffW, 19.f * S,
				                FLinearColor(0.36f, 0.08f, 0.06f, 0.95f),
				                FLinearColor(1.0f, 0.32f, 0.18f, 0.95f), 1.f);
				DrawCenteredText(FString::Printf(TEXT("OVR %.0fs"), E.OverloadRem),
				                 FLinearColor(1.0f, 0.55f, 0.38f, 1.f), BuffX + BuffW * 0.5f, CurBuffY + 3.f * S, SmallFont, 0.80f * S);
				CurBuffY += 22.f * S;
				bDrewBuff = true;
			}
			if (E.BarrierRem > 0.1f)
			{
				DrawBorderedBox(BuffX, CurBuffY, BuffW, 19.f * S,
				                FLinearColor(0.06f, 0.20f, 0.36f, 0.95f),
				                FLinearColor(0.24f, 0.78f, 1.0f, 0.95f), 1.f);
				DrawCenteredText(FString::Printf(TEXT("BAR %.0fs"), E.BarrierRem),
				                 FLinearColor(0.48f, 0.88f, 1.0f, 1.f), BuffX + BuffW * 0.5f, CurBuffY + 3.f * S, SmallFont, 0.80f * S);
				bDrewBuff = true;
			}
			if (!bDrewBuff)
			{
				DrawCenteredText(E.bIsDead ? TEXT("DEAD") : TEXT("READY"),
				                 E.bIsDead ? FLinearColor(0.95f, 0.34f, 0.30f, 0.95f) : FLinearColor(0.48f, 0.56f, 0.66f, 0.85f),
				                 BuffX + BuffW * 0.5f, RY + 24.f * S, SmallFont, 0.86f * S);
			}
		}
	};

	DrawTeamColumn(BlueEntries, PX, BlueAccent);
	DrawTeamColumn(RedEntries, PX + HalfW, RedAccent);

	// 5) Footer Objective Strip (LoL Neutral Camp & Boss Status)
	const float FootY = PY + PanelH - FooterH;
	DrawRect(FLinearColor(0.05f, 0.07f, 0.12f, 0.96f), PX + 2.f, FootY, PanelW - 4.f, FooterH - 2.f);
	DrawLine(PX, FootY, PX + PanelW, FootY, GoldBorder, 1.2f);

	DrawText(FString::Printf(TEXT("OVERLOAD: %d/%d UP"), OverloadAlive, FMath::Max(OverloadTotal, 2)),
	         FLinearColor(1.0f, 0.45f, 0.28f, 0.95f), PX + 18.f * S, FootY + 13.f * S, SmallFont, 0.94f * S);
	DrawText(FString::Printf(TEXT("BARRIER: %d/%d UP"), BarrierAlive, FMath::Max(BarrierTotal, 2)),
	         FLinearColor(0.35f, 0.84f, 1.0f, 0.95f), PX + 220.f * S, FootY + 13.f * S, SmallFont, 0.94f * S);

	if (GS != nullptr && (GS->BlueWaveBuffRemaining > 0.f || GS->RedWaveBuffRemaining > 0.f))
	{
		const FString WaveStr = (GS->BlueWaveBuffRemaining > 0.f)
			? FString::Printf(TEXT("WAVE BUFF: BLUE (%.0fs)"), GS->BlueWaveBuffRemaining)
			: FString::Printf(TEXT("WAVE BUFF: RED (%.0fs)"), GS->RedWaveBuffRemaining);
		DrawText(WaveStr, FLinearColor(1.0f, 0.88f, 0.32f, 1.f), PX + 430.f * S, FootY + 13.f * S, SmallFont, 0.94f * S);
	}
	else
	{
		DrawText(BossStatusStr, BossStatusCol, PX + 430.f * S, FootY + 13.f * S, SmallFont, 0.94f * S);
	}

	DrawRightText(TEXT("HOLD [TAB] TO VIEW"), FLinearColor(0.62f, 0.68f, 0.78f, 0.85f),
	              PX + PanelW - 18.f * S, FootY + 13.f * S, SmallFont, 0.90f * S);
}

void ATPSAOSHUD::DrawOverheadHealthBar(const FVector& WorldPos, float Ratio, float BarWidth, float BarHeight,
                                       const FLinearColor& FillColor, const FString& TopLabel,
                                       int32 SegmentCount, float MaxDrawDist)
{
	if (Canvas == nullptr)
	{
		return;
	}

	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr)
	{
		return;
	}

	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);

	const FVector ToTarget = WorldPos - CamLoc;
	const float DistSq = ToTarget.SizeSquared();
	if (DistSq > FMath::Square(MaxDrawDist))
	{
		return;
	}

	// Skip targets behind the camera
	if (FVector::DotProduct(CamRot.Vector(), ToTarget) <= 0.f)
	{
		return;
	}

	const FVector ScreenPos = Canvas->Project(WorldPos);
	if (ScreenPos.Z <= 0.f)
	{
		return;
	}

	const float Dist = FMath::Sqrt(DistSq);
	// Perspective distance scaling so distant bars shrink naturally
	const float RefDist = 1400.f;
	const float DistScale = FMath::Clamp(RefDist / FMath::Max(Dist, 750.f), 0.38f, 1.15f);
	const float ScaledW = BarWidth * DistScale;
	const float ScaledH = FMath::Max(2.f, BarHeight * FMath::Clamp(DistScale, 0.55f, 1.10f));

	const float X = ScreenPos.X - ScaledW * 0.5f;
	const float Y = ScreenPos.Y - ScaledH * 0.5f;
	if (X + ScaledW < 0.f || X > Canvas->SizeX || Y + ScaledH < 0.f || Y > Canvas->SizeY)
	{
		return;
	}

	const float ClampedRatio = FMath::Clamp(Ratio, 0.f, 1.f);
	const float Pad = 1.0f;

	// Outer dark border & inner background
	DrawRect(FLinearColor(0.02f, 0.02f, 0.04f, 0.90f), X - Pad, Y - Pad, ScaledW + Pad * 2.f, ScaledH + Pad * 2.f);
	DrawRect(FLinearColor(0.10f, 0.11f, 0.14f, 0.88f), X, Y, ScaledW, ScaledH);

	// HP Fill
	const float FillW = ScaledW * ClampedRatio;
	if (FillW > 0.5f)
	{
		DrawRect(FillColor, X, Y, FillW, ScaledH);
		// Subtle top highlight sheen for crisp MOBA bar look
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.16f), X, Y, FillW, FMath::Max(1.f, ScaledH * 0.30f));
	}

	// Optional segment notch dividers
	if (SegmentCount > 1 && ScaledW >= 36.f)
	{
		const FLinearColor DivCol(0.02f, 0.02f, 0.04f, 0.65f);
		for (int32 i = 1; i < SegmentCount; ++i)
		{
			const float SegX = X + (ScaledW * static_cast<float>(i) / static_cast<float>(SegmentCount));
			DrawLine(SegX, Y, SegX, Y + ScaledH, DivCol, 1.f);
		}
	}

	// Optional centered label above the bar (scales with distance, hides if very far)
	if (!TopLabel.IsEmpty() && DistScale >= 0.48f)
	{
		UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
		const float TextScale = FMath::Clamp(DistScale, 0.65f, 1.0f);
		float TextW = 0.f;
		float TextH = 0.f;
		GetTextSize(TopLabel, TextW, TextH, Font, TextScale);
		const float TX = ScreenPos.X - TextW * 0.5f;
		const float TY = Y - TextH - 3.f;
		DrawText(TopLabel, FLinearColor(0.f, 0.f, 0.f, 0.85f), TX + 1.f, TY + 1.f, Font, TextScale);
		DrawText(TopLabel, FLinearColor::White, TX, TY, Font, TextScale);
	}
}

void ATPSAOSHUD::DrawWorldHealthBars()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	APawn* LocalPawn = GetOwningPawn();
	const ETeamType LocalTeam = (LocalPawn != nullptr) ? TPSAOSTeamUtils::GetActorTeam(LocalPawn) : ETeamType::Blue;

	const FLinearColor FriendlyColor(0.16f, 0.76f, 1.0f, 0.96f);
	const FLinearColor FriendlyPlayerColor(0.18f, 0.90f, 0.38f, 0.96f);
	const FLinearColor EnemyColor(0.95f, 0.20f, 0.18f, 0.96f);
	const FLinearColor BossColor(1.0f, 0.52f, 0.08f, 0.98f);
	const FLinearColor ImmuneColor(0.62f, 0.66f, 0.72f, 0.92f);

	// 1) Minions: ONLY show overhead bar when damaged (CurrentHP < MaxHP)
	for (TActorIterator<ARobotMinion> It(World); It; ++It)
	{
		ARobotMinion* Minion = *It;
		if (Minion == nullptr || !TPSAOSTeamUtils::IsActorAlive(Minion))
		{
			continue;
		}
		const float MaxHP = Minion->GetMaxHP();
		const float CurHP = Minion->GetCurrentHP();
		if (MaxHP <= 0.f || CurHP >= MaxHP - 0.1f)
		{
			continue;
		}

		const bool bIsSiege = (Minion->GetMinionType() == EMinionType::Siege);
		const float HeadZ = bIsSiege ? 235.f : ((Minion->GetMinionType() == EMinionType::RangedSupport) ? 145.f : 165.f);
		const FVector BarPos = Minion->GetActorLocation() + FVector(0.f, 0.f, HeadZ);
		const bool bFriendly = (TPSAOSTeamUtils::GetActorTeam(Minion) == LocalTeam);
		DrawOverheadHealthBar(
			BarPos,
			CurHP / MaxHP,
			bIsSiege ? 78.f : 56.f,
			bIsSiege ? 4.5f : 3.5f,
			bFriendly ? FriendlyColor : EnemyColor,
			TEXT(""),
			bIsSiege ? 4 : 0,
			4500.f
		);
	}

	// 2) Turrets: ALWAYS visible while alive
	for (TActorIterator<ATurretActor> It(World); It; ++It)
	{
		ATurretActor* Turret = *It;
		if (Turret == nullptr || Turret->IsDestroyed())
		{
			continue;
		}
		const float MaxHP = Turret->GetMaxHP();
		if (MaxHP <= 0.f)
		{
			continue;
		}
		const bool bFriendly = (Turret->Team == LocalTeam);
		float TopZ = Turret->GetActorLocation().Z + 560.f;
		if (Turret->TurretHeadMesh != nullptr)
		{
			TopZ = Turret->TurretHeadMesh->Bounds.Origin.Z + Turret->TurretHeadMesh->Bounds.BoxExtent.Z + 55.f;
		}
		const FVector BarPos(Turret->GetActorLocation().X, Turret->GetActorLocation().Y, TopZ);
		const FString Label = FString::Printf(TEXT("TURRET  %.0f/%.0f"), Turret->GetCurrentHP(), MaxHP);
		DrawOverheadHealthBar(
			BarPos,
			Turret->GetCurrentHP() / MaxHP,
			128.f,
			6.f,
			bFriendly ? FriendlyColor : EnemyColor,
			Label,
			4,
			9000.f
		);
	}

	// 3) Production Cores: ALWAYS visible while alive
	for (TActorIterator<AProductionCore> It(World); It; ++It)
	{
		AProductionCore* Core = *It;
		if (Core == nullptr || Core->IsDestroyed())
		{
			continue;
		}
		const bool bFriendly = (Core->Team == LocalTeam);
		const FBox CoreBounds = Core->GetComponentsBoundingBox(false);
		const float CoreTopZ = CoreBounds.IsValid ? (CoreBounds.Max.Z + 65.f) : (Core->GetActorLocation().Z + 380.f);
		const FVector BarPos(Core->GetActorLocation().X, Core->GetActorLocation().Y, CoreTopZ);
		const FString CoreLabel = Core->IsImmune()
			? TEXT("CORE [IMMUNE]")
			: FString::Printf(TEXT("CORE  %.0f/%.0f"), Core->GetCurrentHP(), Core->GetMaxHP());
		DrawOverheadHealthBar(
			BarPos,
			Core->GetHealthRatio(),
			140.f,
			6.f,
			Core->IsImmune() ? ImmuneColor : (bFriendly ? FriendlyColor : EnemyColor),
			CoreLabel,
			6,
			10000.f
		);
	}

	// 4) Central Boss (SIEGE-01 : TITAN): ALWAYS visible while alive
	for (TActorIterator<ACentralBoss> It(World); It; ++It)
	{
		ACentralBoss* Boss = *It;
		if (Boss == nullptr || !TPSAOSTeamUtils::IsActorAlive(Boss))
		{
			continue;
		}
		const float MaxHP = Boss->GetMaxHP();
		if (MaxHP <= 0.f)
		{
			continue;
		}
		const FBox BossBounds = Boss->GetComponentsBoundingBox(false);
		const float BossTopZ = BossBounds.IsValid ? (BossBounds.Max.Z + 60.f) : (Boss->GetActorLocation().Z + 520.f);
		const FVector BarPos(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, BossTopZ);

		FLinearColor BarCol = BossColor;
		FString BossLabel;
		if (Boss->IsAlliedLanePush())
		{
			const ETeamType BossTeam = TPSAOSTeamUtils::GetActorTeam(Boss);
			const bool bFriendly = (BossTeam == LocalTeam);
			BarCol = bFriendly ? FriendlyColor : EnemyColor;
			const FString TeamTag = (BossTeam == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED");
			BossLabel = FString::Printf(TEXT("[%s TITAN]  %.0f/%.0f"), *TeamTag, Boss->GetCurrentHP(), MaxHP);
		}
		else
		{
			BossLabel = Boss->IsBossActive()
				? FString::Printf(TEXT("SIEGE-01 : TITAN  %.0f/%.0f"), Boss->GetCurrentHP(), MaxHP)
				: TEXT("SIEGE-01 : TITAN [STANDBY]");
		}
		DrawOverheadHealthBar(
			BarPos,
			Boss->GetCurrentHP() / MaxHP,
			172.f,
			7.f,
			BarCol,
			BossLabel,
			6,
			10000.f
		);
	}

	// 4.5) Neutral Buff Robots (Overload & Barrier): ALWAYS visible while alive
	for (TActorIterator<ANeutralRobot> It(World); It; ++It)
	{
		ANeutralRobot* Robot = *It;
		if (Robot == nullptr || !TPSAOSTeamUtils::IsActorAlive(Robot))
		{
			continue;
		}
		const float MaxHP = Robot->GetMaxHP();
		if (MaxHP <= 0.f)
		{
			continue;
		}
		const bool bIsBarrier = (Robot->GetRobotType() == ENeutralRobotType::Barrier);
		const FLinearColor RobotBarColor = bIsBarrier
			? FLinearColor(0.20f, 0.72f, 1.0f, 0.96f)
			: FLinearColor(1.0f, 0.28f, 0.14f, 0.96f);
		const FString RobotLabel = bIsBarrier
			? FString::Printf(TEXT("BARRIER ROBOT  %.0f/%.0f"), Robot->GetCurrentHP(), MaxHP)
			: FString::Printf(TEXT("OVERLOAD ROBOT  %.0f/%.0f"), Robot->GetCurrentHP(), MaxHP);
		const FVector BarPos = Robot->GetActorLocation() + FVector(0.f, 0.f, 155.f);
		DrawOverheadHealthBar(
			BarPos,
			Robot->GetCurrentHP() / MaxHP,
			112.f,
			6.f,
			RobotBarColor,
			RobotLabel,
			4,
			6500.f
		);
	}

	// 5) Players & AI Player Bots: ALWAYS visible on all other players/bots
	for (TActorIterator<ATPS_Player> It(World); It; ++It)
	{
		ATPS_Player* OtherPlayer = *It;
		if (OtherPlayer == nullptr || OtherPlayer == LocalPawn || !TPSAOSTeamUtils::IsActorAlive(OtherPlayer))
		{
			continue;
		}
		UPlayerStatComp* Stat = OtherPlayer->playerStatComponent;
		if (Stat == nullptr || Stat->GetMaxHP() <= 0.f)
		{
			continue;
		}
		const bool bFriendly = (TPSAOSTeamUtils::GetActorTeam(OtherPlayer) == LocalTeam);
		FString NameStr = TEXT("PLAYER");
		if (const APlayerState* PS = OtherPlayer->GetPlayerState())
		{
			if (!PS->GetPlayerName().IsEmpty())
			{
				NameStr = PS->GetPlayerName();
			}
		}
		const FString PlayerLabel = FString::Printf(TEXT("Lv.%d  %s"), Stat->GetLevel(), *NameStr);
		const FVector BarPos = OtherPlayer->GetActorLocation() + FVector(0.f, 0.f, 128.f);
		DrawOverheadHealthBar(
			BarPos,
			Stat->GetHealthRatio(),
			92.f,
			5.f,
			bFriendly ? FriendlyPlayerColor : EnemyColor,
			PlayerLabel,
			4,
			7500.f
		);
	}
}

void ATPSAOSHUD::DrawBossHealthBar()
{
	UWorld* World = GetWorld();
	if (Canvas == nullptr || World == nullptr)
	{
		return;
	}

	ACentralBoss* ActiveBoss = nullptr;
	for (TActorIterator<ACentralBoss> It(World); It; ++It)
	{
		ACentralBoss* Boss = *It;
		if (Boss != nullptr && TPSAOSTeamUtils::IsActorAlive(Boss))
		{
			const float BossRatio = (Boss->GetMaxHP() > 0.f) ? (Boss->GetCurrentHP() / Boss->GetMaxHP()) : 1.f;
			if (Boss->IsBossActive() || Boss->IsAlliedLanePush() || BossRatio < 0.999f)
			{
				ActiveBoss = Boss;
				break;
			}
		}
	}
	if (ActiveBoss == nullptr)
	{
		return;
	}

	const float W = Canvas->SizeX;
	const float BarW = 420.f;
	const float BarH = 14.f;
	const float X = W * 0.5f - BarW * 0.5f;
	const float Y = 58.f;
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;

	FLinearColor FillCol(1.0f, 0.52f, 0.08f, 0.96f);
	FString Title = TEXT("CENTRAL TITAN  //  NEUTRAL");
	if (ActiveBoss->IsAlliedLanePush())
	{
		const ETeamType BTeam = TPSAOSTeamUtils::GetActorTeam(ActiveBoss);
		if (BTeam == ETeamType::Blue)
		{
			FillCol = FLinearColor(0.18f, 0.76f, 1.0f, 0.96f);
			Title = TEXT("BLUE TITAN  //  MARCHING");
		}
		else if (BTeam == ETeamType::Red)
		{
			FillCol = FLinearColor(1.0f, 0.24f, 0.18f, 0.96f);
			Title = TEXT("RED TITAN  //  MARCHING");
		}
	}

	DrawBorderedBox(X - 8.f, Y - 2.f, BarW + 16.f, 34.f, FLinearColor(0.03f, 0.05f, 0.09f, 0.80f), FillCol * FLinearColor(1.f, 1.f, 1.f, 0.85f), 1.4f);
	const FString Header = FString::Printf(TEXT("%s   [%.0f / %.0f]"), *Title, ActiveBoss->GetCurrentHP(), ActiveBoss->GetMaxHP());
	DrawText(Header, FLinearColor::White, X, Y + 1.f, Font, 0.88f);

	const float ActiveRatio = (ActiveBoss->GetMaxHP() > 0.f) ? FMath::Clamp(ActiveBoss->GetCurrentHP() / ActiveBoss->GetMaxHP(), 0.f, 1.f) : 0.f;
	const float BarY = Y + 16.f;
	DrawRect(FLinearColor(0.10f, 0.12f, 0.16f, 0.95f), X, BarY, BarW, BarH);
	DrawRect(FillCol, X, BarY, BarW * ActiveRatio, BarH);
	for (int32 Seg = 1; Seg < 8; ++Seg)
	{
		const float SX = X + BarW * (static_cast<float>(Seg) / 8.f);
		DrawLine(SX, BarY, SX, BarY + BarH, FLinearColor(0.02f, 0.03f, 0.05f, 0.85f), 1.2f);
	}
}

void ATPSAOSHUD::DrawDamageFeedback()
{
	UWorld* World = GetWorld();
	ATPS_Player* Player = Cast<ATPS_Player>(GetOwningPawn());
	if (Canvas == nullptr || World == nullptr || Player == nullptr || !TPSAOSTeamUtils::IsActorAlive(Player))
	{
		return;
	}

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float CX = W * 0.5f;
	const float CY = H * 0.5f;
	const float Now = World->GetTimeSeconds();

	// 1) Low-HP pulsing crimson border
	if (Player->playerStatComponent != nullptr)
	{
		const float HPRatio = Player->playerStatComponent->GetHealthRatio();
		if (HPRatio > 0.f && HPRatio < 0.28f)
		{
			const float LowFactor = FMath::Clamp((0.28f - HPRatio) / 0.28f, 0.f, 1.f);
			const float Pulse = 0.55f + 0.45f * FMath::Sin(Now * 7.5f);
			const float Alpha = 0.36f * LowFactor * Pulse;
			const FLinearColor DangerCol(0.95f, 0.08f, 0.06f, Alpha);
			const float Edge = 18.f;
			DrawRect(DangerCol, 0.f, 0.f, W, Edge);
			DrawRect(DangerCol, 0.f, H - Edge, W, Edge);
			DrawRect(DangerCol, 0.f, Edge, Edge, H - Edge * 2.f);
			DrawRect(DangerCol, W - Edge, Edge, Edge, H - Edge * 2.f);
		}
	}

	// 2) Directional Damage Indicator chevron around reticle
	const float TimeSinceHit = Now - Player->GetLastDamageTime();
	if (TimeSinceHit >= 0.f && TimeSinceHit < 0.95f)
	{
		const float Fade = 1.f - (TimeSinceHit / 0.95f);
		const float Alpha = FMath::Clamp(Fade * Fade * (0.65f + 0.35f * Player->GetLastDamageStrength()), 0.f, 0.95f);

		const FVector ToAttacker = (Player->GetLastDamageOrigin() - Player->GetActorLocation()).GetSafeNormal2D();
		if (!ToAttacker.IsNearlyZero())
		{
			const FRotator ViewRot = Player->GetControlRotation();
			const FVector CamFwd = FRotationMatrix(FRotator(0.f, ViewRot.Yaw, 0.f)).GetUnitAxis(EAxis::X);
			const FVector CamRight = FRotationMatrix(FRotator(0.f, ViewRot.Yaw, 0.f)).GetUnitAxis(EAxis::Y);
			const float FwdDot = FVector::DotProduct(ToAttacker, CamFwd);
			const float RightDot = FVector::DotProduct(ToAttacker, CamRight);
			const float Angle = FMath::Atan2(RightDot, FwdDot); // 0 = top (ahead), +PI/2 = right

			const float Radius = 96.f;
			const float DirX = FMath::Sin(Angle);
			const float DirY = -FMath::Cos(Angle);
			const float PerpX = -DirY;
			const float PerpY = DirX;

			const FVector2D Tip(CX + DirX * (Radius + 16.f), CY + DirY * (Radius + 16.f));
			const FVector2D LeftPt(CX + DirX * Radius + PerpX * 16.f, CY + DirY * Radius + PerpY * 16.f);
			const FVector2D RightPt(CX + DirX * Radius - PerpX * 16.f, CY + DirY * Radius - PerpY * 16.f);
			const FLinearColor ArcCol(1.0f, 0.14f, 0.10f, Alpha);
			DrawLine(LeftPt.X, LeftPt.Y, Tip.X, Tip.Y, ArcCol, 4.0f);
			DrawLine(RightPt.X, RightPt.Y, Tip.X, Tip.Y, ArcCol, 4.0f);
		}
	}
}

void ATPSAOSHUD::DrawTacticalMinimap()
{
	UWorld* World = GetWorld();
	if (Canvas == nullptr || World == nullptr)
	{
		return;
	}

	EnsureUIGraphicsLoaded();

	// Clean up temporary one-shot SceneCapture2D after its single GPU capture has been queued
	if (PendingMinimapCaptureActor.IsValid())
	{
		PendingMinimapCaptureActor->Destroy();
		PendingMinimapCaptureActor.Reset();
	}
	if (!bMinimapRTCaptured)
	{
		CaptureMinimapRenderTargetOnce();
	}

	const float W = Canvas->SizeX;
	const float MapSize = 232.f;
	const float MX = W - MapSize - 18.f;
	const float MY = 44.f;

	// Exact orthographic capture bounds: Center=(0,0), Rot=(Pitch=-90, Yaw=0), OrthoWidth=18600cm
	// Under Rot(Pitch=-90, Yaw=0): Screen Right (+U) = World +Y, Screen Up (-V) = World +X
	constexpr float OrthoWidth = 18600.f;
	auto WorldToMap = [&](const FVector& Loc) -> FVector2D
	{
		const float U = FMath::Clamp(0.5f + (Loc.Y / OrthoWidth), 0.02f, 0.98f);
		const float V = FMath::Clamp(0.5f - (Loc.X / OrthoWidth), 0.02f, 0.98f);
		return FVector2D(MX + U * MapSize, MY + V * MapSize);
	};

	// One-shot GPU RenderTarget2D top-down capture (fallback to static baked texture) + SF radar bezel frame
	UTexture* ActiveMinimapTex = (MinimapRenderTarget != nullptr && bMinimapRTCaptured)
		? static_cast<UTexture*>(MinimapRenderTarget)
		: static_cast<UTexture*>(MinimapTexture);
	if (ActiveMinimapTex != nullptr)
	{
		DrawTexture(ActiveMinimapTex, MX, MY, MapSize, MapSize, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.96f), BLEND_Translucent);
	}
	else
	{
		DrawRect(FLinearColor(0.03f, 0.05f, 0.09f, 0.88f), MX, MY, MapSize, MapSize);
	}

	const APawn* LocalPawn = GetOwningPawn();
	const ETeamType LocalTeam = LocalPawn ? TPSAOSTeamUtils::GetActorTeam(LocalPawn) : ETeamType::Blue;
	const float Now = World->GetTimeSeconds();

	const FLinearColor BlueTeamCol(0.18f, 0.78f, 1.0f, 1.f);
	const FLinearColor RedTeamCol(1.0f, 0.28f, 0.22f, 1.f);
	const FLinearColor DarkOutline(0.02f, 0.03f, 0.05f, 0.95f);

	// 1) Minions (compact dots; Siege minions slightly larger)
	for (TActorIterator<ARobotMinion> It(World); It; ++It)
	{
		if (ARobotMinion* Minion = *It)
		{
			if (!TPSAOSTeamUtils::IsActorAlive(Minion)) continue;
			const FVector2D P = WorldToMap(Minion->GetActorLocation());
			const bool bSiege = (Minion->MinionType == EMinionType::Siege);
			const float R = bSiege ? 2.8f : 1.8f;
			const FLinearColor C = (TPSAOSTeamUtils::GetActorTeam(Minion) == ETeamType::Blue)
				? FLinearColor(0.32f, 0.84f, 1.0f, 0.95f)
				: FLinearColor(1.0f, 0.36f, 0.28f, 0.95f);
			DrawRect(DarkOutline, P.X - R - 0.8f, P.Y - R - 0.8f, (R + 0.8f) * 2.f, (R + 0.8f) * 2.f);
			DrawRect(C, P.X - R, P.Y - R, R * 2.f, R * 2.f);
		}
	}

	// 2) Neutral Robots (UI Graphic Icon: Overload = amber, Barrier = teal)
	for (TActorIterator<ANeutralRobot> It(World); It; ++It)
	{
		if (ANeutralRobot* NR = *It)
		{
			if (!TPSAOSTeamUtils::IsActorAlive(NR)) continue;
			const FVector2D P = WorldToMap(NR->GetActorLocation());
			const FLinearColor C = (NR->RobotType == ENeutralRobotType::Overload)
				? FLinearColor(1.0f, 0.68f, 0.16f, 1.f)
				: FLinearColor(0.24f, 0.96f, 0.90f, 1.f);
			if (TexIconNeutral != nullptr)
			{
				DrawIconCentered(TexIconNeutral, P.X, P.Y, 13.f, C);
			}
			else
			{
				DrawRect(C, P.X - 3.f, P.Y - 3.f, 6.f, 6.f);
			}
		}
	}

	// 3) Turrets (UI Graphic Icon)
	for (TActorIterator<ATurretActor> It(World); It; ++It)
	{
		if (ATurretActor* T = *It)
		{
			if (!TPSAOSTeamUtils::IsActorAlive(T)) continue;
			const FVector2D P = WorldToMap(T->GetActorLocation());
			const FLinearColor C = (TPSAOSTeamUtils::GetActorTeam(T) == ETeamType::Blue) ? BlueTeamCol : RedTeamCol;
			if (TexIconTurret != nullptr)
			{
				DrawIconCentered(TexIconTurret, P.X, P.Y, 16.f, C);
			}
			else
			{
				DrawRect(C, P.X - 4.f, P.Y - 4.f, 8.f, 8.f);
			}
		}
	}

	// 4) Production Cores (UI Graphic Hexagon Core Icon + shield ring if immune)
	for (TActorIterator<AProductionCore> It(World); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (!TPSAOSTeamUtils::IsActorAlive(Core)) continue;
			const FVector2D P = WorldToMap(Core->GetActorLocation());
			const FLinearColor C = (TPSAOSTeamUtils::GetActorTeam(Core) == ETeamType::Blue) ? BlueTeamCol : RedTeamCol;
			if (Core->IsImmune() && TexIconBarrier != nullptr)
			{
				DrawIconCentered(TexIconBarrier, P.X, P.Y, 26.f, FLinearColor(0.75f, 0.96f, 1.0f, 0.55f));
			}
			if (TexIconCore != nullptr)
			{
				DrawIconCentered(TexIconCore, P.X, P.Y, 21.f, C);
			}
			else
			{
				DrawRect(C, P.X - 5.f, P.Y - 5.f, 10.f, 10.f);
			}
		}
	}

	// 5) Central Boss (pulsing TITAN UI Graphic Emblem)
	for (TActorIterator<ACentralBoss> It(World); It; ++It)
	{
		if (ACentralBoss* Boss = *It)
		{
			if (!TPSAOSTeamUtils::IsActorAlive(Boss)) continue;
			const FVector2D P = WorldToMap(Boss->GetActorLocation());
			FLinearColor C(1.0f, 0.82f, 0.16f, 1.f);
			if (Boss->IsAlliedLanePush())
			{
				C = (TPSAOSTeamUtils::GetActorTeam(Boss) == ETeamType::Blue) ? BlueTeamCol : RedTeamCol;
			}
			const float Pulse = 1.0f + 0.16f * FMath::Sin(Now * 5.0f);
			if (TexIconBoss != nullptr)
			{
				DrawIconCentered(TexIconBoss, P.X, P.Y, 22.f * Pulse, C);
			}
			else
			{
				DrawRect(C, P.X - 5.f, P.Y - 5.f, 10.f, 10.f);
			}
		}
	}

	// 6) Players & AI Bots (allies + enemies first, local player on top with rotated graphic chevron + vision cone)
	for (TActorIterator<ATPS_Player> It(World); It; ++It)
	{
		if (ATPS_Player* Pl = *It)
		{
			if (Pl == LocalPawn || !TPSAOSTeamUtils::IsActorAlive(Pl)) continue;
			const FVector2D P = WorldToMap(Pl->GetActorLocation());
			const bool bAlly = (TPSAOSTeamUtils::GetActorTeam(Pl) == LocalTeam);
			const FLinearColor C = bAlly ? FLinearColor(0.25f, 0.86f, 1.0f, 1.f) : FLinearColor(1.0f, 0.24f, 0.20f, 1.f);
			DrawRect(DarkOutline, P.X - 4.5f, P.Y - 4.5f, 9.f, 9.f);
			DrawRect(FLinearColor::White, P.X - 3.6f, P.Y - 3.6f, 7.2f, 7.2f);
			DrawRect(C, P.X - 2.6f, P.Y - 2.6f, 5.2f, 5.2f);
		}
	}

	if (const ATPS_Player* LocalTPS = Cast<ATPS_Player>(LocalPawn))
	{
		if (TPSAOSTeamUtils::IsActorAlive(LocalTPS))
		{
			const FVector2D P = WorldToMap(LocalTPS->GetActorLocation());
			const FRotator ViewRot = LocalTPS->GetControlRotation();
			const FVector Fwd = FRotationMatrix(FRotator(0.f, ViewRot.Yaw, 0.f)).GetUnitAxis(EAxis::X);
			// Map world forward (X,Y) -> minimap screen dir (+Y, -X)
			const FVector2D MapDir = FVector2D(Fwd.Y, -Fwd.X).GetSafeNormal();
			const FVector2D MapRight(-MapDir.Y, MapDir.X);

			// Directional vision cone lines
			const float ConeLen = 24.f;
			const float ConeSpread = 13.f;
			const FVector2D ConeL = P + MapDir * ConeLen - MapRight * ConeSpread;
			const FVector2D ConeR = P + MapDir * ConeLen + MapRight * ConeSpread;
			DrawLine(P.X, P.Y, ConeL.X, ConeL.Y, FLinearColor(0.45f, 1.0f, 0.65f, 0.52f), 1.4f);
			DrawLine(P.X, P.Y, ConeR.X, ConeR.Y, FLinearColor(0.45f, 1.0f, 0.65f, 0.52f), 1.4f);
			DrawLine(ConeL.X, ConeL.Y, ConeR.X, ConeR.Y, FLinearColor(0.45f, 1.0f, 0.65f, 0.26f), 1.0f);

			if (TexIconPlayerArrow != nullptr)
			{
				// Icon points UP (screen -Y); World +X is screen UP -> Yaw=0 => Angle=0, Yaw=+90 (+Y, screen right) => Angle=+90
				DrawRotatedIcon(TexIconPlayerArrow, P.X, P.Y, 17.f, ViewRot.Yaw, FLinearColor(0.35f, 1.0f, 0.55f, 1.f));
			}
			else
			{
				DrawRect(FLinearColor(0.35f, 1.0f, 0.55f, 1.f), P.X - 3.f, P.Y - 3.f, 6.f, 6.f);
			}
		}
	}

	// Friendly Recon Sensor ward markers & detected enemy pulse rings on existing minimap
	{
		if (LocalTeam == ETeamType::Blue || LocalTeam == ETeamType::Red)
		{
			TArray<const ATacticalConsumableActor*> FriendlySensors;
			for (TActorIterator<ATacticalConsumableActor> It(World); It; ++It)
			{
				const ATacticalConsumableActor* Sensor = *It;
				if (Sensor != nullptr && Sensor->IsReconActive() && Sensor->GetOwnerTeam() == LocalTeam)
				{
					FriendlySensors.Add(Sensor);
					const FVector2D SP = WorldToMap(Sensor->GetActorLocation());
					DrawBorderedBox(SP.X - 4.f, SP.Y - 4.f, 8.f, 8.f, FLinearColor(0.20f, 0.85f, 1.0f, 0.88f), FLinearColor::White, 1.2f);
				}
			}
			if (FriendlySensors.Num() > 0)
			{
				for (TActorIterator<ATPS_Player> It(World); It; ++It)
				{
					const ATPS_Player* Enemy = *It;
					if (Enemy == nullptr || !Enemy->IsAlive_Implementation()) continue;
					const ETeamType EnemyTeam = Enemy->GetTeam_Implementation();
					if (EnemyTeam == LocalTeam || (EnemyTeam != ETeamType::Blue && EnemyTeam != ETeamType::Red)) continue;

					bool bDetected = false;
					for (const ATacticalConsumableActor* S : FriendlySensors)
					{
						if (FVector::Dist(S->GetActorLocation(), Enemy->GetActorLocation()) <= S->GetEffectRadius())
						{
							bDetected = true;
							break;
						}
					}
					if (bDetected)
					{
						const FVector2D EP = WorldToMap(Enemy->GetActorLocation());
						DrawBorderedBox(EP.X - 5.f, EP.Y - 5.f, 10.f, 10.f, FLinearColor(1.0f, 0.16f, 0.14f, 0.96f), FLinearColor::Yellow, 1.6f);
					}
				}
			}
		}
	}

	// Crisp SF radar bezel overlay on top of minimap edges
	if (TexMinimapFrame != nullptr)
	{
		DrawTexture(TexMinimapFrame, MX - 4.f, MY - 4.f, MapSize + 8.f, MapSize + 8.f, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.96f), BLEND_Translucent);
	}
	else
	{
		DrawBorderedBox(MX - 2.f, MY - 2.f, MapSize + 4.f, MapSize + 4.f, FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.28f, 0.62f, 0.92f, 0.90f), 1.8f);
	}
}

void ATPSAOSHUD::DrawCombatFeed()
{
	UWorld* World = GetWorld();
	if (Canvas == nullptr || World == nullptr)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	StructuredKillFeed.RemoveAll([Now](const FStructuredKillFeedItem& Item) { return Now >= Item.ExpireTime; });
	if (StructuredKillFeed.Num() == 0)
	{
		return;
	}

	int32 LocalPlayerId = -999;
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const APlayerState* PS = PC->PlayerState)
		{
			LocalPlayerId = PS->GetPlayerId();
		}
	}

	const float W = Canvas->SizeX;
	const float FeedW = 328.f;
	const float BaseX = W - FeedW - 18.f;
	float Y = 278.f;
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;

	auto GetWeaponTag = [](EKillSourceType Src) -> FString
	{
		switch (Src)
		{
		case EKillSourceType::SniperRifle:  return TEXT("[SNIPER]");
		case EKillSourceType::Shotgun:      return TEXT("[SHOTGUN]");
		case EKillSourceType::Melee:        return TEXT("[KNIFE]");
		case EKillSourceType::Turret:       return TEXT("[TURRET]");
		case EKillSourceType::Boss:         return TEXT("[TITAN]");
		case EKillSourceType::Minion:       return TEXT("[MINION]");
		case EKillSourceType::Environment:  return TEXT("[ENV]");
		case EKillSourceType::AssaultRifle:
		default:                            return TEXT("[M4]");
		}
	};

	const int32 MaxShow = FMath::Clamp(MaxKillFeedEntries, 1, 8);
	const int32 StartIdx = FMath::Max(0, StructuredKillFeed.Num() - MaxShow);
	for (int32 i = StructuredKillFeed.Num() - 1; i >= StartIdx; --i)
	{
		const FStructuredKillFeedItem& Item = StructuredKillFeed[i];
		const FKillFeedEvent& Evt = Item.Event;
		const float Age = Now - Item.SpawnTime;
		const float Rem = Item.ExpireTime - Now;
		const float InAlpha = FMath::Clamp(Age / 0.16f, 0.f, 1.f);
		const float OutAlpha = FMath::Clamp(Rem / 0.65f, 0.f, 1.f);
		const float Alpha = InAlpha * OutAlpha;
		const float SlideX = (1.f - FMath::SmoothStep(0.f, 1.f, InAlpha)) * 42.f;
		const float X = BaseX + SlideX;

		const bool bLocalKill = (LocalPlayerId != -999 && Evt.KillerPlayerId == LocalPlayerId);
		if (TexPanelCompact != nullptr)
		{
			const FLinearColor PanelTint = bLocalKill
				? FLinearColor(1.0f, 0.82f, 0.36f, 0.94f * Alpha)
				: FLinearColor(0.75f, 0.88f, 1.0f, 0.84f * Alpha);
			DrawTexture(TexPanelCompact, X, Y, FeedW, 26.f, 0.f, 0.f, 1.f, 1.f, PanelTint, BLEND_Translucent);
		}
		else
		{
			const FLinearColor BgCol = bLocalKill
				? FLinearColor(0.08f, 0.14f, 0.22f, 0.86f * Alpha)
				: FLinearColor(0.03f, 0.05f, 0.09f, 0.74f * Alpha);
			const FLinearColor BorderCol = bLocalKill
				? FLinearColor(1.0f, 0.78f, 0.22f, 0.95f * Alpha)
				: FLinearColor(0.28f, 0.54f, 0.80f, 0.65f * Alpha);
			DrawBorderedBox(X, Y, FeedW, 26.f, BgCol, BorderCol, bLocalKill ? 1.8f : 1.0f);
		}

		const FLinearColor BlueCol(0.30f, 0.84f, 1.0f, Alpha);
		const FLinearColor RedCol(1.0f, 0.34f, 0.28f, Alpha);
		const FLinearColor NeutralCol(0.95f, 0.82f, 0.32f, Alpha);

		const FLinearColor KCol = (Evt.KillerTeam == ETeamType::Blue) ? BlueCol : ((Evt.KillerTeam == ETeamType::Red) ? RedCol : NeutralCol);
		const FLinearColor VCol = (Evt.VictimTeam == ETeamType::Blue) ? BlueCol : ((Evt.VictimTeam == ETeamType::Red) ? RedCol : NeutralCol);

		float CurX = X + 11.f;
		const float TextY = Y + 5.f;
		float TW = 0.f, TH = 0.f;

		DrawText(Evt.KillerName, KCol, CurX, TextY, Font, 0.84f);
		GetTextSize(Evt.KillerName, TW, TH, Font, 0.84f);
		CurX += TW + 8.f;

		// Crisp weapon / source graphic icon
		UTexture2D* SrcIcon = TexWeaponAR;
		float IconW = 42.f;
		float IconH = 16.f;
		switch (Evt.WeaponSource)
		{
		case EKillSourceType::SniperRifle: SrcIcon = TexWeaponSniper; IconW = 44.f; IconH = 16.f; break;
		case EKillSourceType::Melee:       SrcIcon = TexWeaponKnife;  IconW = 36.f; IconH = 15.f; break;
		case EKillSourceType::Turret:      SrcIcon = TexIconTurret;   IconW = 16.f; IconH = 16.f; break;
		case EKillSourceType::Boss:        SrcIcon = TexIconBoss;     IconW = 16.f; IconH = 16.f; break;
		case EKillSourceType::Minion:
		case EKillSourceType::Environment: SrcIcon = TexIconKillSkull; IconW = 16.f; IconH = 16.f; break;
		default:                           SrcIcon = TexWeaponAR;     IconW = 42.f; IconH = 16.f; break;
		}
		if (SrcIcon != nullptr)
		{
			DrawTexture(SrcIcon, CurX, Y + (26.f - IconH) * 0.5f, IconW, IconH, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.95f, 0.98f, 1.f, 0.95f * Alpha), BLEND_Translucent);
			CurX += IconW + 6.f;
		}
		else
		{
			const FString WTag = GetWeaponTag(Evt.WeaponSource);
			DrawText(WTag, FLinearColor(0.86f, 0.90f, 0.96f, 0.92f * Alpha), CurX, TextY, Font, 0.78f);
			GetTextSize(WTag, TW, TH, Font, 0.78f);
			CurX += TW + 5.f;
		}

		if (Evt.bIsHeadshot)
		{
			if (TexIconHeadshot != nullptr)
			{
				DrawIconCentered(TexIconHeadshot, CurX + 8.f, Y + 13.f, 17.f, FLinearColor(1.0f, 0.30f, 0.22f, Alpha));
				CurX += 20.f;
			}
			else
			{
				const FString HSTag = TEXT("[HS]");
				DrawText(HSTag, FLinearColor(1.0f, 0.22f, 0.16f, Alpha), CurX, TextY, Font, 0.78f);
				GetTextSize(HSTag, TW, TH, Font, 0.78f);
				CurX += TW + 5.f;
			}
		}
		if (Evt.bIsShutdown)
		{
			const FString SDTag = TEXT("[SD]");
			DrawText(SDTag, FLinearColor(1.0f, 0.75f, 0.18f, Alpha), CurX, TextY, Font, 0.78f);
			GetTextSize(SDTag, TW, TH, Font, 0.78f);
			CurX += TW + 5.f;
		}

		DrawText(Evt.VictimName, VCol, CurX, TextY, Font, 0.84f);
		Y += 29.f;
	}
}

void ATPSAOSHUD::HandleKillConfirmed(const FKillConfirmData& ConfirmData)
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}
	if (const ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>())
	{
		if (GS->bEndCinematicActive)
		{
			return;
		}
	}

	const float Now = World->GetTimeSeconds();
	TPSAOSFeel::PlayKillConfirmSound(World, ConfirmData);

	// Crisp local kill-confirm tactile camera punch (skip for routine minions to avoid spam)
	if (ConfirmData.TargetType != EKillTargetType::Minion)
	{
		if (APlayerController* PC = GetOwningPlayerController())
		{
			if (ATPS_Player* LocalPawn = Cast<ATPS_Player>(PC->GetPawn()))
			{
				const float PunchAmp = (ConfirmData.TargetType == EKillTargetType::CentralBoss || ConfirmData.bIsHeadshot)
					? 0.28f
					: ((ConfirmData.TargetType == EKillTargetType::Player || ConfirmData.TargetType == EKillTargetType::Turret) ? 0.20f : 0.14f);
				LocalPawn->TriggerCameraShake(PunchAmp, 0.15f);
			}
		}
	}

	// 1) Differentiated Kill Hitmarker (Minion = subtle cyan-white mini-X; Player/Obj = bold crimson pop-X)
	bKillHitmarkerMinion = (ConfirmData.TargetType == EKillTargetType::Minion);
	bKillHitmarkerHeadshot = ConfirmData.bIsHeadshot;
	KillHitmarkerDuration = bKillHitmarkerMinion ? 0.24f : 0.56f;
	KillHitmarkerExpireTime = Now + KillHitmarkerDuration;

	// 2) Floating ELIMINATED / Reward popup (do not overwrite an active Player/Boss/Turret banner with a Minion kill)
	const bool bHighPriorityActive = (Now < KillConfirmExpireTime) && (ActiveKillConfirm.TargetType != EKillTargetType::Minion);
	if (ConfirmData.TargetType != EKillTargetType::Minion || !bHighPriorityActive)
	{
		ActiveKillConfirm = ConfirmData;
		KillConfirmSpawnTime = Now;
		KillConfirmExpireTime = Now + ((ConfirmData.TargetType == EKillTargetType::Minion) ? 1.05f : 1.95f);
	}

	// 3) Queue personal Special Kill banners cleanly (priority order, no overlap)
	FString LocalName = TEXT("YOU");
	ETeamType LocalTeam = ETeamType::Blue;
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const ATPSAOSPlayerState* PS = PC->GetPlayerState<ATPSAOSPlayerState>())
		{
			if (!PS->GetPlayerName().IsEmpty()) LocalName = PS->GetPlayerName();
			LocalTeam = PS->Team;
		}
	}
	auto Enqueue = [&](ESpecialKillEvent Evt)
	{
		if (Evt == ESpecialKillEvent::None) return;
		FQueuedSpecialBanner B;
		B.KillerName = LocalName;
		B.KillerTeam = LocalTeam;
		B.Event = Evt;
		B.bIsLocalKiller = true;
		SpecialBannerQueue.Add(B);
	};
	if (ConfirmData.bIsFirstBlood) Enqueue(ESpecialKillEvent::FirstBlood);
	if (ConfirmData.bIsShutdown) Enqueue(ESpecialKillEvent::Shutdown);
	Enqueue(ConfirmData.MultiKillEvent);
	Enqueue(ConfirmData.StreakEvent);
}

void ATPSAOSHUD::HandleKillFeedReceived(const FKillFeedEvent& KillEvent)
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	FStructuredKillFeedItem Item;
	Item.Event = KillEvent;
	Item.SpawnTime = Now;
	Item.ExpireTime = Now + FMath::Max(1.0f, KillFeedDuration);
	StructuredKillFeed.Add(Item);
	const int32 MaxCap = FMath::Clamp(MaxKillFeedEntries, 1, 8);
	while (StructuredKillFeed.Num() > MaxCap)
	{
		StructuredKillFeed.RemoveAt(0);
	}
}

void ATPSAOSHUD::HandleSpecialKillBroadcast(const FString& KillerName, ETeamType KillerTeam, ESpecialKillEvent SpecialEvent)
{
	if (SpecialEvent == ESpecialKillEvent::None)
	{
		return;
	}
	// Avoid duplicating a banner already queued locally by HandleKillConfirmed for the local killer
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const APlayerState* PS = PC->PlayerState)
		{
			if (PS->GetPlayerName() == KillerName)
			{
				return;
			}
		}
	}
	FQueuedSpecialBanner B;
	B.KillerName = KillerName;
	B.KillerTeam = KillerTeam;
	B.Event = SpecialEvent;
	B.bIsLocalKiller = false;
	SpecialBannerQueue.Add(B);
}

void ATPSAOSHUD::DrawKillConfirmation()
{
	UWorld* World = GetWorld();
	if (Canvas == nullptr || World == nullptr)
	{
		return;
	}

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float CX = W * 0.5f;
	const float CY = H * 0.5f;
	const float Now = World->GetTimeSeconds();
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

	// 1) Crimson Kill Hitmarker (or compact Minion Kill X) at screen center
	if (Now < KillHitmarkerExpireTime && KillHitmarkerDuration > 0.01f)
	{
		const float LifeFrac = FMath::Clamp((KillHitmarkerExpireTime - Now) / KillHitmarkerDuration, 0.f, 1.f);
		const float Alpha = FMath::Clamp(LifeFrac * 1.45f, 0.f, 1.f);
		const float Pop = 1.0f + (bKillHitmarkerMinion ? 0.22f : 0.55f) * (LifeFrac * LifeFrac);
		const float Dirs[4][2] = { { -1.f, -1.f }, { 1.f, -1.f }, { -1.f, 1.f }, { 1.f, 1.f } };

		if (bKillHitmarkerMinion)
		{
			const float In = 5.f * Pop;
			const float Out = 13.f * Pop;
			const FLinearColor Col(0.45f, 0.95f, 1.0f, Alpha);
			for (int32 i = 0; i < 4; ++i)
			{
				DrawLine(CX + Dirs[i][0] * Out, CY + Dirs[i][1] * Out, CX + Dirs[i][0] * In, CY + Dirs[i][1] * In, Col, 2.4f);
			}
		}
		else
		{
			const float In1 = 7.f * Pop;
			const float Out1 = 24.f * Pop;
			const float In2 = 27.f * Pop;
			const float Out2 = 34.f * Pop;
			const FLinearColor Shadow(0.f, 0.f, 0.f, 0.80f * Alpha);
			const FLinearColor Crimson(1.0f, 0.10f, 0.08f, Alpha);
			const FLinearColor Gold(1.0f, 0.82f, 0.24f, Alpha);
			for (int32 i = 0; i < 4; ++i)
			{
				DrawLine(CX + Dirs[i][0] * Out1 + 1.5f, CY + Dirs[i][1] * Out1 + 1.5f, CX + Dirs[i][0] * In1 + 1.5f, CY + Dirs[i][1] * In1 + 1.5f, Shadow, 5.2f);
				DrawLine(CX + Dirs[i][0] * Out1, CY + Dirs[i][1] * Out1, CX + Dirs[i][0] * In1, CY + Dirs[i][1] * In1, Crimson, 4.2f);
				if (bKillHitmarkerHeadshot)
				{
					DrawLine(CX + Dirs[i][0] * Out2, CY + Dirs[i][1] * Out2, CX + Dirs[i][0] * In2, CY + Dirs[i][1] * In2, Gold, 3.0f);
				}
			}
		}
	}

	// 2) Lower-Center ELIMINATED + Victim Name + Floating +XP Reward
	if (Now < KillConfirmExpireTime)
	{
		const float TotalDur = FMath::Max(0.2f, KillConfirmExpireTime - KillConfirmSpawnTime);
		const float Age = Now - KillConfirmSpawnTime;
		const float Rem = KillConfirmExpireTime - Now;
		const float InAlpha = FMath::Clamp(Age / 0.12f, 0.f, 1.f);
		const float OutAlpha = FMath::Clamp(Rem / 0.40f, 0.f, 1.f);
		const float Alpha = InAlpha * OutAlpha;
		const float FloatUp = (Age / TotalDur) * 26.f;
		const float PopScale = FMath::Lerp(1.24f, 1.0f, FMath::SmoothStep(0.f, 1.f, InAlpha));

		if (ActiveKillConfirm.TargetType == EKillTargetType::Minion)
		{
			const FString RewardStr = FString::Printf(TEXT("+%d XP"), ActiveKillConfirm.XPReward);
			float RW = 0.f, RH = 0.f;
			GetTextSize(RewardStr, RW, RH, Font, 0.95f);
			DrawText(RewardStr, FLinearColor(0.55f, 0.96f, 1.0f, Alpha), CX - RW * 0.5f, H * 0.58f - FloatUp, Font, 0.95f);
			return;
		}

		FString Header = ActiveKillConfirm.bIsHeadshot ? TEXT("헤드샷 처치") : TEXT("적 처치");
		FLinearColor AccentCol(1.0f, 0.24f, 0.18f, Alpha);
		if (ActiveKillConfirm.TargetType == EKillTargetType::NeutralOverload)
		{
			Header = TEXT("과부하 버프 획득");
			AccentCol = FLinearColor(1.0f, 0.64f, 0.14f, Alpha);
		}
		else if (ActiveKillConfirm.TargetType == EKillTargetType::NeutralBarrier)
		{
			Header = TEXT("방벽 버프 획득");
			AccentCol = FLinearColor(0.22f, 0.92f, 0.88f, Alpha);
		}
		else if (ActiveKillConfirm.TargetType == EKillTargetType::Turret)
		{
			Header = TEXT("적 포탑 파괴");
			AccentCol = FLinearColor(1.0f, 0.72f, 0.18f, Alpha);
		}
		else if (ActiveKillConfirm.TargetType == EKillTargetType::CentralBoss)
		{
			Header = TEXT("중앙 보스 처치");
			AccentCol = FLinearColor(1.0f, 0.82f, 0.22f, Alpha);
		}

		const float BaseY = H * 0.63f - FloatUp;
		UTexture2D* KillIcon = ActiveKillConfirm.bIsHeadshot ? TexIconHeadshot : TexIconKillSkull;
		if (ActiveKillConfirm.TargetType == EKillTargetType::NeutralOverload) KillIcon = TexIconOverload;
		else if (ActiveKillConfirm.TargetType == EKillTargetType::NeutralBarrier) KillIcon = TexIconBarrier;
		else if (ActiveKillConfirm.TargetType == EKillTargetType::Turret) KillIcon = TexIconTurret;
		else if (ActiveKillConfirm.TargetType == EKillTargetType::CentralBoss) KillIcon = TexIconBoss;

		if (KillIcon != nullptr)
		{
			DrawIconCentered(KillIcon, CX, BaseY - 20.f, 34.f * PopScale, AccentCol);
		}

		float HW = 0.f, HH = 0.f;
		GetTextSize(Header, HW, HH, Font, 1.15f * PopScale);
		DrawText(Header, AccentCol, CX - HW * 0.5f, BaseY, Font, 1.15f * PopScale);

		FString Detail = ActiveKillConfirm.VictimName;
		if (ActiveKillConfirm.XPReward > 0)
		{
			Detail += FString::Printf(TEXT("   +%d XP"), ActiveKillConfirm.XPReward);
		}
		float DW = 0.f, DH = 0.f;
		GetTextSize(Detail, DW, DH, Font, 0.98f);
		DrawText(Detail, FLinearColor(0.95f, 0.97f, 1.0f, Alpha), CX - DW * 0.5f, BaseY + 24.f, Font, 0.98f);
	}
}

void ATPSAOSHUD::DrawSpecialKillBanner()
{
	UWorld* World = GetWorld();
	if (Canvas == nullptr || World == nullptr)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	if (Now >= SpecialBannerExpireTime)
	{
		if (SpecialBannerQueue.Num() > 0)
		{
			ActiveSpecialBanner = SpecialBannerQueue[0];
			SpecialBannerQueue.RemoveAt(0);
			SpecialBannerSpawnTime = Now;
			SpecialBannerExpireTime = Now + 2.35f;
			TPSAOSFeel::PlaySpecialKillSound(World, ActiveSpecialBanner.Event);
		}
		else
		{
			return;
		}
	}

	const float Age = Now - SpecialBannerSpawnTime;
	const float Rem = SpecialBannerExpireTime - Now;
	const float InAlpha = FMath::Clamp(Age / 0.16f, 0.f, 1.f);
	const float OutAlpha = FMath::Clamp(Rem / 0.45f, 0.f, 1.f);
	const float Alpha = InAlpha * OutAlpha;
	const float PopScale = FMath::Lerp(1.32f, 1.0f, FMath::SmoothStep(0.f, 1.f, InAlpha));

	FString Title = TEXT("MULTI KILL");
	FLinearColor Accent(1.0f, 0.78f, 0.22f, Alpha);
	switch (ActiveSpecialBanner.Event)
	{
	case ESpecialKillEvent::FirstBlood:   Title = TEXT("FIRST BLOOD");   Accent = FLinearColor(1.0f, 0.18f, 0.14f, Alpha); break;
	case ESpecialKillEvent::DoubleKill:   Title = TEXT("DOUBLE KILL");   Accent = FLinearColor(0.28f, 0.86f, 1.0f, Alpha); break;
	case ESpecialKillEvent::TripleKill:   Title = TEXT("TRIPLE KILL");   Accent = FLinearColor(1.0f, 0.62f, 0.14f, Alpha); break;
	case ESpecialKillEvent::QuadraKill:   Title = TEXT("QUADRA KILL");   Accent = FLinearColor(1.0f, 0.22f, 0.16f, Alpha); break;
	case ESpecialKillEvent::KillingSpree: Title = TEXT("KILLING SPREE"); Accent = FLinearColor(0.32f, 0.96f, 0.68f, Alpha); break;
	case ESpecialKillEvent::Rampage:      Title = TEXT("RAMPAGE");       Accent = FLinearColor(1.0f, 0.48f, 0.12f, Alpha); break;
	case ESpecialKillEvent::Unstoppable:  Title = TEXT("UNSTOPPABLE");   Accent = FLinearColor(1.0f, 0.82f, 0.20f, Alpha); break;
	case ESpecialKillEvent::Shutdown:     Title = TEXT("SHUTDOWN");      Accent = FLinearColor(0.95f, 0.30f, 1.0f, Alpha); break;
	default: return;
	}

	const float W = Canvas->SizeX;
	const float CX = W * 0.5f;
	const float Y = 110.f;
	const float BoxW = 380.f;
	const float BoxH = 66.f;
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

	if (TexPanelBanner != nullptr)
	{
		DrawTexture(TexPanelBanner, CX - BoxW * 0.5f, Y, BoxW, BoxH, 0.f, 0.f, 1.f, 1.f,
		            FLinearColor(Accent.R * 0.85f + 0.15f, Accent.G * 0.85f + 0.15f, Accent.B * 0.85f + 0.15f, 0.94f * Alpha), BLEND_Translucent);
	}
	else
	{
		DrawBorderedBox(CX - BoxW * 0.5f, Y, BoxW, BoxH, FLinearColor(0.02f, 0.04f, 0.08f, 0.84f * Alpha), Accent, 2.0f);
	}
	if (TexIconKillSkull != nullptr)
	{
		DrawIconCentered(TexIconKillSkull, CX - BoxW * 0.5f + 36.f, Y + BoxH * 0.5f, 30.f * PopScale, Accent);
		DrawIconCentered(TexIconKillSkull, CX + BoxW * 0.5f - 36.f, Y + BoxH * 0.5f, 30.f * PopScale, Accent);
	}

	float TW = 0.f, TH = 0.f;
	GetTextSize(Title, TW, TH, Font, 1.38f * PopScale);
	DrawText(Title, Accent, CX - TW * 0.5f, Y + 14.f, Font, 1.38f * PopScale);

	float KW = 0.f, KH = 0.f;
	GetTextSize(ActiveSpecialBanner.KillerName, KW, KH, Font, 0.88f);
	DrawText(ActiveSpecialBanner.KillerName, FLinearColor(0.92f, 0.95f, 1.0f, 0.92f * Alpha), CX - KW * 0.5f, Y + 39.f, Font, 0.88f);
}

// ============================================================================
// Tactical Armory Overlay, Credit HUD, 4-Slot Consumables & Recon Pings
// ============================================================================

bool ATPSAOSHUD::IsArmoryOpen() const
{
	return (ArmoryWidget != nullptr && ArmoryWidget->IsArmoryOpen());
}

void ATPSAOSHUD::ToggleArmoryFromInput()
{
	APlayerController* PC = GetOwningPlayerController();
	ATPS_Player* Player = Cast<ATPS_Player>(GetOwningPawn());
	ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr;
	if (PC == nullptr || Player == nullptr || GS == nullptr) return;

	if (IsArmoryOpen())
	{
		ArmoryWidget->CloseArmory();
		bOpenedArmoryInSupplyZone = false;
		return;
	}

	if (GS->MatchPhase == EMatchPhase::InProgress && !GS->bEndCinematicActive && Player->IsAlive_Implementation())
	{
		if (ArmoryWidget == nullptr)
		{
			ArmoryWidget = CreateWidget<UTacticalArmoryWidget>(PC, UTacticalArmoryWidget::StaticClass());
			if (ArmoryWidget != nullptr)
			{
				ArmoryWidget->AddToViewport(80);
			}
		}
		if (ArmoryWidget != nullptr)
		{
			bOpenedArmoryInSupplyZone = GS->IsPlayerInFriendlySupplyZone(Player);
			ArmoryWidget->OpenArmory();
		}
	}
}

void ATPSAOSHUD::CloseArmoryFromInput()
{
	if (IsArmoryOpen())
	{
		ArmoryWidget->CloseArmory();
		bOpenedArmoryInSupplyZone = false;
	}
}

void ATPSAOSHUD::HandleArmoryAndConsumableInputs(ATPS_Player* Player, ATPSAOSGameState* GS)
{
	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr || Player == nullptr || GS == nullptr) return;

	const bool bInZone = GS->IsPlayerInFriendlySupplyZone(Player);
	if (bInZone && !bWasInSupplyZone && GS->MatchPhase == EMatchPhase::InProgress)
	{
		TPSAOSFeel::PlaySound2D(GetWorld(), TEXT("/Game/Audio/Armory/S_Armory_SupplyConnect.S_Armory_SupplyConnect"), 0.58f, 0.98f, 1.03f);
	}
	bWasInSupplyZone = bInZone;

	// Auto-close Armory if player leaves Supply Zone after opening it inside, or dies / match ends
	if (IsArmoryOpen())
	{
		if (GS->MatchPhase != EMatchPhase::InProgress || GS->bEndCinematicActive || !Player->IsAlive_Implementation() || (bOpenedArmoryInSupplyZone && !bInZone))
		{
			ArmoryWidget->CloseArmory();
			bOpenedArmoryInSupplyZone = false;
			return;
		}
		if (PC->WasInputKeyJustPressed(EKeys::Escape))
		{
			ArmoryWidget->CloseArmory();
			bOpenedArmoryInSupplyZone = false;
		}
		return;
	}

	// Consumable Hotkeys [4], [5], [6], [7]
	if (GS->MatchPhase == EMatchPhase::InProgress && !GS->bEndCinematicActive && Player->IsAlive_Implementation())
	{
		if (ATPSAOSPlayerState* PS = Player->GetPlayerState<ATPSAOSPlayerState>())
		{
			if (PC->WasInputKeyJustPressed(EKeys::Four))  PS->Server_UseConsumableSlot(0);
			if (PC->WasInputKeyJustPressed(EKeys::Five))  PS->Server_UseConsumableSlot(1);
			if (PC->WasInputKeyJustPressed(EKeys::Six))   PS->Server_UseConsumableSlot(2);
			if (PC->WasInputKeyJustPressed(EKeys::Seven)) PS->Server_UseConsumableSlot(3);
		}
	}
}

void ATPSAOSHUD::DrawArmoryCreditAndConsumableHUD(ATPS_Player* Player, ATPSAOSGameState* GS, UFont* Font, float W, float H)
{
	if (Player == nullptr || GS == nullptr || Canvas == nullptr) return;
	ATPSAOSPlayerState* PS = Player->GetPlayerState<ATPSAOSPlayerState>();
	if (PS == nullptr) return;

	if (TexArmorySlotFrame == nullptr)
	{
		TexArmorySlotFrame = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Armory/T_Armory_SlotFrame.T_Armory_SlotFrame"));
	}
	if (TexArmoryCreditIcon == nullptr)
	{
		TexArmoryCreditIcon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Armory/T_Armory_Icon_Credit.T_Armory_Icon_Credit"));
	}

	// Smooth animated credit counter
	const float TargetCR = static_cast<float>(PS->Credits);
	DisplayedCreditsSmooth = FMath::FInterpTo(DisplayedCreditsSmooth, TargetCR, GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f, 10.f);
	if (FMath::Abs(DisplayedCreditsSmooth - TargetCR) < 1.f) DisplayedCreditsSmooth = TargetCR;

	const bool bInZone = GS->IsPlayerInFriendlySupplyZone(Player);
	const FLinearColor CyanCol(0.45f, 0.88f, 1.0f, 0.96f);
	const FLinearColor GoldCol(0.96f, 0.78f, 0.29f, 1.0f);

	// 1) Credit Panel right above Bottom-Left HP panel (X=24, Y=H-206, W=246, H=54)
	const float CrX = 24.f;
	const float CrY = H - 206.f;
	const float CrW = 246.f;
	const float CrH = 54.f;

	if (bInZone)
	{
		DrawBorderedBox(CrX, CrY - 26.f, CrW, 22.f, FLinearColor(0.04f, 0.16f, 0.24f, 0.88f), CyanCol, 1.3f);
		DrawText(TEXT("보급 구역 연결됨"), CyanCol, CrX + 12.f, CrY - 23.f, Font, 0.82f);
	}

	const FLinearColor BorderCol = bInZone ? CyanCol : FLinearColor(0.75f, 0.60f, 0.24f, 0.82f);
	DrawBorderedBox(CrX, CrY, CrW, CrH, FLinearColor(0.04f, 0.07f, 0.11f, 0.82f), BorderCol, bInZone ? 2.0f : 1.3f);

	if (TexArmoryCreditIcon != nullptr)
	{
		DrawTexture(TexArmoryCreditIcon, CrX + 10.f, CrY + 11.f, 28.f, 28.f, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
	}
	DrawText(FString::Printf(TEXT("CR %d"), FMath::RoundToInt(DisplayedCreditsSmooth)), GoldCol, CrX + 46.f, CrY + 8.f, Font, 1.22f);
	DrawText(bInZone ? TEXT("[P] 무기고 열기") : TEXT("[P] 무기고 열람"), bInZone ? CyanCol : FLinearColor(0.65f, 0.74f, 0.82f, 0.90f), CrX + 46.f, CrY + 32.f, Font, 0.82f);

	// Temporary Shield Battery readout badge right next to Credit panel if active
	if (PS->TempBatteryShield > 0.5f && PS->TempBatteryShieldRemaining > 0.f)
	{
		DrawBorderedBox(CrX + CrW + 8.f, CrY + 12.f, 166.f, 32.f, FLinearColor(0.05f, 0.15f, 0.24f, 0.88f), CyanCol, 1.3f);
		DrawText(FString::Printf(TEXT("보호막 +%.0f (%.0f초)"), PS->TempBatteryShield, PS->TempBatteryShieldRemaining), CyanCol, CrX + CrW + 16.f, CrY + 20.f, Font, 0.82f);
	}

	// 2) 4 Horizontal Consumable Slots [4][5][6][7] to the right of Bottom-Left HP panel (zero overlap with Center Dash!)
	const float SlotStartX = 334.f;
	const float SlotY = H - 82.f;
	const float SlotSize = 48.f;
	const float SlotGap = 6.f;
	static const TCHAR* KeyLabels[4] = { TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7") };

	for (int32 i = 0; i < 4; ++i)
	{
		const float SX = SlotStartX + i * (SlotSize + SlotGap);
		const bool bHasItem = PS->ConsumableSlots.IsValidIndex(i) && !PS->ConsumableSlots[i].IsEmpty();

		if (TexArmorySlotFrame != nullptr)
		{
			DrawTexture(TexArmorySlotFrame, SX, SlotY, SlotSize, SlotSize, 0.f, 0.f, 1.f, 1.f,
			            bHasItem ? FLinearColor(0.85f, 0.96f, 1.0f, 0.95f) : FLinearColor(0.45f, 0.52f, 0.60f, 0.65f), BLEND_Translucent);
		}
		else
		{
			DrawBorderedBox(SX, SlotY, SlotSize, SlotSize, FLinearColor(0.04f, 0.07f, 0.11f, 0.78f),
			                bHasItem ? CyanCol : FLinearColor(0.28f, 0.36f, 0.44f, 0.65f), 1.2f);
		}

		DrawText(KeyLabels[i], FLinearColor(0.70f, 0.82f, 0.92f, 0.90f), SX + 4.f, SlotY + 3.f, Font, 0.76f);

		if (bHasItem)
		{
			if (const FArmoryCatalogItem* Item = FArmoryCatalog::FindConsumableItem(PS->ConsumableSlots[i].Type))
			{
				if (UTexture2D* IconTex = LoadObject<UTexture2D>(nullptr, *Item->IconPath))
				{
					DrawTexture(IconTex, SX + 9.f, SlotY + 9.f, 30.f, 30.f, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
				}
			}
			DrawText(FString::Printf(TEXT("x%d"), PS->ConsumableSlots[i].Count), GoldCol, SX + 28.f, SlotY + 33.f, Font, 0.80f);
		}
	}

	// 3) Active Medkit Channel Progress Bar above center-bottom Dash gauge
	if (PS->IsChannelingMedkit())
	{
		const float Prog = 1.f - FMath::Clamp(PS->MedkitUseRemaining / FMath::Max(0.1f, PS->MedkitUseDuration), 0.f, 1.f);
		const float BarW = 240.f;
		const float BX = W * 0.5f - BarW * 0.5f;
		const float BY = H - 122.f;
		DrawBorderedBox(BX, BY, BarW, 34.f, FLinearColor(0.03f, 0.08f, 0.06f, 0.88f), FLinearColor(0.38f, 0.94f, 0.58f, 0.95f), 1.5f);
		DrawText(FString::Printf(TEXT("치료 키트 사용 중... %.1f초"), PS->MedkitUseRemaining), FLinearColor(0.55f, 1.0f, 0.72f, 1.f), BX + 18.f, BY + 4.f, Font, 0.85f);
		DrawRect(FLinearColor(0.10f, 0.20f, 0.14f, 0.92f), BX + 12.f, BY + 22.f, BarW - 24.f, 7.f);
		DrawRect(FLinearColor(0.35f, 0.96f, 0.58f, 0.98f), BX + 12.f, BY + 22.f, (BarW - 24.f) * Prog, 7.f);
	}
}

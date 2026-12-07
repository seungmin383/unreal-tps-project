#include "TPSAOSHUD.h"

#include "CentralBoss.h"
#include "LobbyWidget.h"
#include "NeutralRobot.h"
#include "PlayerCombatComp.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "ProductionCore.h"
#include "RobotMinion.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "TurretActor.h"
#include "Blueprint/UserWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

void ATPSAOSHUD::BeginPlay()
{
	Super::BeginPlay();
	EnsureDelegatesBound();
}

void ATPSAOSHUD::EnsureDelegatesBound()
{
	if (!bGameStateBound && GetWorld() != nullptr)
	{
		if (ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
		{
			GS->OnMatchAnnouncement.AddDynamic(this, &ATPSAOSHUD::HandleMatchAnnouncement);
			bGameStateBound = true;
		}
	}

	if (!bPlayerCombatBound && GetOwningPawn() != nullptr)
	{
		if (ATPS_Player* Player = Cast<ATPS_Player>(GetOwningPawn()))
		{
			if (Player->playerCombatComponent != nullptr)
			{
				Player->playerCombatComponent->OnHitMarker.AddDynamic(this, &ATPSAOSHUD::HandleHitMarker);
				bPlayerCombatBound = true;
			}
		}
	}
}

void ATPSAOSHUD::HandleMatchAnnouncement(const FText& Message)
{
	LastAnnouncement = Message;
	if (GetWorld() != nullptr)
	{
		AnnouncementExpireTime = GetWorld()->GetTimeSeconds() + 4.5f;
	}
}

void ATPSAOSHUD::HandleHitMarker(float DamageDealt, bool bIsHeadshot)
{
	LastHitDamage = DamageDealt;
	bLastHitHeadshot = bIsHeadshot;
	if (GetWorld() != nullptr)
	{
		HitMarkerExpireTime = GetWorld()->GetTimeSeconds() + 0.35f;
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
		if (GSCheck->MatchPhase == EMatchPhase::Waiting)
		{
			return;
		}
	}

	// 0) World-space projected overhead Health Bars (Minions on damage, Turrets/Boss/Players/Cores always)
	DrawWorldHealthBars();

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float Now = GetWorld()->GetTimeSeconds();
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

	// 1) Top Center: Core HP, Timer, Kills, Buffs
	if (ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
	{
		const float RemTime = GS->GetRemainingMatchTime();
		const int32 Mins = FMath::FloorToInt(RemTime / 60.f);
		const int32 Secs = FMath::FloorToInt(FMath::Fmod(RemTime, 60.f));

		const FString TopBar = FString::Printf(
			TEXT("BLUE CORE %.0f%%  [%d]   |   %02d:%02d   |   [%d]  RED CORE %.0f%%"),
			GS->BlueCoreHPRatio * 100.f,
			GS->BlueKills,
			Mins,
			Secs,
			GS->RedKills,
			GS->RedCoreHPRatio * 100.f
		);

		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), W * 0.5f - 280.f, 16.f, 560.f, 36.f);
		DrawText(TopBar, FLinearColor::White, W * 0.5f - 250.f, 24.f, Font, 1.15f);

		if (GS->bIsBossActive)
		{
			DrawText(TEXT("CENTRAL BOSS ACTIVE!"), FLinearColor(1.f, 0.6f, 0.1f, 1.f), W * 0.5f - 95.f, 58.f, Font, 1.1f);
		}
		else if (GS->BlueWaveBuffRemaining > 0.f || GS->RedWaveBuffRemaining > 0.f)
		{
			const FString BuffStr = (GS->BlueWaveBuffRemaining > 0.f)
				? FString::Printf(TEXT("BLUE WAVE BUFF: %.0fs"), GS->BlueWaveBuffRemaining)
				: FString::Printf(TEXT("RED WAVE BUFF: %.0fs"), GS->RedWaveBuffRemaining);
			DrawText(BuffStr, FLinearColor::Yellow, W * 0.5f - 95.f, 58.f, Font, 1.1f);
		}

		if (GS->MatchPhase == EMatchPhase::Ended)
		{
			const FString WinStr = (GS->WinningTeam == ETeamType::Blue)
				? TEXT("BLUE TEAM VICTORY!")
				: ((GS->WinningTeam == ETeamType::Red) ? TEXT("RED TEAM VICTORY!") : TEXT("MATCH DRAW"));
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), W * 0.5f - 220.f, H * 0.35f, 440.f, 64.f);
			DrawText(WinStr, FLinearColor::Yellow, W * 0.5f - 150.f, H * 0.35f + 18.f, Font, 1.8f);
		}
	}

	// Announcement banner
	if (Now < AnnouncementExpireTime && !LastAnnouncement.IsEmpty())
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), W * 0.5f - 260.f, 88.f, 520.f, 32.f);
		DrawText(LastAnnouncement.ToString(), FLinearColor::Yellow, W * 0.5f - 240.f, 94.f, Font, 1.05f);
	}

	// 2) Hitmarker at screen center
	if (Now < HitMarkerExpireTime)
	{
		const FLinearColor Color = bLastHitHeadshot ? FLinearColor::Red : FLinearColor::White;
		const float CX = W * 0.5f;
		const float CY = H * 0.5f;
		DrawLine(CX - 10.f, CY - 10.f, CX - 4.f, CY - 4.f, Color, 2.f);
		DrawLine(CX + 10.f, CY - 10.f, CX + 4.f, CY - 4.f, Color, 2.f);
		DrawLine(CX - 10.f, CY + 10.f, CX - 4.f, CY + 4.f, Color, 2.f);
		DrawLine(CX + 10.f, CY + 10.f, CX + 4.f, CY + 4.f, Color, 2.f);
		DrawText(FString::Printf(TEXT("%.0f"), LastHitDamage), Color, CX + 14.f, CY - 12.f, Font, 1.1f);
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
		const float BoxY = H - 120.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), BoxX, BoxY, 270.f, 92.f);

		const FString TeamTag = (TPSAOSTeamUtils::GetActorTeam(Player) == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED");
		const float CurShield = Stat->GetCurrentShield();
		const FString HPHeader = (CurShield > 0.1f)
			? FString::Printf(TEXT("[%s] Lv.%d   HP %.0f / %.0f  (+%.0f)"), *TeamTag, Stat->GetLevel(), Stat->GetCurrentHP(), Stat->GetMaxHP(), CurShield)
			: FString::Printf(TEXT("[%s] Lv.%d   HP %.0f / %.0f"), *TeamTag, Stat->GetLevel(), Stat->GetCurrentHP(), Stat->GetMaxHP());
		DrawText(HPHeader, FLinearColor::White, BoxX + 12.f, BoxY + 10.f, Font, 1.05f);

		// HP bar + Barrier shield bar overlay
		DrawRect(FLinearColor(0.2f, 0.2f, 0.2f, 0.9f), BoxX + 12.f, BoxY + 34.f, 246.f, 14.f);
		DrawRect(FLinearColor(0.15f, 0.85f, 0.25f, 0.95f), BoxX + 12.f, BoxY + 34.f, 246.f * Stat->GetHealthRatio(), 14.f);
		if (CurShield > 0.1f && Stat->GetMaxHP() > 0.f)
		{
			const float ShieldBarW = FMath::Clamp(246.f * (CurShield / Stat->GetMaxHP()), 0.f, 246.f);
			DrawRect(FLinearColor(0.20f, 0.78f, 1.0f, 0.92f), BoxX + 12.f, BoxY + 34.f, ShieldBarW, 5.f);
		}

		// Active Neutral Robot Buffs above HP box
		float BuffY = BoxY - 30.f;
		if (Stat->GetPendingTraitPoints() > 0)
		{
			BuffY -= 44.f;
		}
		if (Stat->HasOverloadBuff())
		{
			DrawRect(FLinearColor(0.35f, 0.06f, 0.04f, 0.78f), BoxX, BuffY, 270.f, 24.f);
			DrawText(FString::Printf(TEXT("OVERLOAD  +30%% AS   (%.1fs)"), Stat->GetOverloadBuffRemaining()),
			         FLinearColor(1.0f, 0.35f, 0.20f, 1.f), BoxX + 10.f, BuffY + 4.f, Font, 0.95f);
			BuffY -= 28.f;
		}
		if (Stat->HasBarrierBuff())
		{
			DrawRect(FLinearColor(0.04f, 0.18f, 0.35f, 0.78f), BoxX, BuffY, 270.f, 24.f);
			const FString BarrierStr = Stat->HasActiveBarrierShield()
				? FString::Printf(TEXT("BARRIER  SHIELD %.0f/%.0f  (%.1fs)"), Stat->GetCurrentShield(), Stat->GetMaxShield(), Stat->GetBarrierBuffRemaining())
				: FString::Printf(TEXT("BARRIER  RECHARGE %.1fs  (%.1fs)"), Stat->GetBarrierRechargeRemaining(), Stat->GetBarrierBuffRemaining());
			DrawText(BarrierStr, FLinearColor(0.35f, 0.85f, 1.0f, 1.f), BoxX + 10.f, BuffY + 4.f, Font, 0.92f);
		}

		// XP bar
		const int32 NextXP = FMath::Max(1, Stat->GetNextLevelXP());
		const float XPRatio = FMath::Clamp(static_cast<float>(Stat->GetCurrentXP()) / NextXP, 0.f, 1.f);
		DrawText(FString::Printf(TEXT("XP %d / %d"), Stat->GetCurrentXP(), NextXP), FLinearColor(0.75f, 0.9f, 1.f, 1.f), BoxX + 12.f, BoxY + 54.f, Font, 0.95f);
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
		const float CX = W * 0.5f - 90.f;
		const float CY = H - 72.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), CX, CY, 180.f, 46.f);

		const float DashRem = Move->GetDashCooldownRemaining();
		const FString DashStr = (DashRem <= 0.01f) ? TEXT("DASH [ALT]: READY") : FString::Printf(TEXT("DASH [ALT]: %.1fs"), DashRem);
		DrawText(DashStr, (DashRem <= 0.01f) ? FLinearColor::Green : FLinearColor::Yellow, CX + 12.f, CY + 8.f, Font, 0.95f);
		DrawRect(FLinearColor(0.2f, 0.2f, 0.2f, 0.9f), CX + 12.f, CY + 30.f, 156.f, 8.f);
		DrawRect(FLinearColor(0.2f, 0.9f, 0.9f, 0.95f), CX + 12.f, CY + 30.f, 156.f * (1.f - Move->GetDashCooldownRatio()), 8.f);
	}

	// 5) Bottom Right: Weapon Slot & Ammo
	if (UPlayerCombatComp* Combat = Player->playerCombatComponent)
	{
		const float RX = W - 260.f;
		const float RY = H - 100.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), RX, RY, 232.f, 72.f);

		const FWeaponData Weapon = Combat->GetActiveWeaponData();
		const int32 SlotNum = Combat->GetActiveSlotIndex() + 1;
		DrawText(FString::Printf(TEXT("[%d] %s"), SlotNum, *Weapon.WeaponName.ToString()), FLinearColor::White, RX + 12.f, RY + 10.f, Font, 1.05f);

		FString AmmoStr;
		if (Weapon.bIsMelee)
		{
			AmmoStr = TEXT("MELEE (UNLIMITED)");
		}
		else if (Combat->IsReloading())
		{
			AmmoStr = TEXT("RELOADING...");
		}
		else
		{
			AmmoStr = FString::Printf(TEXT("AMMO: %d / %d  [R]"), Combat->GetCurrentAmmo(), Combat->GetMaxAmmo());
		}
		DrawText(AmmoStr, Combat->IsReloading() ? FLinearColor::Yellow : FLinearColor(0.85f, 0.95f, 1.f, 1.f), RX + 12.f, RY + 38.f, Font, 1.05f);
	}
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
		const FString BossLabel = Boss->IsBossActive()
			? FString::Printf(TEXT("SIEGE-01 : TITAN  %.0f/%.0f"), Boss->GetCurrentHP(), MaxHP)
			: TEXT("SIEGE-01 : TITAN [STANDBY]");
		DrawOverheadHealthBar(
			BarPos,
			Boss->GetCurrentHP() / MaxHP,
			172.f,
			7.f,
			BossColor,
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

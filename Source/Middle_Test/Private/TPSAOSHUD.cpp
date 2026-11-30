#include "TPSAOSHUD.h"

#include "PlayerCombatComp.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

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

void ATPSAOSHUD::DrawHUD()
{
	Super::DrawHUD();

	if (Canvas == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	EnsureDelegatesBound();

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
		DrawText(FString::Printf(TEXT("[%s] Lv.%d   HP %.0f / %.0f"), *TeamTag, Stat->GetLevel(), Stat->GetCurrentHP(), Stat->GetMaxHP()),
		         FLinearColor::White, BoxX + 12.f, BoxY + 10.f, Font, 1.05f);

		// HP bar
		DrawRect(FLinearColor(0.2f, 0.2f, 0.2f, 0.9f), BoxX + 12.f, BoxY + 34.f, 246.f, 14.f);
		DrawRect(FLinearColor(0.15f, 0.85f, 0.25f, 0.95f), BoxX + 12.f, BoxY + 34.f, 246.f * Stat->GetHealthRatio(), 14.f);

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

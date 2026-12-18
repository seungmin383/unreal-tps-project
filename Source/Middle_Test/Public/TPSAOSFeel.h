#pragma once

#include "CoreMinimal.h"
#include "TPSAOSTypes.h"

class UNiagaraSystem;
class UParticleSystem;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;
class UWorld;

enum class ETPSAudioRange : uint8
{
	UI2D,
	Short,      // Footsteps, impacts, melee, reload, minion/robot
	Weapon,     // Player firearms, turret shots
	BossGlobal  // Central boss, turret/core destruction
};

enum class ETPSImpactSurface : uint8
{
	Concrete,
	Metal,
	EnemyBody,
	EnemyHeadshot,
	Shield
};

/**
 * Centralized, cached audio & VFX helper for SECTOR-09 polishing.
 * - Caches all loaded assets in static weak pointers (zero repeated LoadObject stalls)
 * - Automatically skips cosmetic audio/VFX on Dedicated Servers
 * - Applies consistent SoundAttenuation & SoundConcurrency presets
 */
namespace TPSAOSFeel
{
	USoundAttenuation* GetAttenuation(ETPSAudioRange Range);
	USoundConcurrency* GetConcurrency(ETPSAudioRange Range);

	void PlaySound3D(
		UWorld* World,
		const TCHAR* AssetPath,
		const FVector& Location,
		ETPSAudioRange Range,
		float Volume = 1.0f,
		float PitchMin = 0.95f,
		float PitchMax = 1.05f);

	void PlaySound2D(
		UWorld* World,
		const TCHAR* AssetPath,
		float Volume = 0.8f,
		float PitchMin = 0.98f,
		float PitchMax = 1.02f);

	void SpawnNiagara(
		UWorld* World,
		const TCHAR* AssetPath,
		const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator,
		const FVector& Scale = FVector::OneVector,
		float DeactivateAfter = 0.35f,
		float DestroyAfter = 0.90f);

	void SpawnCascade(
		UWorld* World,
		const TCHAR* AssetPath,
		const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator,
		const FVector& Scale = FVector::OneVector,
		float DeactivateAfter = 0.30f,
		float DestroyAfter = 0.85f);

	// High-level combat & game-feel cues
	void PlayWeaponFire(UWorld* World, EWeaponType WeaponType, const FVector& MuzzleLoc, const FRotator& MuzzleRot, bool bIsLocalPlayer);
	void PlayWeaponFireProfile(UWorld* World, EWeaponFeelProfile Profile, const FVector& MuzzleLoc, const FRotator& MuzzleRot, bool bIsLocalPlayer, bool bLowAmmo = false);
	void PlayDryFireClick(UWorld* World, const FVector& Location);
	void PlayBulletImpact(UWorld* World, const FVector& ImpactLoc, const FVector& ImpactNormal, ETPSImpactSurface Surface);
	void PlayMeleeSwing(UWorld* World, const FVector& Origin, const FRotator& FacingRot, bool bDidHit, const FVector& HitLoc);
	void PlayHitMarkerSound(UWorld* World, bool bIsHeadshot, bool bIsKill = false);
	void PlayReloadSound(UWorld* World, const FVector& Location, bool bFinished);
	void PlayWeaponSwitchSound(UWorld* World, const FVector& Location);
	void PlayFootstep(UWorld* World, const FVector& Location, bool bIsMetal, bool bIsSprinting);
	void PlayDashSound(UWorld* World, const FVector& Location);
	void PlaySlideSound(UWorld* World, const FVector& Location, const FRotator& FacingRot);
	void PlayConsumableThrow(UWorld* World, const FVector& Location);
	void PlayConsumableBounce(UWorld* World, const FVector& Location, float SpeedRatio = 1.0f);
	void PlayFragExplosion(UWorld* World, const FVector& Location);
	void PlayEMPDetonation(UWorld* World, const FVector& Location);
	void PlayEMPStunShock(UWorld* World, const FVector& Location);
	void PlayReconDestroyed(UWorld* World, const FVector& Location);
	void PlayConsumableBuffFeedback(UWorld* World, const FVector& Location, bool bIsShield, bool bCompleted, bool bCancelled = false);
	void TriggerNearbyCameraShake(UWorld* World, const FVector& Epicenter, float MaxRadius, float MaxIntensity, float Duration);
	void PlayUIClick(UWorld* World, bool bConfirm = true);
	void PlayStructureExplosion(UWorld* World, const FVector& Location, bool bIsCore);
	void PlayRobotDestroyed(UWorld* World, const FVector& Location, bool bIsBoss);
	void PlayBossTelegraph(UWorld* World, const FVector& Location, uint8 PatternIndex);
	void PlayBossAttack(UWorld* World, const FVector& Location, uint8 PatternIndex);
	void PlayMatchOutcomeSting(UWorld* World, bool bVictory);
	void PlayKillConfirmSound(UWorld* World, const FKillConfirmData& ConfirmData);
	void PlaySpecialKillSound(UWorld* World, ESpecialKillEvent SpecialEvent);
}

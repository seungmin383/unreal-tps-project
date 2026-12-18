#include "TPSAOSFeel.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"
#include "TPS_Player.h"
#include "TimerManager.h"

namespace TPSAOSFeel
{
	namespace
	{
		bool ShouldSkipCosmetics(const UWorld* World)
		{
			return World == nullptr || World->GetNetMode() == NM_DedicatedServer;
		}

		template <typename TAsset>
		TAsset* LoadCachedAsset(const TCHAR* AssetPath)
		{
			static TMap<FString, TWeakObjectPtr<UObject>> AssetCache;
			const FString Key(AssetPath);
			if (const TWeakObjectPtr<UObject>* Found = AssetCache.Find(Key))
			{
				if (Found->IsValid())
				{
					return Cast<TAsset>(Found->Get());
				}
			}

			TAsset* Loaded = LoadObject<TAsset>(nullptr, AssetPath);
			if (Loaded != nullptr)
			{
				AssetCache.Add(Key, Loaded);
			}
			return Loaded;
		}
	}

	USoundAttenuation* GetAttenuation(ETPSAudioRange Range)
	{
		switch (Range)
		{
		case ETPSAudioRange::Short:
			return LoadCachedAsset<USoundAttenuation>(TEXT("/Game/Audio/SA_CombatShort.SA_CombatShort"));
		case ETPSAudioRange::Weapon:
			return LoadCachedAsset<USoundAttenuation>(TEXT("/Game/Audio/SA_WeaponFire.SA_WeaponFire"));
		case ETPSAudioRange::BossGlobal:
			return LoadCachedAsset<USoundAttenuation>(TEXT("/Game/Audio/SA_BossGlobal.SA_BossGlobal"));
		default:
			return nullptr;
		}
	}

	USoundConcurrency* GetConcurrency(ETPSAudioRange Range)
	{
		switch (Range)
		{
		case ETPSAudioRange::Short:
			return LoadCachedAsset<USoundConcurrency>(TEXT("/Game/Audio/SC_ImpactAndStep.SC_ImpactAndStep"));
		case ETPSAudioRange::Weapon:
			return LoadCachedAsset<USoundConcurrency>(TEXT("/Game/Audio/SC_WeaponFire.SC_WeaponFire"));
		default:
			return nullptr;
		}
	}

	void PlaySound3D(
		UWorld* World,
		const TCHAR* AssetPath,
		const FVector& Location,
		ETPSAudioRange Range,
		float Volume,
		float PitchMin,
		float PitchMax)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (USoundBase* Sound = LoadCachedAsset<USoundBase>(AssetPath))
		{
			const float Pitch = (PitchMin < PitchMax) ? FMath::FRandRange(PitchMin, PitchMax) : PitchMin;
			UGameplayStatics::PlaySoundAtLocation(
				World,
				Sound,
				Location,
				FRotator::ZeroRotator,
				Volume,
				Pitch,
				0.f,
				GetAttenuation(Range),
				GetConcurrency(Range));
		}
	}

	void PlaySound2D(
		UWorld* World,
		const TCHAR* AssetPath,
		float Volume,
		float PitchMin,
		float PitchMax)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (USoundBase* Sound = LoadCachedAsset<USoundBase>(AssetPath))
		{
			const float Pitch = (PitchMin < PitchMax) ? FMath::FRandRange(PitchMin, PitchMax) : PitchMin;
			UGameplayStatics::PlaySound2D(World, Sound, Volume, Pitch);
		}
	}

	void SpawnNiagara(
		UWorld* World,
		const TCHAR* AssetPath,
		const FVector& Location,
		const FRotator& Rotation,
		const FVector& Scale,
		float DeactivateAfter,
		float DestroyAfter)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (UNiagaraSystem* System = LoadCachedAsset<UNiagaraSystem>(AssetPath))
		{
			// Auto-tune lifetime for known looping muzzle flashes and large explosions when callers use defaults
			const FString PathStr(AssetPath);
			if (PathStr.Contains(TEXT("MuzzleFlash")) && DeactivateAfter > 0.12f)
			{
				DeactivateAfter = 0.06f;
				DestroyAfter = 0.18f;
			}
			else if ((PathStr.Contains(TEXT("EXP")) || PathStr.Contains(TEXT("Explosion"))) && DeactivateAfter < 0.8f)
			{
				DeactivateAfter = 1.20f;
				DestroyAfter = 2.60f;
			}

			if (UNiagaraComponent* NC = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World, System, Location, Rotation, Scale, false, true, ENCPoolMethod::None, true))
			{
				TWeakObjectPtr<UNiagaraComponent> WeakNC(NC);
				FTimerHandle DeactHandle;
				World->GetTimerManager().SetTimer(
					DeactHandle,
					FTimerDelegate::CreateLambda([WeakNC]()
					{
						if (UNiagaraComponent* Comp = WeakNC.Get())
						{
							Comp->Deactivate();
						}
					}),
					FMath::Max(0.03f, DeactivateAfter),
					false);

				FTimerHandle DestroyHandle;
				World->GetTimerManager().SetTimer(
					DestroyHandle,
					FTimerDelegate::CreateLambda([WeakNC]()
					{
						if (UNiagaraComponent* Comp = WeakNC.Get())
						{
							Comp->DeactivateImmediate();
							Comp->DestroyComponent();
						}
					}),
					FMath::Max(DeactivateAfter + 0.08f, DestroyAfter),
					false);
			}
		}
	}

	void SpawnCascade(
		UWorld* World,
		const TCHAR* AssetPath,
		const FVector& Location,
		const FRotator& Rotation,
		const FVector& Scale,
		float DeactivateAfter,
		float DestroyAfter)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (UParticleSystem* System = LoadCachedAsset<UParticleSystem>(AssetPath))
		{
			const FString PathStr(AssetPath);
			if (PathStr.Contains(TEXT("Explosion")) && DeactivateAfter < 0.8f)
			{
				DeactivateAfter = 1.10f;
				DestroyAfter = 2.40f;
			}

			if (UParticleSystemComponent* PSC = UGameplayStatics::SpawnEmitterAtLocation(
				World, System, Location, Rotation, Scale, false, EPSCPoolMethod::None, true))
			{
				TWeakObjectPtr<UParticleSystemComponent> WeakPSC(PSC);
				FTimerHandle DeactHandle;
				World->GetTimerManager().SetTimer(
					DeactHandle,
					FTimerDelegate::CreateLambda([WeakPSC]()
					{
						if (UParticleSystemComponent* Comp = WeakPSC.Get())
						{
							Comp->DeactivateSystem();
						}
					}),
					FMath::Max(0.04f, DeactivateAfter),
					false);

				FTimerHandle DestroyHandle;
				World->GetTimerManager().SetTimer(
					DestroyHandle,
					FTimerDelegate::CreateLambda([WeakPSC]()
					{
						if (UParticleSystemComponent* Comp = WeakPSC.Get())
						{
							Comp->DeactivateImmediate();
							Comp->DestroyComponent();
						}
					}),
					FMath::Max(DeactivateAfter + 0.10f, DestroyAfter),
					false);
			}
		}
	}

	void PlayWeaponFire(UWorld* World, EWeaponType WeaponType, const FVector& MuzzleLoc, const FRotator& MuzzleRot, bool bIsLocalPlayer)
	{
		EWeaponFeelProfile Profile = EWeaponFeelProfile::AssaultRifle;
		if (WeaponType == EWeaponType::SniperRifle)      Profile = EWeaponFeelProfile::SniperRifle;
		else if (WeaponType == EWeaponType::Shotgun)     Profile = EWeaponFeelProfile::Shotgun;
		else if (WeaponType == EWeaponType::Melee)       Profile = EWeaponFeelProfile::Melee;
		PlayWeaponFireProfile(World, Profile, MuzzleLoc, MuzzleRot, bIsLocalPlayer, false);
	}

	void PlayWeaponFireProfile(UWorld* World, EWeaponFeelProfile Profile, const FVector& MuzzleLoc, const FRotator& MuzzleRot, bool bIsLocalPlayer, bool bLowAmmo)
	{
		if (ShouldSkipCosmetics(World) || Profile == EWeaponFeelProfile::Melee)
		{
			return;
		}

		const float VolScale = bIsLocalPlayer ? 1.0f : 0.78f;
		constexpr const TCHAR* MuzzleFX = TEXT("/Game/MuzzleFlash/MuzzleFlash/Niagara/NS_MuzzleFlash.NS_MuzzleFlash");
		constexpr const TCHAR* RifleHeavySfx = TEXT("/Game/Asset/SniperGun/Rifle.Rifle");
		constexpr const TCHAR* RifleSnapSfx = TEXT("/Game/MuzzleFlash/Demo/FPWeapon/Cue/FirstPersonTemplateWeaponFire02_Cue.FirstPersonTemplateWeaponFire02_Cue");

		switch (Profile)
		{
		case EWeaponFeelProfile::SniperRifle:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(1.42f));
			PlaySound3D(World, RifleHeavySfx, MuzzleLoc, ETPSAudioRange::Weapon, 1.08f * VolScale, 0.86f, 0.94f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), MuzzleLoc, ETPSAudioRange::Weapon, 0.32f * VolScale, 1.32f, 1.48f);
			break;

		case EWeaponFeelProfile::Shotgun:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(1.32f));
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), MuzzleLoc, MuzzleRot, FVector(0.55f), 0.10f, 0.30f);
			PlaySound3D(World, RifleHeavySfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.98f * VolScale, 0.68f, 0.76f);
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.78f * VolScale, 0.72f, 0.80f);
			break;

		case EWeaponFeelProfile::HeavyRifle:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(1.02f));
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.78f * VolScale, 0.86f, 0.94f);
			PlaySound3D(World, RifleHeavySfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.42f * VolScale, 1.12f, 1.22f);
			break;

		case EWeaponFeelProfile::DMR:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(1.12f));
			PlaySound3D(World, RifleHeavySfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.84f * VolScale, 1.18f, 1.28f);
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.48f * VolScale, 1.20f, 1.30f);
			break;

		case EWeaponFeelProfile::LMG:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(1.10f));
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.84f * VolScale, 0.78f, 0.86f);
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_ThinRattle_01_Cue.MetalPanel_ThinRattle_01_Cue"), MuzzleLoc, ETPSAudioRange::Short, 0.24f * VolScale, 1.45f, 1.65f);
			break;

		case EWeaponFeelProfile::SMG:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(0.68f));
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.62f * VolScale, 1.30f, 1.42f);
			break;

		case EWeaponFeelProfile::MachinePistol:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(0.58f));
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.54f * VolScale, 1.46f, 1.60f);
			break;

		case EWeaponFeelProfile::LightPistol:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(0.62f));
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.66f * VolScale, 1.22f, 1.34f);
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Metal_Cue.Footstep_Metal_Cue"), MuzzleLoc, ETPSAudioRange::Short, 0.22f * VolScale, 1.85f, 2.00f);
			break;

		case EWeaponFeelProfile::HeavyHandgun:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(1.15f));
			PlaySound3D(World, RifleHeavySfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.90f * VolScale, 0.98f, 1.06f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), MuzzleLoc, ETPSAudioRange::Weapon, 0.36f * VolScale, 1.45f, 1.60f);
			break;

		case EWeaponFeelProfile::AssaultRifle:
		default:
			SpawnNiagara(World, MuzzleFX, MuzzleLoc, MuzzleRot, FVector(0.88f));
			PlaySound3D(World, RifleSnapSfx, MuzzleLoc, ETPSAudioRange::Weapon, 0.74f * VolScale, 1.00f, 1.12f);
			break;
		}

		// Subtle low-ammo mechanical ping for local shooter during final 20% of magazine
		if (bLowAmmo && bIsLocalPlayer)
		{
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light01.Light01"), 0.22f, 1.95f, 2.08f);
		}
	}

	void PlayDryFireClick(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Metal_Cue.Footstep_Metal_Cue"), Location, ETPSAudioRange::Short, 0.42f, 1.95f, 2.12f);
	}

	void PlayBulletImpact(UWorld* World, const FVector& ImpactLoc, const FVector& ImpactNormal, ETPSImpactSurface Surface)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		const FRotator NormRot = ImpactNormal.IsNearlyZero() ? FRotator::ZeroRotator : ImpactNormal.Rotation();

		switch (Surface)
		{
		case ETPSImpactSurface::EnemyHeadshot:
			SpawnNiagara(World, TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), ImpactLoc, NormRot, FVector(1.35f));
			SpawnCascade(World, TEXT("/Game/Fab/SoulCity/EffectsMobileOpt/Sparks/ParticleSystems/P_WeldSparks.P_WeldSparks"), ImpactLoc, NormRot, FVector(0.75f));
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), ImpactLoc, ETPSAudioRange::Short, 0.70f, 1.35f, 1.55f);
			break;

		case ETPSImpactSurface::EnemyBody:
			SpawnNiagara(World, TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), ImpactLoc, NormRot, FVector(0.90f));
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_ThinRattle_01_Cue.MetalPanel_ThinRattle_01_Cue"), ImpactLoc, ETPSAudioRange::Short, 0.48f, 1.10f, 1.30f);
			break;

		case ETPSImpactSurface::Shield:
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), ImpactLoc, NormRot, FVector(0.85f));
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_Vibrate_Cue.MetalPanel_Vibrate_Cue"), ImpactLoc, ETPSAudioRange::Short, 0.55f, 1.35f, 1.55f);
			break;

		case ETPSImpactSurface::Metal:
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), ImpactLoc, NormRot, FVector(0.65f));
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_ThinRattle_01_Cue.MetalPanel_ThinRattle_01_Cue"), ImpactLoc, ETPSAudioRange::Short, 0.42f, 1.25f, 1.50f);
			break;

		case ETPSImpactSurface::Concrete:
		default:
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Smoke.P_Smoke"), ImpactLoc, NormRot, FVector(0.32f));
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), ImpactLoc, NormRot, FVector(0.35f));
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), ImpactLoc, ETPSAudioRange::Short, 0.25f, 1.55f, 1.85f);
			break;
		}
	}

	void PlayMeleeSwing(UWorld* World, const FVector& Origin, const FRotator& FacingRot, bool bDidHit, const FVector& HitLoc)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}

		// Slash trail VFX + swing whoosh
		const FVector SlashPos = Origin + FacingRot.Vector() * 75.f;
		SpawnNiagara(World, TEXT("/Game/Variant_Platforming/VFX/NS_Jump_Trail.NS_Jump_Trail"), SlashPos, FacingRot, FVector(1.1f));
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Smoke01.Smoke01"), Origin, ETPSAudioRange::Short, 0.55f, 1.35f, 1.55f);

		if (bDidHit)
		{
			SpawnNiagara(World, TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), HitLoc, FacingRot, FVector(1.25f));
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), HitLoc, FacingRot, FVector(0.85f));
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), HitLoc, ETPSAudioRange::Short, 0.72f, 1.15f, 1.35f);
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_ThinRattle_01_Cue.MetalPanel_ThinRattle_01_Cue"), HitLoc, ETPSAudioRange::Short, 0.55f, 0.90f, 1.10f);
		}
	}

	void PlayHitMarkerSound(UWorld* World, bool bIsHeadshot, bool bIsKill)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (bIsKill)
		{
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.70f, 1.45f, 1.55f);
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light01.Light01"), 0.55f, 1.85f, 1.95f);
		}
		else if (bIsHeadshot)
		{
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.62f, 1.70f, 1.85f);
		}
		else
		{
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light01.Light01"), 0.42f, 1.55f, 1.75f);
		}
	}

	void PlayReloadSound(UWorld* World, const FVector& Location, bool bFinished)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (bFinished)
		{
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Metal_Cue.Footstep_Metal_Cue"), Location, ETPSAudioRange::Short, 0.65f, 1.45f, 1.60f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Light01.Light01"), Location, ETPSAudioRange::Short, 0.45f, 1.35f, 1.45f);
		}
		else
		{
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Steam01.Steam01"), Location, ETPSAudioRange::Short, 0.35f, 1.40f, 1.55f);
			PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Metal_Cue.Footstep_Metal_Cue"), Location, ETPSAudioRange::Short, 0.48f, 1.10f, 1.25f);
		}
	}

	void PlayWeaponSwitchSound(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Metal_Cue.Footstep_Metal_Cue"), Location, ETPSAudioRange::Short, 0.45f, 1.65f, 1.85f);
	}

	void PlayFootstep(UWorld* World, const FVector& Location, bool bIsMetal, bool bIsSprinting)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		const float Vol = bIsSprinting ? 0.52f : 0.34f;
		const TCHAR* CuePath = bIsMetal
			? TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Metal_Cue.Footstep_Metal_Cue")
			: TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Dirt_Cue.Footstep_Dirt_Cue");
		PlaySound3D(World, CuePath, Location, ETPSAudioRange::Short, Vol, 0.92f, 1.08f);
	}

	void PlayDashSound(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		SpawnNiagara(World, TEXT("/Game/Variant_Platforming/VFX/NS_Jump_Trail.NS_Jump_Trail"), Location, FRotator::ZeroRotator, FVector(1.0f));
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Steam01.Steam01"), Location, ETPSAudioRange::Short, 0.58f, 1.15f, 1.30f);
	}

	void PlaySlideSound(UWorld* World, const FVector& Location, const FRotator& FacingRot)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		const FVector GroundPos = Location - FVector(0.f, 0.f, 52.f);
		SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Smoke.P_Smoke"), GroundPos, FacingRot, FVector(0.45f), 0.24f, 0.75f);
		SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), GroundPos, FacingRot, FVector(0.35f), 0.14f, 0.45f);
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Steam01.Steam01"), GroundPos, ETPSAudioRange::Short, 0.48f, 0.78f, 0.92f);
		PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Dirt_Cue.Footstep_Dirt_Cue"), GroundPos, ETPSAudioRange::Short, 0.55f, 0.80f, 0.95f);
	}

	void PlayConsumableThrow(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Smoke01.Smoke01"), Location, ETPSAudioRange::Short, 0.48f, 1.48f, 1.66f);
	}

	void PlayConsumableBounce(UWorld* World, const FVector& Location, float SpeedRatio)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		const float Vol = FMath::Clamp(0.24f + SpeedRatio * 0.34f, 0.20f, 0.62f);
		PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Footstep_Metal_Cue.Footstep_Metal_Cue"), Location, ETPSAudioRange::Short, Vol, 1.42f, 1.72f);
	}

	void TriggerNearbyCameraShake(UWorld* World, const FVector& Epicenter, float MaxRadius, float MaxIntensity, float Duration)
	{
		if (ShouldSkipCosmetics(World) || MaxRadius <= 1.f || MaxIntensity <= 0.f)
		{
			return;
		}
		const float RadiusSq = FMath::Square(MaxRadius);
		for (TActorIterator<ATPS_Player> It(World); It; ++It)
		{
			ATPS_Player* Player = *It;
			if (Player == nullptr || !Player->IsLocallyControlled())
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Epicenter, Player->GetActorLocation());
			if (DistSq <= RadiusSq)
			{
				const float Alpha = 1.f - FMath::Clamp(FMath::Sqrt(DistSq) / MaxRadius, 0.f, 1.f);
				const float FinalIntensity = MaxIntensity * (0.25f + 0.75f * Alpha * Alpha);
				Player->TriggerCameraShake(FinalIntensity, Duration);
			}
		}
	}

	void PlayFragExplosion(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		SpawnNiagara(World, TEXT("/Game/Asset/Boss/VFX/NS_Boss_Explosion_Artillery.NS_Boss_Explosion_Artillery"), Location + FVector(0.f, 0.f, 35.f), FRotator::ZeroRotator, FVector(1.05f));
		SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Large_001_01.NS_Sub_EXP_Large_001_01"), Location + FVector(0.f, 0.f, 35.f), FRotator::ZeroRotator, FVector(1.30f));
		SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Explosion.P_Explosion"), Location + FVector(0.f, 0.f, 25.f), FRotator::ZeroRotator, FVector(1.75f));
		SpawnCascade(World, TEXT("/Game/Fab/SoulCity/EffectsMobileOpt/Sparks/ParticleSystems/P_WeldSparks.P_WeldSparks"), Location + FVector(0.f, 0.f, 30.f), FRotator::ZeroRotator, FVector(1.70f), 0.40f, 0.95f);
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), Location, ETPSAudioRange::BossGlobal, 1.15f, 0.88f, 0.98f);
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), Location, ETPSAudioRange::Weapon, 0.80f, 1.02f, 1.15f);
		TriggerNearbyCameraShake(World, Location, 1500.f, 0.72f, 0.34f);
	}

	void PlayEMPDetonation(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		SpawnNiagara(World, TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), Location + FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator, FVector(2.4f), 0.40f, 1.0f);
		SpawnCascade(World, TEXT("/Game/Fab/SoulCity/EffectsMobileOpt/Sparks/ParticleSystems/P_WeldSparks.P_WeldSparks"), Location + FVector(0.f, 0.f, 45.f), FRotator::ZeroRotator, FVector(2.1f), 0.42f, 1.05f);
		SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), Location + FVector(0.f, 0.f, 35.f), FRotator::ZeroRotator, FVector(2.8f), 0.45f, 1.10f);
		PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_EMP.S_Consumable_EMP"), Location, ETPSAudioRange::Weapon, 1.02f, 0.96f, 1.04f);
		PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_Vibrate_Cue.MetalPanel_Vibrate_Cue"), Location, ETPSAudioRange::Weapon, 0.65f, 1.38f, 1.52f);
		TriggerNearbyCameraShake(World, Location, 1100.f, 0.34f, 0.22f);
	}

	void PlayEMPStunShock(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), Location + FVector(0.f, 0.f, 65.f), FRotator::ZeroRotator, FVector(1.15f), 0.35f, 0.85f);
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), Location, ETPSAudioRange::Short, 0.55f, 1.52f, 1.75f);
	}

	void PlayReconDestroyed(UWorld* World, const FVector& Location)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Small_002.NS_Sub_EXP_Small_002"), Location + FVector(0.f, 0.f, 15.f), FRotator::ZeroRotator, FVector(0.85f));
		SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), Location + FVector(0.f, 0.f, 18.f), FRotator::ZeroRotator, FVector(1.4f), 0.30f, 0.75f);
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), Location, ETPSAudioRange::Short, 0.76f, 1.25f, 1.45f);
		PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_ThinRattle_01_Cue.MetalPanel_ThinRattle_01_Cue"), Location, ETPSAudioRange::Short, 0.62f, 1.35f, 1.55f);
	}

	void PlayConsumableBuffFeedback(UWorld* World, const FVector& Location, bool bIsShield, bool bCompleted, bool bCancelled)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (bCancelled)
		{
			PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Armory_BuyFail.S_Armory_BuyFail"), Location, ETPSAudioRange::Short, 0.55f, 0.85f, 0.95f);
			return;
		}
		if (bIsShield)
		{
			SpawnNiagara(World, TEXT("/Game/Variant_Platforming/VFX/NS_Jump_Trail.NS_Jump_Trail"), Location + FVector(0.f, 0.f, 45.f), FRotator::ZeroRotator, FVector(1.45f), 0.30f, 0.80f);
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), Location + FVector(0.f, 0.f, 55.f), FRotator::ZeroRotator, FVector(0.95f), 0.25f, 0.65f);
			PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_Shield.S_Consumable_Shield"), Location, ETPSAudioRange::Short, 0.88f, 0.98f, 1.04f);
		}
		else if (bCompleted)
		{
			SpawnNiagara(World, TEXT("/Game/Variant_Platforming/VFX/NS_Jump_Trail.NS_Jump_Trail"), Location + FVector(0.f, 0.f, 30.f), FRotator::ZeroRotator, FVector(1.35f), 0.32f, 0.85f);
			PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Armory_BuySuccess.S_Armory_BuySuccess"), Location, ETPSAudioRange::Short, 0.72f, 1.15f, 1.24f);
		}
		else
		{
			PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_Medkit.S_Consumable_Medkit"), Location, ETPSAudioRange::Short, 0.82f, 0.98f, 1.04f);
		}
	}

	void PlayUIClick(UWorld* World, bool bConfirm)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		const TCHAR* Path = bConfirm
			? TEXT("/Game/Asset/StarterContent/Audio/Light01.Light01")
			: TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02");
		PlaySound2D(World, Path, 0.48f, bConfirm ? 1.25f : 0.95f, bConfirm ? 1.32f : 1.02f);
	}

	void PlayStructureExplosion(UWorld* World, const FVector& Location, bool bIsCore)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (bIsCore)
		{
			SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Large_001_01.NS_Sub_EXP_Large_001_01"), Location + FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, FVector(2.4f));
			SpawnNiagara(World, TEXT("/Game/Asset/Boss/VFX/NS_Boss_Explosion_Large.NS_Boss_Explosion_Large"), Location + FVector(0.f, 0.f, 160.f), FRotator::ZeroRotator, FVector(2.1f));
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Explosion.P_Explosion"), Location + FVector(0.f, 0.f, 90.f), FRotator::ZeroRotator, FVector(3.4f));
			SpawnCascade(World, TEXT("/Game/Fab/SoulCity/EffectsMobileOpt/Sparks/ParticleSystems/P_WeldSparks.P_WeldSparks"), Location + FVector(0.f, 0.f, 180.f), FRotator::ZeroRotator, FVector(2.8f), 0.70f, 1.60f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), Location, ETPSAudioRange::BossGlobal, 1.38f, 0.60f, 0.68f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), Location, ETPSAudioRange::BossGlobal, 1.18f, 0.68f, 0.78f);
		}
		else
		{
			SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Mid_002_02.NS_Sub_EXP_Mid_002_02"), Location + FVector(0.f, 0.f, 140.f), FRotator::ZeroRotator, FVector(1.6f));
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Explosion.P_Explosion"), Location + FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, FVector(2.1f));
			SpawnCascade(World, TEXT("/Game/Fab/SoulCity/EffectsMobileOpt/Sparks/ParticleSystems/P_WeldSparks.P_WeldSparks"), Location + FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, FVector(1.8f), 0.50f, 1.20f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), Location, ETPSAudioRange::BossGlobal, 1.12f, 0.78f, 0.88f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), Location, ETPSAudioRange::BossGlobal, 0.92f, 0.85f, 0.95f);
			TriggerNearbyCameraShake(World, Location, 2200.f, 0.78f, 0.40f);
		}
	}

	void PlayRobotDestroyed(UWorld* World, const FVector& Location, bool bIsBoss)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (bIsBoss)
		{
			SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Large_001_01.NS_Sub_EXP_Large_001_01"), Location + FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, FVector(2.0f));
			SpawnNiagara(World, TEXT("/Game/Asset/Boss/VFX/NS_Boss_Explosion_Large.NS_Boss_Explosion_Large"), Location, FRotator::ZeroRotator, FVector(1.6f));
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), Location, ETPSAudioRange::BossGlobal, 1.30f, 0.65f, 0.72f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), Location, ETPSAudioRange::BossGlobal, 1.05f, 0.75f, 0.85f);
		}
		else
		{
			SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Mid_002_02.NS_Sub_EXP_Mid_002_02"), Location + FVector(0.f, 0.f, 60.f), FRotator::ZeroRotator, FVector(1.1f));
			SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), Location + FVector(0.f, 0.f, 60.f), FRotator::ZeroRotator, FVector(1.5f));
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), Location, ETPSAudioRange::Weapon, 0.95f, 0.92f, 1.04f);
		}
	}

	void PlayBossTelegraph(UWorld* World, const FVector& Location, uint8 PatternIndex)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		// Distinct telegraph warning pitch per pattern
		const float Pitch = (PatternIndex == 0) ? 1.25f : (PatternIndex == 1 ? 0.78f : 1.0f);
		PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_Vibrate_Cue.MetalPanel_Vibrate_Cue"), Location, ETPSAudioRange::BossGlobal, 0.95f, Pitch, Pitch + 0.06f);
		PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Steam01.Steam01"), Location, ETPSAudioRange::BossGlobal, 0.65f, 0.80f, 0.92f);
	}

	void PlayBossAttack(UWorld* World, const FVector& Location, uint8 PatternIndex)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (PatternIndex == 0) // MachineGunCone: heavy rapid cannon burst instead of explosion cue
		{
			PlaySound3D(World, TEXT("/Game/Asset/SniperGun/Rifle.Rifle"), Location, ETPSAudioRange::BossGlobal, 1.15f, 0.62f, 0.72f);
			PlaySound3D(World, TEXT("/Game/MuzzleFlash/Demo/FPWeapon/Cue/FirstPersonTemplateWeaponFire02_Cue.FirstPersonTemplateWeaponFire02_Cue"), Location, ETPSAudioRange::BossGlobal, 1.05f, 0.68f, 0.78f);
		}
		else if (PatternIndex == 1) // GroundShockwave
		{
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), Location, ETPSAudioRange::BossGlobal, 1.25f, 0.68f, 0.76f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), Location, ETPSAudioRange::BossGlobal, 1.05f, 0.72f, 0.82f);
		}
		else // ArtilleryStrike
		{
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), Location, ETPSAudioRange::BossGlobal, 1.20f, 0.82f, 0.90f);
			PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), Location, ETPSAudioRange::BossGlobal, 0.85f, 0.88f, 0.98f);
		}
	}

	void PlayMatchOutcomeSting(UWorld* World, bool bVictory)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}
		if (bVictory)
		{
			PlaySound2D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Music/Soul_Music_FlyUp01_Cue.Soul_Music_FlyUp01_Cue"), 0.75f, 1.0f, 1.0f);
		}
		else
		{
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), 0.70f, 0.62f, 0.68f);
		}
	}

	void PlayKillConfirmSound(UWorld* World, const FKillConfirmData& ConfirmData)
	{
		if (ShouldSkipCosmetics(World))
		{
			return;
		}

		// Rate-limit rapid minion kill sounds to prevent audio stacking
		if (ConfirmData.TargetType == EKillTargetType::Minion)
		{
			static float LastMinionKillSoundTime = -10.f;
			const float Now = World->GetTimeSeconds();
			if (Now >= LastMinionKillSoundTime && (Now - LastMinionKillSoundTime) < 0.09f)
			{
				return;
			}
			LastMinionKillSoundTime = Now;
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light01.Light01"), 0.36f, 1.62f, 1.78f);
			return;
		}

		if (ConfirmData.TargetType == EKillTargetType::Player)
		{
			if (ConfirmData.bIsHeadshot)
			{
				PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.82f, 1.82f, 1.94f);
				PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), 0.56f, 1.52f, 1.66f);
				PlaySound2D(World, TEXT("/Game/Audio/Intro/S_Intro_VSImpact.S_Intro_VSImpact"), 0.34f, 1.35f, 1.45f);
			}
			else if (ConfirmData.WeaponSource == EKillSourceType::Melee)
			{
				PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.76f, 1.50f, 1.60f);
				PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), 0.44f, 1.40f, 1.55f);
				PlaySound2D(World, TEXT("/Game/Audio/Intro/S_Intro_VSImpact.S_Intro_VSImpact"), 0.30f, 1.15f, 1.25f);
			}
			else
			{
				PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.70f, 1.38f, 1.48f);
				PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), 0.34f, 1.72f, 1.85f);
				PlaySound2D(World, TEXT("/Game/Audio/Intro/S_Intro_VSImpact.S_Intro_VSImpact"), 0.22f, 1.25f, 1.32f);
			}
		}
		else if (ConfirmData.TargetType == EKillTargetType::NeutralOverload || ConfirmData.TargetType == EKillTargetType::NeutralBarrier)
		{
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.72f, 1.20f, 1.28f);
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Steam01.Steam01"), 0.45f, 1.30f, 1.40f);
		}
		else if (ConfirmData.TargetType == EKillTargetType::Turret)
		{
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Collapse01.Collapse01"), 0.58f, 0.90f, 0.98f);
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.65f, 1.10f, 1.16f);
		}
		else if (ConfirmData.TargetType == EKillTargetType::CentralBoss)
		{
			PlaySound2D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Music/Soul_Music_FlyUp01_Cue.Soul_Music_FlyUp01_Cue"), 0.72f, 1.05f, 1.08f);
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), 0.55f, 0.72f, 0.78f);
		}
	}

	void PlaySpecialKillSound(UWorld* World, ESpecialKillEvent SpecialEvent)
	{
		if (ShouldSkipCosmetics(World) || SpecialEvent == ESpecialKillEvent::None)
		{
			return;
		}
		switch (SpecialEvent)
		{
		case ESpecialKillEvent::FirstBlood:
		case ESpecialKillEvent::Shutdown:
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.80f, 1.15f, 1.20f);
			PlaySound2D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Music/Soul_Music_FlyUp01_Cue.Soul_Music_FlyUp01_Cue"), 0.52f, 1.08f, 1.12f);
			break;
		case ESpecialKillEvent::DoubleKill:
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.72f, 1.45f, 1.50f);
			break;
		case ESpecialKillEvent::TripleKill:
		case ESpecialKillEvent::KillingSpree:
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.80f, 1.62f, 1.68f);
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), 0.40f, 1.35f, 1.42f);
			break;
		case ESpecialKillEvent::QuadraKill:
		case ESpecialKillEvent::Rampage:
		case ESpecialKillEvent::Unstoppable:
			PlaySound2D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/Music/Soul_Music_FlyUp01_Cue.Soul_Music_FlyUp01_Cue"), 0.68f, 1.15f, 1.20f);
			PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.85f, 1.82f, 1.88f);
			break;
		default:
			break;
		}
	}
}

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UTeamInterface : public UInterface
{
	GENERATED_BODY()
};

class MIDDLE_TEST_API ITeamInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Team")
	ETeamType GetTeam() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Team")
	bool IsAlive() const;
};

namespace TPSAOSTeamUtils
{
	inline ETeamType GetActorTeam(const AActor* Actor)
	{
		if (Actor != nullptr && Actor->GetClass()->ImplementsInterface(UTeamInterface::StaticClass()))
		{
			return ITeamInterface::Execute_GetTeam(Actor);
		}
		return ETeamType::None;
	}

	inline bool IsActorAlive(const AActor* Actor)
	{
		if (Actor == nullptr || !IsValid(Actor))
		{
			return false;
		}
		if (Actor->GetClass()->ImplementsInterface(UTeamInterface::StaticClass()))
		{
			return ITeamInterface::Execute_IsAlive(Actor);
		}
		return true;
	}

	inline bool AreEnemies(const AActor* A, const AActor* B)
	{
		if (A == nullptr || B == nullptr || A == B)
		{
			return false;
		}
		const ETeamType TeamA = GetActorTeam(A);
		const ETeamType TeamB = GetActorTeam(B);
		if (TeamA == ETeamType::None || TeamB == ETeamType::None)
		{
			return false;
		}
		return TeamA != TeamB;
	}
}

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS()
class MIDDLE_TEST_API ULobbyWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandleFindMatchClicked();

	UFUNCTION()
	void HandlePracticeClicked();

protected:
	UPROPERTY()
	UButton* FindMatchButton = nullptr;

	UPROPERTY()
	UTextBlock* FindMatchButtonText = nullptr;

	UPROPERTY()
	UButton* PracticeButton = nullptr;

	UPROPERTY()
	UTextBlock* StatusText = nullptr;
};

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyWidget.generated.h"

class UButton;
class UEditableTextBox;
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

	UFUNCTION()
	void HandleHostMatchClicked();

	UFUNCTION()
	void HandleJoinMatchClicked();

	static FString DetectLocalIPv4();

protected:
	UPROPERTY()
	UButton* FindMatchButton = nullptr;

	UPROPERTY()
	UTextBlock* FindMatchButtonText = nullptr;

	UPROPERTY()
	UButton* PracticeButton = nullptr;

	UPROPERTY()
	UButton* HostMatchButton = nullptr;

	UPROPERTY()
	UTextBlock* HostMatchButtonText = nullptr;

	UPROPERTY()
	UEditableTextBox* JoinIpTextBox = nullptr;

	UPROPERTY()
	UButton* JoinMatchButton = nullptr;

	UPROPERTY()
	UTextBlock* NetworkInfoText = nullptr;

	UPROPERTY()
	UTextBlock* StatusText = nullptr;

	FString CachedLocalIP;
	bool bJoiningInProgress = false;
};

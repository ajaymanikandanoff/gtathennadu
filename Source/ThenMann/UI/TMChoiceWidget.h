#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TMChoiceWidget.generated.h"

struct FTMChoice;
class UTextBlock;

/**
 * A story decision: the question (English + Tamil) and up to four answers as buttons.
 * Click an answer or press 1-4 (gamepad: A = first answer). The answer is passed to UTMMissionSubsystem::MakeChoice.
 */
UCLASS()
class THENMANN_API UTMChoiceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Builds the question and answer buttons. Call once, before AddToViewport. */
	void ShowChoice(const FTMChoice& Choice);
	UFUNCTION(BlueprintCallable, Category = "Choice") void Pick(int32 Index);
	UFUNCTION(BlueprintPure, Category = "Choice") int32 GetOptionCount() const { return OptionCount; }
	UFUNCTION(BlueprintPure, Category = "Choice") FText GetPromptText() const;

	UFUNCTION() void OnPick0() { Pick(0); }
	UFUNCTION() void OnPick1() { Pick(1); }
	UFUNCTION() void OnPick2() { Pick(2); }
	UFUNCTION() void OnPick3() { Pick(3); }

private:
	UPROPERTY() TObjectPtr<UTextBlock> PromptBlock;
	int32 OptionCount = 0;
};

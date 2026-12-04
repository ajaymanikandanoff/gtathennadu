#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TMHangoutWidget.generated.h"

class UTextBlock;
class UButton;
class ATMCharacter;

/**
 * "Hang out with ASVI - where to?" menu (UMG, built in code). Up to 5 destination buttons from
 * UTMHangoutSubsystem; locked ones are greyed with the reason shown. Picking one starts the ride.
 */
UCLASS()
class THENMANN_API UTMHangoutWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	UFUNCTION(BlueprintCallable, Category = "Hangout") void SetCompanion(ATMCharacter* NewCompanion);
	/** What the destination buttons call. Returns true if the ride started; false (with a message) if not. */
	UFUNCTION(BlueprintCallable, Category = "Hangout") bool ChooseDestination(FName DestinationId);
	UFUNCTION(BlueprintCallable, Category = "Hangout") void CloseMenu();

	UFUNCTION(BlueprintPure, Category = "Hangout") int32 GetShownDestinationCount() const { return ShownIds.Num(); }
	UFUNCTION(BlueprintPure, Category = "Hangout") FName GetShownDestinationId(int32 Index) const { return ShownIds.IsValidIndex(Index) ? ShownIds[Index] : NAME_None; }
	UFUNCTION(BlueprintPure, Category = "Hangout") FText GetDestinationLabel(int32 Index) const;
	UFUNCTION(BlueprintPure, Category = "Hangout") bool IsDestinationEnabled(int32 Index) const;
	UFUNCTION(BlueprintPure, Category = "Hangout") FText GetReasonText(int32 Index) const;
	UFUNCTION(BlueprintPure, Category = "Hangout") FText GetTitleText() const;
	UFUNCTION(BlueprintPure, Category = "Hangout") FText GetStatusText() const;

	UFUNCTION() void OnDest0() { PickSlot(0); }
	UFUNCTION() void OnDest1() { PickSlot(1); }
	UFUNCTION() void OnDest2() { PickSlot(2); }
	UFUNCTION() void OnDest3() { PickSlot(3); }
	UFUNCTION() void OnDest4() { PickSlot(4); }
	UFUNCTION() void OnCancel() { CloseMenu(); }

protected:
	void PickSlot(int32 ButtonIndex);
	void Rebuild();

	static constexpr int32 MaxSlots = 5;
	UPROPERTY() TObjectPtr<UTextBlock> TitleBlock;
	UPROPERTY() TObjectPtr<UTextBlock> StatusBlock;
	UPROPERTY() TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> Labels;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> Reasons;
	TArray<FName> ShownIds;
	TWeakObjectPtr<ATMCharacter> Companion;
};

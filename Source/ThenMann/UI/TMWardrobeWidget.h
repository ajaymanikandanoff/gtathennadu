#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/TMCharacterId.h"
#include "TMWardrobeWidget.generated.h"

class UTextBlock;

/**
 * Wardrobe screen (UMG, built in code) for one character. Per slot (Top/Bottom/Shoes/Accessory):
 * previous/next buttons step through owned clothing; Save look / Load look keep a named outfit;
 * Close returns to gameplay. All changes go through UTMGameStateSubsystem so they persist in saves.
 * Below them, colour rows (Top/Bottom/Shoes) step through a palette. Garments are drawn on the character in the world, so the
 * change is visible as it is made (there is no separate 3D preview).
 */
UCLASS()
class THENMANN_API UTMWardrobeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void SetCharacter(ETMCharacterId NewCharacter);
	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void StepSlot(FName SlotName, int32 Direction);
	/** Steps the slot's colour through the palette (Top/Bottom/Shoes); the garment on the character changes colour at once. */
	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void StepColour(FName SlotName, int32 Direction);
	UFUNCTION(BlueprintPure, Category = "Wardrobe") FText GetColourText(FName SlotName) const;
	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void SaveLook();
	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void LoadLook();
	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void CloseWardrobe();

	UFUNCTION(BlueprintPure, Category = "Wardrobe") FText GetItemText(FName SlotName) const;
	UFUNCTION(BlueprintPure, Category = "Wardrobe") FText GetTitleText() const;
	UFUNCTION(BlueprintPure, Category = "Wardrobe") FText GetStatusText() const;

	/** Per-button handlers (dynamic delegates cannot carry arguments). */
	UFUNCTION() void OnTopPrev() { StepSlot(TEXT("Top"), -1); }
	UFUNCTION() void OnTopNext() { StepSlot(TEXT("Top"), +1); }
	UFUNCTION() void OnBottomPrev() { StepSlot(TEXT("Bottom"), -1); }
	UFUNCTION() void OnBottomNext() { StepSlot(TEXT("Bottom"), +1); }
	UFUNCTION() void OnShoesPrev() { StepSlot(TEXT("Shoes"), -1); }
	UFUNCTION() void OnShoesNext() { StepSlot(TEXT("Shoes"), +1); }
	UFUNCTION() void OnAccessoryPrev() { StepSlot(TEXT("Accessory"), -1); }
	UFUNCTION() void OnAccessoryNext() { StepSlot(TEXT("Accessory"), +1); }
	UFUNCTION() void OnTopColPrev() { StepColour(TEXT("Top"), -1); }
	UFUNCTION() void OnTopColNext() { StepColour(TEXT("Top"), +1); }
	UFUNCTION() void OnBottomColPrev() { StepColour(TEXT("Bottom"), -1); }
	UFUNCTION() void OnBottomColNext() { StepColour(TEXT("Bottom"), +1); }
	UFUNCTION() void OnShoesColPrev() { StepColour(TEXT("Shoes"), -1); }
	UFUNCTION() void OnShoesColNext() { StepColour(TEXT("Shoes"), +1); }
	UFUNCTION() void OnSaveLook() { SaveLook(); }
	UFUNCTION() void OnLoadLook() { LoadLook(); }
	UFUNCTION() void OnClose() { CloseWardrobe(); }

	UPROPERTY(BlueprintReadOnly, Category = "Wardrobe") ETMCharacterId Character = ETMCharacterId::Ajay;

protected:
	void RefreshRows();

	UPROPERTY() TObjectPtr<UTextBlock> TitleBlock;
	UPROPERTY() TObjectPtr<UTextBlock> StatusBlock;
	UPROPERTY() TMap<FName, TObjectPtr<UTextBlock>> ItemBlocks;
	UPROPERTY() TMap<FName, TObjectPtr<UTextBlock>> ColourBlocks;

	static const FName LookName;
};

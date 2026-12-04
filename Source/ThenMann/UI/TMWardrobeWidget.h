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
 * Note: there is no 3D preview yet - characters have no clothing meshes.
 */
UCLASS()
class THENMANN_API UTMWardrobeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void SetCharacter(ETMCharacterId NewCharacter);
	UFUNCTION(BlueprintCallable, Category = "Wardrobe") void StepSlot(FName SlotName, int32 Direction);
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
	UFUNCTION() void OnSaveLook() { SaveLook(); }
	UFUNCTION() void OnLoadLook() { LoadLook(); }
	UFUNCTION() void OnClose() { CloseWardrobe(); }

	UPROPERTY(BlueprintReadOnly, Category = "Wardrobe") ETMCharacterId Character = ETMCharacterId::Ajay;

protected:
	void RefreshRows();

	UPROPERTY() TObjectPtr<UTextBlock> TitleBlock;
	UPROPERTY() TObjectPtr<UTextBlock> StatusBlock;
	UPROPERTY() TMap<FName, TObjectPtr<UTextBlock>> ItemBlocks;

	static const FName LookName;
};

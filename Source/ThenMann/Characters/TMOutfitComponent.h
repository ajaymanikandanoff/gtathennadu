#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TMOutfitComponent.generated.h"

class USkeletalMeshComponent;
class UMaterialInstanceDynamic;
class USkeletalMesh;

/**
 * Draws the character's current outfit (from the saved wardrobe data) as separate garment meshes that follow the body's
 * skeleton (leader pose). One piece per slot: Top, Bottom, Shoes. Clothing is never part of the body, so changing an item
 * only swaps that piece's mesh and colours. Only characters without an NpcId (the player and ASVI) wear the saved outfit.
 * It re-checks the saved outfit 4 times a second, so wardrobe changes, loading a save and New Game all show up by themselves.
 */
UCLASS(ClassGroup = (TM), meta = (BlueprintSpawnableComponent))
class THENMANN_API UTMOutfitComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTMOutfitComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Brings the drawn garments in line with the saved outfit now. */
	UFUNCTION(BlueprintCallable, Category = "Outfit") void Refresh();

	/** The garment component for a slot ("Top", "Bottom", "Shoes"), or null. */
	UFUNCTION(BlueprintPure, Category = "Outfit") USkeletalMeshComponent* GetPiece(FName Slot) const;
	/** Name of the garment mesh asset currently shown in a slot (empty if nothing is worn there). */
	UFUNCTION(BlueprintPure, Category = "Outfit") FString GetPieceMeshName(FName Slot) const;
	/** The main colour (ColorA) currently applied to a slot's garment. */
	UFUNCTION(BlueprintPure, Category = "Outfit") FLinearColor GetPieceColor(FName Slot) const;
	UFUNCTION(BlueprintPure, Category = "Outfit") bool IsWearing(FName Slot) const;

private:
	struct FWorn { FName Item; int32 Colour = -1; bool bMale = false; };
	void ApplySlot(const FName Slot, FName Item, int32 Colour, bool bMale);
	void ApplyDef(const FName Slot, FName Item, const struct FTMClothingDef* Def, int32 Colour, bool bMale);

	UPROPERTY(Transient) TMap<FName, TObjectPtr<USkeletalMeshComponent>> Comps;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Mids;
	TMap<FName, FWorn> Worn;
};

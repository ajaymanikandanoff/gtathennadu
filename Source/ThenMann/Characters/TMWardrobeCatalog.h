#pragma once

#include "CoreMinimal.h"

/** One wearable item: which garment shape it uses and how it is coloured. Loaded from Content/Wardrobe/clothing.json. */
struct FTMClothingDef
{
	FName Id;
	FName Garment;                              // TShirt, Shirt, Jeans, Trousers, Shorts, Shoes
	FLinearColor ColorA = FLinearColor::White;
	FLinearColor ColorB = FLinearColor::Black;
	float Pattern = 0.f;                        // 0 solid, 1 stripes, 2 checks
	float Scale = 12.f;
};

namespace TMWardrobe
{
	/** The catalogue entry for a clothing id, or null (the item is then listed in the wardrobe but draws nothing). */
	const FTMClothingDef* FindClothing(FName ItemId);
	int32 CatalogueCount();

	/** Fixed palette for the colour buttons (a colour index of -1 means "the item's own colour"). */
	int32 PaletteSize();
	FLinearColor PaletteColor(int32 Index);
	FText PaletteName(int32 Index);

	/** Asset path of a garment mesh for a body type. */
	FString GarmentMeshPath(FName Garment, bool bMaleBody);
}

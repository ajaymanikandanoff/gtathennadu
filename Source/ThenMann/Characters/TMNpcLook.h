#pragma once

#include "CoreMinimal.h"
#include "Core/TMCharacterId.h"

/**
 * How a non-hero person looks: skin, hair, beard, eyes and what they wear. Data only; UTMLookComponent draws the skin, eyes, brows, nose,
 * mouth, ears, hair and beard, UTMOutfitComponent draws the clothes. Everybody gets a look: a few named people have their own, the rest
 * is derived from a hash of the NpcId so a person always looks the same.
 */
struct FTMNpcLook
{
	FLinearColor Skin = FLinearColor(0.30f, 0.16f, 0.08f);
	FLinearColor Hair = FLinearColor(0.012f, 0.010f, 0.009f);
	FLinearColor Eye = FLinearColor(0.035f, 0.018f, 0.010f);
	FLinearColor Lip = FLinearColor(0.20f, 0.07f, 0.06f);
	/** 0 bald, 1 short crop, 2 side-parted short, 3 long and loose, 4 plait or bun, 5 receding (short at the sides and back). */
	int32 HairStyle = 1;
	/** 0 clean-shaven, 1 moustache, 2 full beard, 3 stubble. */
	int32 Beard = 0;
	bool bBindi = false;
	/** Slightly wider or narrower face / head, 1 = the mannequin's. */
	float FaceWidth = 1.f;
	FName TopGarment = FName("Shirt");      // TShirt, Shirt
	FLinearColor TopColour = FLinearColor::White;
	FName BottomGarment = FName("Trousers"); // Jeans, Trousers, Shorts
	FLinearColor BottomColour = FLinearColor(0.02f, 0.02f, 0.02f);
	FLinearColor ShoeColour = FLinearColor(0.04f, 0.03f, 0.02f);
};

namespace TMNpcLooks
{
	/** The look of a story NPC (NpcId set) or, with a none NpcId, of a main character drawn with a mannequin body (AJAY, ASVI, AFI). */
	FTMNpcLook Make(FName NpcId, ETMCharacterId BodyId, bool bFemaleBody);
}

#include "Characters/TMNpcLook.h"

#include "Math/RandomStream.h"
#include "Misc/Crc.h"

namespace
{
	FLinearColor Hex(uint32 Rgb) { return FLinearColor::FromSRGBColor(FColor((Rgb >> 16) & 0xFF, (Rgb >> 8) & 0xFF, Rgb & 0xFF, 255)); }

	// skin tones seen in southern Tamil Nadu, light wheat to deep brown (sRGB hex)
	const uint32 GSkin[] = { 0xC9946A, 0xB5794F, 0xA06640, 0x87502F, 0x704022, 0x5A321B };
	// everyday clothes: shirts / tops
	const uint32 GTops[] = { 0xF2F0EA, 0x2E4F8F, 0x8C2B2B, 0x3E6B48, 0xD9B44A, 0x6C4A8A, 0x1E6F78, 0xC96B3C, 0x7A7F85, 0xE4A9B8, 0x20252B, 0x9FC1E0 };
	const uint32 GBottoms[] = { 0x202124, 0x26385E, 0x2B2B2E, 0x6B5B45, 0xEDEBE4, 0x3B3F46 };
	const uint32 GShoes[] = { 0x1A1410, 0xF0F0F0, 0x3A2A1C, 0x2A2A2E };

	FLinearColor Pick(const uint32* A, int32 N, FRandomStream& R) { return Hex(A[R.RandRange(0, N - 1)]); }
}

FTMNpcLook TMNpcLooks::Make(FName NpcId, ETMCharacterId BodyId, bool bFemale)
{
	FTMNpcLook L;
	const FString Id = NpcId.IsNone() ? FString() : NpcId.ToString();

	// ---- main characters drawn with mannequin bodies (the hero models are used when present)
	if (NpcId.IsNone())
	{
		switch (BodyId)
		{
		case ETMCharacterId::Ajay:
			L.Skin = Hex(0x7A4A2B); L.HairStyle = 2; L.Beard = 3; L.TopGarment = FName("Shirt"); L.TopColour = Hex(0xF2F0EA); L.BottomGarment = FName("Jeans"); L.BottomColour = Hex(0x26385E); L.ShoeColour = Hex(0xF0F0F0);
			return L;
		case ETMCharacterId::Asvi:
			L.Skin = Hex(0xA06640); L.HairStyle = 3; L.bBindi = false; L.TopGarment = FName("TShirt"); L.TopColour = Hex(0xE4A9B8); L.BottomGarment = FName("Trousers"); L.BottomColour = Hex(0x202124); L.ShoeColour = Hex(0xF0F0F0);
			return L;
		default:
			L.Skin = Hex(0xB5794F); L.HairStyle = 4; L.bBindi = true; L.TopGarment = FName("TShirt"); L.TopColour = Hex(0x1E6F78); L.BottomGarment = FName("Jeans"); L.BottomColour = Hex(0x2B4268); L.ShoeColour = Hex(0xF0F0F0);
			return L;
		}
	}

	// ---- everybody else: derived from the id, then a few named overrides
	FRandomStream R(int32(FCrc::StrCrc32(*Id) & 0x7FFFFFFF));
	L.Skin = Pick(GSkin, UE_ARRAY_COUNT(GSkin), R);
	const bool bOlder = R.FRand() < 0.30f;
	if (bOlder) { L.Hair = FLinearColor(0.35f, 0.35f, 0.36f); }
	else { L.Hair = FLinearColor(0.012f, 0.010f, 0.009f); }
	L.FaceWidth = 0.95f + 0.12f * R.FRand();
	if (bFemale)
	{
		L.HairStyle = R.FRand() < 0.55f ? 3 : 4;
		L.bBindi = R.FRand() < 0.6f;
		L.Lip = FLinearColor(0.30f, 0.09f, 0.08f);
		L.TopGarment = R.FRand() < 0.5f ? FName("Shirt") : FName("TShirt");
		L.TopColour = Pick(GTops, UE_ARRAY_COUNT(GTops), R);
		L.BottomGarment = FName("Trousers"); L.BottomColour = Pick(GBottoms, UE_ARRAY_COUNT(GBottoms), R);
	}
	else
	{
		const float H = R.FRand();
		L.HairStyle = bOlder ? 5 : (H < 0.4f ? 1 : (H < 0.85f ? 2 : 0));
		const float B = R.FRand();
		L.Beard = B < 0.35f ? 0 : (B < 0.65f ? 1 : (B < 0.82f ? 3 : 2));
		L.TopGarment = R.FRand() < 0.7f ? FName("Shirt") : FName("TShirt");
		L.TopColour = Pick(GTops, UE_ARRAY_COUNT(GTops), R);
		L.BottomGarment = R.FRand() < 0.5f ? FName("Trousers") : FName("Jeans"); L.BottomColour = Pick(GBottoms, UE_ARRAY_COUNT(GBottoms), R);
	}
	L.ShoeColour = Pick(GShoes, UE_ARRAY_COUNT(GShoes), R);
	L.Lip = FMath::Lerp(L.Skin, bFemale ? FLinearColor(0.32f, 0.06f, 0.07f) : FLinearColor(0.22f, 0.08f, 0.07f), 0.6f);

	// named people (the owner's story cast); everything not listed keeps the derived look
	if (Id == TEXT("Rahmath"))        // "Modi", runs the tea stall: older, grey hair in a bun, bindi, plain top
	{ L.Hair = FLinearColor(0.30f, 0.30f, 0.31f); L.HairStyle = 4; L.bBindi = true; L.Skin = Hex(0x87502F); L.TopGarment = FName("Shirt"); L.TopColour = Hex(0x3E6B48); L.BottomColour = Hex(0x3B3F46); }
	else if (Id == TEXT("Sheru"))     // Sheru Bhai: strong moustache and beard, dark shirt
	{ L.Beard = 2; L.HairStyle = 1; L.Hair = FLinearColor(0.012f, 0.010f, 0.009f); L.TopColour = Hex(0x20252B); L.TopGarment = FName("Shirt"); }
	else if (Id == TEXT("Mama") || Id == TEXT("MamaFest"))   // the old uncle: grey, moustache, white shirt, white trousers (dhoti look)
	{ L.Hair = FLinearColor(0.38f, 0.38f, 0.39f); L.HairStyle = 5; L.Beard = 1; L.TopGarment = FName("Shirt"); L.TopColour = Hex(0xF2F0EA); L.BottomGarment = FName("Trousers"); L.BottomColour = Hex(0xEDEBE4); L.ShoeColour = Hex(0x3A2A1C); }
	return L;
}

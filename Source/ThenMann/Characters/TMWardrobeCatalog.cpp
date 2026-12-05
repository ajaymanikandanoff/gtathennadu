#include "Characters/TMWardrobeCatalog.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TMap<FName, FTMClothingDef>& Catalogue()
	{
		static TMap<FName, FTMClothingDef> Items;
		static bool bLoaded = false;
		if (bLoaded) { return Items; }
		bLoaded = true;
		FString Text;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Wardrobe/clothing.json");
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("TM: wardrobe catalogue missing or invalid: %s"), *Path);
			return Items;
		}
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Root->TryGetArrayField(TEXT("items"), Arr)) { return Items; }
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			if (!O.IsValid()) { continue; }
			FTMClothingDef D;
			D.Id = FName(*O->GetStringField(TEXT("id")));
			D.Garment = FName(*O->GetStringField(TEXT("garment")));
			FString Hex;
			if (O->TryGetStringField(TEXT("a"), Hex)) { D.ColorA = FLinearColor(FColor::FromHex(Hex)); }
			if (O->TryGetStringField(TEXT("b"), Hex)) { D.ColorB = FLinearColor(FColor::FromHex(Hex)); }
			FString Pat;
			if (O->TryGetStringField(TEXT("pattern"), Pat)) { D.Pattern = Pat == TEXT("stripes") ? 1.f : (Pat == TEXT("checks") ? 2.f : 0.f); }
			double Sc = 0; if (O->TryGetNumberField(TEXT("scale"), Sc)) { D.Scale = (float)Sc; }
			Items.Add(D.Id, D);
		}
		UE_LOG(LogTemp, Display, TEXT("TM: wardrobe catalogue loaded: %d items"), Items.Num());
		return Items;
	}

	struct FPaletteEntry { const TCHAR* Name; const TCHAR* Hex; };
	const FPaletteEntry GPalette[] = {
		{ TEXT("White"), TEXT("#F2F2F2") }, { TEXT("Black"), TEXT("#1C1C1E") }, { TEXT("Grey"), TEXT("#7A7F85") }, { TEXT("Navy"), TEXT("#1F2F5C") },
		{ TEXT("Sky blue"), TEXT("#6FA8DC") }, { TEXT("Teal"), TEXT("#1E6F78") }, { TEXT("Green"), TEXT("#3E8E41") }, { TEXT("Olive"), TEXT("#6B6B2F") },
		{ TEXT("Yellow"), TEXT("#E8C440") }, { TEXT("Orange"), TEXT("#E07A24") }, { TEXT("Red"), TEXT("#C0282D") }, { TEXT("Maroon"), TEXT("#7A1F3A") },
		{ TEXT("Pink"), TEXT("#E58AA6") }, { TEXT("Purple"), TEXT("#6A3D9A") }, { TEXT("Brown"), TEXT("#6B4423") }, { TEXT("Khaki"), TEXT("#B8A27A") },
	};
}

const FTMClothingDef* TMWardrobe::FindClothing(FName ItemId) { return Catalogue().Find(ItemId); }
int32 TMWardrobe::CatalogueCount() { return Catalogue().Num(); }
int32 TMWardrobe::PaletteSize() { return UE_ARRAY_COUNT(GPalette); }
FLinearColor TMWardrobe::PaletteColor(int32 Index) { return GPalette[FMath::Clamp(Index, 0, PaletteSize() - 1)].Hex ? FLinearColor(FColor::FromHex(GPalette[FMath::Clamp(Index, 0, PaletteSize() - 1)].Hex)) : FLinearColor::White; }
FText TMWardrobe::PaletteName(int32 Index) { return (Index < 0 || Index >= PaletteSize()) ? NSLOCTEXT("TMWardrobe", "OwnColour", "Original") : FText::FromString(GPalette[Index].Name); }

FString TMWardrobe::GarmentMeshPath(FName Garment, bool bMaleBody)
{
	const TCHAR* Folder = bMaleBody ? TEXT("Male") : TEXT("Female");
	const TCHAR* Body = bMaleBody ? TEXT("Manny") : TEXT("Quinn");
	const FString Name = FString::Printf(TEXT("GM_%s_%s"), Body, *Garment.ToString());
	return FString::Printf(TEXT("/Game/Wardrobe/Meshes/%s/%s.%s"), Folder, *Name, *Name);
}

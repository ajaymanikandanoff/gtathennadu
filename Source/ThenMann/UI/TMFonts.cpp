#include "UI/TMFonts.h"

#include "Fonts/CompositeFont.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

namespace
{
	FString FindTamilFontFile()
	{
		const FString Project = FPaths::ProjectContentDir() / TEXT("Fonts/NotoSansTamil-Regular.ttf");
		if (FPlatformFileManager::Get().GetPlatformFile().FileExists(*Project)) { return Project; }
#if !UE_BUILD_SHIPPING
		// Development fallback only: Microsoft's font may not be shipped with a game.
		const FString Windows = TEXT("C:/Windows/Fonts/Nirmala.ttc");
		if (FPlatformFileManager::Get().GetPlatformFile().FileExists(*Windows)) { return Windows; }
#endif
		return FString();
	}
}

FString TMFonts::TamilFontSource()
{
	return FindTamilFontFile();
}

FSlateFontInfo TMFonts::Tamil(int32 Size)
{
	static TSharedPtr<FStandaloneCompositeFont> Composite;
	static bool bTried = false;
	if (!bTried)
	{
		bTried = true;
		const FString File = FindTamilFontFile();
		if (!File.IsEmpty())
		{
			Composite = MakeShared<FStandaloneCompositeFont>();
			Composite->DefaultTypeface.AppendFont(FName("Regular"), File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			UE_LOG(LogTemp, Display, TEXT("TM: Tamil font source: %s"), *File);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("TM: no Tamil font found (add Content/Fonts/NotoSansTamil-Regular.ttf); Tamil text will not render"));
		}
	}
	if (Composite.IsValid()) { return FSlateFontInfo(Composite, Size, FName("Regular")); }
	return FCoreStyle::GetDefaultFontStyle("Regular", Size);
}

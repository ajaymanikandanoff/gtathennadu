#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

/**
 * Font helpers. The engine has no Tamil font, so Tamil text needs one from the project:
 *   1. Content/Fonts/NotoSansTamil-Regular.ttf  (free SIL Open Font Licence; safe to ship) - preferred.
 *   2. DEVELOPMENT ONLY fallback: Windows' Nirmala UI (Microsoft font, NOT redistributable). Disabled in Shipping builds.
 * If neither exists the default font is returned and Tamil shows as empty boxes.
 */
namespace TMFonts
{
	/** Font for Tamil text at the given size. */
	THENMANN_API FSlateFontInfo Tamil(int32 Size);

	/** Which file backs Tamil text right now (empty if none). For logging/tests. */
	THENMANN_API FString TamilFontSource();
}

#pragma once

#include "CoreMinimal.h"
#include "TMCharacterId.generated.h"

/** Characters the player can control or travel with. */
UENUM(BlueprintType)
enum class ETMCharacterId : uint8
{
	Ajay UMETA(DisplayName = "AJAY"),
	Asvi UMETA(DisplayName = "ASVI"),
	Afi UMETA(DisplayName = "AFI")
};

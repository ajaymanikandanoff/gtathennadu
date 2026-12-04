#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TMEndingResolver.generated.h"

class UTMSaveGame;

UENUM(BlueprintType)
enum class ETMEnding : uint8
{
	PeoplesVictory   UMETA(DisplayName = "The People's Victory"),
	TheDeal          UMETA(DisplayName = "The Deal"),
	TheLaw           UMETA(DisplayName = "The Law"),
	LostOpportunity  UMETA(DisplayName = "The Lost Opportunity"),
	NewOwner         UMETA(DisplayName = "The New Owner"),
	TrueFriendship   UMETA(DisplayName = "The True Meaning of Friendship")
};

/**
 * Decides the ending from the whole campaign state (scores, flags, relationship),
 * never from a single final dialogue choice. Priority order is documented in code.
 *
 * Score names: Community, Law, Profit, Loyalty.
 * Flags: EvidencePublic, AlliesKept, EvidenceToCourt, AcceptedPayoff, TookOverCompany, ChoseFriendshipOverVictory.
 */
UCLASS()
class THENMANN_API UTMEndingResolver : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "TM|Story")
	static ETMEnding ResolveEnding(const UTMSaveGame* Save);
};

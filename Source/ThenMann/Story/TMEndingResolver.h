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

	/**
	 * Turns the Chapter 8 festival decision and the earlier choices into the flags ResolveEnding reads. Safe to call repeatedly; does nothing
	 * until a Festival_* decision flag exists.
	 *   EvidencePublic <- Festival_Public            EvidenceToCourt <- Festival_Court
	 *   AcceptedPayoff <- Festival_Deal              TookOverCompany <- Festival_Deal AND Varman_Counter (you hold the co-op stake)
	 *   ChoseFriendshipOverVictory <- Festival_Friends
	 *   AlliesKept <- not Betrayal_Expose and not Varman_Deal
	 */
	static void DeriveCampaignFlags(UTMSaveGame* Save);

	/** Short key of an ending ("PeoplesVictory", "TheDeal", "TheLaw", "LostOpportunity", "NewOwner", "TrueFriendship"); used for scene and flag names. */
	static FName EndingKey(ETMEnding Ending);
	static FText EndingTitle(ETMEnding Ending);
};

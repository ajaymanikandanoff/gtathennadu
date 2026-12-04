#include "Story/TMEndingResolver.h"
#include "SaveSystem/TMSaveGame.h"

ETMEnding UTMEndingResolver::ResolveEnding(const UTMSaveGame* Save)
{
	if (!Save) { return ETMEnding::LostOpportunity; }

	auto Score = [Save](const TCHAR* Name) { return Save->StoryScores.FindRef(FName(Name)); };
	auto Flag = [Save](const TCHAR* Name) { return Save->StoryFlags.Contains(FName(Name)); };

	const FTMRelationship* Bond = Save->Relationships.Find(FName(TEXT("Ajay|Asvi")));
	const bool bDeepBond = Bond && Bond->Friendship >= 90 && Bond->Trust >= 80 && Bond->SharedMissions.Num() >= 5;

	// Priority: most specific / demanding conditions first.
	if (bDeepBond && Score(TEXT("Loyalty")) >= 8 && Flag(TEXT("ChoseFriendshipOverVictory"))) { return ETMEnding::TrueFriendship; }
	if (Flag(TEXT("TookOverCompany"))) { return ETMEnding::NewOwner; }
	if (Flag(TEXT("AcceptedPayoff")) && Score(TEXT("Profit")) >= 10) { return ETMEnding::TheDeal; }
	if (Flag(TEXT("EvidenceToCourt")) && Score(TEXT("Law")) >= 10) { return ETMEnding::TheLaw; }
	if (Flag(TEXT("EvidencePublic")) && Flag(TEXT("AlliesKept")) && Score(TEXT("Community")) >= 10) { return ETMEnding::PeoplesVictory; }

	return ETMEnding::LostOpportunity;
}

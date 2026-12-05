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

void UTMEndingResolver::DeriveCampaignFlags(UTMSaveGame* Save)
{
	if (!Save) { return; }
	auto Has = [Save](const TCHAR* Name) { return Save->StoryFlags.Contains(FName(Name)); };
	auto Set = [Save](const TCHAR* Name) { Save->StoryFlags.Add(FName(Name)); };
	if (!Has(TEXT("Festival_Public")) && !Has(TEXT("Festival_Court")) && !Has(TEXT("Festival_Deal")) && !Has(TEXT("Festival_Friends"))) { return; }
	if (Has(TEXT("Festival_Public"))) { Set(TEXT("EvidencePublic")); }
	if (Has(TEXT("Festival_Court"))) { Set(TEXT("EvidenceToCourt")); }
	if (Has(TEXT("Festival_Deal"))) { Set(TEXT("AcceptedPayoff")); if (Has(TEXT("Varman_Counter"))) { Set(TEXT("TookOverCompany")); } }
	if (Has(TEXT("Festival_Friends"))) { Set(TEXT("ChoseFriendshipOverVictory")); }
	if (!Has(TEXT("Betrayal_Expose")) && !Has(TEXT("Varman_Deal"))) { Set(TEXT("AlliesKept")); }
}

FName UTMEndingResolver::EndingKey(ETMEnding Ending)
{
	switch (Ending)
	{
	case ETMEnding::PeoplesVictory: return FName(TEXT("PeoplesVictory"));
	case ETMEnding::TheDeal: return FName(TEXT("TheDeal"));
	case ETMEnding::TheLaw: return FName(TEXT("TheLaw"));
	case ETMEnding::NewOwner: return FName(TEXT("NewOwner"));
	case ETMEnding::TrueFriendship: return FName(TEXT("TrueFriendship"));
	default: return FName(TEXT("LostOpportunity"));
	}
}

FText UTMEndingResolver::EndingTitle(ETMEnding Ending)
{
	const UEnum* E = StaticEnum<ETMEnding>();
	return E ? E->GetDisplayNameTextByValue((int64)Ending) : FText::GetEmpty();
}

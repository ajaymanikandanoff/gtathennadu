#include "SaveSystem/TMGameStateSubsystem.h"
#include "Characters/TMWardrobeCatalog.h"
#include "Kismet/GameplayStatics.h"
#include "Story/TMEndingResolver.h"

void UTMGameStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	NewGame();
	if (FParse::Param(FCommandLine::Get(), TEXT("TMSelfTest")))
	{
		SettingsSlot = TEXT("TMSettings_Test");   // the test flips every switch; it must not change the real settings file
		UGameplayStatics::DeleteGameInSlot(SettingsSlot, 0);
	}
	else
	{
		LoadSettings();
	}
}

bool UTMGameStateSubsystem::SaveSettings() const
{
	UTMSettingsSave* S = Cast<UTMSettingsSave>(UGameplayStatics::CreateSaveGameObject(UTMSettingsSave::StaticClass()));
	if (!S) { return false; }
	S->bShowTamilSubtitles = bShowTamilSubtitles;
	S->bShowEnglishSubtitles = bShowEnglishSubtitles;
	S->bVoiceEnabled = bVoiceEnabled;
	S->VoiceVolume = VoiceVolume;
	S->bShowMapIcons = bShowMapIcons;
	return UGameplayStatics::SaveGameToSlot(S, SettingsSlot, 0);
}

bool UTMGameStateSubsystem::LoadSettings()
{
	const UTMSettingsSave* S = Cast<UTMSettingsSave>(UGameplayStatics::LoadGameFromSlot(SettingsSlot, 0));
	if (!S) { return false; }
	bShowTamilSubtitles = S->bShowTamilSubtitles;
	bShowEnglishSubtitles = S->bShowEnglishSubtitles;
	bVoiceEnabled = S->bVoiceEnabled;
	VoiceVolume = FMath::Clamp(S->VoiceVolume, 0.f, 1.f);
	bShowMapIcons = S->bShowMapIcons;
	return true;
}

FString UTMGameStateSubsystem::SlotName(int32 SlotIndex)
{
	return FString::Printf(TEXT("TMSlot_%d"), SlotIndex);
}

FName UTMGameStateSubsystem::PairKey(FName A, FName B)
{
	// Sorted so (A,B) and (B,A) share one record.
	const FString SA = A.ToString();
	const FString SB = B.ToString();
	return SA.Compare(SB, ESearchCase::IgnoreCase) <= 0
		? FName(*FString::Printf(TEXT("%s|%s"), *SA, *SB))
		: FName(*FString::Printf(TEXT("%s|%s"), *SB, *SA));
}

int32* UTMGameStateSubsystem::ColourRef(FTMOutfit& Outfit, FName Slot)
{
	if (Slot == TEXT("Top")) { return &Outfit.TopColor; }
	if (Slot == TEXT("Bottom")) { return &Outfit.BottomColor; }
	if (Slot == TEXT("Shoes")) { return &Outfit.ShoesColor; }
	return nullptr;
}

FName* UTMGameStateSubsystem::SlotRef(FTMOutfit& Outfit, FName Slot)
{
	if (Slot == TEXT("Top")) return &Outfit.Top;
	if (Slot == TEXT("Bottom")) return &Outfit.Bottom;
	if (Slot == TEXT("Shoes")) return &Outfit.Shoes;
	if (Slot == TEXT("Accessory")) return &Outfit.Accessory;
	return nullptr;
}

void UTMGameStateSubsystem::NewGame()
{
	CurrentSave = NewObject<UTMSaveGame>(this);
	CurrentSave->CurrentChapter = TEXT("Chapter1");
	CurrentSave->Money = 500;

	// Default outfits: AJAY casual shirt + jeans, ASVI casual top + jeans.
	FTMOutfit Ajay; Ajay.Top = TEXT("Ajay_CasualShirt"); Ajay.Bottom = TEXT("Ajay_Jeans");
	FTMOutfit Asvi; Asvi.Top = TEXT("Asvi_CasualTop");   Asvi.Bottom = TEXT("Asvi_Jeans");
	FTMOutfit Afi;  Afi.Top = TEXT("Afi_CasualTop");     Afi.Bottom = TEXT("Afi_Jeans");

	CurrentSave->CurrentOutfits.Add(ETMCharacterId::Ajay, Ajay);
	CurrentSave->CurrentOutfits.Add(ETMCharacterId::Asvi, Asvi);
	CurrentSave->CurrentOutfits.Add(ETMCharacterId::Afi, Afi);
	CurrentSave->DefaultOutfits = CurrentSave->CurrentOutfits;

	CurrentSave->CurrentObjective = NSLOCTEXT("TMStory", "StartObjective", "Have breakfast and head out with ASVI");

	// Starter wardrobe: defaults plus a little variety so the wardrobe screen has choices.
	for (const FName Item : { FName("Ajay_CasualShirt"), FName("Ajay_Jeans"), FName("Ajay_BlueCottonShirt"), FName("Ajay_Trousers"), FName("Ajay_Sneakers"),
		FName("Asvi_CasualTop"), FName("Asvi_Jeans"), FName("Asvi_WhiteShirt"), FName("Asvi_Trousers"), FName("Asvi_Sneakers"),
		FName("Afi_CasualTop"), FName("Afi_Jeans") })
	{
		CurrentSave->OwnedClothing.Add(Item);
	}

	// Starting friendship values.
	ModifyRelationship(TEXT("Ajay"), TEXT("Asvi"), 60, 50, 70);

	// Starter phone messages (English for now; Tamil message text still to be written and reviewed).
	AddMessage(TEXT("Asvi"), NSLOCTEXT("TMPhone", "MsgAsvi", "Tea at the Tea Shop later? Ask me when you're ready!"));
	AddMessage(TEXT("Afi"), NSLOCTEXT("TMPhone", "MsgAfi", "Come by the shop when you can. I have something to show you."));
	AddMessage(TEXT("SheruBhai"), NSLOCTEXT("TMPhone", "MsgSheru", "The car's fuelled and parked in your garage. Drive safe!"));
	bHasWaypoint = false;
}

bool UTMGameStateSubsystem::SaveToSlot(int32 SlotIndex)
{
	if (!CurrentSave) { return false; }
	CurrentSave->SavedAt = FDateTime::Now();
	CurrentSave->SlotLabel = SlotName(SlotIndex);
	return UGameplayStatics::SaveGameToSlot(CurrentSave, SlotName(SlotIndex), 0);
}

bool UTMGameStateSubsystem::LoadFromSlot(int32 SlotIndex)
{
	if (!DoesSlotExist(SlotIndex)) { return false; }
	if (UTMSaveGame* Loaded = Cast<UTMSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName(SlotIndex), 0)))
	{
		CurrentSave = Loaded;
		return true;
	}
	return false;
}

bool UTMGameStateSubsystem::DoesSlotExist(int32 SlotIndex) const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName(SlotIndex), 0);
}

bool UTMGameStateSubsystem::DeleteSlot(int32 SlotIndex)
{
	return UGameplayStatics::DeleteGameInSlot(SlotName(SlotIndex), 0);
}

void UTMGameStateSubsystem::ModifyRelationship(FName A, FName B, int32 DF, int32 DT, int32 DFam)
{
	FTMRelationship& R = CurrentSave->Relationships.FindOrAdd(PairKey(A, B));
	R.Friendship = FMath::Clamp(R.Friendship + DF, 0, 100);
	R.Trust = FMath::Clamp(R.Trust + DT, 0, 100);
	R.Familiarity = FMath::Clamp(R.Familiarity + DFam, 0, 100);
}

FTMRelationship UTMGameStateSubsystem::GetRelationship(FName A, FName B) const
{
	if (const FTMRelationship* R = CurrentSave->Relationships.Find(PairKey(A, B))) { return *R; }
	return FTMRelationship();
}

void UTMGameStateSubsystem::RecordSharedMission(FName A, FName B, FName MissionId)
{
	CurrentSave->Relationships.FindOrAdd(PairKey(A, B)).SharedMissions.AddUnique(MissionId);
}

void UTMGameStateSubsystem::UnlockClothing(FName ItemId) { CurrentSave->OwnedClothing.Add(ItemId); }
bool UTMGameStateSubsystem::OwnsClothing(FName ItemId) const { return CurrentSave->OwnedClothing.Contains(ItemId); }

bool UTMGameStateSubsystem::EquipClothing(ETMCharacterId Character, FName Slot, FName ItemId)
{
	if (!OwnsClothing(ItemId)) { return false; }
	FTMOutfit& Outfit = CurrentSave->CurrentOutfits.FindOrAdd(Character);
	if (FName* Ref = SlotRef(Outfit, Slot)) { if (*Ref != ItemId) { if (int32* Col = ColourRef(Outfit, Slot)) { *Col = -1; } } *Ref = ItemId; return true; }
	return false;
}

FTMOutfit UTMGameStateSubsystem::GetCurrentOutfit(ETMCharacterId Character) const
{
	if (const FTMOutfit* O = CurrentSave->CurrentOutfits.Find(Character)) { return *O; }
	return FTMOutfit();
}

void UTMGameStateSubsystem::SaveNamedOutfit(ETMCharacterId Character, FName OutfitName)
{
	CurrentSave->SavedOutfits.FindOrAdd(Character).Named.Add(OutfitName, GetCurrentOutfit(Character));
}

bool UTMGameStateSubsystem::LoadNamedOutfit(ETMCharacterId Character, FName OutfitName)
{
	if (const FTMNamedOutfits* Set = CurrentSave->SavedOutfits.Find(Character))
	{
		if (const FTMOutfit* O = Set->Named.Find(OutfitName))
		{
			CurrentSave->CurrentOutfits.Add(Character, *O);
			return true;
		}
	}
	return false;
}

void UTMGameStateSubsystem::SetDefaultOutfit(ETMCharacterId Character)
{
	CurrentSave->DefaultOutfits.Add(Character, GetCurrentOutfit(Character));
}

FName UTMGameStateSubsystem::GetItemSlot(FName ItemId)
{
	const FString S = ItemId.ToString();
	if (S.Contains(TEXT("Shirt")) || S.Contains(TEXT("Top"))) { return TEXT("Top"); }
	if (S.Contains(TEXT("Jeans")) || S.Contains(TEXT("Trousers")) || S.Contains(TEXT("Shorts"))) { return TEXT("Bottom"); }
	if (S.Contains(TEXT("Shoes")) || S.Contains(TEXT("Sneakers")) || S.Contains(TEXT("Boots"))) { return TEXT("Shoes"); }
	return TEXT("Accessory");
}

int32 UTMGameStateSubsystem::GetSlotColour(ETMCharacterId Character, FName Slot) const
{
	FTMOutfit O = GetCurrentOutfit(Character);
	const int32* C = ColourRef(O, Slot);
	return C ? *C : -1;
}

int32 UTMGameStateSubsystem::StepSlotColour(ETMCharacterId Character, FName Slot, int32 Direction)
{
	FTMOutfit& Outfit = CurrentSave->CurrentOutfits.FindOrAdd(Character);
	int32* C = ColourRef(Outfit, Slot);
	if (!C) { return -1; }
	const int32 N = TMWardrobe::PaletteSize();
	// positions: -1 (original), 0..N-1 (palette)
	const int32 Pos = *C + 1;
	const int32 Next = ((Pos + (Direction >= 0 ? 1 : -1)) % (N + 1) + (N + 1)) % (N + 1);
	*C = Next - 1;
	return *C;
}

FText UTMGameStateSubsystem::GetClothingDisplayName(FName ItemId)
{
	if (ItemId.IsNone()) { return NSLOCTEXT("TMWardrobe", "None", "(none)"); }
	FString S = ItemId.ToString();
	int32 Underscore;
	if (S.FindChar('_', Underscore)) { S = S.RightChop(Underscore + 1); }
	FString Out;
	for (int32 i = 0; i < S.Len(); ++i)
	{
		// Insert a space before an upper-case letter that follows a lower-case one.
		if (i > 0 && FChar::IsUpper(S[i]) && FChar::IsLower(S[i - 1])) { Out.AppendChar(' '); }
		Out.AppendChar(S[i]);
	}
	return FText::FromString(Out);
}

void UTMGameStateSubsystem::SetObjective(FText NewObjective) { CurrentSave->CurrentObjective = NewObjective; }

FName UTMGameStateSubsystem::CycleClothing(ETMCharacterId Character, FName Slot)
{
	return StepClothing(Character, Slot, +1);
}

FName UTMGameStateSubsystem::StepClothing(ETMCharacterId Character, FName Slot, int32 Direction)
{
	const FString Prefix = UEnum::GetValueAsString(Character).RightChop(FString(TEXT("ETMCharacterId::")).Len()) + TEXT("_");
	TArray<FName> Candidates;
	for (const FName Item : CurrentSave->OwnedClothing)
	{
		if (Item.ToString().StartsWith(Prefix, ESearchCase::IgnoreCase) && GetItemSlot(Item) == Slot)
		{
			Candidates.Add(Item);
		}
	}
	if (Candidates.IsEmpty()) { return NAME_None; }
	Candidates.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });

	FTMOutfit& Outfit = CurrentSave->CurrentOutfits.FindOrAdd(Character);
	FName* Ref = SlotRef(Outfit, Slot);
	if (!Ref) { return NAME_None; }

	const int32 Index = Candidates.IndexOfByKey(*Ref);
	const int32 Count = Candidates.Num();
	const int32 Start = (Index == INDEX_NONE) ? (Direction >= 0 ? -1 : 0) : Index;
	const FName Picked = Candidates[((Start + (Direction >= 0 ? 1 : -1)) % Count + Count) % Count];
	if (Picked != *Ref) { if (int32* Col = ColourRef(Outfit, Slot)) { *Col = -1; } }   // a different item starts in its own colour
	*Ref = Picked;
	if (Character == ETMCharacterId::Ajay) { SetStoryFlag(TEXT("Wardrobe_Changed")); }   // Chapter 1 tutorial step
	return *Ref;
}

bool UTMGameStateSubsystem::SleepUntilMorning(int32 SaveSlot)
{
	CurrentSave->Day += 1;
	CurrentSave->GameHour = 7.f;
	return SaveToSlot(SaveSlot);
}

void UTMGameStateSubsystem::AddMessage(FName Sender, FText Text)
{
	FTMPhoneMessage M;
	M.Sender = Sender;
	M.Text = Text;
	M.Day = CurrentSave->Day;
	M.Hour = CurrentSave->GameHour;
	M.bRead = false;
	CurrentSave->Messages.Add(M);
}

int32 UTMGameStateSubsystem::GetUnreadMessageCount() const
{
	int32 N = 0;
	for (const FTMPhoneMessage& M : CurrentSave->Messages) { if (!M.bRead) { ++N; } }
	return N;
}

void UTMGameStateSubsystem::MarkAllMessagesRead()
{
	for (FTMPhoneMessage& M : CurrentSave->Messages) { M.bRead = true; }
}

void UTMGameStateSubsystem::AddPhoto(const FString& FullPath) { CurrentSave->PhotoFiles.Add(FullPath); }

void UTMGameStateSubsystem::SetWaypoint(FText Name, FVector Location)
{
	bHasWaypoint = true;
	WaypointName = Name;
	WaypointLocation = Location;
}

void UTMGameStateSubsystem::ClearWaypoint() { bHasWaypoint = false; }

void UTMGameStateSubsystem::SetStoryFlag(FName Flag) { CurrentSave->StoryFlags.Add(Flag); }
void UTMGameStateSubsystem::RemoveStoryFlag(FName Flag) { CurrentSave->StoryFlags.Remove(Flag); }
bool UTMGameStateSubsystem::HasStoryFlag(FName Flag) const { return CurrentSave->StoryFlags.Contains(Flag); }
void UTMGameStateSubsystem::AddStoryScore(FName Score, int32 Delta) { CurrentSave->StoryScores.FindOrAdd(Score) += Delta; }
void UTMGameStateSubsystem::SetMissionState(FName MissionId, ETMMissionState State) { CurrentSave->Missions.Add(MissionId, State); }

bool UTMGameStateSubsystem::RunSelfTest()
{
	constexpr int32 TestSlot = 99;
	bool bOk = true;
	auto Check = [&bOk](bool Cond, const char* What)
	{
		UE_LOG(LogTemp, Display, TEXT("TM SELFTEST %s: %s"), Cond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
		bOk &= Cond;
	};

	NewGame();
	Check(GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_CasualShirt"), "AJAY default top is casual shirt");
	Check(GetCurrentOutfit(ETMCharacterId::Asvi).Bottom == TEXT("Asvi_Jeans"), "ASVI default bottom is jeans");
	Check(!EquipClothing(ETMCharacterId::Ajay, TEXT("Top"), TEXT("Ajay_FestivalShirt")), "cannot equip unowned item");

	UnlockClothing(TEXT("Ajay_FestivalShirt"));
	Check(EquipClothing(ETMCharacterId::Ajay, TEXT("Top"), TEXT("Ajay_FestivalShirt")), "can equip after unlock");
	SaveNamedOutfit(ETMCharacterId::Ajay, TEXT("FestivalLook"));
	ModifyRelationship(TEXT("Asvi"), TEXT("Ajay"), 15, 10, 5);   // reversed order on purpose
	RecordSharedMission(TEXT("Ajay"), TEXT("Asvi"), TEXT("M1_03_OruRide"));
	SetStoryFlag(TEXT("MetThalukMama"));
	AddStoryScore(TEXT("Community"), 3);
	SetMissionState(TEXT("M1_01"), ETMMissionState::Completed);
	CurrentSave->Money = 1234;

	Check(SaveToSlot(TestSlot), "save to slot 99");

	NewGame(); // wipe live state
	Check(GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_CasualShirt"), "state reset to default");
	Check(LoadFromSlot(TestSlot), "load slot 99");

	Check(GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_FestivalShirt"), "outfit persisted after reload");
	Check(OwnsClothing(TEXT("Ajay_FestivalShirt")), "clothing ownership persisted");
	Check(LoadNamedOutfit(ETMCharacterId::Ajay, TEXT("FestivalLook")), "named outfit persisted");
	const FTMRelationship R = GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
	Check(R.Friendship == 75 && R.Trust == 60 && R.Familiarity == 75, "relationship values persisted (symmetric pair)");
	Check(R.SharedMissions.Contains(TEXT("M1_03_OruRide")), "shared mission persisted");
	Check(HasStoryFlag(TEXT("MetThalukMama")), "story flag persisted");
	Check(CurrentSave->StoryScores.FindRef(TEXT("Community")) == 3, "story score persisted");
	Check(CurrentSave->Missions.FindRef(TEXT("M1_01")) == ETMMissionState::Completed, "mission state persisted");
	Check(CurrentSave->Money == 1234, "money persisted");

	// --- Ending resolver: each of the six endings must be reachable from campaign state ---
	auto EndingIs = [this](ETMEnding Expected) { return UTMEndingResolver::ResolveEnding(CurrentSave) == Expected; };
	auto Reset = [this]() { NewGame(); };

	Reset();
	Check(EndingIs(ETMEnding::LostOpportunity), "ending: default state is Lost Opportunity");

	Reset(); SetStoryFlag(TEXT("EvidencePublic")); SetStoryFlag(TEXT("AlliesKept")); AddStoryScore(TEXT("Community"), 10);
	Check(EndingIs(ETMEnding::PeoplesVictory), "ending: People's Victory");

	Reset(); SetStoryFlag(TEXT("AcceptedPayoff")); AddStoryScore(TEXT("Profit"), 10);
	Check(EndingIs(ETMEnding::TheDeal), "ending: The Deal");

	Reset(); SetStoryFlag(TEXT("EvidenceToCourt")); AddStoryScore(TEXT("Law"), 10);
	Check(EndingIs(ETMEnding::TheLaw), "ending: The Law");

	Reset(); SetStoryFlag(TEXT("TookOverCompany"));
	Check(EndingIs(ETMEnding::NewOwner), "ending: The New Owner");

	Reset(); ModifyRelationship(TEXT("Ajay"), TEXT("Asvi"), 40, 40, 0);
	for (int32 i = 0; i < 5; ++i) { RecordSharedMission(TEXT("Ajay"), TEXT("Asvi"), FName(*FString::Printf(TEXT("Shared_%d"), i))); }
	AddStoryScore(TEXT("Loyalty"), 8); SetStoryFlag(TEXT("ChoseFriendshipOverVictory"));
	Check(EndingIs(ETMEnding::TrueFriendship), "ending: True Meaning of Friendship");

	Reset(); SetStoryFlag(TEXT("ChoseFriendshipOverVictory")); AddStoryScore(TEXT("Loyalty"), 8);
	Check(!EndingIs(ETMEnding::TrueFriendship), "ending: friendship ending needs the deep bond, not just one choice");

	DeleteSlot(TestSlot);
	NewGame();
	UE_LOG(LogTemp, Display, TEXT("TM SELFTEST RESULT: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"));
	return bOk;
}

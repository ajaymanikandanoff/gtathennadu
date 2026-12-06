#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SaveSystem/TMSaveGame.h"
#include "TMGameStateSubsystem.generated.h"

/**
 * Owns the live save data and exposes save/load, relationship and wardrobe APIs.
 * UI and missions talk to this; nothing else touches USaveGame directly.
 */
UCLASS()
class THENMANN_API UTMGameStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "TM|Save") void NewGame();
	UFUNCTION(BlueprintCallable, Category = "TM|Save") bool SaveToSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "TM|Save") bool LoadFromSlot(int32 SlotIndex);
	UFUNCTION(BlueprintPure, Category = "TM|Save") bool DoesSlotExist(int32 SlotIndex) const;
	UFUNCTION(BlueprintCallable, Category = "TM|Save") bool DeleteSlot(int32 SlotIndex);

	// --- Relationships ---
	UFUNCTION(BlueprintCallable, Category = "TM|Relationships")
	void ModifyRelationship(FName CharacterA, FName CharacterB, int32 DFriendship, int32 DTrust, int32 DFamiliarity);
	UFUNCTION(BlueprintPure, Category = "TM|Relationships")
	FTMRelationship GetRelationship(FName CharacterA, FName CharacterB) const;
	UFUNCTION(BlueprintCallable, Category = "TM|Relationships")
	void RecordSharedMission(FName CharacterA, FName CharacterB, FName MissionId);

	// --- Wardrobe (slot names: Top, Bottom, Shoes, Accessory) ---
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") void UnlockClothing(FName ItemId);
	UFUNCTION(BlueprintPure, Category = "TM|Wardrobe") bool OwnsClothing(FName ItemId) const;
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") bool EquipClothing(ETMCharacterId Character, FName Slot, FName ItemId);
	UFUNCTION(BlueprintPure, Category = "TM|Wardrobe") FTMOutfit GetCurrentOutfit(ETMCharacterId Character) const;
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") void SaveNamedOutfit(ETMCharacterId Character, FName OutfitName);
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") bool LoadNamedOutfit(ETMCharacterId Character, FName OutfitName);
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") void SetDefaultOutfit(ETMCharacterId Character);
	/** Equips the next owned item for the slot (alphabetical, wraps). Items are named "<Character>_<Name>". Returns the new item. */
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") FName CycleClothing(ETMCharacterId Character, FName Slot);
	/** Direction +1 = next owned item, -1 = previous (alphabetical, wraps). Returns the newly equipped item. */
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") FName StepClothing(ETMCharacterId Character, FName Slot, int32 Direction);
	/** Colour override of a slot (Top/Bottom/Shoes): palette index or -1 = the item's own colour. */
	UFUNCTION(BlueprintPure, Category = "TM|Wardrobe") int32 GetSlotColour(ETMCharacterId Character, FName Slot) const;
	/** Steps the slot's colour through the palette (wraps through "original"). Returns the new index. */
	UFUNCTION(BlueprintCallable, Category = "TM|Wardrobe") int32 StepSlotColour(ETMCharacterId Character, FName Slot, int32 Direction);
	/** Readable name for a clothing id, e.g. "Ajay_FestivalShirt" -> "Festival Shirt". */
	UFUNCTION(BlueprintPure, Category = "TM|Wardrobe") static FText GetClothingDisplayName(FName ItemId);
	UFUNCTION(BlueprintCallable, Category = "TM|Story") void SetObjective(FText NewObjective);
	/** Which slot an item id belongs to (Top/Bottom/Shoes/Accessory), by name convention. */
	UFUNCTION(BlueprintPure, Category = "TM|Wardrobe") static FName GetItemSlot(FName ItemId);

	// --- Time ---
	/** Advance to 07:00 the next day and autosave to SaveSlot. */
	UFUNCTION(BlueprintCallable, Category = "TM|Time") bool SleepUntilMorning(int32 SaveSlot);

	// --- Story ---
	UFUNCTION(BlueprintCallable, Category = "TM|Story") void SetStoryFlag(FName Flag);
	UFUNCTION(BlueprintCallable, Category = "TM|Story") void RemoveStoryFlag(FName Flag);
	UFUNCTION(BlueprintPure, Category = "TM|Story") bool HasStoryFlag(FName Flag) const;
	UFUNCTION(BlueprintCallable, Category = "TM|Story") void AddStoryScore(FName Score, int32 Delta);
	UFUNCTION(BlueprintCallable, Category = "TM|Story") void SetMissionState(FName MissionId, ETMMissionState State);

	// --- Phone ---
	UFUNCTION(BlueprintCallable, Category = "TM|Phone") void AddMessage(FName Sender, FText Text);
	UFUNCTION(BlueprintPure, Category = "TM|Phone") int32 GetUnreadMessageCount() const;
	UFUNCTION(BlueprintCallable, Category = "TM|Phone") void MarkAllMessagesRead();
	UFUNCTION(BlueprintCallable, Category = "TM|Phone") void AddPhoto(const FString& FullPath);

	/** Map app waypoint (not saved). HUD shows its name and distance. */
	UFUNCTION(BlueprintCallable, Category = "TM|Phone") void SetWaypoint(FText Name, FVector Location);
	UFUNCTION(BlueprintCallable, Category = "TM|Phone") void ClearWaypoint();
	UPROPERTY(BlueprintReadOnly, Category = "TM|Phone") bool bHasWaypoint = false;
	UPROPERTY(BlueprintReadOnly, Category = "TM|Phone") FText WaypointName;
	UPROPERTY(BlueprintReadOnly, Category = "TM|Phone") FVector WaypointLocation = FVector::ZeroVector;

	/** Settings app: which subtitle lines the HUD shows. All settings are saved to their own file (SaveSettings) whenever one changes and
	 *  loaded when the game starts. */
	UPROPERTY(BlueprintReadWrite, Category = "TM|Settings") bool bShowTamilSubtitles = true;
	UPROPERTY(BlueprintReadWrite, Category = "TM|Settings") bool bShowEnglishSubtitles = true;
	/** Voice lines: on/off and volume 0..1. */
	UPROPERTY(BlueprintReadWrite, Category = "TM|Settings") bool bVoiceEnabled = true;
	UPROPERTY(BlueprintReadWrite, Category = "TM|Settings") float VoiceVolume = 1.0f;
	/** Map icons (people, shop, places, cars, home) on the radar and the full map. */
	UPROPERTY(BlueprintReadWrite, Category = "TM|Settings") bool bShowMapIcons = true;
	/** Writes the settings to disk (call after changing one). Returns false if the file could not be written. */
	UFUNCTION(BlueprintCallable, Category = "TM|Settings") bool SaveSettings() const;
	/** Reads them back; false (and the defaults stay) when there is no file or it is unreadable. */
	UFUNCTION(BlueprintCallable, Category = "TM|Settings") bool LoadSettings();
	/** The settings file name. The self-test uses another one so it never touches the player's real settings. */
	FString SettingsSlot = TEXT("TMSettings");

	/** Saves, resets, reloads and checks results. Returns true when everything persisted. */
	bool RunSelfTest();

	UPROPERTY(BlueprintReadOnly, Category = "TM|Save")
	TObjectPtr<UTMSaveGame> CurrentSave;

private:
	static FName PairKey(FName A, FName B);
	static FName* SlotRef(FTMOutfit& Outfit, FName Slot);
	static int32* ColourRef(FTMOutfit& Outfit, FName Slot);
	static FString SlotName(int32 SlotIndex);
};

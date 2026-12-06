#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Core/TMNames.h"
#include "TMSaveGame.generated.h"

/** A text message on a phone (shown in the Messages app; unread ones count as notifications). */
USTRUCT(BlueprintType)
struct FTMPhoneMessage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Sender;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Text;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Day = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Hour = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bRead = false;
};

UENUM(BlueprintType)
enum class ETMMissionState : uint8
{
	NotStarted,
	Active,
	Completed,
	Failed
};

/** Relationship between two characters. Stored once per (sorted) pair. */
USTRUCT(BlueprintType)
struct FTMRelationship
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Friendship = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Trust = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Familiarity = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> SharedMissions;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> KeyConversations;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> Choices;
};

/** One equipped item per slot; names refer to clothing data ids. */
USTRUCT(BlueprintType)
struct FTMOutfit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Top;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Bottom;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Shoes;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Accessory;
	/** Colour override per slot: index into the wardrobe palette, -1 = the item's own colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 TopColor = -1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 BottomColor = -1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ShoesColor = -1;
};

USTRUCT(BlueprintType)
struct FTMNamedOutfits
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) TMap<FName, FTMOutfit> Named;
};

/** Everything that must persist between sessions (one object per save slot). */
UCLASS(BlueprintType)
class THENMANN_API UTMSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) int32 SaveVersion = 1;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) FString SlotLabel;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) FDateTime SavedAt;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) double PlaytimeSeconds = 0.0;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) int32 Money = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) int32 Day = 1;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) float GameHour = 8.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) FText CurrentObjective;

	// Story / ending tracking
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) FName CurrentChapter;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TMap<FName, ETMMissionState> Missions;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TSet<FName> StoryFlags;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TMap<FName, int32> StoryScores;

	// Relationships (key = sorted "A|B" pair)
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TMap<FName, FTMRelationship> Relationships;

	// Wardrobe
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TMap<ETMCharacterId, FTMOutfit> CurrentOutfits;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TMap<ETMCharacterId, FTMOutfit> DefaultOutfits;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TMap<ETMCharacterId, FTMNamedOutfits> SavedOutfits;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TSet<FName> OwnedClothing;

	// Phone
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TArray<FTMPhoneMessage> Messages;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TArray<FString> PhotoFiles;   // full paths of photos taken with the phone camera

	// World
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TArray<FName> OwnedVehicles;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) TSet<FName> Collectibles;
};

/** The player's settings (subtitles, voices, map icons). Kept in its own file, apart from the story save slots, so a new game or a
 *  loaded slot never changes them. */
UCLASS()
class THENMANN_API UTMSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Version = 1;
	UPROPERTY() bool bShowTamilSubtitles = true;
	UPROPERTY() bool bShowEnglishSubtitles = true;
	UPROPERTY() bool bVoiceEnabled = true;
	UPROPERTY() float VoiceVolume = 1.0f;
	UPROPERTY() bool bShowMapIcons = true;
};

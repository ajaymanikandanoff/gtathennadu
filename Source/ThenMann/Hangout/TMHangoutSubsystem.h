#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TMHangoutSubsystem.generated.h"

class ATMCharacter;
class ATMVehicle;
class ATMDestinationMarker;

USTRUCT(BlueprintType)
struct FTMHangoutLine
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadWrite) FText Tamil;
	UPROPERTY(BlueprintReadWrite) FText English;
};

USTRUCT(BlueprintType)
struct FTMHangoutDestination
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadWrite) FName Id;
	UPROPERTY(BlueprintReadWrite) FText Name;
	UPROPERTY(BlueprintReadWrite) bool bLocked = false;
	UPROPERTY(BlueprintReadWrite) FText LockedReason;
	/** If set, the destination is listed and usable only while this mission (e.g. "M1_03") is Active. */
	UPROPERTY(BlueprintReadWrite) FName RequiresMission;
	FTMHangoutLine Arrival;   // spoken on arrival
};

/**
 * "Hang out with ASVI": pick a destination, ASVI gets in the nearest free car, AJAY drives there,
 * ASVI talks on the way (Tamil + English subtitles chosen by time of day) and on arrival the
 * friendship record is updated. Dialogue and destination text live in Content/Dialogue/hangout.json.
 */
UCLASS()
class THENMANN_API UTMHangoutSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Destinations from the JSON file; each is usable only if a marker with its Id exists in the map. */
	UFUNCTION(BlueprintCallable, Category = "Hangout") TArray<FTMHangoutDestination> GetDestinations() const;

	/** Starts a hangout. Fails (with a reason) if the destination is locked/unknown or no free car is near. */
	UFUNCTION(BlueprintCallable, Category = "Hangout") bool BeginHangout(FName DestinationId, ATMCharacter* Player, ATMCharacter* Companion, FText& OutError);
	UFUNCTION(BlueprintCallable, Category = "Hangout") void CancelHangout();

	UFUNCTION(BlueprintPure, Category = "Hangout") bool IsHangoutActive() const { return bActive; }
	UFUNCTION(BlueprintPure, Category = "Hangout") FName GetActiveDestinationId() const { return ActiveId; }

	/** What ASVI says when AJAY phones her to hang out. */
	UFUNCTION(BlueprintPure, Category = "Hangout") FTMHangoutLine GetCallAnswer() const { return CallAnswer; }

	/** Number of lines loaded (for tests). */
	int32 GetLoadedRideLineCount() const;
	bool WasDialogueLoaded() const { return bDialogueLoaded; }

private:
	void LoadDialogue();
	ATMDestinationMarker* FindMarker(FName Id) const;
	const FTMHangoutDestination* FindDestination(FName Id) const;
	ATMVehicle* FindFreeCarNear(const FVector& Where) const;
	FTMHangoutLine PickRideLine() const;
	void TickHangout();
	void SayRideLine();
	void CompleteHangout();
	void ShowLine(const FText& Tamil, const FText& English, float Seconds = 5.5f) const;

	TArray<FTMHangoutDestination> Destinations;
	FTMHangoutLine Boarding;
	FTMHangoutLine CallAnswer;
	TArray<FTMHangoutLine> RideMorning, RideAfternoon, RideEvening;
	bool bDialogueLoaded = false;

	bool bActive = false;
	FName ActiveId;
	FText ActiveName;
	TWeakObjectPtr<ATMVehicle> ActiveCar;
	TWeakObjectPtr<ATMCharacter> ActiveCompanion;
	TWeakObjectPtr<ATMDestinationMarker> ActiveMarker;
	FTimerHandle ArrivalTimer;
	FTimerHandle RideTalkTimer;
	mutable int32 RideLineCounter = 0;
};

#include "Hangout/TMHangoutSubsystem.h"

#include "Characters/TMCharacter.h"
#include "Core/TMPlayerController.h"
#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Hangout/TMDestinationMarker.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"
#include "UI/TMHudWidget.h"
#include "Vehicles/TMVehicle.h"

namespace
{
	FTMHangoutLine ParseLine(const TSharedPtr<FJsonObject>& O, const TCHAR* TamilKey, const TCHAR* EnglishKey)
	{
		FTMHangoutLine L;
		if (O.IsValid())
		{
			L.Tamil = FText::FromString(O->GetStringField(TamilKey));
			L.English = FText::FromString(O->GetStringField(EnglishKey));
		}
		return L;
	}

	void ParseLineArray(const TSharedPtr<FJsonObject>& Root, const TCHAR* Key, TArray<FTMHangoutLine>& Out)
	{
		const TSharedPtr<FJsonObject>* Ride = nullptr;
		if (!Root->TryGetObjectField(TEXT("ride"), Ride)) { return; }
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!(*Ride)->TryGetArrayField(Key, Arr)) { return; }
		for (const TSharedPtr<FJsonValue>& V : *Arr) { Out.Add(ParseLine(V->AsObject(), TEXT("tamil"), TEXT("english"))); }
	}

	UTMGameStateSubsystem* StateOf(const UWorld* W)
	{
		UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	}
}

void UTMHangoutSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	LoadDialogue();
}

void UTMHangoutSubsystem::LoadDialogue()
{
	Destinations.Reset();
	RideMorning.Reset(); RideAfternoon.Reset(); RideEvening.Reset();
	bDialogueLoaded = false;

	const FString Path = FPaths::ProjectContentDir() / TEXT("Dialogue/hangout.json");
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: hangout dialogue file missing: %s"), *Path);
		return;
	}
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: hangout dialogue file is not valid JSON: %s"), *Path);
		return;
	}

	const TArray<TSharedPtr<FJsonValue>>* Dests = nullptr;
	if (Root->TryGetArrayField(TEXT("destinations"), Dests))
	{
		for (const TSharedPtr<FJsonValue>& V : *Dests)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			if (!O.IsValid()) { continue; }
			FTMHangoutDestination D;
			D.Id = FName(*O->GetStringField(TEXT("id")));
			D.Name = FText::FromString(O->GetStringField(TEXT("name")));
			D.bLocked = O->GetBoolField(TEXT("locked"));
			D.LockedReason = FText::FromString(O->GetStringField(TEXT("lockedReason")));
			FString Req;
			if (O->TryGetStringField(TEXT("requiresMission"), Req)) { D.RequiresMission = FName(*Req); }
			D.Arrival = ParseLine(O, TEXT("arrivalTamil"), TEXT("arrivalEnglish"));
			Destinations.Add(D);
		}
	}
	const TSharedPtr<FJsonObject>* BoardingObj = nullptr;
	if (Root->TryGetObjectField(TEXT("boarding"), BoardingObj)) { Boarding = ParseLine(*BoardingObj, TEXT("tamil"), TEXT("english")); }
	const TSharedPtr<FJsonObject>* CallObj = nullptr;
	if (Root->TryGetObjectField(TEXT("callAnswer"), CallObj)) { CallAnswer = ParseLine(*CallObj, TEXT("tamil"), TEXT("english")); }
	ParseLineArray(Root, TEXT("morning"), RideMorning);
	ParseLineArray(Root, TEXT("afternoon"), RideAfternoon);
	ParseLineArray(Root, TEXT("evening"), RideEvening);
	bDialogueLoaded = Destinations.Num() > 0;
	UE_LOG(LogTemp, Display, TEXT("TM: hangout dialogue loaded: %d destinations, %d ride lines"), Destinations.Num(), GetLoadedRideLineCount());
}

int32 UTMHangoutSubsystem::GetLoadedRideLineCount() const
{
	return RideMorning.Num() + RideAfternoon.Num() + RideEvening.Num();
}

ATMDestinationMarker* UTMHangoutSubsystem::FindMarker(FName Id) const
{
	for (TActorIterator<ATMDestinationMarker> It(GetWorld()); It; ++It)
	{
		if (It->DestinationId == Id) { return *It; }
	}
	return nullptr;
}

const FTMHangoutDestination* UTMHangoutSubsystem::FindDestination(FName Id) const
{
	return Destinations.FindByPredicate([Id](const FTMHangoutDestination& D) { return D.Id == Id; });
}

TArray<FTMHangoutDestination> UTMHangoutSubsystem::GetDestinations() const
{
	TArray<FTMHangoutDestination> Out = Destinations;
	// Mission-only destinations are hidden unless their mission is active.
	const UTMGameStateSubsystem* State = StateOf(GetWorld());
	Out.RemoveAll([State](const FTMHangoutDestination& D)
	{
		if (D.RequiresMission.IsNone()) { return false; }
		const ETMMissionState* S = (State && State->CurrentSave) ? State->CurrentSave->Missions.Find(D.RequiresMission) : nullptr;
		return !S || *S != ETMMissionState::Active;
	});
	for (FTMHangoutDestination& D : Out)
	{
		if (!D.bLocked && !FindMarker(D.Id))
		{
			D.bLocked = true;
			D.LockedReason = NSLOCTEXT("TMHangout", "NoMarker", "Not available in this area yet.");
		}
	}
	return Out;
}

ATMVehicle* UTMHangoutSubsystem::FindFreeCarNear(const FVector& Where) const
{
	ATMVehicle* Best = nullptr;
	float BestDist = 4000.f;   // cm
	for (TActorIterator<ATMVehicle> It(GetWorld()); It; ++It)
	{
		if (It->IsOccupied() || It->GetPassenger()) { continue; }
		const float D = FVector::Dist(It->GetActorLocation(), Where);
		if (D < BestDist) { BestDist = D; Best = *It; }
	}
	return Best;
}

void UTMHangoutSubsystem::ShowLine(const FText& Tamil, const FText& English, float Seconds) const
{
	if (const ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		if (UTMHudWidget* Hud = PC->GetHudWidget())
		{
			Hud->ShowSubtitle(FText::FromString(TEXT("ASVI")), Tamil, English, Seconds);
		}
	}
}

bool UTMHangoutSubsystem::BeginHangout(FName DestinationId, ATMCharacter* Player, ATMCharacter* Companion, FText& OutError)
{
	if (bActive) { OutError = NSLOCTEXT("TMHangout", "Busy", "You are already on a hangout."); return false; }
	if (!Player || !Companion) { OutError = NSLOCTEXT("TMHangout", "NoPeople", "Nobody to hang out with."); return false; }

	const FTMHangoutDestination* Dest = FindDestination(DestinationId);
	if (!Dest) { OutError = NSLOCTEXT("TMHangout", "Unknown", "Unknown destination."); return false; }
	if (Dest->bLocked) { OutError = Dest->LockedReason; return false; }
	if (!Dest->RequiresMission.IsNone())
	{
		const UTMGameStateSubsystem* State = StateOf(GetWorld());
		const ETMMissionState* S = (State && State->CurrentSave) ? State->CurrentSave->Missions.Find(Dest->RequiresMission) : nullptr;
		if (!S || *S != ETMMissionState::Active) { OutError = NSLOCTEXT("TMHangout", "NotNow", "Not now."); return false; }
	}
	ATMDestinationMarker* Marker = FindMarker(DestinationId);
	if (!Marker) { OutError = NSLOCTEXT("TMHangout", "NoMarker2", "That place is not in this area yet."); return false; }

	ATMVehicle* Car = FindFreeCarNear(Companion->GetActorLocation());
	if (!Car) { OutError = NSLOCTEXT("TMHangout", "NoCar", "No free car nearby. Bring a car close first."); return false; }

	if (!Car->SeatPassenger(Companion)) { OutError = NSLOCTEXT("TMHangout", "NoSeat", "ASVI could not get in the car."); return false; }
	if (!Car->EnterVehicle(Player)) { Car->UnseatPassenger(); OutError = NSLOCTEXT("TMHangout", "NoEnter", "You could not get in the car."); return false; }

	bActive = true;
	ActiveId = DestinationId;
	ActiveName = Dest->Name;
	ActiveCar = Car;
	ActiveCompanion = Companion;
	ActiveMarker = Marker;

	if (UTMGameStateSubsystem* State = StateOf(GetWorld()))
	{
		State->SetObjective(FText::Format(NSLOCTEXT("TMHangout", "Objective", "Drive ASVI to {0}"), ActiveName));
	}
	ShowLine(Boarding.Tamil, Boarding.English);

	GetWorld()->GetTimerManager().SetTimer(ArrivalTimer, this, &UTMHangoutSubsystem::TickHangout, 0.25f, true);
	GetWorld()->GetTimerManager().SetTimer(RideTalkTimer, this, &UTMHangoutSubsystem::SayRideLine, 9.0f, true, 6.0f);
	return true;
}

FTMHangoutLine UTMHangoutSubsystem::PickRideLine() const
{
	float Hour = 12.f;
	if (const UTMGameStateSubsystem* State = StateOf(GetWorld())) { if (State->CurrentSave) { Hour = State->CurrentSave->GameHour; } }
	const TArray<FTMHangoutLine>& Pool = Hour < 12.f ? RideMorning : (Hour < 17.f ? RideAfternoon : RideEvening);
	if (Pool.IsEmpty()) { return FTMHangoutLine(); }
	return Pool[(RideLineCounter++) % Pool.Num()];
}

void UTMHangoutSubsystem::SayRideLine()
{
	if (!bActive) { return; }
	const FTMHangoutLine L = PickRideLine();
	if (!L.English.IsEmpty() || !L.Tamil.IsEmpty()) { ShowLine(L.Tamil, L.English); }
}

void UTMHangoutSubsystem::TickHangout()
{
	if (!bActive) { return; }
	ATMVehicle* Car = ActiveCar.Get();
	ATMDestinationMarker* Marker = ActiveMarker.Get();
	if (!Car || !Marker || !ActiveCompanion.IsValid()) { CancelHangout(); return; }
	if (!Car->IsOccupied())   // the player got out before arriving: the trip is off
	{
		CancelHangout();
		return;
	}
	const float Dist = FVector::Dist2D(Car->GetActorLocation(), Marker->GetActorLocation());
	if (Dist < Marker->Radius && Car->GetSpeedKmh() < 25.f) { CompleteHangout(); }
}

void UTMHangoutSubsystem::CompleteHangout()
{
	ATMVehicle* Car = ActiveCar.Get();
	const FTMHangoutDestination* Dest = FindDestination(ActiveId);
	if (Car) { Car->UnseatPassenger(); }

	UTMGameStateSubsystem* State = StateOf(GetWorld());
	if (State)
	{
		State->ModifyRelationship(TEXT("Ajay"), TEXT("Asvi"), 5, 3, 4);
		const FName Tag(*FString::Printf(TEXT("Hangout_%s"), *ActiveId.ToString()));
		State->RecordSharedMission(TEXT("Ajay"), TEXT("Asvi"), Tag);
		State->SetStoryFlag(Tag);
		State->SetObjective(NSLOCTEXT("TMHangout", "Enjoy", "Enjoy your time with ASVI"));
		State->AddMessage(TEXT("Asvi"), FText::Format(NSLOCTEXT("TMHangout", "AfterMsg", "That was fun! Thanks for the ride to {0}."), ActiveName));
	}
	if (Dest) { ShowLine(Dest->Arrival.Tamil, Dest->Arrival.English, 6.f); }
	if (const ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		if (UTMHudWidget* Hud = PC->GetHudWidget())
		{
			Hud->ShowNotification(NSLOCTEXT("TMHangout", "Bond", "Friendship with ASVI increased"), 4.f);
		}
	}

	GetWorld()->GetTimerManager().ClearTimer(ArrivalTimer);
	GetWorld()->GetTimerManager().ClearTimer(RideTalkTimer);
	bActive = false;
}

void UTMHangoutSubsystem::CancelHangout()
{
	if (ATMVehicle* Car = ActiveCar.Get()) { Car->UnseatPassenger(); }
	GetWorld()->GetTimerManager().ClearTimer(ArrivalTimer);
	GetWorld()->GetTimerManager().ClearTimer(RideTalkTimer);
	if (UTMGameStateSubsystem* State = StateOf(GetWorld()))
	{
		State->SetObjective(NSLOCTEXT("TMHangout", "Cancelled", "Plans changed. Ask ASVI again any time."));
	}
	bActive = false;
}

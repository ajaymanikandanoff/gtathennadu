#include "Audio/TMVoiceSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "Sound/SoundBase.h"

FString UTMVoiceSubsystem::MakeLineId(const FString& Chapter, const FString& Scene, int32 LineIndex)
{
	return FString::Printf(TEXT("VO_%s_%s_%02d"), *Chapter, *Scene, LineIndex);
}

FString UTMVoiceSubsystem::LinePackage(const FString& Chapter, const FString& LineId)
{
	return FString::Printf(TEXT("/Game/Audio/Voice/%s/%s"), *Chapter, *LineId);
}

bool UTMVoiceSubsystem::FindSound(const FString& Chapter, const FString& LineId, USoundBase*& OutSound, float& OutSeconds) const
{
	if (const FTestLine* T = TestLines.Find(LineId))
	{
		OutSound = T->Sound.Get(); OutSeconds = T->Seconds;
		return true;
	}
	const FString Package = LinePackage(Chapter, LineId);
	if (!FPackageName::DoesPackageExist(Package)) { return false; }
	OutSound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *LineId));
	OutSeconds = OutSound ? OutSound->GetDuration() : 0.f;
	return OutSound != nullptr;
}

bool UTMVoiceSubsystem::HasLine(const FString& Chapter, const FString& LineId) const
{
	return TestLines.Contains(LineId) || FPackageName::DoesPackageExist(LinePackage(Chapter, LineId));
}

float UTMVoiceSubsystem::PlayLine(const FString& Chapter, const FString& LineId)
{
	StopLine();
	const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UTMGameStateSubsystem* State = GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	if (State && !State->bVoiceEnabled) { return 0.f; }
	USoundBase* Sound = nullptr; float Seconds = 0.f;
	if (!FindSound(Chapter, LineId, Sound, Seconds) || Seconds <= 0.f) { return 0.f; }
	PlayingId = LineId;
	if (Sound)
	{
		const float Volume = State ? State->VoiceVolume : 1.f;
		Current = UGameplayStatics::SpawnSound2D(GetWorld(), Sound, Volume);   // null on a machine with no audio device: the timing still works
	}
	UE_LOG(LogTemp, Display, TEXT("TM: voice line %s (%.1f s)"), *LineId, Seconds);
	return Seconds;
}

void UTMVoiceSubsystem::StopLine()
{
	if (Current) { Current->Stop(); Current = nullptr; }
	PlayingId.Reset();
}

void UTMVoiceSubsystem::RegisterTestLine(const FString& LineId, USoundBase* Sound, float Seconds)
{
	FTestLine T; T.Sound = Sound; T.Seconds = Seconds;
	TestLines.Add(LineId, T);
}

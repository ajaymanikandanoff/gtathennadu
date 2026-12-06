#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TMVoiceSubsystem.generated.h"

class USoundBase;
class UAudioComponent;

/**
 * Plays recorded voice lines for the dialogue scenes. A line is found by its ID, VO_<chapter file>_<scene>_<two-digit line number>
 * (for example VO_chapter7_Varman_Meet_00, the same IDs as docs/voice/Voice_Script.csv), as the sound asset
 * /Game/Audio/Voice/<chapter file>/<ID>. tools/import_voice.py imports a folder of WAV files under those names.
 * A line without a recording is simply not voiced: the subtitle shows as before. Settings: State->bVoiceEnabled, State->VoiceVolume.
 */
UCLASS()
class THENMANN_API UTMVoiceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static FString MakeLineId(const FString& Chapter, const FString& Scene, int32 LineIndex);
	static FString LinePackage(const FString& Chapter, const FString& LineId);

	/** True when a recording for this line exists (the asset file is there). */
	bool HasLine(const FString& Chapter, const FString& LineId) const;
	/**
	 * Starts the recording for this line (stopping the previous one). Returns the length in seconds, or 0 when the line has no
	 * recording or voices are off. The subtitle code waits at least that long.
	 */
	float PlayLine(const FString& Chapter, const FString& LineId);
	void StopLine();
	bool IsPlaying() const { return !PlayingId.IsEmpty(); }
	FString GetPlayingId() const { return PlayingId; }

	/** Tests: use this sound and length for a line ID instead of looking for an asset. */
	void RegisterTestLine(const FString& LineId, USoundBase* Sound, float Seconds);
	void ClearTestLines() { TestLines.Reset(); }

private:
	bool FindSound(const FString& Chapter, const FString& LineId, USoundBase*& OutSound, float& OutSeconds) const;

	struct FTestLine { TWeakObjectPtr<USoundBase> Sound; float Seconds = 0.f; };
	TMap<FString, FTestLine> TestLines;
	UPROPERTY() TObjectPtr<UAudioComponent> Current;
	FString PlayingId;
};

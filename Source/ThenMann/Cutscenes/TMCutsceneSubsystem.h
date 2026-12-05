#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TMCutsceneSubsystem.generated.h"

class UMediaPlayer;
class UFileMediaSource;
class UMediaTexture;
class UMediaSoundComponent;
class UTMCutsceneWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTMCutsceneFinished, FName, CutsceneId, bool, bSkipped);

/**
 * Plays the pre-rendered story videos (made outside the game, see docs/Cutscene_Briefs_Antigravity.md) full screen.
 *
 *  - Files: C01_oru_nalla_kaalai.mp4 ... C05_garage_day.mp4. Looked up in Content/Movies/ first, then in a "cutscenes" folder
 *    next to the project folder (D:/projects/ThenMann/cutscenes while developing).
 *  - Starts: from the mission data ("cutsceneOnStart" on a mission, "cutscene" on a step), or Play() directly.
 *  - Skip: Space, Enter, Escape, gamepad A, or a click. Each video plays once per save (story flag Cutscene_<id>).
 *  - A missing file is not an error for the player: the game logs it and carries on, so the story never blocks on a video.
 *  - Never plays in automated runs (-TMSelfTest / -TMTour / -TMNoCutscenes), so tests stay deterministic.
 */
UCLASS()
class THENMANN_API UTMCutsceneSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	/** Starts a cutscene by id (C01..C05). Returns true if a video started. bForce replays one already seen. PathOverride plays that file instead. */
	UFUNCTION(BlueprintCallable, Category = "Cutscenes") bool Play(FName CutsceneId, bool bForce = false, const FString& PathOverride = FString());
	/** Ends the playing video now (as if the player pressed skip). */
	UFUNCTION(BlueprintCallable, Category = "Cutscenes") void Skip();
	UFUNCTION(BlueprintPure, Category = "Cutscenes") bool IsPlaying() const { return !PlayingId.IsNone(); }
	UFUNCTION(BlueprintPure, Category = "Cutscenes") FName GetPlayingId() const { return PlayingId; }
	/** The video file for this id if it exists on disk, else an empty string. */
	UFUNCTION(BlueprintPure, Category = "Cutscenes") FString FindFile(FName CutsceneId) const;
	/** True once the player has watched or skipped it. */
	UFUNCTION(BlueprintPure, Category = "Cutscenes") bool HasBeenSeen(FName CutsceneId) const;
	/** Expected file name for an id ("C01" -> "C01_oru_nalla_kaalai.mp4"), empty for unknown ids. */
	static FString FileNameFor(FName CutsceneId);
	/** True while automated runs are on. */
	static bool IsDisabledByCommandLine();

	/** Number of videos that started / finished / were skipped in this run (tests, diagnostics). */
	UFUNCTION(BlueprintPure, Category = "Cutscenes") int32 GetStartedCount() const { return Started; }
	UFUNCTION(BlueprintPure, Category = "Cutscenes") int32 GetSkippedCount() const { return SkippedCount; }
	UFUNCTION(BlueprintPure, Category = "Cutscenes") UMediaTexture* GetMediaTexture() const { return VideoTexture; }
	UFUNCTION(BlueprintPure, Category = "Cutscenes") UMediaPlayer* GetMediaPlayer() const { return Player; }

	UPROPERTY(BlueprintAssignable, Category = "Cutscenes") FTMCutsceneFinished OnFinished;

	UFUNCTION() void HandleEndReached();
	UFUNCTION() void HandleOpenFailed(FString Url);

private:
	void Finish(bool bSkipped);

	UPROPERTY() TObjectPtr<UMediaPlayer> Player;
	UPROPERTY() TObjectPtr<UFileMediaSource> Source;
	UPROPERTY() TObjectPtr<UMediaTexture> VideoTexture;
	UPROPERTY() TObjectPtr<UMediaSoundComponent> Sound;
	UPROPERTY() TObjectPtr<AActor> SoundHolder;
	UPROPERTY() TObjectPtr<UTMCutsceneWidget> Widget;
	FName PlayingId;
	int32 Started = 0, SkippedCount = 0;
};

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TMMissionSubsystem.generated.h"

/** One spoken line (speaker label, Tamil text, English subtitle). */
struct FTMMissionLine
{
	FString Speaker;
	FText Tamil;
	FText English;
};

/** A short scripted exchange. Plays its lines as subtitles, then sets a flag and/or shows a notice. */
struct FTMScene
{
	TArray<FTMMissionLine> Lines;
	FString Chapter;   // the dialogue file it came from ("chapter7"): part of the voice line ID
	FName SetFlag;
	FString Notice;
};

/** One answer in a story choice. Sets a flag, changes story scores (Community, Law, Profit, Truth, Loyalty) and may play a scene. */
struct FTMChoiceOption
{
	FText Label;
	FText Tamil;
	FName SetFlag;
	TMap<FName, int32> Scores;
	FName SceneId;
	int32 BondFriendship = 0;   // change to the AJAY-ASVI friendship (answers about ASVI: she notices how you treat her)
	int32 BondTrust = 0;        // change to the AJAY-ASVI trust
};

/** A decision the player makes (shown as buttons, keys 1-4). Chapter 2 onwards. */
struct FTMChoice
{
	FText Prompt;
	FText PromptTamil;
	TArray<FTMChoiceOption> Options;
};

/** One objective. It completes when its story flag is set or when the player reaches its marker. */
struct FTMMissionStep
{
	FText Text;               // objective shown on the HUD
	FText TargetName;         // waypoint label
	FName Flag;               // complete when this story flag is set...
	FName ReachMarker;        // ...or when the player reaches this destination marker (ids starting "M_" are only shown while active)
	float Radius = 0.f;       // 0 = use the marker's own radius
	bool bVehicle = false;    // the player must arrive in a car (and be slow)
	FName Target;             // where the waypoint points: marker id, NPC id, actor tag or "Asvi" (defaults to ReachMarker)
	FName SceneId;            // scene played when the step completes
	FName SetFlag;            // flag set when the step completes
	FString Notice;           // short hint shown when the step begins
	FName Cutscene;           // video (C01..C05) played when the step completes
	bool bHasChoice = false;  // the step shows a decision when it begins; "flag" is set by whichever answer is picked
	FTMChoice Choice;
	FName TeleportTo;         // destination marker the player is moved to when the step completes (a bus ride to another city)
	int32 PursuerCount = 0;   // > 0: this step is a chase; that many pursuers start at PursuerSpawn and run after the player
	FName PursuerSpawn;       // marker where the pursuers start
	float PursuerSpeed = 480.f;   // cm/s (walking 250, sprinting 550)
	bool bResolveEnding = false;  // the finale: works out the ending from the whole campaign, sets flag Ending_<Key> and plays scene Ending_<Key> instead of "scene"
};

struct FTMMissionDef
{
	FName Id;
	FText Title;
	FName Next;               // mission started when this one completes
	int32 Reward = 0;         // money
	bool bSharedWithAsvi = false;
	int32 SaveSlot = -1;      // autosave slot used on completion (-1 = none)
	FName CompleteFlag;
	FString StartMessageText; // phone message from ASVI when the mission starts (optional)
	TArray<TPair<FName, FString>> StartMessages;   // more phone messages (sender id, text) sent when the mission starts; "messages" in the JSON, for example from Afi or AC
	FString EndObjective;     // objective text if no mission follows
	FName CutsceneOnStart;    // video (C01..C05) played when the mission starts
	TArray<FName> UnlockClothing;   // wardrobe items given when the mission completes
	TArray<FName> ClearFlagsOnStart; // story flags removed when the mission starts (so a repeatable event, e.g. a hangout, can be done again for this mission)
	TArray<FTMMissionStep> Steps;
};

struct FTMTalkOption
{
	FName RequiresMission;    // only while this mission is Active
	FName UnlessFlag;         // skipped once this flag is set
	FName RequiresFlag;       // only once this flag is set (used for lines that react to a decision)
	FName SceneId;
};

struct FTMNpcDef
{
	FText Name;
	TArray<FTMTalkOption> Talks;
};

/**
 * Story missions. Data lives in Content/Missions/chapterN.json (missions and steps) and
 * Content/Dialogue/chapterN.json (scenes and NPC conversations); chapters 1 and 2 are loaded. Progress is saved in the game state
 * (mission states, story flags, and a "Step_<id>" score for the current step).
 * The subsystem checks the active mission every 0.25 s, sets the HUD objective and waypoint, plays scenes and rewards.
 */
UCLASS()
class THENMANN_API UTMMissionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** The video attached to a mission start / to a step's completion (NAME_None if none). For tests. */
	FName GetCutsceneOnStart(FName MissionId) const { const FTMMissionDef* M = FindMission(MissionId); return M ? M->CutsceneOnStart : NAME_None; }
	FName GetStepCutscene(FName MissionId, int32 StepIndex) const { const FTMMissionDef* M = FindMission(MissionId); return (M && M->Steps.IsValidIndex(StepIndex)) ? M->Steps[StepIndex].Cutscene : NAME_None; }

	UFUNCTION(BlueprintCallable, Category = "Missions") bool StartMission(FName MissionId);
	/** Starts the first mission if no mission has been started yet (a new game). Called by the title screen's PLAY. */
	UFUNCTION(BlueprintCallable, Category = "Missions") bool StartChapterIfFresh();
	UFUNCTION(BlueprintPure, Category = "Missions") FName GetActiveMissionId() const;
	UFUNCTION(BlueprintPure, Category = "Missions") int32 GetStepIndex(FName MissionId) const;
	UFUNCTION(BlueprintPure, Category = "Missions") FText GetMissionTitle(FName MissionId) const;
	UFUNCTION(BlueprintPure, Category = "Missions") FText GetCurrentStepText() const;
	UFUNCTION(BlueprintPure, Category = "Missions") bool IsMissionCompleted(FName MissionId) const;
	UFUNCTION(BlueprintPure, Category = "Missions") int32 GetMissionCount() const { return Missions.Num(); }
	UFUNCTION(BlueprintPure, Category = "Missions") int32 GetStepCount(FName MissionId) const;
	UFUNCTION(BlueprintPure, Category = "Missions") bool WasLoaded() const { return bLoaded; }

	/** Talks to a story NPC: plays the first conversation whose conditions hold. False if nothing to say. */
	UFUNCTION(BlueprintCallable, Category = "Missions") bool TalkTo(FName NpcId);
	/** Plays a named scene (subtitles line by line). False if unknown or one is already playing. */
	UFUNCTION(BlueprintCallable, Category = "Missions") bool PlayScene(FName SceneId);
	UFUNCTION(BlueprintPure, Category = "Missions") bool IsScenePlaying() const { return bScenePlaying; }
	/** The English subtitle of line Index of a scene (empty when there is no such scene or line); used by tests to check later lines of a scene. */
	UFUNCTION(BlueprintPure, Category = "Missions") FText GetSceneEnglishLine(FName SceneId, int32 Index) const;
	/** Finishes the current scene at once (sets its flag). Used by tests and to skip dialogue. */
	UFUNCTION(BlueprintCallable, Category = "Missions") void SkipScene();

	/** True while the decision of the current step is on screen, waiting for an answer. */
	UFUNCTION(BlueprintPure, Category = "Missions") bool IsChoicePending() const;
	UFUNCTION(BlueprintPure, Category = "Missions") int32 GetChoiceOptionCount() const;
	UFUNCTION(BlueprintPure, Category = "Missions") FText GetChoicePrompt() const;
	/** Picks an answer (0-based) of the pending choice: sets its flag and scores, plays its scene, completes the step. */
	UFUNCTION(BlueprintCallable, Category = "Missions") bool MakeChoice(int32 Index);

	/** Chase steps: the pursuers run after the player (also runs on a 0.1 s timer; tests call it directly). Being caught puts the player back at the start of the chase. */
	UFUNCTION(BlueprintCallable, Category = "Missions") void TickPursuit(float DeltaSeconds);
	UFUNCTION(BlueprintPure, Category = "Missions") int32 GetPursuerCount() const;
	UFUNCTION(BlueprintPure, Category = "Missions") int32 GetCaughtCount() const { return CaughtCount; }
	/** Where a pursuer currently is (for tests); zero vector if the index is invalid. */
	FVector GetPursuerLocation(int32 Index) const;

	/** One evaluation pass (also runs on a 0.25 s timer). */
	UFUNCTION(BlueprintCallable, Category = "Missions") void Evaluate();

	/** Voice: how many scene lines have a recording, of how many in all (the rest show as subtitles only). */
	void CountVoicedLines(int32& OutVoiced, int32& OutTotal) const;
	/** Seconds the current scene line stays on screen (5.2 unless a longer recording is playing). */
	float GetCurrentLineSeconds() const { return CurrentLineSeconds; }

	/** Resolves a waypoint target id to a world location. */
	bool ResolveTarget(FName TargetId, FVector& OutLocation) const;

private:
	void LoadData();
	const FTMMissionDef* FindMission(FName Id) const;
	const FTMMissionDef* ActiveDef() const;
	void BeginStep(const FTMMissionDef& M, const FTMMissionStep& S);
	void FinishStep(const FTMMissionDef& M, const FTMMissionStep& S, int32 Index);
	void CompleteMission(const FTMMissionDef& M);
	bool ReachedMarker(const FTMMissionStep& S) const;
	void UpdateMissionMarkers(FName ActiveMarker) const;
	void ShowNotice(const FString& Text, float Seconds = 4.f) const;
	void ShowSceneLine();
	void EndScene();

	TArray<FTMMissionDef> Missions;
	TMap<FName, FTMScene> Scenes;
	TMap<FName, FTMNpcDef> Npcs;
	bool bLoaded = false;

	const FTMChoice* PendingChoiceDef() const;
	void OpenChoiceIfDue();
	void CloseChoice();
	UPROPERTY() TObjectPtr<class UTMChoiceWidget> ChoiceWidget;

	void SpawnPursuers(const FTMMissionStep& S);
	void ClearPursuers();
	void TeleportPlayerTo(const FVector& Where);
	TArray<TWeakObjectPtr<class ATMCharacter>> Pursuers;
	FVector ChasePlayerStart = FVector::ZeroVector;
	FVector ChaseSpawnAt = FVector::ZeroVector;
	float ChaseSpeed = 480.f;
	int32 CaughtCount = 0;
	FTimerHandle PursuitTimer;

	FTimerHandle EvalTimer;
	FString BegunKey;
	FString ResolvedEndingTitle;   // display name of the ending the finale step resolved (fills %ENDING% in endObjective)

	FName PlayingScene;
	int32 SceneLine = 0;
	bool bScenePlaying = false;
	FTimerHandle SceneTimer;
	float CurrentLineSeconds = 5.2f;
};

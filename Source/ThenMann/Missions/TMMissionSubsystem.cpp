#include "Missions/TMMissionSubsystem.h"
#include "Audio/TMVoiceSubsystem.h"
#include "Cutscenes/TMCutsceneSubsystem.h"

#include "Characters/TMCharacter.h"
#include "Core/TMPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Hangout/TMDestinationMarker.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "Story/TMEndingResolver.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"
#include "UI/TMChoiceWidget.h"
#include "UI/TMHudWidget.h"
#include "Vehicles/TMVehicle.h"

namespace
{
	UTMGameStateSubsystem* MissionStateOf(const UWorld* W)
	{
		UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	}

	TSharedPtr<FJsonObject> LoadJsonFile(const FString& RelativeToContent)
	{
		const FString Path = FPaths::ProjectContentDir() / RelativeToContent;
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { UE_LOG(LogTemp, Warning, TEXT("TM: missing data file %s"), *Path); return nullptr; }
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("TM: data file is not valid JSON: %s"), *Path);
			return nullptr;
		}
		return Root;
	}

	FString Str(const TSharedPtr<FJsonObject>& O, const TCHAR* Key)
	{
		FString V;
		if (O.IsValid()) { O->TryGetStringField(Key, V); }
		return V;
	}
}

void UTMMissionSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	LoadData();
	InWorld.GetTimerManager().SetTimer(EvalTimer, this, &UTMMissionSubsystem::Evaluate, 0.25f, true);

	// Chapter 1 begins when PLAY is pressed on the title screen (StartChapterIfFresh). Tests and tours drive missions themselves.
}

bool UTMMissionSubsystem::StartChapterIfFresh()
{
	if (!bLoaded) { return false; }
	const UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State || !State->CurrentSave || !State->CurrentSave->Missions.IsEmpty()) { return false; }
	return StartMission(Missions[0].Id);
}

void UTMMissionSubsystem::LoadData()
{
	Missions.Reset(); Scenes.Reset(); Npcs.Reset(); bLoaded = false;

	for (const TCHAR* Chapter : { TEXT("chapter1"), TEXT("chapter2"), TEXT("chapter3"), TEXT("chapter4"), TEXT("chapter5"), TEXT("chapter6"), TEXT("chapter7"), TEXT("chapter8"), TEXT("chapter9") })
	{
	if (TSharedPtr<FJsonObject> Root = LoadJsonFile(FString::Printf(TEXT("Missions/%s.json"), Chapter)))
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Root->TryGetArrayField(TEXT("missions"), Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				const TSharedPtr<FJsonObject> O = V->AsObject();
				if (!O.IsValid()) { continue; }
				FTMMissionDef M;
				M.Id = FName(*Str(O, TEXT("id")));
				M.Title = FText::FromString(Str(O, TEXT("title")));
				M.Next = FName(*Str(O, TEXT("next")));
				O->TryGetNumberField(TEXT("reward"), M.Reward);
				O->TryGetBoolField(TEXT("sharedWithAsvi"), M.bSharedWithAsvi);
				if (O->HasField(TEXT("saveSlot"))) { M.SaveSlot = (int32)O->GetNumberField(TEXT("saveSlot")); }
				M.CompleteFlag = FName(*Str(O, TEXT("completeFlag")));
				M.StartMessageText = Str(O, TEXT("startMessage"));
				const TArray<TSharedPtr<FJsonValue>>* Msgs = nullptr;
				if (O->TryGetArrayField(TEXT("messages"), Msgs))
				{
					for (const TSharedPtr<FJsonValue>& MV : *Msgs)
					{
						const TSharedPtr<FJsonObject> MO = MV.IsValid() ? MV->AsObject() : nullptr;
						if (MO.IsValid() && !Str(MO, TEXT("from")).IsEmpty() && !Str(MO, TEXT("text")).IsEmpty()) { M.StartMessages.Add(TPair<FName, FString>(FName(*Str(MO, TEXT("from"))), Str(MO, TEXT("text")))); }
					}
				}
				M.EndObjective = Str(O, TEXT("endObjective"));
				M.CutsceneOnStart = FName(*Str(O, TEXT("cutsceneOnStart")));
				const TArray<TSharedPtr<FJsonValue>>* Unlocks = nullptr;
				if (O->TryGetArrayField(TEXT("unlockClothing"), Unlocks)) { for (const TSharedPtr<FJsonValue>& UV : *Unlocks) { M.UnlockClothing.Add(FName(*UV->AsString())); } }
				const TArray<TSharedPtr<FJsonValue>>* Clears = nullptr;
				if (O->TryGetArrayField(TEXT("clearFlagsOnStart"), Clears)) { for (const TSharedPtr<FJsonValue>& CV : *Clears) { M.ClearFlagsOnStart.Add(FName(*CV->AsString())); } }
				const TArray<TSharedPtr<FJsonValue>>* Steps = nullptr;
				if (O->TryGetArrayField(TEXT("steps"), Steps))
				{
					for (const TSharedPtr<FJsonValue>& SV : *Steps)
					{
						const TSharedPtr<FJsonObject> SO = SV->AsObject();
						if (!SO.IsValid()) { continue; }
						FTMMissionStep S;
						S.Text = FText::FromString(Str(SO, TEXT("text")));
						S.TargetName = FText::FromString(Str(SO, TEXT("targetName")));
						S.Flag = FName(*Str(SO, TEXT("flag")));
						S.ReachMarker = FName(*Str(SO, TEXT("reach")));
						double R = 0; SO->TryGetNumberField(TEXT("radius"), R); S.Radius = (float)R;
						SO->TryGetBoolField(TEXT("vehicle"), S.bVehicle);
						S.Target = FName(*Str(SO, TEXT("target")));
						if (S.Target.IsNone()) { S.Target = S.ReachMarker; }
						S.SceneId = FName(*Str(SO, TEXT("scene")));
						S.SetFlag = FName(*Str(SO, TEXT("setFlag")));
						S.Notice = Str(SO, TEXT("notice"));
						S.Cutscene = FName(*Str(SO, TEXT("cutscene")));
						S.TeleportTo = FName(*Str(SO, TEXT("teleportTo")));
						SO->TryGetBoolField(TEXT("resolveEnding"), S.bResolveEnding);
						const TSharedPtr<FJsonObject>* ChaseObj = nullptr;
						if (SO->TryGetObjectField(TEXT("chase"), ChaseObj))
						{
							double Cnt = 0, Spd = 480; (*ChaseObj)->TryGetNumberField(TEXT("pursuers"), Cnt); (*ChaseObj)->TryGetNumberField(TEXT("speed"), Spd);
							S.PursuerCount = (int32)Cnt; S.PursuerSpeed = (float)Spd; S.PursuerSpawn = FName(*Str(*ChaseObj, TEXT("spawn")));
						}
						const TSharedPtr<FJsonObject>* ChoiceObj = nullptr;
						if (SO->TryGetObjectField(TEXT("choice"), ChoiceObj))
						{
							S.bHasChoice = true;
							S.Choice.Prompt = FText::FromString(Str(*ChoiceObj, TEXT("prompt")));
							S.Choice.PromptTamil = FText::FromString(Str(*ChoiceObj, TEXT("promptTamil")));
							const TArray<TSharedPtr<FJsonValue>>* Opts = nullptr;
							if ((*ChoiceObj)->TryGetArrayField(TEXT("options"), Opts))
							{
								for (const TSharedPtr<FJsonValue>& OV : *Opts)
								{
									const TSharedPtr<FJsonObject> OO = OV->AsObject();
									if (!OO.IsValid()) { continue; }
									FTMChoiceOption Opt;
									Opt.Label = FText::FromString(Str(OO, TEXT("label")));
									Opt.Tamil = FText::FromString(Str(OO, TEXT("tamil")));
									Opt.SetFlag = FName(*Str(OO, TEXT("setFlag")));
									Opt.SceneId = FName(*Str(OO, TEXT("scene")));
									const TSharedPtr<FJsonObject>* BondObj = nullptr;
									if (OO->TryGetObjectField(TEXT("bond"), BondObj))
									{
										double Fr = 0, Tr = 0; (*BondObj)->TryGetNumberField(TEXT("friendship"), Fr); (*BondObj)->TryGetNumberField(TEXT("trust"), Tr);
										Opt.BondFriendship = (int32)Fr; Opt.BondTrust = (int32)Tr;
									}
									const TSharedPtr<FJsonObject>* Sc = nullptr;
									if (OO->TryGetObjectField(TEXT("scores"), Sc))
									{
										for (const auto& KV : (*Sc)->Values) { Opt.Scores.Add(FName(*KV.Key), (int32)KV.Value->AsNumber()); }
									}
									S.Choice.Options.Add(Opt);
								}
							}
						}
						M.Steps.Add(S);
					}
				}
				Missions.Add(M);
			}
		}
	}

	if (TSharedPtr<FJsonObject> Root = LoadJsonFile(FString::Printf(TEXT("Dialogue/%s.json"), Chapter)))
	{
		const TSharedPtr<FJsonObject>* SceneObj = nullptr;
		if (Root->TryGetObjectField(TEXT("scenes"), SceneObj))
		{
			for (const auto& Pair : (*SceneObj)->Values)
			{
				const TSharedPtr<FJsonObject> O = Pair.Value->AsObject();
				if (!O.IsValid()) { continue; }
				FTMScene Sc;
				Sc.Chapter = Chapter;
				Sc.SetFlag = FName(*Str(O, TEXT("setFlag")));
				Sc.Notice = Str(O, TEXT("notice"));
				const TArray<TSharedPtr<FJsonValue>>* Lines = nullptr;
				if (O->TryGetArrayField(TEXT("lines"), Lines))
				{
					for (const TSharedPtr<FJsonValue>& LV : *Lines)
					{
						const TSharedPtr<FJsonObject> LO = LV->AsObject();
						if (!LO.IsValid()) { continue; }
						FTMMissionLine L;
						L.Speaker = Str(LO, TEXT("speaker"));
						L.Tamil = FText::FromString(Str(LO, TEXT("tamil")));
						L.English = FText::FromString(Str(LO, TEXT("english")));
						Sc.Lines.Add(L);
					}
				}
				Scenes.Add(FName(*Pair.Key), Sc);
			}
		}
		const TSharedPtr<FJsonObject>* NpcObj = nullptr;
		if (Root->TryGetObjectField(TEXT("npcs"), NpcObj))
		{
			for (const auto& Pair : (*NpcObj)->Values)
			{
				const TSharedPtr<FJsonObject> O = Pair.Value->AsObject();
				if (!O.IsValid()) { continue; }
				FTMNpcDef N;
				N.Name = FText::FromString(Str(O, TEXT("name")));
				const TArray<TSharedPtr<FJsonValue>>* Talks = nullptr;
				if (O->TryGetArrayField(TEXT("talks"), Talks))
				{
					for (const TSharedPtr<FJsonValue>& TV : *Talks)
					{
						const TSharedPtr<FJsonObject> TO = TV->AsObject();
						if (!TO.IsValid()) { continue; }
						FTMTalkOption T;
						T.RequiresMission = FName(*Str(TO, TEXT("requiresMission")));
						T.UnlessFlag = FName(*Str(TO, TEXT("unlessFlag")));
						T.RequiresFlag = FName(*Str(TO, TEXT("requiresFlag")));
						T.SceneId = FName(*Str(TO, TEXT("scene")));
						N.Talks.Add(T);
					}
				}
				if (FTMNpcDef* Old = Npcs.Find(FName(*Pair.Key)))
				{
					N.Talks.Append(Old->Talks);   // a later chapter's conversations come first; the earlier idle lines stay as the fallback
					*Old = N;
				}
				else { Npcs.Add(FName(*Pair.Key), N); }
			}
		}
	}
	}

	bLoaded = Missions.Num() > 0 && Scenes.Num() > 0;
	UE_LOG(LogTemp, Display, TEXT("TM: missions loaded: %d missions, %d scenes, %d NPCs"), Missions.Num(), Scenes.Num(), Npcs.Num());
}

const FTMMissionDef* UTMMissionSubsystem::FindMission(FName Id) const
{
	return Missions.FindByPredicate([Id](const FTMMissionDef& M) { return M.Id == Id; });
}

const FTMMissionDef* UTMMissionSubsystem::ActiveDef() const
{
	const UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State || !State->CurrentSave) { return nullptr; }
	for (const FTMMissionDef& M : Missions)
	{
		const ETMMissionState* S = State->CurrentSave->Missions.Find(M.Id);
		if (S && *S == ETMMissionState::Active) { return &M; }
	}
	return nullptr;
}

FName UTMMissionSubsystem::GetActiveMissionId() const
{
	const FTMMissionDef* M = ActiveDef();
	return M ? M->Id : NAME_None;
}

int32 UTMMissionSubsystem::GetStepIndex(FName MissionId) const
{
	const UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State || !State->CurrentSave) { return 0; }
	const int32* V = State->CurrentSave->StoryScores.Find(FName(*FString::Printf(TEXT("Step_%s"), *MissionId.ToString())));
	return V ? *V : 0;
}

FText UTMMissionSubsystem::GetMissionTitle(FName MissionId) const
{
	const FTMMissionDef* M = FindMission(MissionId);
	return M ? M->Title : FText::GetEmpty();
}

int32 UTMMissionSubsystem::GetStepCount(FName MissionId) const
{
	const FTMMissionDef* M = FindMission(MissionId);
	return M ? M->Steps.Num() : 0;
}

FText UTMMissionSubsystem::GetCurrentStepText() const
{
	const FTMMissionDef* M = ActiveDef();
	if (!M) { return FText::GetEmpty(); }
	const int32 I = GetStepIndex(M->Id);
	return M->Steps.IsValidIndex(I) ? M->Steps[I].Text : FText::GetEmpty();
}

bool UTMMissionSubsystem::IsMissionCompleted(FName MissionId) const
{
	const UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State || !State->CurrentSave) { return false; }
	const ETMMissionState* S = State->CurrentSave->Missions.Find(MissionId);
	return S && *S == ETMMissionState::Completed;
}

void UTMMissionSubsystem::ShowNotice(const FString& Text, float Seconds) const
{
	if (Text.IsEmpty()) { return; }
	if (const ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->ShowNotification(FText::FromString(Text), Seconds); }
	}
}

bool UTMMissionSubsystem::StartMission(FName MissionId)
{
	UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	const FTMMissionDef* M = FindMission(MissionId);
	if (!State || !State->CurrentSave || !M) { return false; }
	State->SetMissionState(M->Id, ETMMissionState::Active);
	for (const FName F : M->ClearFlagsOnStart) { State->RemoveStoryFlag(F); }
	State->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *M->Id.ToString())), -GetStepIndex(M->Id));   // reset to 0
	BegunKey.Reset();
	if (!M->StartMessageText.IsEmpty()) { State->AddMessage(TEXT("Asvi"), FText::FromString(M->StartMessageText)); }
	for (const TPair<FName, FString>& Msg : M->StartMessages) { State->AddMessage(Msg.Key, FText::FromString(Msg.Value)); }
	ShowNotice(FString::Printf(TEXT("New mission: %s"), *M->Title.ToString()), 4.f);
	UE_LOG(LogTemp, Display, TEXT("TM: mission started: %s (%s)"), *M->Id.ToString(), *M->Title.ToString());
	if (!M->CutsceneOnStart.IsNone()) { if (UTMCutsceneSubsystem* Cs = GetWorld()->GetSubsystem<UTMCutsceneSubsystem>()) { Cs->Play(M->CutsceneOnStart); } }
	return true;
}

void UTMMissionSubsystem::UpdateMissionMarkers(FName ActiveMarker) const
{
	for (TActorIterator<ATMDestinationMarker> It(GetWorld()); It; ++It)
	{
		if (It->DestinationId.ToString().StartsWith(TEXT("M_"))) { It->SetActorHiddenInGame(It->DestinationId != ActiveMarker); }
	}
}

bool UTMMissionSubsystem::ResolveTarget(FName TargetId, FVector& OutLocation) const
{
	if (TargetId.IsNone()) { return false; }
	const UWorld* W = GetWorld();
	for (TActorIterator<ATMDestinationMarker> It(W); It; ++It) { if (It->DestinationId == TargetId) { OutLocation = It->GetActorLocation(); return true; } }
	for (TActorIterator<ATMCharacter> It(W); It; ++It)
	{
		if (It->IsPlayerControlled()) { continue; }
		if (It->NpcId == TargetId || (TargetId == TEXT("Asvi") && It->CharacterId == ETMCharacterId::Asvi && It->NpcId.IsNone() && !It->IsOffstage()))
		{
			OutLocation = It->GetActorLocation(); return true;
		}
	}
	for (TActorIterator<AActor> It(W); It; ++It) { if (It->ActorHasTag(TargetId)) { OutLocation = It->GetActorLocation(); return true; } }
	return false;
}

void UTMMissionSubsystem::BeginStep(const FTMMissionDef& M, const FTMMissionStep& S)
{
	UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State) { return; }
	State->SetObjective(S.Text);
	UpdateMissionMarkers(S.ReachMarker);
	if (S.PursuerCount > 0) { SpawnPursuers(S); } else { ClearPursuers(); }
	FVector Where;
	if (ResolveTarget(S.Target, Where)) { State->SetWaypoint(S.TargetName.IsEmpty() ? S.Text : S.TargetName, Where); }
	else { State->ClearWaypoint(); }
	ShowNotice(S.Notice, 5.f);
}

bool UTMMissionSubsystem::ReachedMarker(const FTMMissionStep& S) const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!Pawn) { return false; }
	for (TActorIterator<ATMDestinationMarker> It(GetWorld()); It; ++It)
	{
		if (It->DestinationId != S.ReachMarker) { continue; }
		const FVector D = Pawn->GetActorLocation() - It->GetActorLocation();
		const float Radius = S.Radius > 0.f ? S.Radius : It->Radius;
		if (D.Size2D() > Radius || FMath::Abs(D.Z) > 250.f) { return false; }
		if (const ATMVehicle* Car = Cast<ATMVehicle>(Pawn)) { return Car->GetSpeedKmh() < 8.f; }   // park, do not fly past
		return !S.bVehicle;
	}
	return false;
}

void UTMMissionSubsystem::Evaluate()
{
	UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State || !State->CurrentSave) { return; }
	const FTMMissionDef* M = ActiveDef();
	if (!M) { ClearPursuers(); return; }
	const int32 Index = GetStepIndex(M->Id);
	if (!M->Steps.IsValidIndex(Index)) { ClearPursuers(); CompleteMission(*M); return; }
	const FTMMissionStep& S = M->Steps[Index];

	const FString Key = FString::Printf(TEXT("%s#%d"), *M->Id.ToString(), Index);
	if (BegunKey != Key) { BegunKey = Key; BeginStep(*M, S); }

	bool bDone = false;
	if (!S.Flag.IsNone()) { bDone = State->HasStoryFlag(S.Flag); }
	else if (!S.ReachMarker.IsNone()) { bDone = ReachedMarker(S); }
	if (S.bHasChoice && !bDone) { OpenChoiceIfDue(); }
	if (bDone && S.bHasChoice && bScenePlaying) { return; }   // let the answer's scene finish before the mission moves on
	if (bDone) { FinishStep(*M, S, Index); }
}

// ---------------------------------------------------------------- travel and chase steps (Chapter 3)
void UTMMissionSubsystem::TeleportPlayerTo(const FVector& Where)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!Pawn) { return; }
	if (ATMVehicle* Car = Cast<ATMVehicle>(Pawn)) { Car->ExitVehicle(); Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0); if (!Pawn || Pawn == Car) { return; } }
	FVector To = Where; To.Z = 94.f;
	Pawn->TeleportTo(To, Pawn->GetActorRotation(), false, true);
}

void UTMMissionSubsystem::SpawnPursuers(const FTMMissionStep& S)
{
	ClearPursuers();
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	FVector Spawn;
	if (!Pawn || !ResolveTarget(S.PursuerSpawn, Spawn)) { return; }
	ChasePlayerStart = Pawn->GetActorLocation();
	ChaseSpawnAt = Spawn; ChaseSpawnAt.Z = 94.f;
	ChaseSpeed = S.PursuerSpeed;
	for (int32 i = 0; i < S.PursuerCount; ++i)
	{
		const FVector At = ChaseSpawnAt + FVector(i * 120.f, (i % 2 ? 90.f : -90.f), 0.f);
		const FTransform T(FRotator::ZeroRotator, At);
		// NpcId is set before BeginPlay so the pursuers do not copy the player's saved outfit
		ATMCharacter* C = GetWorld()->SpawnActorDeferred<ATMCharacter>(ATMCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!C) { continue; }
		C->NpcId = TEXT("Pursuer");
		C->NpcName = FText::FromString(TEXT("Pazhani's man"));
		C->Tags.Add(TEXT("Pursuer"));
		C->FinishSpawning(T);
		Pursuers.Add(C);
	}
	GetWorld()->GetTimerManager().SetTimer(PursuitTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { TickPursuit(0.1f); }), 0.1f, true);
	UE_LOG(LogTemp, Display, TEXT("TM: chase started with %d pursuers"), Pursuers.Num());
}

void UTMMissionSubsystem::ClearPursuers()
{
	for (TWeakObjectPtr<ATMCharacter>& P : Pursuers) { if (P.IsValid()) { P->Destroy(); } }
	Pursuers.Reset();
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(PursuitTimer); }
}

int32 UTMMissionSubsystem::GetPursuerCount() const
{
	int32 N = 0; for (const TWeakObjectPtr<ATMCharacter>& P : Pursuers) { if (P.IsValid()) { ++N; } } return N;
}

FVector UTMMissionSubsystem::GetPursuerLocation(int32 Index) const
{
	return (Pursuers.IsValidIndex(Index) && Pursuers[Index].IsValid()) ? Pursuers[Index]->GetActorLocation() : FVector::ZeroVector;
}

void UTMMissionSubsystem::TickPursuit(float DeltaSeconds)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!Pawn || Pursuers.IsEmpty() || bScenePlaying || IsChoicePending()) { return; }   // they wait while a conversation is on screen
	const FVector Target = Pawn->GetActorLocation();
	for (TWeakObjectPtr<ATMCharacter>& P : Pursuers)
	{
		if (!P.IsValid()) { continue; }
		FVector Dir = Target - P->GetActorLocation(); Dir.Z = 0.f;
		const float Dist = Dir.Size();
		if (Dist < 140.f && FMath::Abs(Target.Z - P->GetActorLocation().Z) < 250.f)
		{
			// caught: back to the start of the chase, pursuers back to theirs
			++CaughtCount;
			if (UTMGameStateSubsystem* State = MissionStateOf(GetWorld())) { State->AddStoryScore(TEXT("ChaseCaught"), 1); }
			ShowNotice(TEXT("They caught you! Back to the start - sprint (Shift) and keep moving."), 4.f);
			UE_LOG(LogTemp, Display, TEXT("TM: caught by a pursuer (%d)"), CaughtCount);
			if (ATMVehicle* Car = Cast<ATMVehicle>(Pawn)) { Car->ExitVehicle(); }
			if (APawn* Foot = UGameplayStatics::GetPlayerPawn(GetWorld(), 0)) { if (!Cast<ATMVehicle>(Foot)) { Foot->TeleportTo(ChasePlayerStart, Foot->GetActorRotation(), false, true); } }
			int32 k = 0;
			for (TWeakObjectPtr<ATMCharacter>& Q : Pursuers) { if (Q.IsValid()) { Q->SetActorLocation(ChaseSpawnAt + FVector(k * 120.f, (k % 2 ? 90.f : -90.f), 0.f), false, nullptr, ETeleportType::TeleportPhysics); ++k; } }
			return;
		}
		if (Dist < 1.f) { continue; }
		const FVector Step = Dir / Dist * ChaseSpeed * DeltaSeconds;
		FHitResult Hit;
		P->SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
		P->AddActorWorldOffset(Step, true, &Hit);
		if (Hit.bBlockingHit)   // slide along the obstacle: try each axis alone
		{
			P->AddActorWorldOffset(FVector(Step.X, 0.f, 0.f), true);
			P->AddActorWorldOffset(FVector(0.f, Step.Y, 0.f), true);
		}
	}
}

const FTMChoice* UTMMissionSubsystem::PendingChoiceDef() const
{
	const FTMMissionDef* M = ActiveDef();
	if (!M) { return nullptr; }
	const int32 I = GetStepIndex(M->Id);
	return (M->Steps.IsValidIndex(I) && M->Steps[I].bHasChoice) ? &M->Steps[I].Choice : nullptr;
}

void UTMMissionSubsystem::OpenChoiceIfDue()
{
	if (ChoiceWidget && ChoiceWidget->IsInViewport()) { return; }
	if (bScenePlaying) { return; }   // the conversation before the decision finishes first
	const FTMChoice* C = PendingChoiceDef();
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0));
	if (!C || !PC || C->Options.IsEmpty()) { return; }
	if (UTMCutsceneSubsystem* Cs = GetWorld()->GetSubsystem<UTMCutsceneSubsystem>()) { if (Cs->IsPlaying()) { return; } }
	ChoiceWidget = CreateWidget<UTMChoiceWidget>(PC, UTMChoiceWidget::StaticClass());
	if (!ChoiceWidget) { return; }
	ChoiceWidget->ShowChoice(*C);
	ChoiceWidget->AddToViewport(30);
	PC->EnterUIMode();
	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(ChoiceWidget->TakeWidget());
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);
	UE_LOG(LogTemp, Display, TEXT("TM: choice shown: %s (%d options)"), *C->Prompt.ToString(), C->Options.Num());
}

void UTMMissionSubsystem::CloseChoice()
{
	if (ChoiceWidget)
	{
		ChoiceWidget->RemoveFromParent();
		ChoiceWidget = nullptr;
		if (ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0))) { PC->ExitUIMode(); }
	}
}

bool UTMMissionSubsystem::IsChoicePending() const { return ChoiceWidget && ChoiceWidget->IsInViewport(); }
int32 UTMMissionSubsystem::GetChoiceOptionCount() const { const FTMChoice* C = PendingChoiceDef(); return C ? C->Options.Num() : 0; }
FText UTMMissionSubsystem::GetChoicePrompt() const { const FTMChoice* C = PendingChoiceDef(); return C ? C->Prompt : FText::GetEmpty(); }

bool UTMMissionSubsystem::MakeChoice(int32 Index)
{
	const FTMMissionDef* M = ActiveDef();
	const FTMChoice* C = PendingChoiceDef();
	UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!M || !C || !State || !C->Options.IsValidIndex(Index)) { return false; }
	const FTMMissionStep& S = M->Steps[GetStepIndex(M->Id)];
	const FTMChoiceOption& Opt = C->Options[Index];
	CloseChoice();
	for (const TPair<FName, int32>& KV : Opt.Scores) { State->AddStoryScore(KV.Key, KV.Value); }
	if (!Opt.SetFlag.IsNone()) { State->SetStoryFlag(Opt.SetFlag); }
	if (Opt.BondFriendship != 0 || Opt.BondTrust != 0) { State->ModifyRelationship(TEXT("Ajay"), TEXT("Asvi"), Opt.BondFriendship, Opt.BondTrust, 0); }
	UTMEndingResolver::DeriveCampaignFlags(State->CurrentSave);   // the Chapter 8 decision also sets the flags the ending resolver reads
	if (!S.Flag.IsNone()) { State->SetStoryFlag(S.Flag); }   // "the decision is made"
	UE_LOG(LogTemp, Display, TEXT("TM: choice made in %s: option %d (%s)"), *M->Id.ToString(), Index + 1, *Opt.Label.ToString());
	if (!Opt.SceneId.IsNone()) { PlayScene(Opt.SceneId); }
	return true;
}

void UTMMissionSubsystem::FinishStep(const FTMMissionDef& M, const FTMMissionStep& S, int32 Index)
{
	UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State) { return; }
	if (!S.SetFlag.IsNone()) { State->SetStoryFlag(S.SetFlag); }
	State->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *M.Id.ToString())), 1);
	State->ClearWaypoint();
	UE_LOG(LogTemp, Display, TEXT("TM: mission %s step %d done: %s"), *M.Id.ToString(), Index + 1, *S.Text.ToString());
	if (S.PursuerCount > 0) { ClearPursuers(); }
	if (!S.TeleportTo.IsNone())
	{
		FVector Where;
		if (ResolveTarget(S.TeleportTo, Where)) { TeleportPlayerTo(Where); }
		else { UE_LOG(LogTemp, Warning, TEXT("TM: teleport destination %s not found"), *S.TeleportTo.ToString()); }
	}
	if (S.bResolveEnding)
	{
		UTMEndingResolver::DeriveCampaignFlags(State->CurrentSave);
		const ETMEnding Ending = UTMEndingResolver::ResolveEnding(State->CurrentSave);
		const FString Key = UTMEndingResolver::EndingKey(Ending).ToString();
		State->SetStoryFlag(FName(*FString::Printf(TEXT("Ending_%s"), *Key)));
		ResolvedEndingTitle = UTMEndingResolver::EndingTitle(Ending).ToString();
		UE_LOG(LogTemp, Display, TEXT("TM: the ending is %s"), *Key);
		PlayScene(FName(*FString::Printf(TEXT("Ending_%s"), *Key)));
	}
	else if (!S.SceneId.IsNone()) { PlayScene(S.SceneId); }
	if (!S.Cutscene.IsNone()) { if (UTMCutsceneSubsystem* Cs = GetWorld()->GetSubsystem<UTMCutsceneSubsystem>()) { Cs->Play(S.Cutscene); } }
	if (Index + 1 >= M.Steps.Num()) { CompleteMission(M); }
}

void UTMMissionSubsystem::CompleteMission(const FTMMissionDef& M)
{
	UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!State || IsMissionCompleted(M.Id)) { return; }
	State->SetMissionState(M.Id, ETMMissionState::Completed);
	State->CurrentSave->Money += M.Reward;
	if (M.bSharedWithAsvi) { State->RecordSharedMission(TEXT("Ajay"), TEXT("Asvi"), M.Id); State->ModifyRelationship(TEXT("Ajay"), TEXT("Asvi"), 2, 2, 0); }   // doing things together deepens the bond
	if (!M.CompleteFlag.IsNone()) { State->SetStoryFlag(M.CompleteFlag); }
	UpdateMissionMarkers(NAME_None);
	FString Notice = FString::Printf(TEXT("Mission complete: %s  (+Rs. %d)"), *M.Title.ToString(), M.Reward);
	for (const FName Item : M.UnlockClothing) { State->UnlockClothing(Item); }
	if (!M.UnlockClothing.IsEmpty()) { Notice += TEXT("  New clothes in your wardrobe."); }
	UE_LOG(LogTemp, Display, TEXT("TM: mission complete: %s (%s)"), *M.Id.ToString(), *M.Title.ToString());
	BegunKey.Reset();
	if (!M.Next.IsNone() && FindMission(M.Next))
	{
		StartMission(M.Next);
		if (const FTMMissionDef* N = FindMission(M.Next)) { Notice += FString::Printf(TEXT("  Next: %s"), *N->Title.ToString()); }
	}
	else
	{
		FString End = M.EndObjective.IsEmpty() ? FString(TEXT("No more missions yet.")) : M.EndObjective;
		End = End.Replace(TEXT("%ENDING%"), *ResolvedEndingTitle);
		State->SetObjective(FText::FromString(End));
		State->ClearWaypoint();
	}
	// Saved after the next mission has started, so loading the slot continues where the player was.
	if (M.SaveSlot >= 0 && State->SaveToSlot(M.SaveSlot)) { Notice += TEXT("  Game saved."); }
	ShowNotice(Notice, 5.f);
}

bool UTMMissionSubsystem::TalkTo(FName NpcId)
{
	const FTMNpcDef* N = Npcs.Find(NpcId);
	const UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	if (!N || !State || !State->CurrentSave || bScenePlaying) { return false; }
	for (const FTMTalkOption& T : N->Talks)
	{
		if (!T.RequiresMission.IsNone())
		{
			const ETMMissionState* S = State->CurrentSave->Missions.Find(T.RequiresMission);
			if (!S || *S != ETMMissionState::Active) { continue; }
		}
		if (!T.UnlessFlag.IsNone() && State->HasStoryFlag(T.UnlessFlag)) { continue; }
		if (!T.RequiresFlag.IsNone() && !State->HasStoryFlag(T.RequiresFlag)) { continue; }
		return PlayScene(T.SceneId);
	}
	return false;
}

FText UTMMissionSubsystem::GetSceneEnglishLine(FName SceneId, int32 Index) const
{
	const FTMScene* Sc = Scenes.Find(SceneId);
	return (Sc && Sc->Lines.IsValidIndex(Index)) ? Sc->Lines[Index].English : FText::GetEmpty();
}

void UTMMissionSubsystem::CountVoicedLines(int32& OutVoiced, int32& OutTotal) const
{
	OutVoiced = 0; OutTotal = 0;
	const UTMVoiceSubsystem* Voice = GetWorld() ? GetWorld()->GetSubsystem<UTMVoiceSubsystem>() : nullptr;
	for (const TPair<FName, FTMScene>& P : Scenes)
	{
		for (int32 i = 0; i < P.Value.Lines.Num(); ++i)
		{
			++OutTotal;
			if (Voice && Voice->HasLine(P.Value.Chapter, UTMVoiceSubsystem::MakeLineId(P.Value.Chapter, P.Key.ToString(), i))) { ++OutVoiced; }
		}
	}
}

bool UTMMissionSubsystem::PlayScene(FName SceneId)
{
	const FTMScene* Sc = Scenes.Find(SceneId);
	if (!Sc || bScenePlaying || Sc->Lines.IsEmpty()) { return false; }
	bScenePlaying = true;
	PlayingScene = SceneId;
	UE_LOG(LogTemp, Display, TEXT("TM: scene started: %s"), *SceneId.ToString());
	SceneLine = 0;
	ShowSceneLine();
	return true;
}

void UTMMissionSubsystem::ShowSceneLine()
{
	const FTMScene* Sc = Scenes.Find(PlayingScene);
	if (!Sc || !Sc->Lines.IsValidIndex(SceneLine)) { EndScene(); return; }
	const FTMMissionLine& L = Sc->Lines[SceneLine];
	// A recorded voice line (if there is one) plays with its subtitle; a longer recording keeps the subtitle up until it ends.
	float Hold = 5.2f;
	if (UTMVoiceSubsystem* Voice = GetWorld()->GetSubsystem<UTMVoiceSubsystem>())
	{
		const float Secs = Voice->PlayLine(Sc->Chapter, UTMVoiceSubsystem::MakeLineId(Sc->Chapter, PlayingScene.ToString(), SceneLine));
		Hold = FMath::Max(Hold, Secs + 0.6f);
	}
	CurrentLineSeconds = Hold;
	if (const ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->ShowSubtitle(FText::FromString(L.Speaker), L.Tamil, L.English, Hold - 0.2f); }
	}
	++SceneLine;
	GetWorld()->GetTimerManager().SetTimer(SceneTimer, this, &UTMMissionSubsystem::ShowSceneLine, Hold, false);
}

void UTMMissionSubsystem::EndScene()
{
	GetWorld()->GetTimerManager().ClearTimer(SceneTimer);
	if (UTMVoiceSubsystem* Voice = GetWorld()->GetSubsystem<UTMVoiceSubsystem>()) { Voice->StopLine(); }
	const FTMScene* Sc = Scenes.Find(PlayingScene);
	bScenePlaying = false;
	if (!Sc) { return; }
	UTMGameStateSubsystem* State = MissionStateOf(GetWorld());
	UE_LOG(LogTemp, Display, TEXT("TM: scene ended: %s (sets flag '%s')"), *PlayingScene.ToString(), *Sc->SetFlag.ToString());
	if (State && !Sc->SetFlag.IsNone()) { State->SetStoryFlag(Sc->SetFlag); }
	ShowNotice(Sc->Notice, 5.f);
	PlayingScene = NAME_None;
}

void UTMMissionSubsystem::SkipScene()
{
	if (bScenePlaying) { EndScene(); }
}

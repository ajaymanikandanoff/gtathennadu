#include "Cutscenes/TMCutsceneSubsystem.h"

#include "Core/TMPlayerController.h"
#include "Engine/World.h"
#include "FileMediaSource.h"
#include "GameFramework/Actor.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "HAL/PlatformFileManager.h"
#include "Kismet/GameplayStatics.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UI/TMCutsceneWidget.h"
#include "UI/TMHudWidget.h"

namespace
{
	struct FCutsceneFile { const TCHAR* Id; const TCHAR* File; };
	const FCutsceneFile GCutscenes[] = {
		{ TEXT("C01"), TEXT("C01_oru_nalla_kaalai.mp4") },
		{ TEXT("C02"), TEXT("C02_tea_time.mp4") },
		{ TEXT("C03"), TEXT("C03_oru_ride.mp4") },
		{ TEXT("C04"), TEXT("C04_the_stake.mp4") },
		{ TEXT("C05"), TEXT("C05_garage_day.mp4") },
	};
	FName SeenFlag(FName Id) { return FName(*FString::Printf(TEXT("Cutscene_%s"), *Id.ToString())); }
}

FString UTMCutsceneSubsystem::FileNameFor(FName CutsceneId)
{
	for (const FCutsceneFile& C : GCutscenes) { if (CutsceneId == FName(C.Id)) { return C.File; } }
	return FString();
}

bool UTMCutsceneSubsystem::IsDisabledByCommandLine()
{
	const TCHAR* Cmd = FCommandLine::Get();
	return FParse::Param(Cmd, TEXT("TMSelfTest")) || FParse::Param(Cmd, TEXT("TMTour")) || FParse::Param(Cmd, TEXT("TMStartShot")) || FParse::Param(Cmd, TEXT("TMNoCutscenes"));
}

FString UTMCutsceneSubsystem::FindFile(FName CutsceneId) const
{
	const FString Name = FileNameFor(CutsceneId);
	if (Name.IsEmpty()) { return FString(); }
	const FString Candidates[] = {
		FPaths::ProjectContentDir() / TEXT("Movies") / Name,
		FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../cutscenes") / Name),
	};
	for (const FString& P : Candidates)
	{
		if (FPlatformFileManager::Get().GetPlatformFile().FileExists(*P)) { return FPaths::ConvertRelativePathToFull(P); }
	}
	return FString();
}

bool UTMCutsceneSubsystem::HasBeenSeen(FName CutsceneId) const
{
	const UTMGameStateSubsystem* State = GetWorld() && GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	return State && State->HasStoryFlag(SeenFlag(CutsceneId));
}

bool UTMCutsceneSubsystem::Play(FName CutsceneId, bool bForce, const FString& PathOverride)
{
	if (IsPlaying()) { return false; }
	if (PathOverride.IsEmpty() && IsDisabledByCommandLine()) { return false; }
	if (!bForce && HasBeenSeen(CutsceneId)) { return false; }
	const FString Path = PathOverride.IsEmpty() ? FindFile(CutsceneId) : PathOverride;
	if (Path.IsEmpty() || !FPlatformFileManager::Get().GetPlatformFile().FileExists(*Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: cutscene %s not played: video file %s not found (Content/Movies or ../cutscenes)"), *CutsceneId.ToString(), *FileNameFor(CutsceneId));
		return false;
	}
	UWorld* World = GetWorld();
	ATMPlayerController* PC = World ? Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(World, 0)) : nullptr;
	if (!PC) { return false; }

	Player = NewObject<UMediaPlayer>(this);
	Player->SetLooping(false);
	Player->OnEndReached.AddDynamic(this, &UTMCutsceneSubsystem::HandleEndReached);
	Player->OnMediaOpenFailed.AddDynamic(this, &UTMCutsceneSubsystem::HandleOpenFailed);
	VideoTexture = NewObject<UMediaTexture>(this);
	VideoTexture->NewStyleOutput = true;
	VideoTexture->SetMediaPlayer(Player);
	VideoTexture->UpdateResource();
	Source = NewObject<UFileMediaSource>(this);
	Source->SetFilePath(Path);

	// sound: a media sound component on a throw-away actor, not spatialised
	FActorSpawnParameters SP; SP.ObjectFlags |= RF_Transient;
	SoundHolder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
	if (SoundHolder)
	{
		Sound = NewObject<UMediaSoundComponent>(SoundHolder);
		Sound->bAllowSpatialization = false;
		Sound->SetMediaPlayer(Player);
		Sound->RegisterComponent();
	}

	PlayingId = CutsceneId;
	++Started;
	Widget = CreateWidget<UTMCutsceneWidget>(PC, UTMCutsceneWidget::StaticClass());
	if (Widget)
	{
		Widget->SetVideo(VideoTexture, CutsceneId);
		Widget->AddToViewport(200);
		if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->SetRenderOpacity(0.f); }
		PC->EnterUIMode();
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Widget->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	UE_LOG(LogTemp, Display, TEXT("TM: cutscene %s started: %s"), *CutsceneId.ToString(), *Path);
	if (!Player->OpenSource(Source))
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: cutscene %s could not be opened"), *CutsceneId.ToString());
		Finish(false);
		return false;
	}
	return true;
}

void UTMCutsceneSubsystem::HandleEndReached() { if (IsPlaying()) { Finish(false); } }

void UTMCutsceneSubsystem::HandleOpenFailed(FString Url)
{
	UE_LOG(LogTemp, Warning, TEXT("TM: cutscene %s failed to open (%s): codec or file not supported"), *PlayingId.ToString(), *Url);
	if (IsPlaying()) { Finish(false); }
}

void UTMCutsceneSubsystem::Skip() { if (IsPlaying()) { Finish(true); } }

void UTMCutsceneSubsystem::Finish(bool bSkipped)
{
	const FName Id = PlayingId;
	PlayingId = NAME_None;
	if (bSkipped) { ++SkippedCount; }
	UWorld* World = GetWorld();
	if (Player) { Player->OnEndReached.RemoveAll(this); Player->OnMediaOpenFailed.RemoveAll(this); Player->Close(); }
	if (Sound) { Sound->SetMediaPlayer(nullptr); }
	if (SoundHolder) { SoundHolder->Destroy(); SoundHolder = nullptr; Sound = nullptr; }
	if (Widget) { Widget->RemoveFromParent(); Widget = nullptr; }
	if (World)
	{
		if (ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
		{
			PC->ExitUIMode();
			if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->SetRenderOpacity(1.f); }
		}
		if (UTMGameStateSubsystem* State = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>() : nullptr)
		{
			State->SetStoryFlag(SeenFlag(Id));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("TM: cutscene %s finished (%s)"), *Id.ToString(), bSkipped ? TEXT("skipped") : TEXT("played to the end"));
	OnFinished.Broadcast(Id, bSkipped);
}

void UTMCutsceneSubsystem::Deinitialize()
{
	if (Player) { Player->Close(); }
	Super::Deinitialize();
}

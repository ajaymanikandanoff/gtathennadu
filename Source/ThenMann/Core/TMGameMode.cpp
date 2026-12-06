#include "Core/TMGameMode.h"
#include "Characters/TMAmbientNpc.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cutscenes/TMCutsceneSubsystem.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Interaction/TMInteractables.h"
#include "Core/TMPlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Missions/TMMissionSubsystem.h"
#include "Audio/TMVoiceSubsystem.h"
#include "UI/TMFullMapWidget.h"
#include "UI/TMMinimap.h"
#include "World/TMRealWorld.h"
#include "World/TMEnvironment.h"
#include "Hangout/TMDestinationMarker.h"
#include "Hangout/TMHangoutSubsystem.h"
#include "UI/TMHangoutWidget.h"
#include "UI/TMHudWidget.h"
#include "UI/TMPhoneWidget.h"
#include "UI/TMStartScreenWidget.h"
#include "UI/TMTeaShopWidget.h"
#include "UI/TMWardrobeWidget.h"
#include "Characters/TMCharacter.h"
#include "Characters/TMHeroAnimInstance.h"
#include "Materials/MaterialInterface.h"
#include "Characters/TMOutfitComponent.h"
#include "Characters/TMLookComponent.h"
#include "Characters/TMNpcLook.h"
#include "Characters/TMWardrobeCatalog.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Vehicles/TMVehicle.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/CameraActor.h"
#include "Misc/CommandLine.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "TimerManager.h"

ATMGameMode::ATMGameMode()
{
	DefaultPawnClass = ATMCharacter::StaticClass();
	PlayerControllerClass = ATMPlayerController::StaticClass();
	// The self-tests were written for the mannequin bodies and the wardrobe garments; the hero models get their own checks (HERO suite).
	// -TMMannequins forces the old bodies for any run.
	if (FParse::Param(FCommandLine::Get(), TEXT("TMSelfTest")) || FParse::Param(FCommandLine::Get(), TEXT("TMMannequins"))) { ATMCharacter::bForceMannequins = true; }
}

AActor* ATMGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	const bool bAutomation = FParse::Param(FCommandLine::Get(), TEXT("TMSelfTest")) || FParse::Param(FCommandLine::Get(), TEXT("TMTour"));
	// Normal play: the tagged start in AJAY's room. Tests and tours: the other start (the gate), never the room.
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("ChapterStart")) != bAutomation) { return *It; }
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void ATMGameMode::BeginPlay()
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("TMNoEnv"))) { ATMEnvironment::EnsureFor(GetWorld(), 8.f); }   // sky, sun, clouds, fog, camera look

	Super::BeginPlay();

	// `-TMSelfTest` runs the save/relationship/wardrobe checks, then the interaction checks.
	if (FParse::Param(FCommandLine::Get(), TEXT("TMSelfTest")))
	{
		if (UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>())
		{
			State->RunSelfTest();
		}
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, this, &ATMGameMode::RunInteractionSelfTest, 1.0f, false);
		GetWorldTimerManager().SetTimer(LookTimer, this, &ATMGameMode::RunLookSelfTest, 4.0f, false);
	}

	// `-TMStartShot`: a normal start (AJAY's room, Chapter 1 begins), one screenshot with the HUD, then exit.
	if (FParse::Param(FCommandLine::Get(), TEXT("TMStartShot")))
	{
		IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Tour")), true);
		// 8 s: the title screen. 9 s: PLAY is pressed (as a player would). 14 s: the first moments of Chapter 1. 17 s: exit.
		static FTimerHandle TitleShot, PressPlay, GameShot, Quit;
		GetWorldTimerManager().SetTimer(TitleShot, FTimerDelegate::CreateLambda([]()
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / TEXT("00a_title_screen.png"), /*bShowUI*/ true, false);
		}), 8.f, false);
		GetWorldTimerManager().SetTimer(PressPlay, FTimerDelegate::CreateLambda([this]()
		{
			if (ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
			{
				if (UTMStartScreenWidget* S = PC->GetStartScreen()) { S->Play(); }
			}
		}), 9.f, false);
		GetWorldTimerManager().SetTimer(GameShot, FTimerDelegate::CreateLambda([]()
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / TEXT("00_chapter1_start.png"), /*bShowUI*/ true, false);
		}), 14.f, false);
		GetWorldTimerManager().SetTimer(Quit, FTimerDelegate::CreateLambda([]() { FPlatformMisc::RequestExit(false); }), 17.f, false);
	}

	// `-TMPlayCutscene=<file.mp4>`: plays that video through the real cutscene player (after the world settles), takes two
	// screenshots while it plays, and exits when it ends. `-TMCutsceneSkipAfter=<seconds>` presses skip after that long instead.
	FString CutscenePath;
	if (FParse::Value(FCommandLine::Get(), TEXT("TMPlayCutscene="), CutscenePath))
	{
		IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Tour")), true);
		float SkipAfter = -1.f;
		FParse::Value(FCommandLine::Get(), TEXT("TMCutsceneSkipAfter="), SkipAfter);
		static FTimerHandle Start, ShotA, ShotB, SkipT;
		if (UTMCutsceneSubsystem* Cs = GetWorld()->GetSubsystem<UTMCutsceneSubsystem>())
		{
			Cs->OnFinished.AddDynamic(this, &ATMGameMode::OnCutsceneTestFinished);
		}
		GetWorldTimerManager().SetTimer(Start, FTimerDelegate::CreateLambda([this, CutscenePath]()
		{
			UTMCutsceneSubsystem* Cs = GetWorld()->GetSubsystem<UTMCutsceneSubsystem>();
			const bool bOk = Cs && Cs->Play(TEXT("C01"), true, CutscenePath);
			UE_LOG(LogTemp, Display, TEXT("TM CUTSCENE test: Play returned %d"), bOk ? 1 : 0);
			if (!bOk) { FPlatformMisc::RequestExit(false); }
		}), 6.f, false);
		GetWorldTimerManager().SetTimer(ShotA, FTimerDelegate::CreateLambda([]()
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / TEXT("cutscene_a.png"), /*bShowUI*/ true, false);
		}), 9.f, false);
		GetWorldTimerManager().SetTimer(ShotB, FTimerDelegate::CreateLambda([]()
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / TEXT("cutscene_b.png"), /*bShowUI*/ true, false);
		}), 11.f, false);
		if (SkipAfter > 0.f)
		{
			GetWorldTimerManager().SetTimer(SkipT, FTimerDelegate::CreateLambda([this]()
			{
				if (UTMCutsceneSubsystem* Cs = GetWorld()->GetSubsystem<UTMCutsceneSubsystem>())
				{
					UE_LOG(LogTemp, Display, TEXT("TM CUTSCENE test: playing=%d, pressing skip"), Cs->IsPlaying() ? 1 : 0);
					Cs->Skip();
				}
			}), 6.f + SkipAfter, false);
		}
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("TMHeroTest")))
	{
		GetWorldTimerManager().SetTimer(HeroTimer, this, &ATMGameMode::RunHeroSelfTest, 5.0f, false);
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("TMTour")))
	{
		IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Tour")), true);
		// First shot waits longer: shaders compile and lighting settles after the level loads.
		int32 From = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("TMTourFrom="), From)) { TourIndex = From; }   // e.g. -TMTourFrom=40 to redo only the last shots
		GetWorldTimerManager().SetTimer(TourTimer, this, &ATMGameMode::TourStep, 10.0f, false);
	}
}

namespace
{
	struct FTourStop { FVector Loc; float Yaw; float Pitch; const TCHAR* Name; float Delay = 4.f; };
	// Character stands 92 cm above the floor. Floors: ground 0, upper 320, terrace 640.
	const FTourStop GTourStops[] = {
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("01_gate_front_of_house") },
		{ FVector(600, -300, 92),  90.f, -5.f,  TEXT("02_yard_front_door") },
		{ FVector(550, -90, 92),   90.f, -5.f,  TEXT("03_front_door_prompt") },
		{ FVector(300, 250, 92),    0.f, -8.f,  TEXT("04_living_room") },
		{ FVector(250, 600, 92),   90.f, -8.f,  TEXT("05_kitchen") },
		{ FVector(600, 300, 412), 90.f, -8.f,   TEXT("06_upper_lounge") },
		{ FVector(250, 600, 412), 90.f, -8.f,   TEXT("07_ajay_room") },
		{ FVector(600, -100, 412), -90.f, -8.f, TEXT("08_balcony_view") },
		{ FVector(600, 600, 732),  0.f, -10.f,  TEXT("09_terrace") },
		{ FVector(250, 600, 412), 90.f, -8.f,   TEXT("10_wardrobe_screen") },   // opens AJAY's wardrobe screen
		{ FVector(540, 170, 92),   90.f, -6.f,  TEXT("11_ajay_meets_asvi") },    // ASVI (680,350) stands ahead-right, not hidden behind AJAY
		{ FVector(-80, 360, 92),  180.f, -8.f,  TEXT("12_garage_car") },         // the parked car, seen from the garage door side
		{ FVector(-90, 260, 92),  180.f, -8.f,  TEXT("13_driving_out_of_garage"), 1.8f },   // gets in (Interact) and drives for ~1.8s, speed on HUD
		{ FVector(680, 250, 92),   90.f, -6.f,  TEXT("14_hangout_menu"), 2.0f },             // talks to ASVI: destination menu
		{ FVector(680, 250, 92),   90.f, -6.f,  TEXT("15_hangout_ride"), 0.9f },             // picks Tea Shop: ASVI boards, boarding subtitle, driving
		{ FVector(0, 0, 92),        0.f, -6.f, TEXT("16_hangout_arrival"), 0.8f },           // pose computed from the tea stall pad (real map): ASVI out, arrival subtitle + friendship notice
		// Phones (the player stands at the gate; the phone is drawn over the scene)
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("17_phone_ajay_home"), 1.0f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("18_phone_ajay_messages"), 1.0f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("19_phone_ajay_camera"), 1.5f },        // takes a real photo
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("20_phone_ajay_gallery"), 1.0f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("21_phone_ajay_map"), 1.0f },           // sets a waypoint; HUD shows distance
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("22_phone_asvi_home"), 1.0f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("23_phone_asvi_contacts"), 1.0f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("24_phone_asvi_messages"), 1.0f },
		// The real Tenkasi - Courtallam map. Stops marked (dynamic) are placed from the map data / placed actors by ResolveTourPose.
		{ FVector(600, -1100, 92), -90.f, -4.f, TEXT("25_real_road_from_gate"), 3.0f },     // the real road in front of the safehouse gate
		{ FVector(600, -1400, 92),   0.f, -3.f, TEXT("26_real_road_along"), 1.0f },
		{ FVector(0, 0, 92),         0.f, -3.f, TEXT("27_real_tea_stall"), 1.0f },           // (dynamic)
		{ FVector(0, 0, 92),         0.f, 24.f, TEXT("28_real_temple_gopuram"), 1.0f },      // (dynamic) the real temple outline, stand-in tower
		{ FVector(0, 0, 92),         0.f, 8.f,  TEXT("29_real_temple_inside"), 1.0f },       // (dynamic)
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("30_real_old_bus_stand"), 1.0f },       // (dynamic)
		{ FVector(0, 0, 92),         0.f, -3.f, TEXT("31_real_street_with_houses"), 1.0f },  // (dynamic) along the real road, generated filler houses
		{ FVector(0, 0, 92),         0.f, 14.f, TEXT("32_real_courtallam_falls"), 1.0f },    // (dynamic) 6 km away by road
		// Chapter 1 people and clue (these stops start missions so the objective and waypoint show)
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("33_ch1_talk_rahmath"), 2.0f },         // (dynamic)
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("34_ch1_talk_sheru"), 2.0f },           // (dynamic)
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("35_ch1_field_track"), 2.0f },          // (dynamic) the real farmland outline
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("36_ch1_talk_mama"), 2.0f },            // (dynamic)
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("37_ch1_survey_stake"), 2.0f },         // (dynamic)
		// Tea stall
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("38_tea_counter_prompt"), 2.0f },       // (dynamic)
		{ FVector(0, 0, 92),         0.f, -4.f, TEXT("39_tea_menu"), 1.0f },                 // (dynamic) opens the menu through Interact
		// The car parked on the road in front of the gate, seen from the side, the rear and the front (wheel check)
		{ FVector(1000, -1050, 92),  -90.f, -3.f, TEXT("40_car_view_side"), 2.0f },
		{ FVector(560, -1400, 92),     0.f, -3.f, TEXT("41_car_view_rear"), 1.0f },
		{ FVector(1500, -1400, 92),  180.f, -3.f, TEXT("42_car_view_front"), 1.0f },
		// Cities: landmark stand-ins with their name boards, and background people (dynamic poses)
		{ FVector(0, 0, 92),         0.f, 6.f,  TEXT("43_city_landmark_Meenakshi"), 2.0f },
		{ FVector(0, 0, 92),         0.f, 6.f,  TEXT("44_city_landmark_Lighthouse"), 2.0f },
		{ FVector(0, 0, 92),         0.f, -3.f, TEXT("45_city_person_standing"), 2.0f },
		{ FVector(0, 0, 92),         0.f, -3.f, TEXT("46_city_person_sitting"), 2.0f },
		{ FVector(0, 0, 92),         0.f, -3.f, TEXT("47_city_person_walking"), 2.0f },
		{ FVector(0, 0, 92),         0.f, 6.f,  TEXT("48_city_landmark_Kalasalingam_University"), 2.0f },
		{ FVector(0, 0, 92),         0.f, 8.f,  TEXT("49_city_landmark_Thiruvalluvar"), 2.0f },
		// Getting in: AJAY walks up to the car on the real road, gets in; a side camera shows him mid-slide and then seated
		{ FVector(1010, -1290, 92),  90.f, -3.f, TEXT("50_car_boarding_side"), 0.5f },
		{ FVector(0, 0, 92),          0.f, 0.f,  TEXT("51_car_seated_side"), 1.3f },
		// Chapter 2 places (dynamic poses): cricket ground, pump house, forged notice board, Murugesan at the festival gate, a decision on screen
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("52_ch2_cricket_ground"), 2.0f },
		{ FVector(0, 0, 92),        180.f, -3.f, TEXT("53_ch2_pump_house"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -2.f, TEXT("54_ch2_notice_board"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -2.f, TEXT("55_ch2_talk_murugesan"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("56_ch2_choice_screen"), 2.5f },
		// Outfits: garments are separate meshes on the body; a camera in front shows them (the player stands at the gate)
		{ FVector(600, -700, 92),    90.f, 0.f,  TEXT("57_outfit_ajay_default"), 1.2f },
		{ FVector(600, -700, 92),    90.f, 0.f,  TEXT("58_outfit_ajay_festival_mix"), 1.2f },
		{ FVector(600, -700, 92),    90.f, 0.f,  TEXT("59_outfit_asvi_default"), 1.2f },
		{ FVector(600, -700, 92),    90.f, 0.f,  TEXT("60_outfit_asvi_mixed_colour"), 1.2f },
		// Chapter 3 in Madurai (dynamic poses; each stop starts the right mission so the HUD objective is real)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("61_ch3_periyar_arrival"), 4.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("62_ch3_talk_priya"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("63_ch3_showroom"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("64_ch3_ledger_prompt"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("65_ch3_choice_showroom"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("66_ch3_theatre"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("67_ch3_night_market"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("68_ch3_chase"), 2.2f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("69_ch3_safehouse_priya"), 2.0f },
		// Chapter 4 in Tirunelveli (dynamic poses; each stop starts the right mission)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("70_ch4_nellai_arrival"), 4.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("71_ch4_records"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("72_ch4_choice_register"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("73_ch4_register_prompt"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("74_ch4_hospital"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("75_ch4_collectorate"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("76_ch4_choice_subbiah"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("77_ch4_chase"), 2.2f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("78_ch4_kareem_safe"), 2.0f },
		// Chapter 5 at Kalasalingam (dynamic poses; each stop starts the right mission)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("79_ch5_campus_gate"), 4.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("80_ch5_canteen"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("81_ch5_bench_prompt"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("82_ch5_auditorium"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("83_ch5_choice_future"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("84_ch5_lawn"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("85_ch5_choice_reconcile"), 2.5f },
		// Chapter 6 in Veerankulam (dynamic poses; each stop starts the right mission)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("86_ch6_veer_arrival"), 4.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("87_ch6_warehouse"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("88_ch6_choice_warehouse"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("89_ch6_book_prompt"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("90_ch6_yard"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("91_ch6_night_road"), 2.2f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("92_ch6_lit_house"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("93_ch6_choice_betrayal"), 2.5f },
		// Chapter 7 in Kadalpuram, Kanyakumari (dynamic poses; each stop starts the right mission)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("94_ch7_bus_stand"), 3.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("95_ch7_school"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("96_ch7_harbour"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("97_ch7_choice_rally"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("98_ch7_lease_prompt"), 2.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("99_ch7_sunrise"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("100_ch7_choice_varman"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("101_ch7_sunset"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("102_ch7_choice_sunset"), 2.5f },
		// Chapter 8 at the Tenkasi festival (dynamic poses; each stop starts the right mission)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("103_ch8_festival_gate"), 3.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("104_ch8_varman_stage"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("105_ch8_choice_festival"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("106_ch8_ending_scene"), 3.0f },
		// Chapter 9 epilogue at the cricket ground (dynamic poses; each stop starts the right mission)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("107_ch9_doom_meet"), 3.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("108_ch9_choice_doom"), 2.5f },
		// Full-screen map (M key)
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("109_full_map"), 1.5f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("110_full_map_icons_close"), 1.5f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("111_full_map_icons_wide"), 1.5f },
		{ FVector(600, -700, 92),  90.f, -8.f,  TEXT("112_full_map_mission_wp"), 1.5f },
		// AFI's tailoring shop and AC's survey office (dynamic poses: in front of the NPC)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("113_ch1_afi_shop"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("114_ch1_ac_office"), 2.5f },
		// Faces and dress of the people who are not AJAY/ASVI: a row of them on the road, then close-ups (dynamic poses and a side camera)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("115_look_row"), 3.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("116_look_close_a"), 1.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("117_look_close_b"), 1.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("118_look_side"), 1.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("119_look_close_c"), 1.0f },
		// the player's own hands, close up (camera at the hand bone)
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("120_hand_left_outside"), 2.5f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("121_hand_left_front"), 1.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("122_hand_right_outside"), 1.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("123_hand_both_behind"), 1.0f },
		{ FVector(0, 0, 92),          0.f, -3.f, TEXT("124_hand_left_back"), 1.0f },
	};

	// ---- poses that depend on where the real-map places are ----
	ATMRealWorld* RealWorldOf(UWorld* W) { for (TActorIterator<ATMRealWorld> It(W); It; ++It) { if (It->CityName == TEXT("Tenkasi")) { return *It; } } return nullptr; }
	FVector2D AnchorOf(UWorld* W, const TCHAR* N) { FVector2D P(0, 0); if (ATMRealWorld* R = RealWorldOf(W)) { R->GetAnchor(N, P); } return P; }
	ATMCharacter* TourNpc(UWorld* W, FName Id) { for (TActorIterator<ATMCharacter> It(W); It; ++It) { if (It->NpcId == Id) { return *It; } } return nullptr; }
	FVector TourMarker(UWorld* W, FName Id) { for (TActorIterator<ATMDestinationMarker> It(W); It; ++It) { if (It->DestinationId == Id) { return It->GetActorLocation(); } } return FVector::ZeroVector; }
	/** Unit direction of the last stretch of the drive route to the tea stall (pointing at the stall's road pad). */
	FVector TeaRouteDir(UWorld* W)
	{
		if (ATMRealWorld* R = RealWorldOf(W))
		{
			const TArray<FVector2D> Rt = R->GetRoute(TEXT("TeaShop"));
			if (Rt.Num() >= 2) { return FVector(Rt.Last() - Rt[Rt.Num() - 2], 0.f).GetSafeNormal(); }
		}
		return FVector::ForwardVector;
	}
	float YawTo(const FVector& From, const FVector& To) { return (To - From).GetSafeNormal2D().Rotation().Yaw; }


	/** The row of test people for the "look" stops (spawned once, only in the tour). */
	TArray<TWeakObjectPtr<ATMCharacter>> GLookRow;
	TWeakObjectPtr<AActor> GLookCam;
	void EnsureLookRow(UWorld* W, const FVector& Base)
	{
		if (GLookRow.Num() > 0 && GLookRow[0].IsValid()) { return; }
		struct FWho { const TCHAR* Id; ETMCharacterId Body; };
		const FWho Who[] = { { TEXT("Rahmath"), ETMCharacterId::Afi }, { TEXT("Sheru"), ETMCharacterId::Ajay }, { TEXT("Mama"), ETMCharacterId::Ajay }, { TEXT("Priya"), ETMCharacterId::Afi },
		                     { TEXT("Raghavan"), ETMCharacterId::Ajay }, { TEXT("Fathima"), ETMCharacterId::Afi }, { TEXT("Kareem"), ETMCharacterId::Ajay }, { TEXT("Gopal"), ETMCharacterId::Ajay } };
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 i = 0; i < UE_ARRAY_COUNT(Who); ++i)
		{
			const float Lat = -520.f + 150.f * i;
			ATMCharacter* N = W->SpawnActor<ATMCharacter>(Base + FVector(450.f, Lat, 0.f), FRotator(0.f, 180.f, 0.f), P);
			if (!N) { continue; }
			N->NpcId = Who[i].Id;
			N->SetCharacterId(Who[i].Body);
			GLookRow.Add(N);
		}
	}
	bool ResolveLookPose(UWorld* W, const FString& Name, FVector& Loc, float& Yaw, APlayerController* PC)
	{
		if (!Name.Contains(TEXT("_look_"))) { return false; }
		const FVector Base(600.f, -1400.f, 92.f);
		EnsureLookRow(W, Base);
		Loc = Base; Yaw = 0.f;
		int32 Who = Name.Contains(TEXT("close_a")) ? 0 : (Name.Contains(TEXT("close_b")) ? 2 : (Name.Contains(TEXT("close_c")) ? 3 : (Name.Contains(TEXT("side")) ? 1 : -1)));
		if (Who < 0 || !GLookRow.IsValidIndex(Who) || !GLookRow[Who].IsValid()) { return true; }
		ATMCharacter* N = GLookRow[Who].Get();
		const FVector HeadP = N->GetActorLocation() + FVector(0.f, 0.f, 75.f);
		if (!GLookCam.IsValid()) { GLookCam = W->SpawnActor<ACameraActor>(HeadP, FRotator::ZeroRotator); }
		if (GLookCam.IsValid())
		{
			const bool bSide = Name.Contains(TEXT("side"));
			const FVector CamP = bSide ? HeadP + FVector(0.f, -90.f, 0.f) : HeadP + FVector(-95.f, 0.f, 0.f);
			GLookCam->SetActorLocation(CamP);
			GLookCam->SetActorRotation((HeadP - CamP).Rotation());
			if (PC) { PC->SetViewTarget(GLookCam.Get()); }
		}
		return true;
	}

	/** The "hand" stops: the camera goes next to one of the player's hands (or behind both) and looks at it. */
	bool ResolveHandPose(UWorld* W, const FString& Name, FVector& Loc, float& Yaw, APlayerController* PC)
	{
		if (!Name.Contains(TEXT("_hand_"))) { return false; }
		Loc = FVector(600.f, -1400.f, 92.f); Yaw = 0.f;
		ATMCharacter* P = PC ? Cast<ATMCharacter>(PC->GetPawn()) : nullptr;
		USkeletalMeshComponent* M = P ? P->GetMesh() : nullptr;
		if (!M) { return true; }
		const bool bLeft = !Name.Contains(TEXT("right"));
		const FName Bone = M->DoesSocketExist(FName("LeftHand")) ? FName(bLeft ? "LeftHand" : "RightHand") : FName(bLeft ? "hand_l" : "hand_r");
		const FVector Hand = M->GetSocketLocation(Bone) + P->GetActorForwardVector() * 0.f;
		const FVector Fwd = P->GetActorForwardVector(), Right = P->GetActorRightVector();
		FVector CamP = Hand - Right * (bLeft ? 42.f : -42.f);                      // outside of the hand
		FVector Look = Hand - FVector(0.f, 0.f, 8.f);
		float Fov = 32.f;
		if (Name.Contains(TEXT("front"))) { CamP = Hand + Fwd * 42.f; }
		else if (Name.Contains(TEXT("_back"))) { CamP = Hand - Fwd * 42.f; }
		else if (Name.Contains(TEXT("behind"))) { CamP = P->GetActorLocation() - Fwd * 120.f + FVector(0.f, 0.f, -5.f); Look = P->GetActorLocation() + FVector(0.f, 0.f, -25.f); Fov = 45.f; }
		if (!GLookCam.IsValid()) { GLookCam = W->SpawnActor<ACameraActor>(CamP, FRotator::ZeroRotator); }
		if (ACameraActor* Cam = Cast<ACameraActor>(GLookCam.Get()))
		{
			Cam->SetActorLocation(CamP);
			Cam->SetActorRotation((Look - CamP).Rotation());
			if (Cam->GetCameraComponent()) { Cam->GetCameraComponent()->SetFieldOfView(Fov); }
			if (PC) { PC->SetViewTarget(Cam); }
		}
		return true;
	}

	/** Fills in the pose for a dynamic stop. Returns false for stops that keep their table pose. */
	bool ResolveTourPose(UWorld* W, const FString& Name, FVector& Loc, float& Yaw)
	{
		auto Is = [&](const TCHAR* Part) { return Name.Contains(Part); };
		if (Is(TEXT("hangout_arrival")))
		{
			const FVector M = TourMarker(W, TEXT("TeaShop")); const FVector D = TeaRouteDir(W); const FVector Perp(-D.Y, D.X, 0.f);
			Loc = M + Perp * 1100.f; Loc.Z = 92.f; Yaw = YawTo(Loc, M); return true;
		}
		if (Is(TEXT("real_tea_stall")) || Is(TEXT("tea_counter_prompt")) || Is(TEXT("tea_menu")))
		{
			const bool bCounter = !Is(TEXT("real_tea_stall"));
			for (TActorIterator<ATMTeaCounter> It(W); It; ++It)
			{
				const FVector F = It->GetActorForwardVector();
				Loc = It->GetActorLocation() + F * (bCounter ? 220.f : 1800.f); Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("temple_gopuram")) || Is(TEXT("temple_inside")))
		{
			const FVector2D G = AnchorOf(W, TEXT("templeGate")), O = AnchorOf(W, TEXT("templeOut")), C = AnchorOf(W, TEXT("templeCentre"));
			const FVector Gate(G.X, G.Y, 92.f), Out(O.X, O.Y, 0.f);
			if (Is(TEXT("temple_gopuram"))) { Loc = Gate + Out * 4800.f; Yaw = YawTo(Loc, Gate); }
			else { Loc = Gate - Out * 3000.f; Loc.Z = 92.f; Yaw = YawTo(Loc, FVector(C.X, C.Y, 0.f)); }
			return true;
		}
		if (Is(TEXT("afi_shop")) || Is(TEXT("ac_office")))
		{
			const FName Id = Is(TEXT("afi_shop")) ? FName(TEXT("Afi")) : FName(TEXT("AC"));
			for (TActorIterator<ATMCharacter> It(W); It; ++It)
			{
				if (It->NpcId != Id) { continue; }
				const FVector F = It->GetActorForwardVector().GetSafeNormal2D();
				Loc = It->GetActorLocation() + F * 650.f + FVector(F.Y, -F.X, 0.f) * 120.f; Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation() + FVector(0, 0, 0)); return true;
			}
		}
		if (Is(TEXT("old_bus_stand")))
		{
			const FVector2D B = AnchorOf(W, TEXT("oldBusStand")); const FVector Bs(B.X, B.Y, 92.f);
			Loc = Bs + FVector(2200.f, 1400.f, 0.f); Yaw = YawTo(Loc, Bs); return true;
		}
		if (Is(TEXT("street_with_houses")))
		{
			if (ATMRealWorld* R = RealWorldOf(W))
			{
				const TArray<FVector2D> Rt = R->GetRoute(TEXT("TeaShop"));
				if (Rt.Num() >= 6) { const int32 I = Rt.Num() / 2; Loc = FVector(Rt[I], 92.f); Yaw = FVector(Rt[I + 1] - Rt[I], 0.f).Rotation().Yaw; return true; }
			}
		}
		if (Is(TEXT("courtallam_falls")))
		{
			const FVector2D R0 = AnchorOf(W, TEXT("courtallamRoad")), F0 = AnchorOf(W, TEXT("falls"));
			Loc = FVector(R0.X, R0.Y, 92.f); Yaw = YawTo(Loc, FVector(F0.X, F0.Y, 0.f)); return true;
		}
		if (Is(TEXT("talk_rahmath")) || Is(TEXT("talk_sheru")) || Is(TEXT("talk_mama")))
		{
			ATMCharacter* N = TourNpc(W, Is(TEXT("talk_rahmath")) ? FName("Rahmath") : (Is(TEXT("talk_sheru")) ? FName("Sheru") : FName("Mama")));
			if (N)
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				Loc = N->GetActorLocation() + F * 170.f + Perp * 50.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch2_cricket")) || Is(TEXT("ch2_choice")))
		{
			Loc = TourMarker(W, TEXT("M_CricketGround")) + FVector(-900.f, 0.f, 0.f); Loc.Z = 92.f; Yaw = 0.f; return true;
		}
		if (Is(TEXT("ch2_pump")))
		{
			Loc = TourMarker(W, TEXT("M_PumpHouse")) + FVector(1500.f, 0.f, 0.f); Loc.Z = 92.f; Yaw = 180.f; return true;
		}
		if (Is(TEXT("ch2_notice")))
		{
			for (TActorIterator<ATMSurveyStake> It(W); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("ForgedNotice"))) { continue; }
				Loc = It->GetActorLocation() - It->GetActorRightVector() * 520.f; Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch2_talk_murugesan")))
		{
			if (ATMCharacter* N = TourNpc(W, TEXT("Murugesan")))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch3_periyar_arrival")))
		{
			Loc = TourMarker(W, TEXT("M_MaduraiArrival")); Loc.Z = 92.f;
			if (ATMCharacter* N = TourNpc(W, TEXT("Priya"))) { Yaw = YawTo(Loc, N->GetActorLocation()); } else { Yaw = 0.f; }
			return true;
		}
		if (Is(TEXT("ch3_talk_priya")) || Is(TEXT("ch3_safehouse_priya")) || Is(TEXT("ch3_showroom")) || Is(TEXT("ch3_theatre")))
		{
			const FName Who = Is(TEXT("talk_priya")) ? FName("Priya") : (Is(TEXT("safehouse")) ? FName("PriyaSafe") : (Is(TEXT("showroom")) ? FName("Raghavan") : FName("Balan")));
			const bool bBuilding = Is(TEXT("showroom")) || Is(TEXT("theatre"));
			if (ATMCharacter* N = TourNpc(W, Who))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				if (bBuilding)   // from the road, at an angle: the person in front, the building behind
				{
					Loc = N->GetActorLocation() + F * 500.f + Perp * 1700.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation() - F * 900.f); return true;
				}
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch3_ledger_prompt")) || Is(TEXT("ch3_choice_showroom")))
		{
			for (TActorIterator<ATMSurveyStake> It(W); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("ShowroomLedger"))) { continue; }
				Loc = It->GetActorLocation() - It->GetActorRightVector() * (Is(TEXT("ledger")) ? 150.f : 900.f); Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch3_night_market")) || Is(TEXT("ch3_chase")))
		{
			const FVector Along = FRotator(0.f, 147.f, 0.f).Vector();   // the chase road runs this way (see tools/real_world.py)
			Loc = TourMarker(W, TEXT("M_Market")); Loc.Z = 92.f;
			if (Is(TEXT("night_market"))) { Loc -= Along * 2500.f; Yaw = 147.f; } else { Yaw = 147.f + 180.f; }   // the chase stop faces the runners
			return true;
		}
		if (Is(TEXT("ch4_nellai_arrival")) || Is(TEXT("ch4_kareem_safe")))
		{
			if (ATMCharacter* N = TourNpc(W, Is(TEXT("nellai_arrival")) ? FName("Kareem") : FName("KareemSafe")))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch4_records")) || Is(TEXT("ch4_hospital")) || Is(TEXT("ch4_collectorate")))
		{
			if (ATMCharacter* N = TourNpc(W, Is(TEXT("records")) ? FName("Gopal") : (Is(TEXT("hospital")) ? FName("Fathima") : FName("Subbiah"))))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);   // from the road, at an angle: the person in front, the building behind
				Loc = N->GetActorLocation() + F * 500.f + Perp * 1700.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation() - F * 900.f); return true;
			}
		}
		if (Is(TEXT("ch4_register_prompt")) || Is(TEXT("ch4_choice_register")) || Is(TEXT("ch4_choice_subbiah")))
		{
			const FName Tag = Is(TEXT("choice_subbiah")) ? FName("NellaiVisitors") : FName("NellaiRegister");
			for (TActorIterator<ATMSurveyStake> It(W); It; ++It)
			{
				if (!It->ActorHasTag(Tag)) { continue; }
				Loc = It->GetActorLocation() - It->GetActorRightVector() * (Is(TEXT("register_prompt")) ? 150.f : 900.f); Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch5_campus_gate")) || Is(TEXT("ch5_canteen")) || Is(TEXT("ch5_auditorium")) || Is(TEXT("ch5_choice_future")) || Is(TEXT("ch5_lawn")) || Is(TEXT("ch5_choice_reconcile")))
		{
			const FName Who = Is(TEXT("campus_gate")) ? FName("AsviCampus") : (Is(TEXT("canteen")) ? FName("AsviCanteen") : (Is(TEXT("auditorium")) ? FName("Prof") : (Is(TEXT("choice_future")) ? FName("AsviAud") : FName("AsviLawn"))));
			if (ATMCharacter* N = TourNpc(W, Who))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f), Road = N->GetActorRightVector();   // the NPC faces the road, so its right is the road direction
				if (Is(TEXT("campus_gate"))) { Loc = N->GetActorLocation() + Road * 2000.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation() - Road * 1500.f); return true; }   // the gate arch is 15 m behind ASVI
				if (Is(TEXT("canteen"))) { Loc = N->GetActorLocation() - F * 500.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation() + F * 1500.f); return true; }   // look across the road at the canteen
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch6_veer_arrival")) || Is(TEXT("ch6_warehouse")) || Is(TEXT("ch6_choice_warehouse")) || Is(TEXT("ch6_yard")) || Is(TEXT("ch6_lit_house")) || Is(TEXT("ch6_choice_betrayal")))
		{
			const FName Who = Is(TEXT("veer_arrival")) ? FName("Mani") : ((Is(TEXT("warehouse"))) ? FName("Durai") : (Is(TEXT("yard")) ? FName("Raja") : FName("BalanSafe")));
			const bool bBuilding = Is(TEXT("ch6_warehouse")) || Is(TEXT("ch6_yard")) || Is(TEXT("ch6_lit_house"));
			if (ATMCharacter* N = TourNpc(W, Who))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				if (bBuilding)   // from the road, at an angle: the person in front, the building behind
				{
					Loc = N->GetActorLocation() + F * 500.f + Perp * 1700.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation() - F * 900.f); return true;
				}
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch8_festival_gate")))
		{
			Loc = TourMarker(W, TEXT("M_TempleGate")); Loc.Z = 92.f;
			if (ATMCharacter* N = TourNpc(W, FName("VarmanFest"))) { Yaw = YawTo(Loc, N->GetActorLocation()); return true; }   // face the guests outside the gate
		}
		if (Is(TEXT("ch9_doom_meet")) || Is(TEXT("ch9_choice_doom")))
		{
			if (ATMCharacter* N = TourNpc(W, FName("Doom")))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch8_varman_stage")) || Is(TEXT("ch8_choice_festival")) || Is(TEXT("ch8_ending_scene")))
		{
			if (ATMCharacter* N = TourNpc(W, Is(TEXT("ch8_ending_scene")) ? FName("Sheru") : FName("VarmanFest")))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch7_bus_stand")))
		{
			Loc = TourMarker(W, TEXT("M_KanArrival")); Loc.Z = 92.f; Yaw = 180.f; return true;
		}
		if (Is(TEXT("ch7_school")) || Is(TEXT("ch7_harbour")) || Is(TEXT("ch7_choice_rally")) || Is(TEXT("ch7_sunrise")) || Is(TEXT("ch7_choice_varman")) || Is(TEXT("ch7_sunset")) || Is(TEXT("ch7_choice_sunset")))
		{
			const FName Who = Is(TEXT("ch7_school")) ? FName("SisterClara") : ((Is(TEXT("ch7_harbour")) || Is(TEXT("ch7_choice_rally"))) ? FName("Yesudas")
				: ((Is(TEXT("ch7_sunrise")) || Is(TEXT("ch7_choice_varman"))) ? FName("Varman") : FName("AsviCoast")));
			const bool bBuilding = Is(TEXT("ch7_school")) || Is(TEXT("ch7_harbour"));
			if (ATMCharacter* N = TourNpc(W, Who))
			{
				const FVector F = N->GetActorForwardVector(), Perp(-F.Y, F.X, 0.f);
				if (bBuilding)   // from the road, at an angle: the person in front, the building behind
				{
					Loc = N->GetActorLocation() + F * 500.f + Perp * 1700.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation() - F * 900.f); return true;
				}
				Loc = N->GetActorLocation() + F * 260.f + Perp * 60.f; Loc.Z = 92.f; Yaw = YawTo(Loc, N->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch7_lease_prompt")))
		{
			for (TActorIterator<ATMSurveyStake> It(W); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("HarbourLease"))) { continue; }
				Loc = It->GetActorLocation() - It->GetActorRightVector() * 150.f; Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch6_book_prompt")))
		{
			for (TActorIterator<ATMSurveyStake> It(W); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("VeerLedger"))) { continue; }
				Loc = It->GetActorLocation() - It->GetActorRightVector() * 150.f; Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch6_night_road")))
		{
			Loc = TourMarker(W, TEXT("M_VeerRoad")); Loc.Z = 92.f; Yaw = YawTo(Loc, TourMarker(W, TEXT("M_VeerChaseSpawn"))); return true;   // face the runners
		}
		if (Is(TEXT("ch5_bench_prompt")))
		{
			for (TActorIterator<ATMSurveyStake> It(W); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("CampusBench"))) { continue; }
				Loc = It->GetActorLocation() - It->GetActorRightVector() * 150.f; Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
			}
		}
		if (Is(TEXT("ch4_chase")))
		{
			Loc = TourMarker(W, TEXT("M_NellaiRoad")); Loc.Z = 92.f; Yaw = YawTo(Loc, TourMarker(W, TEXT("M_NellaiChaseSpawn"))); return true;   // face the runners
		}
		if (Is(TEXT("field_track")))
		{
			const FVector M = TourMarker(W, TEXT("MamaField")); const FVector2D S = AnchorOf(W, TEXT("stake"));
			Loc = M; Loc.Z = 92.f; Yaw = YawTo(Loc, FVector(S.X, S.Y, 0.f)); return true;
		}
		if (Is(TEXT("survey_stake")))
		{
			const FVector2D S = AnchorOf(W, TEXT("stake")), Ma = AnchorOf(W, TEXT("mama"));
			const FVector Away = FVector(S - Ma, 0.f).GetSafeNormal2D(); const FVector St(S.X, S.Y, 92.f);
			Loc = St + Away * 160.f; Yaw = YawTo(Loc, St); return true;
		}
		if (Is(TEXT("city_landmark_")))
		{
			const FString Key = Name.RightChop(Name.Find(TEXT("city_landmark_")) + 14);   // e.g. "Meenakshi"
			for (TActorIterator<AActor> It(W); It; ++It)
			{
				const FString L = It->GetActorLabel();
				if (L.StartsWith(TEXT("LM_")) && L.EndsWith(TEXT("_Name")) && L.Contains(Key))
				{
					const FVector F = It->GetActorForwardVector();
					Loc = It->GetActorLocation() + F * 2600.f; Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
				}
			}
		}
		if (Is(TEXT("city_person_")))
		{
			const int32 Want = Is(TEXT("sitting")) ? 1 : (Is(TEXT("walking")) ? 2 : 0);
			for (TActorIterator<ATMAmbientNpc> It(W); It; ++It)
			{
				if (It->PoseKind == Want && It->GetActorLabel().Contains(TEXT("madurai")))
				{
					const FVector F = It->GetActorForwardVector();
					Loc = It->GetActorLocation() + F * 350.f; Loc.Z = 92.f; Yaw = YawTo(Loc, It->GetActorLocation()); return true;
				}
			}
		}
		return false;
	}
}

void ATMGameMode::OnCutsceneTestFinished(FName CutsceneId, bool bSkipped)
{
	UE_LOG(LogTemp, Display, TEXT("TM CUTSCENE test: %s finished, skipped=%d"), *CutsceneId.ToString(), bSkipped ? 1 : 0);
	FTimerHandle Quit;
	GetWorldTimerManager().SetTimer(Quit, FTimerDelegate::CreateLambda([]() { FPlatformMisc::RequestExit(false); }), 1.5f, false);
}

void ATMGameMode::TourStep()
{
	// The "seated" stop only takes another picture of the previous stop (the player is still in the car, a side camera is still on it).
	if (TourIndex < UE_ARRAY_COUNT(GTourStops) && FCString::Strstr(GTourStops[TourIndex].Name, TEXT("seated_side")))
	{
		GetWorldTimerManager().SetTimer(TourTimer, this, &ATMGameMode::TourShoot, GTourStops[TourIndex].Delay, false);
		return;
	}
	// If the previous stop left the player driving, get out first so the tour can place the character.
	if (ATMVehicle* Driving = Cast<ATMVehicle>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Driving->DoThrottle(0.f);
		Driving->ExitVehicle();
	}
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Player ? Cast<ATMPlayerController>(Player->GetController()) : nullptr;
	if (!Player || !PC) { UE_LOG(LogTemp, Display, TEXT("TM TOUR: no player, exiting")); FPlatformMisc::RequestExit(false); return; }

	// Close a tea menu left open by the previous stop.
	if (UTMTeaShopWidget* OpenShop = PC->GetTeaShop()) { if (OpenShop->IsInViewport()) { OpenShop->CloseShop(); } }

	// Close a wardrobe screen left open by the previous stop.
	for (TActorIterator<ATMWardrobe> It(GetWorld()); It; ++It)
	{
		if (It->IsUiOpen()) { It->GetActiveWidget()->CloseWardrobe(); }
	}

	if (TourIndex >= UE_ARRAY_COUNT(GTourStops))
	{
		UE_LOG(LogTemp, Display, TEXT("TM TOUR DONE (%d shots)"), TourIndex);
		FPlatformMisc::RequestExit(false);
		return;
	}

	const FTourStop& Stop = GTourStops[TourIndex];
	if (TourIndex == 0) { GetWorld()->Exec(GetWorld(), TEXT("DisableAllScreenMessages")); }   // hide "Preparing Shaders" etc.
	// The tour owns the camera: ignore keyboard/mouse so stray input cannot move the player,
	// and place the player without sweeping (TeleportTo can refuse when it thinks it overlaps).
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	Player->GetCharacterMovement()->StopMovementImmediately();
	FVector StopLoc = Stop.Loc; float StopYaw = Stop.Yaw;
	ResolveTourPose(GetWorld(), Stop.Name, StopLoc, StopYaw);   // real-map stops: pose from the placed actors / map data
	ResolveLookPose(GetWorld(), Stop.Name, StopLoc, StopYaw, PC);
	const bool bHandStop = FString(Stop.Name).Contains(TEXT("_hand_"));
	if (bHandStop) { FVector L; float Y; ResolveHandPose(GetWorld(), Stop.Name, L, Y, PC); StopLoc = FVector(600.f, -1400.f, 92.f); StopYaw = 0.f; }
	Player->SetActorLocationAndRotation(StopLoc, FRotator(0.f, StopYaw, 0.f), /*bSweep*/ false, nullptr, ETeleportType::ResetPhysics);
	if (bHandStop) { FVector L; float Y; ResolveHandPose(GetWorld(), Stop.Name, L, Y, PC); }     // again, now that the player stands there
	PC->SetControlRotation(FRotator(Stop.Pitch, StopYaw, 0.f));

	// Phone stops: close the previous phone, open the right one on the right app.
	if (UTMPhoneWidget* Old = PC->GetPhone()) { if (Old->IsInViewport()) { Old->ClosePhone(); } }
	PC->CloseMap();
	if (FCString::Strstr(Stop.Name, TEXT("_full_map")))
	{
		PC->ToggleMap();
		if (PC->GetFullMap() && PC->GetFullMap()->GetMapView())
		{
			UTMMinimap* MV = PC->GetFullMap()->GetMapView();
			MV->SetMapWaypoint(FVector2D(1500.f, 22000.f));
			if (FCString::Strstr(Stop.Name, TEXT("icons_close"))) { MV->ZoomBy(6.f); }   // 30000 x 0.85^6 = 11300 cm: names show
			if (FCString::Strstr(Stop.Name, TEXT("icons_wide"))) { MV->ZoomBy(-4.f); }   // wider, more places in view
			if (FCString::Strstr(Stop.Name, TEXT("mission_wp")))
			{
				MV->ZoomBy(-4.f);
				for (TActorIterator<ATMDestinationMarker> It(GetWorld()); It; ++It)
				{
					if (It->DestinationId == TEXT("M_OldBusStand")) { GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>()->SetWaypoint(FText::FromString(TEXT("Old Bus Stand")), It->GetActorLocation()); }
				}
			}
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_phone_")))
	{
		const bool bAsvi = FCString::Strstr(Stop.Name, TEXT("_asvi_")) != nullptr;
		if (UTMPhoneWidget* Phone = PC->OpenPhone(bAsvi ? ETMCharacterId::Asvi : ETMCharacterId::Ajay))
		{
			if (FCString::Strstr(Stop.Name, TEXT("messages"))) { Phone->OpenScreen(ETMPhoneScreen::Messages); }
			else if (FCString::Strstr(Stop.Name, TEXT("contacts"))) { Phone->OpenScreen(ETMPhoneScreen::Contacts); }
			else if (FCString::Strstr(Stop.Name, TEXT("camera"))) { Phone->OpenScreen(ETMPhoneScreen::Camera); Phone->TakePhoto(); }
			else if (FCString::Strstr(Stop.Name, TEXT("gallery"))) { Phone->OpenScreen(ETMPhoneScreen::Gallery); }
			else if (FCString::Strstr(Stop.Name, TEXT("map"))) { Phone->OpenScreen(ETMPhoneScreen::Map); Phone->SetWaypointTo(0); }
		}
	}
	// Chapter 1 stops: start the right mission (and set the earlier flags) so the HUD objective and waypoint are real.
	if (FCString::Strstr(Stop.Name, TEXT("_ch1_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			if (FCString::Strstr(Stop.Name, TEXT("talk_rahmath"))) { St->NewGame(); Mis->StartMission(TEXT("M1_02")); }
			else if (FCString::Strstr(Stop.Name, TEXT("talk_sheru"))) { St->SetStoryFlag(TEXT("Talked_Rahmath")); }
			else if (FCString::Strstr(Stop.Name, TEXT("field_track"))) { St->NewGame(); Mis->StartMission(TEXT("M1_04")); }
			else if (FCString::Strstr(Stop.Name, TEXT("afi_shop"))) { Mis->SkipScene(); St->NewGame(); Mis->StartMission(TEXT("M1_06")); Mis->PlayScene(TEXT("Afi_Intro")); }
			else if (FCString::Strstr(Stop.Name, TEXT("ac_office"))) { Mis->SkipScene(); St->NewGame(); St->SetStoryFlag(TEXT("Talked_Afi")); Mis->StartMission(TEXT("M1_07")); Mis->PlayScene(TEXT("AC_Intro")); }
			else if (FCString::Strstr(Stop.Name, TEXT("survey_stake"))) { St->SetStoryFlag(TEXT("Talked_Mama")); }
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_ch3_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			St->NewGame();
			FName Mission = TEXT("M3_01"); int32 StepIndex = 0;
			if (FCString::Strstr(Stop.Name, TEXT("periyar_arrival")) || FCString::Strstr(Stop.Name, TEXT("talk_priya"))) { StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_showroom"))) { Mission = TEXT("M3_02"); StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("ledger_prompt"))) { Mission = TEXT("M3_02"); StepIndex = 3; }
			else if (FCString::Strstr(Stop.Name, TEXT("_showroom"))) { Mission = TEXT("M3_02"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("_theatre"))) { Mission = TEXT("M3_03"); StepIndex = 1; St->SetStoryFlag(TEXT("Showroom_Direct")); }
			else if (FCString::Strstr(Stop.Name, TEXT("night_market"))) { Mission = TEXT("M3_04"); StepIndex = 0; }
			else if (FCString::Strstr(Stop.Name, TEXT("_chase"))) { Mission = TEXT("M3_04"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("safehouse_priya"))) { Mission = TEXT("M3_05"); StepIndex = 0; }
			Mis->StartMission(Mission);
			if (StepIndex > 0) { St->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *Mission.ToString())), StepIndex); }
			Mis->Evaluate();
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_ch4_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			if (Mis->IsChoicePending()) { Mis->MakeChoice(0); Mis->SkipScene(); }   // clear the previous stop's decision screen
			St->NewGame();
			St->SetStoryFlag(TEXT("Priya_Print"));
			FName Mission = TEXT("M4_01"); int32 StepIndex = 0;
			if (FCString::Strstr(Stop.Name, TEXT("nellai_arrival"))) { StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_register"))) { Mission = TEXT("M4_02"); StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("register_prompt"))) { Mission = TEXT("M4_02"); StepIndex = 3; }
			else if (FCString::Strstr(Stop.Name, TEXT("_records"))) { Mission = TEXT("M4_02"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("_hospital"))) { Mission = TEXT("M4_03"); StepIndex = 1; St->SetStoryFlag(TEXT("Register_Form")); }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_subbiah"))) { Mission = TEXT("M4_04"); StepIndex = 4; }
			else if (FCString::Strstr(Stop.Name, TEXT("_collectorate"))) { Mission = TEXT("M4_04"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("_chase"))) { Mission = TEXT("M4_05"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("kareem_safe"))) { Mission = TEXT("M4_05"); StepIndex = 2; St->SetStoryFlag(TEXT("Subbiah_Record")); }
			Mis->StartMission(Mission);
			if (StepIndex > 0) { St->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *Mission.ToString())), StepIndex); }
			Mis->Evaluate();
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_ch5_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			if (Mis->IsChoicePending()) { Mis->MakeChoice(0); Mis->SkipScene(); }   // clear the previous stop's decision screen
			St->NewGame();
			FName Mission = TEXT("M5_01"); int32 StepIndex = 0;
			if (FCString::Strstr(Stop.Name, TEXT("campus_gate"))) { StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("bench_prompt"))) { Mission = TEXT("M5_02"); StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("_canteen"))) { Mission = TEXT("M5_02"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_future"))) { Mission = TEXT("M5_03"); StepIndex = 3; }
			else if (FCString::Strstr(Stop.Name, TEXT("_auditorium"))) { Mission = TEXT("M5_03"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_reconcile"))) { Mission = TEXT("M5_04"); StepIndex = 2; St->SetStoryFlag(TEXT("Asvi_Stay")); }
			else if (FCString::Strstr(Stop.Name, TEXT("_lawn"))) { Mission = TEXT("M5_04"); StepIndex = 1; St->SetStoryFlag(TEXT("Asvi_Stay")); }
			Mis->StartMission(Mission);
			if (StepIndex > 0) { St->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *Mission.ToString())), StepIndex); }
			Mis->Evaluate();
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_ch6_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			if (Mis->IsChoicePending()) { Mis->MakeChoice(0); Mis->SkipScene(); }   // clear the previous stop's decision screen
			St->NewGame();
			FName Mission = TEXT("M6_01"); int32 StepIndex = 0;
			if (FCString::Strstr(Stop.Name, TEXT("veer_arrival"))) { StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_warehouse"))) { Mission = TEXT("M6_02"); StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("book_prompt"))) { Mission = TEXT("M6_02"); StepIndex = 3; }
			else if (FCString::Strstr(Stop.Name, TEXT("_warehouse"))) { Mission = TEXT("M6_02"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("_yard"))) { Mission = TEXT("M6_03"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("night_road"))) { Mission = TEXT("M6_04"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_betrayal"))) { Mission = TEXT("M6_05"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("lit_house"))) { Mission = TEXT("M6_05"); StepIndex = 0; }
			Mis->StartMission(Mission);
			if (StepIndex > 0) { St->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *Mission.ToString())), StepIndex); }
			Mis->Evaluate();
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_ch7_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			if (Mis->IsChoicePending()) { Mis->MakeChoice(0); Mis->SkipScene(); }   // clear the previous stop's decision screen
			St->NewGame();
			FName Mission = TEXT("M7_01"); int32 StepIndex = 0;
			if (FCString::Strstr(Stop.Name, TEXT("bus_stand"))) { StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("_school"))) { StepIndex = 3; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_rally"))) { Mission = TEXT("M7_02"); StepIndex = 2; }
			else if (FCString::Strstr(Stop.Name, TEXT("lease_prompt"))) { Mission = TEXT("M7_02"); StepIndex = 3; }
			else if (FCString::Strstr(Stop.Name, TEXT("_harbour"))) { Mission = TEXT("M7_02"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_varman"))) { Mission = TEXT("M7_03"); StepIndex = 2; St->SetStoryFlag(TEXT("Evidence_Protect")); }
			else if (FCString::Strstr(Stop.Name, TEXT("_sunrise"))) { Mission = TEXT("M7_03"); StepIndex = 1; St->SetStoryFlag(TEXT("Evidence_Protect")); }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_sunset"))) { Mission = TEXT("M7_04"); StepIndex = 2; St->SetStoryFlag(TEXT("Asvi_Go")); }
			else if (FCString::Strstr(Stop.Name, TEXT("_sunset"))) { Mission = TEXT("M7_04"); StepIndex = 1; St->SetStoryFlag(TEXT("Asvi_Go")); }
			Mis->StartMission(Mission);
			if (StepIndex > 0) { St->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *Mission.ToString())), StepIndex); }
			Mis->Evaluate();
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_ch8_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			if (Mis->IsChoicePending()) { Mis->MakeChoice(0); Mis->SkipScene(); }   // clear the previous stop's decision screen
			if (Mis->IsScenePlaying()) { Mis->SkipScene(); }
			St->NewGame();
			St->SetStoryFlag(TEXT("Varman_Counter")); St->SetStoryFlag(TEXT("Evidence_Protect"));
			FName Mission = TEXT("M8_01"); int32 StepIndex = 0;
			if (FCString::Strstr(Stop.Name, TEXT("festival_gate"))) { Mission = TEXT("M8_02"); StepIndex = 0; }
			else if (FCString::Strstr(Stop.Name, TEXT("choice_festival"))) { Mission = TEXT("M8_04"); StepIndex = 1; }
			else if (FCString::Strstr(Stop.Name, TEXT("varman_stage"))) { Mission = TEXT("M8_04"); StepIndex = 0; }
			else if (FCString::Strstr(Stop.Name, TEXT("ending_scene"))) { Mission = TEXT("M8_05"); StepIndex = 2; St->SetStoryFlag(TEXT("Festival_Friends")); }
			Mis->StartMission(Mission);
			if (StepIndex > 0) { St->AddStoryScore(FName(*FString::Printf(TEXT("Step_%s"), *Mission.ToString())), StepIndex); }
			Mis->Evaluate();
			if (FCString::Strstr(Stop.Name, TEXT("ending_scene")))
			{
				Mis->TalkTo(TEXT("Sheru")); Mis->SkipScene(); Mis->Evaluate();   // the finale step: the ending scene starts on screen
			}
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_ch9_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			if (Mis->IsChoicePending()) { Mis->MakeChoice(0); Mis->SkipScene(); }
			if (Mis->IsScenePlaying()) { Mis->SkipScene(); }
			St->NewGame();
			St->SetStoryFlag(TEXT("Festival_Public")); St->SetStoryFlag(TEXT("Ending_PeoplesVictory"));
			Mis->StartMission(TEXT("M9_02"));
			const bool bChoice = FCString::Strstr(Stop.Name, TEXT("choice_doom")) != nullptr;
			St->AddStoryScore(TEXT("Step_M9_02"), bChoice ? 2 : 1);   // choice: Jill and Doom already talked to; meet: Jill talked to
			if (bChoice) { St->SetStoryFlag(TEXT("Talked_JillGround")); St->SetStoryFlag(TEXT("Talked_Doom")); }
			else { St->SetStoryFlag(TEXT("Talked_JillGround")); }
			Mis->Evaluate();
			if (!bChoice) { Mis->TalkTo(TEXT("Doom")); }   // Doom's first lines are on screen
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("ch2_choice_screen")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		UTMMissionSubsystem* Mis = GetWorld()->GetSubsystem<UTMMissionSubsystem>();
		if (St && Mis)
		{
			St->NewGame(); Mis->StartMission(TEXT("M2_07"));
			St->AddStoryScore(TEXT("Step_M2_07"), 2);   // the third step: the decision
			Mis->Evaluate();
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("_outfit_")))
	{
		UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
		if (St && Player->Outfit)
		{
			St->NewGame();
			const bool bAsvi = FCString::Strstr(Stop.Name, TEXT("_asvi_")) != nullptr;
			const ETMCharacterId Id = bAsvi ? ETMCharacterId::Asvi : ETMCharacterId::Ajay;
			if (Player->CharacterId != Id) { Player->SetCharacterId(Id); }
			if (FCString::Strstr(Stop.Name, TEXT("festival_mix")))
			{
				for (const FName N : { FName("Ajay_FestivalShirt"), FName("Ajay_Shorts"), FName("Ajay_Sneakers") }) { St->UnlockClothing(N); }
				St->EquipClothing(Id, TEXT("Top"), TEXT("Ajay_FestivalShirt")); St->EquipClothing(Id, TEXT("Bottom"), TEXT("Ajay_Shorts")); St->EquipClothing(Id, TEXT("Shoes"), TEXT("Ajay_Sneakers"));
			}
			if (FCString::Strstr(Stop.Name, TEXT("mixed_colour")))
			{
				for (const FName N : { FName("Asvi_MaroonTShirt"), FName("Asvi_Shorts") }) { St->UnlockClothing(N); }
				St->EquipClothing(Id, TEXT("Top"), TEXT("Asvi_WhiteShirt")); St->EquipClothing(Id, TEXT("Bottom"), TEXT("Asvi_Shorts")); St->EquipClothing(Id, TEXT("Shoes"), TEXT("Asvi_Sneakers"));
				for (int32 i = 0; i < 9; ++i) { St->StepSlotColour(Id, TEXT("Top"), +1); }   // palette index 8: yellow
			}
			Player->Outfit->Refresh();
			const FVector Target = Player->GetActorLocation();
			const FVector CamLoc = Target + Player->GetActorForwardVector() * 330.f + FVector(0.f, 0.f, 30.f);
			if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (Target + FVector(0, 0, 5) - CamLoc).Rotation())) { PC->SetViewTarget(Cam); }
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("tea_counter_prompt")))
	{
		if (UTMGameStateSubsystem* St = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>()) { St->NewGame(); }
	}
	if (FCString::Strstr(Stop.Name, TEXT("car_view")))
	{
		for (TActorIterator<ATMVehicle> CarIt(GetWorld()); CarIt; ++CarIt)
		{
			CarIt->SetActorTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(1000.f, -1400.f, 40.f)), false, nullptr, ETeleportType::TeleportPhysics);   // on the real road in front of the gate
			CarIt->GetMesh()->WakeAllRigidBodies();
			// Diagnostics for the wheel visuals: every bone with its axes in the car's own frame, plus the wheel mesh size.
			const USkeletalMeshComponent* Sk = CarIt->GetMesh();
			const FTransform CarT = CarIt->GetActorTransform();
			for (int32 b = 0; b < Sk->GetNumBones(); ++b)
			{
				const FTransform BT = Sk->GetBoneTransform(b);
				const FQuat Rel = CarT.GetRotation().Inverse() * BT.GetRotation();
				UE_LOG(LogTemp, Display, TEXT("TM CARBONE %s pos=%s axisX=%s axisY=%s axisZ=%s"), *Sk->GetBoneName(b).ToString(),
					*CarT.InverseTransformPosition(BT.GetLocation()).ToCompactString(), *Rel.RotateVector(FVector::ForwardVector).ToCompactString(),
					*Rel.RotateVector(FVector::RightVector).ToCompactString(), *Rel.RotateVector(FVector::UpVector).ToCompactString());
			}
			for (UStaticMeshComponent* W : CarIt->GetWheelVisuals())
			{
				UE_LOG(LogTemp, Display, TEXT("TM CARWHEEL %s meshBoxExtent=%s relRot=%s"), *W->GetName(), W->GetStaticMesh() ? *W->GetStaticMesh()->GetBounds().BoxExtent.ToCompactString() : TEXT("none"), *W->GetRelativeRotation().ToCompactString());
			}
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("boarding_side")))
	{
		for (TActorIterator<ATMVehicle> CarIt(GetWorld()); CarIt; ++CarIt)
		{
			const FVector CarLoc(1010.f, -1050.f, 40.f);
			CarIt->SetActorTransform(FTransform(FRotator(0.f, 0.f, 0.f), CarLoc), false, nullptr, ETeleportType::TeleportPhysics);
			CarIt->GetMesh()->WakeAllRigidBodies();
			const bool bIn = Player->TryInteract();
			UE_LOG(LogTemp, Display, TEXT("TM TOUR boarding stop: entered car = %d"), bIn ? 1 : 0);
			CarIt->DoHandbrake(true);   // hold the car still so the side camera keeps it in frame
			const FVector CamLoc = CarLoc + FVector(0.f, -650.f, 110.f);
			if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (CarLoc + FVector(0, 0, 60) - CamLoc).Rotation()))
			{
				PC->SetViewTarget(Cam);
			}
			break;
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("tea_menu")))
	{
		UE_LOG(LogTemp, Display, TEXT("TM TOUR tea menu opened = %d"), Player->TryInteract() ? 1 : 0);
	}
	if (FCString::Strstr(Stop.Name, TEXT("wardrobe")))
	{
		for (TActorIterator<ATMWardrobe> It(GetWorld()); It; ++It)
		{
			if (It->WardrobeOwner == ETMCharacterId::Ajay) { It->Interact(Player); break; }
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("hangout_menu")))
	{
		UE_LOG(LogTemp, Display, TEXT("TM TOUR hangout menu opened = %d"), Player->TryInteract() ? 1 : 0);
	}
	else if (FCString::Strstr(Stop.Name, TEXT("hangout_ride")))
	{
		bool bStarted = false;
		if (UTMHangoutWidget* Menu = PC->GetHangoutMenu()) { bStarted = Menu->ChooseDestination(TEXT("TeaShop")); }
		UE_LOG(LogTemp, Display, TEXT("TM TOUR hangout started from the menu = %d (menu %s, status '%s')"), bStarted ? 1 : 0,
			PC->GetHangoutMenu() ? TEXT("open") : TEXT("missing"), PC->GetHangoutMenu() ? *PC->GetHangoutMenu()->GetStatusText().ToString() : TEXT(""));
		// The Tea Shop is ~50 m away in town: put the car on Main Road just before the pad and let it roll in.
		if (ATMVehicle* Car = Cast<ATMVehicle>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			const FVector RideDir = TeaRouteDir(GetWorld());
			FVector CarStart = TourMarker(GetWorld(), TEXT("TeaShop")) - RideDir * 1000.f; CarStart.Z = 30.f;
			Car->SetActorTransform(FTransform(RideDir.Rotation(), CarStart), false, nullptr, ETeleportType::TeleportPhysics);
			Car->GetMesh()->WakeAllRigidBodies();
			Car->DoSteering(0.f); Car->DoThrottle(0.4f);
		}
	}
	if (FCString::Strstr(Stop.Name, TEXT("driving")))
	{
		// What is directly under the car? (the car rests ~60 cm higher in the garage than in the open yard)
		for (TActorIterator<ATMVehicle> CarIt(GetWorld()); CarIt; ++CarIt)
		{
			TArray<FHitResult> Hits;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(TMUnderCar), false, *CarIt);
			const FVector C = CarIt->GetActorLocation();
			// Trace down from below the garage roof at the centre and at points around the car (along its own axes).
			const FVector Fw = CarIt->GetActorForwardVector(), Rt = CarIt->GetActorRightVector();
			const FVector Offsets[] = { FVector::ZeroVector, Fw * 180.f, -Fw * 180.f, Rt * 80.f, -Rt * 80.f };
			for (const FVector& O : Offsets)
			{
				FHitResult H;
				const FVector S(C.X + O.X, C.Y + O.Y, 250.f);
				const bool bHit = GetWorld()->LineTraceSingleByChannel(H, S, FVector(S.X, S.Y, -50.f), ECC_Visibility, Q);
				UE_LOG(LogTemp, Display, TEXT("TM TOUR   below car at (%.0f,%.0f): %s top z=%.0f"), S.X, S.Y, bHit ? *GetNameSafe(H.GetActor()) : TEXT("nothing"), bHit ? H.ImpactPoint.Z : -999.f);
			}
			UE_LOG(LogTemp, Display, TEXT("TM TOUR   car before entering: pos=%s awake=%d"), *C.ToCompactString(), CarIt->GetMesh()->RigidBodyIsAwake() ? 1 : 0);
		}
		// Get in through the normal Interact path and drive: proves the car works in the real map.
		const bool bEntered = Player->TryInteract();
		UE_LOG(LogTemp, Display, TEXT("TM TOUR driving stop: entered car = %d"), bEntered ? 1 : 0);
		if (ATMVehicle* Car = Cast<ATMVehicle>(UGameplayStatics::GetPlayerPawn(this, 0))) { Car->DoThrottle(0.6f); }
	}
	GetWorldTimerManager().SetTimer(TourTimer, this, &ATMGameMode::TourShoot, Stop.Delay, false);
}

void ATMGameMode::TourShoot()
{
	const FTourStop& Stop = GTourStops[TourIndex];

	// Log what the game believes at this moment so screenshots can be cross-checked against state.
	if (const ATMVehicle* Car = Cast<ATMVehicle>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		UE_LOG(LogTemp, Display, TEXT("TM TOUR   driving: car speed at shot %.1f km/h at %s"), Car->GetSpeedKmh(), *Car->GetActorLocation().ToCompactString());
	}
	if (const ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const ATMInteractable* Focus = Player->FindInteractable();
		UE_LOG(LogTemp, Display, TEXT("TM TOUR state %s: want=%s pos=%s yaw=%.0f vel=%s lastInput=%s focus=%s prompt='%s'"), Stop.Name,
			*Stop.Loc.ToCompactString(), *Player->GetActorLocation().ToCompactString(), Player->GetActorRotation().Yaw,
			*Player->GetVelocity().ToCompactString(), *Player->GetLastMovementInputVector().ToCompactString(),
			Focus ? *Focus->GetName() : TEXT("none"), Focus ? *Focus->GetPrompt().ToString() : TEXT(""));
		for (TActorIterator<ATMDoor> It(GetWorld()); It; ++It)
		{
			UE_LOG(LogTemp, Display, TEXT("TM TOUR   door %s open=%d"), *It->GetActorLabel(), It->IsOpen() ? 1 : 0);
		}
	}

	const FString Path = FPaths::ProjectSavedDir() / TEXT("Tour") / (FString(Stop.Name) + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, /*bShowUI*/ true, /*bAddFilenameSuffix*/ false);
	UE_LOG(LogTemp, Display, TEXT("TM TOUR shot %s"), *Path);
	++TourIndex;
	GetWorldTimerManager().SetTimer(TourTimer, this, &ATMGameMode::TourStep, 2.0f, false);
}

void ATMGameMode::RunInteractionSelfTest()
{
	bool bOk = true;
	auto Check = [&bOk](bool Cond, const char* What)
	{
		UE_LOG(LogTemp, Display, TEXT("TM INTERACT %s: %s"), Cond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
		bOk &= Cond;
	};

	UWorld* World = GetWorld();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	Check(Player != nullptr && State != nullptr, "player pawn and game state exist");
	if (!Player || !State) { UE_LOG(LogTemp, Display, TEXT("TM INTERACT RESULT: FAIL")); return; }
	State->NewGame();

	// ---------------- character bodies (placeholder mannequins; no photo likeness yet)
	Check(Player->GetBodyMeshName() == TEXT("SKM_Manny_Simple"), "AJAY uses the Manny body");
	Check(Player->GetMesh()->GetAnimInstance() != nullptr, "AJAY has a running animation instance");
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATMCharacter* TestAsvi = World->SpawnActor<ATMCharacter>(FVector(5000, 5000, 200), FRotator::ZeroRotator, P);
		ATMCharacter* TestAfi = World->SpawnActor<ATMCharacter>(FVector(5200, 5000, 200), FRotator::ZeroRotator, P);
		Check(TestAsvi && TestAfi, "ASVI and AFI test pawns spawned");
		if (TestAsvi && TestAfi)
		{
			TestAsvi->SetCharacterId(ETMCharacterId::Asvi);
			TestAfi->SetCharacterId(ETMCharacterId::Afi);
			Check(TestAsvi->GetBodyMeshName() == TEXT("SKM_Quinn_Simple") && TestAsvi->GetCharacterDisplayName().ToString() == TEXT("ASVI"), "ASVI uses the Quinn body and is named ASVI");
			Check(TestAfi->GetBodyMeshName() == TEXT("SKM_Quinn_Simple") && TestAfi->GetCharacterDisplayName().ToString() == TEXT("AFI"), "AFI uses a Quinn body and is named AFI");
			Check(TestAsvi->GetMesh()->GetMaterial(0) != TestAfi->GetMesh()->GetMaterial(0), "ASVI and AFI have different body materials");
			Check(TestAsvi->GetBodyMeshName() != Player->GetBodyMeshName(), "ASVI's body differs from AJAY's");
			TestAsvi->Destroy();
			TestAfi->Destroy();
		}
	}

	// ---------------- door in front of the player (player faces +Y at the gate)
	const FVector P = Player->GetActorLocation();
	const FVector Fwd = Player->GetActorForwardVector();
	const float GroundZ = P.Z - 92.15f;                       // capsule rests ~92 cm above ground
	FVector DoorPos = P + Fwd * 120.f;                        // hinge 120 cm ahead
	DoorPos.Z = GroundZ;
	DoorPos.X -= 60.f;                                        // door panel spans X -60..+60 around the player's line
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATMDoor* Door = World->SpawnActor<ATMDoor>(DoorPos, FRotator::ZeroRotator, Params);
	Check(Door != nullptr, "door spawned");
	if (!Door) { return; }
	Door->ConfigureDoor(120.f, 90.f);

	// a sofa directly behind the player must not be picked
	ATMSofa* BehindSofa = World->SpawnActor<ATMSofa>(P - Fwd * 90.f + FVector(0, 0, -P.Z + GroundZ + 40.f), FRotator::ZeroRotator, Params);
	Check(BehindSofa != nullptr, "sofa behind player spawned");

	Check(Player->FindInteractable() == Door, "FindInteractable picks the door in front, not the sofa behind");

	// ---------------- HUD
	ATMPlayerController* PC = Cast<ATMPlayerController>(Player->GetController());
	Check(PC != nullptr, "player controller is ATMPlayerController");
	UTMHudWidget* Hud = PC ? PC->GetHudWidget() : nullptr;
	Check(Hud != nullptr && Hud->IsInViewport(), "HUD widget created and on screen");
	if (Hud)
	{
		Hud->Refresh();
		Check(Hud->IsPromptVisible() && Hud->GetPromptText().ToString().Contains(TEXT("Open door")), "HUD prompt shows 'Open door' for the door in front");
		State->CurrentSave->Money = 1234;
		State->CurrentSave->Day = 2;
		State->CurrentSave->GameHour = 7.5f;
		Hud->Refresh();
		Check(Hud->GetMoneyText().ToString() == TEXT("Rs. 1234"), "HUD money text");
		Check(Hud->GetTimeText().ToString() == TEXT("Day 2  07:30"), "HUD day/time text");
		Check(Hud->GetObjectiveText().ToString().Contains(TEXT("ASVI")), "HUD objective text mentions ASVI");
		Hud->ShowNotification(FText::FromString(TEXT("Saved")), 3.f);
		Check(Hud->IsNotificationVisible() && Hud->GetNotificationText().ToString() == TEXT("Saved"), "HUD notification shows");
		State->NewGame();
	}

	// closed door blocks a walking capsule; open door lets it pass
	auto Blocked = [&]() -> bool
	{
		// Start close to the door: the test sofa is parked behind the player and must not be in the sweep path.
		const FVector S(DoorPos.X + 60.f, DoorPos.Y - 90.f, GroundZ + 95.f);
		const FVector E(DoorPos.X + 60.f, DoorPos.Y + 150.f, GroundZ + 95.f);
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(TMDoorTest), false, Player);
		return World->SweepSingleByChannel(Hit, S, E, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(35.f, 90.f), Q);
	};
	// remove the behind-sofa from the sweep path (it is behind the start point anyway)
	Check(!Door->IsOpen() && Blocked(), "closed door blocks the capsule");
	Check(Player->TryInteract() && Door->IsOpen(), "TryInteract opens the door");
	if (Hud) { Hud->Refresh(); Check(Hud->GetPromptText().ToString().Contains(TEXT("Close door")), "HUD prompt switches to 'Close door'"); }
	Check(!Blocked(), "open door lets the capsule pass");
	Check(Player->TryInteract() && !Door->IsOpen(), "TryInteract closes the door again");

	// ---------------- sofa: sit locks movement, interact again stands up
	ATMSofa* Sofa = World->SpawnActor<ATMSofa>(FVector(3000, 3000, GroundZ + 40.f), FRotator::ZeroRotator, Params);
	Check(Sofa->Interact(Player), "sit on sofa");
	Check(Sofa->IsOccupied() && Player->LockedInteractable == Sofa && Player->GetCharacterMovement()->MovementMode == MOVE_None, "seated: movement locked");
	if (Hud) { Hud->Refresh(); Check(Hud->GetPromptText().ToString().Contains(TEXT("Stand up")), "HUD prompt shows 'Stand up' while seated"); }
	Check(Player->TryInteract(), "interact key while seated goes to the sofa");
	Check(!Sofa->IsOccupied() && Player->LockedInteractable == nullptr && Player->GetCharacterMovement()->MovementMode == MOVE_Walking, "stood up: movement restored");

	// ---------------- bed: advances time and autosaves (uses slot 98, not the real autosave slot)
	ATMBed* Bed = World->SpawnActor<ATMBed>(FVector(3200, 3000, GroundZ + 25.f), FRotator::ZeroRotator, Params);
	Bed->AutosaveSlot = 98;
	State->CurrentSave->GameHour = 22.f;
	const int32 DayBefore = State->CurrentSave->Day;
	Check(Bed->Interact(Player), "sleep in bed");
	Check(State->CurrentSave->GameHour == 7.f && State->CurrentSave->Day == DayBefore + 1, "time advanced to 07:00 next day");
	Check(State->DoesSlotExist(98), "bed autosaved");
	State->DeleteSlot(98);

	// ---------------- wardrobes: change the owner's outfit; wrong character is refused
	State->UnlockClothing(TEXT("Ajay_FestivalShirt"));
	ATMWardrobe* AjayWardrobe = World->SpawnActor<ATMWardrobe>(FVector(3400, 3000, GroundZ + 100.f), FRotator::ZeroRotator, Params);
	AjayWardrobe->WardrobeOwner = ETMCharacterId::Ajay;
	ATMWardrobe* AsviWardrobe = World->SpawnActor<ATMWardrobe>(FVector(3600, 3000, GroundZ + 100.f), FRotator::ZeroRotator, Params);
	AsviWardrobe->WardrobeOwner = ETMCharacterId::Asvi;

	Check(State->GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_CasualShirt"), "AJAY starts in casual shirt");
	Check(!AsviWardrobe->Interact(Player), "AJAY cannot use ASVI's wardrobe");
	Check(!AsviWardrobe->IsUiOpen(), "ASVI's wardrobe screen did not open for AJAY");

	// Opening the wardrobe shows the screen and switches to UI input.
	Check(AjayWardrobe->Interact(Player), "AJAY opens AJAY's wardrobe");
	Check(AjayWardrobe->IsUiOpen(), "wardrobe screen is on screen");
	Check(PC && PC->bShowMouseCursor && PC->IsMoveInputIgnored(), "UI mode: cursor shown, movement paused");
	UTMWardrobeWidget* W = AjayWardrobe->GetActiveWidget();
	Check(W != nullptr, "wardrobe widget exists");
	if (W)
	{
		const FName Top(TEXT("Top")), Bottom(TEXT("Bottom")), Shoes(TEXT("Shoes")), Accessory(TEXT("Accessory"));
		Check(W->GetTitleText().ToString().Contains(TEXT("AJAY")), "wardrobe title names AJAY");
		Check(W->GetItemText(Top).ToString() == TEXT("Casual Shirt"), "top row shows Casual Shirt");
		Check(W->GetItemText(Shoes).ToString() == TEXT("(none)"), "shoes row shows (none) at start");

		W->StepSlot(Top, +1);
		Check(State->GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_FestivalShirt") && W->GetItemText(Top).ToString() == TEXT("Festival Shirt"), "next top -> Festival Shirt (model and screen agree)");
		W->StepSlot(Top, +1);
		Check(State->GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_BlueCottonShirt") && W->GetItemText(Top).ToString() == TEXT("Blue Cotton Shirt"), "next top wraps to Blue Cotton Shirt");
		W->StepSlot(Top, -1);
		W->StepSlot(Top, -1);
		Check(State->GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_CasualShirt"), "previous twice returns to Casual Shirt");
		W->StepSlot(Bottom, +1);
		Check(State->GetCurrentOutfit(ETMCharacterId::Ajay).Bottom == TEXT("Ajay_Trousers"), "next bottom -> Trousers");
		W->StepSlot(Shoes, +1);
		Check(State->GetCurrentOutfit(ETMCharacterId::Ajay).Shoes == TEXT("Ajay_Sneakers") && W->GetItemText(Shoes).ToString() == TEXT("Sneakers"), "next shoes -> Sneakers");
		W->StepSlot(Accessory, +1);
		Check(W->GetStatusText().ToString().Contains(TEXT("No owned items")), "empty accessory slot reports no owned items");
		Check(State->GetCurrentOutfit(ETMCharacterId::Asvi).Top == TEXT("Asvi_CasualTop"), "ASVI's outfit untouched by AJAY's wardrobe");

		W->SaveLook();
		W->StepSlot(Top, +1);
		const FName ChangedTop = State->GetCurrentOutfit(ETMCharacterId::Ajay).Top;
		W->LoadLook();
		Check(ChangedTop != State->GetCurrentOutfit(ETMCharacterId::Ajay).Top && State->GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_CasualShirt"), "Save look / Load look restores the saved outfit");

		W->CloseWardrobe();
		Check(!AjayWardrobe->IsUiOpen(), "Close removes the wardrobe screen");
		Check(PC && !PC->bShowMouseCursor && !PC->IsMoveInputIgnored(), "back to gameplay input: cursor hidden, movement restored");
	}

	// The outfit chosen in the wardrobe persists through a save/load cycle.
	State->EquipClothing(ETMCharacterId::Ajay, TEXT("Top"), TEXT("Ajay_FestivalShirt"));
	State->SaveToSlot(97);
	State->NewGame();
	State->LoadFromSlot(97);
	Check(State->GetCurrentOutfit(ETMCharacterId::Ajay).Top == TEXT("Ajay_FestivalShirt") && State->GetCurrentOutfit(ETMCharacterId::Ajay).Shoes == TEXT("Ajay_Sneakers"), "wardrobe choices persist after save and reload");
	State->DeleteSlot(97);

	// ---------------- television
	ATMTelevision* TV = World->SpawnActor<ATMTelevision>(FVector(3800, 3000, GroundZ + 60.f), FRotator::ZeroRotator, Params);
	Check(!TV->IsOn() && TV->Interact(Player) && TV->IsOn() && TV->Interact(Player) && !TV->IsOn(), "TV toggles on and off");

	// With nothing usable in range, the HUD prompt must hide.
	Door->Destroy();
	BehindSofa->Destroy();
	if (Hud) { Hud->Refresh(); Check(!Hud->IsPromptVisible(), "HUD prompt hides when nothing is in range"); }

	State->NewGame();
	UE_LOG(LogTemp, Display, TEXT("TM INTERACT RESULT: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"));

	GetWorldTimerManager().SetTimer(VehicleTimer, this, &ATMGameMode::RunVehicleSelfTest, 1.0f, false);
}

// ======================================================================== vehicle test
void ATMGameMode::VehicleCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bVehicleOk &= bCond;
}

void ATMGameMode::RunVehicleSelfTest()
{
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player) { UE_LOG(LogTemp, Display, TEXT("TM VEHICLE RESULT: FAIL (no player)")); return; }

	// The map has a car parked in the garage (placed by tools/make_safehouse.py). It must settle on its wheels like a spawned one.
	// Doors: where is each panel actually? (a car must never rest on one)
	for (TActorIterator<ATMDoor> DoorIt(GetWorld()); DoorIt; ++DoorIt)
	{
		const FBox DB = DoorIt->GetComponentsBoundingBox();
		UE_LOG(LogTemp, Display, TEXT("TM VEHICLE   door %s: origin=%s open=%d bounds min=%s max=%s"), *DoorIt->GetActorLabel(),
			*DoorIt->GetActorLocation().ToCompactString(), DoorIt->IsOpen() ? 1 : 0, *DB.Min.ToCompactString(), *DB.Max.ToCompactString());
	}

	TArray<ATMVehicle*> PlacedCars;
	for (TActorIterator<ATMVehicle> It(GetWorld()); It; ++It) { PlacedCars.Add(*It); }
	for (ATMVehicle* Placed : PlacedCars)
	{
		VehicleDiagnosticsFor(Placed, TEXT("placed garage car"));
		const float Rest = Placed->GetActorLocation().Z;
		UE_LOG(LogTemp, Display, TEXT("TM VEHICLE measured: placed car %s rests at z=%.1f (a car on its wheels on flat ground rests at about z=17)"), *Placed->GetActorLabel(), Rest);
		VehicleCheck(Rest < 40.f, "the car parked in the garage rests on its wheels, not hovering");
	}

	// The yard is walled (X -690..1690, Y -790..1190). Test on the long runway: car at the west end
	// pointing +X (about 1900 cm of free road), player standing beside it. Ground top is z=0.
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Player->SetActorLocationAndRotation(FVector(-420.f, -480.f, 92.15f), FRotator(0.f, 0.f, 0.f), false, nullptr, ETeleportType::ResetPhysics);
	const FVector Pos(-420.f, -650.f, 110.f);
	TestCar = GetWorld()->SpawnActor<ATMVehicle>(Pos, FRotator::ZeroRotator, P);
	VehicleCheck(TestCar != nullptr, "car spawned");
	if (!TestCar) { return; }
	GetWorldTimerManager().SetTimer(VehicleTimer, this, &ATMGameMode::VehiclePhase1, 2.5f, false);   // let it settle on its wheels
}

void ATMGameMode::VehiclePhase1()
{
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Player ? Cast<ATMPlayerController>(Player->GetController()) : nullptr;
	if (!Player || !PC || !TestCar) { VehicleCheck(false, "player, controller and car exist"); return; }

	VehicleCheck(TestCar->GetMesh()->GetSkeletalMeshAsset() && TestCar->GetMesh()->GetSkeletalMeshAsset()->GetName() == TEXT("SKM_SportsCar"), "car uses the sports car body");
	VehicleCheck(TestCar->GetSpeedKmh() < 3.f, "parked car is stationary (handbrake holds it)");

	VehicleCheck(Player->FindVehicle() == TestCar, "FindVehicle finds the parked car near the player");
	VehicleCheck(Player->GetInteractionPrompt().ToString().Contains(TEXT("Drive car")), "interaction prompt says 'Drive car'");

	UTMHudWidget* Hud = PC->GetHudWidget();
	if (Hud) { Hud->Refresh(); VehicleCheck(Hud->GetPromptText().ToString().Contains(TEXT("Drive car")), "HUD prompt says 'Drive car'"); }

	VehicleCheck(Player->TryInteract(), "Interact gets into the car");
	VehicleCheck(PC->GetPawn() == TestCar && TestCar->IsOccupied(), "controller now possesses the car");
	VehicleCheck(!Player->IsHidden() && TestCar->IsBoarding() && TestCar->GetDriver() == Player && Player->GetAttachParentActor() == TestCar && Player->IsOffstage(), "the driver is still visible, sliding into the seat (attached to the car, off stage)");
	if (Hud)
	{
		Hud->Refresh();
		VehicleCheck(Hud->IsSpeedVisible() && Hud->GetPromptText().ToString().Contains(TEXT("Get out")), "HUD shows speed and 'Get out' while driving");
	}

	VehicleDiagnostics(TEXT("before throttle"));
	TestStart = TestCar->GetActorLocation();
	TestCar->DoThrottle(1.f);
	VehicleDiagnostics(TEXT("throttle just applied"));
	GetWorldTimerManager().SetTimer(VehicleTimer, this, &ATMGameMode::VehiclePhase2, 1.0f, false);
}

void ATMGameMode::VehicleDiagnostics(const TCHAR* When)
{
	VehicleDiagnosticsFor(TestCar, When);
}

void ATMGameMode::VehicleDiagnosticsFor(ATMVehicle* Car, const TCHAR* When)
{
	if (!Car) { return; }
	UChaosWheeledVehicleMovementComponent* M = Cast<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovement());
	USkeletalMeshComponent* Body = Car->GetMesh();
	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE diag [%s]: pos=%s simPhysics=%d awake=%d wheels=%d gear=%d throttleIn=%.2f brakeIn=%.2f rpm=%.0f linVel=%s bodies=%d"),
		When, *Car->GetActorLocation().ToCompactString(), Body->IsSimulatingPhysics() ? 1 : 0, Body->RigidBodyIsAwake() ? 1 : 0,
		M ? M->Wheels.Num() : -1, M ? M->GetCurrentGear() : -99, M ? M->GetThrottleInput() : -1.f, M ? M->GetBrakeInput() : -1.f,
		M ? M->GetEngineRotationSpeed() : -1.f, *Body->GetPhysicsLinearVelocity().ToCompactString(), Body->Bodies.Num());
	if (FCString::Strstr(When, TEXT("placed")))
	{
		// Which other actors touch the car's bounds (expanded a little)? Reveals what it is resting on.
		const FBox CarBox = Car->GetComponentsBoundingBox().ExpandBy(40.f);
		UE_LOG(LogTemp, Display, TEXT("TM VEHICLE   car bounds z=%.0f..%.0f x=%.0f..%.0f y=%.0f..%.0f"),
			Car->GetComponentsBoundingBox().Min.Z, Car->GetComponentsBoundingBox().Max.Z,
			Car->GetComponentsBoundingBox().Min.X, Car->GetComponentsBoundingBox().Max.X,
			Car->GetComponentsBoundingBox().Min.Y, Car->GetComponentsBoundingBox().Max.Y);
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (*It == Car) { continue; }
			const FBox B = It->GetComponentsBoundingBox();
			if (B.IsValid && B.Max.X - B.Min.X < 50000.f && CarBox.Intersect(B))   // skip the huge ground plane
			{
				UE_LOG(LogTemp, Display, TEXT("TM VEHICLE   near car: %s [%s] z=%.0f..%.0f"), *It->GetActorLabel(), *It->GetClass()->GetName(), B.Min.Z, B.Max.Z);
			}
		}
	}
	if (M)
	{
		UE_LOG(LogTemp, Display, TEXT("TM VEHICLE diag [%s]: handbrake=%d parked=%d targetGear=%d fwdSpeed=%.1f movingOnGround=%d"),
			When, M->GetHandbrakeInput() ? 1 : 0, M->IsParked() ? 1 : 0, M->GetTargetGear(), M->GetForwardSpeed(), M->IsMovingOnGround() ? 1 : 0);
		for (int32 i = 0; i < M->Wheels.Num(); ++i)
		{
			if (const UChaosVehicleWheel* W = M->Wheels[i])
			{
				UE_LOG(LogTemp, Display, TEXT("TM VEHICLE diag [%s]:   wheel %d inAir=%d angVel=%.2f suspOffset=%.1f steer=%.1f radius=%.1f"),
					When, i, W->IsInAir() ? 1 : 0, W->GetWheelAngularVelocity(), W->GetSuspensionOffset(), W->GetSteerAngle(), W->GetWheelRadius());
			}
		}
	}
}

void ATMGameMode::VehicleTrace()
{
	if (!TestCar) { return; }
	UChaosWheeledVehicleMovementComponent* M = Cast<UChaosWheeledVehicleMovementComponent>(TestCar->GetVehicleMovement());
	if (!M) { return; }
	TestMinFwd = FMath::Min(TestMinFwd, M->GetForwardSpeed());   // most negative = fastest reversing so far
	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE trace t=%.2f fwd=%.0f cm/s rpm=%.0f gear=%d/%d rawThrottle=%.1f rawBrake=%.1f pos=%s"),
		GetWorld()->GetTimeSeconds(), M->GetForwardSpeed(), M->GetEngineRotationSpeed(), M->GetCurrentGear(), M->GetTargetGear(),
		M->GetThrottleInput(), M->GetBrakeInput(), *TestCar->GetActorLocation().ToCompactString());
}

void ATMGameMode::VehiclePhase2()
{
	VehicleDiagnostics(TEXT("after 4s throttle"));
	const float Dist = (TestCar->GetActorLocation() - TestStart).Size2D();
	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE measured: after 1s full throttle speed=%.1f km/h travelled=%.0f cm (x=%.0f)"), TestCar->GetSpeedKmh(), Dist, TestCar->GetActorLocation().X);
	VehicleCheck(TestCar->GetSpeedKmh() > 10.f, "full throttle gains speed");
	VehicleCheck(Dist > 100.f, "car actually travels forward");
	{
		// the get-in slide has finished: the driver sits at the driver's seat, in the car's own frame, facing forward
		ATMCharacter* Drv = TestCar->GetDriver();
		const FVector Rel = Drv ? Drv->GetRootComponent()->GetRelativeLocation() : FVector(9999.f);
		UE_LOG(LogTemp, Display, TEXT("TM VEHICLE measured: driver seat offset %s (wanted %s), boarding=%d, seated at rest=%d"), *Rel.ToCompactString(), *TestCar->DriverSeat.ToCompactString(), TestCar->IsBoarding() ? 1 : 0, TestCar->IsSeatedAtRest(Drv) ? 1 : 0);
		VehicleCheck(Drv && !TestCar->IsBoarding() && TestCar->IsSeatedAtRest(Drv) && FVector::Dist(Rel, TestCar->DriverSeat) < 3.f && Drv->IsHidden(), "the driver finished sliding into the driver's seat while the car moved off, and is then not drawn (opaque windows, no seated pose)");
	}
	TestYaw = TestCar->GetActorRotation().Yaw;
	TestCar->DoThrottle(0.5f);      // keep some speed while steering so the turn is measured at speed
	TestCar->DoSteering(1.f);
	GetWorldTimerManager().SetTimer(VehicleTimer, this, &ATMGameMode::VehiclePhase3, 1.0f, false);
}

void ATMGameMode::VehiclePhase3()
{
	const float Turned = FMath::Abs(FMath::FindDeltaAngleDegrees(TestYaw, TestCar->GetActorRotation().Yaw));
	TestSpeed = TestCar->GetSpeedKmh();
	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE measured: steering for 1s at half throttle turned the car %.1f degrees, speed=%.1f km/h, pos=%s"), Turned, TestSpeed, *TestCar->GetActorLocation().ToCompactString());
	VehicleCheck(Turned > 8.f, "steering turns the car");
	VehicleCheck(TestSpeed > 6.f, "car is still moving when the brake test starts");
	TestCar->DoSteering(0.f);
	TestCar->DoThrottle(0.f);
	TestCar->DoBrake(1.f);          // brake while moving forward
	GetWorldTimerManager().SetTimer(VehicleTraceTimer, this, &ATMGameMode::VehicleTrace, 0.25f, true);   // sample every 0.25s while braking/reversing
	GetWorldTimerManager().SetTimer(VehicleTimer, this, &ATMGameMode::VehiclePhase4, 0.7f, false);
}

void ATMGameMode::VehiclePhase4()
{
	const float SpeedNow = TestCar->GetSpeedKmh();
	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE measured: braking for 0.7s took the car from %.1f to %.1f km/h"), TestSpeed, SpeedNow);
	VehicleCheck(SpeedNow < TestSpeed * 0.6f, "braking while moving slows the car substantially");
	VehicleDiagnostics(TEXT("0.7s into braking"));
	// Keep holding the brake: from standstill the car should engage reverse (auto-reverse).
	GetWorldTimerManager().SetTimer(VehicleTimer, this, &ATMGameMode::VehiclePhase5, 1.8f, false);
}

void ATMGameMode::VehiclePhase5()
{
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Cast<ATMPlayerController>(GetWorld()->GetFirstPlayerController());
	const float SignedFwd = Cast<UChaosWheeledVehicleMovementComponent>(TestCar->GetVehicleMovement())->GetForwardSpeed();   // cm/s, negative = backwards
	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE measured: final forward speed %.0f cm/s; fastest reverse seen while holding the brake = %.0f cm/s (negative = backwards)"), SignedFwd, TestMinFwd);
	GetWorldTimerManager().ClearTimer(VehicleTraceTimer);
	VehicleDiagnostics(TEXT("2.5s into braking"));
	// The car may hit the yard wall while reversing, so judge the peak reverse speed, not the final speed.
	VehicleCheck(TestMinFwd < -100.f, "holding the brake after stopping makes the car reverse (peak over 1 m/s backwards)");
	TestCar->DoBrake(0.f);

	// The full-screen map works from the driver's seat: the car is held while it is open, and the map follows the car's heading.
	PC->ToggleMap();
	VehicleCheck(PC->GetFullMap() && PC->GetFullMap()->IsInViewport() && TestCar->IsMapHeld() && PC->bShowMouseCursor, "M in the car opens the map and holds the car");
	if (PC->GetFullMap() && PC->GetFullMap()->GetMapView())
	{
		FVector2D MapPos; float MapYaw = 0.f;
		VehicleCheck(PC->GetFullMap()->GetMapView()->GetCentre(MapPos, MapYaw) && FMath::Abs(FRotator::NormalizeAxis(MapYaw - TestCar->GetActorRotation().Yaw)) < 0.5f
			&& FVector2D::Distance(MapPos, FVector2D(TestCar->GetActorLocation().X, TestCar->GetActorLocation().Y)) < 1.f, "the map is centred on the car and points the way the car faces");
	}
	PC->ToggleMap();
	VehicleCheck(!TestCar->IsMapHeld() && !PC->bShowMouseCursor && PC->GetPawn() == TestCar, "closing the map releases the car and returns to driving");

	// The driver is still the character we put in; exit through the car.
	ATMCharacter* Driver = TestCar->GetDriver();
	VehicleCheck(Driver != nullptr, "car knows its driver");
	VehicleCheck(TestCar->ExitVehicle(), "ExitVehicle succeeds");
	VehicleCheck(PC && PC->GetPawn() == Driver && Driver && !Driver->IsHidden(), "control and visibility return to the character");
	VehicleCheck(Driver && Driver->GetCharacterMovement()->MovementMode == MOVE_Walking, "character can walk again");
	VehicleCheck(!TestCar->IsOccupied(), "car is empty after exit");
	if (Driver)
	{
		// measured in the car's own frame: the world-axis box of a car that has turned during the drive is much bigger than the car
		const FBox LocalBox = TestCar->CalculateComponentsBoundingBoxInLocalSpace();
		const float Gap = FMath::Sqrt(LocalBox.ComputeSquaredDistanceToPoint(TestCar->GetActorTransform().InverseTransformPosition(Driver->GetActorLocation())));
		UE_LOG(LogTemp, Display, TEXT("TM VEHICLE measured: exit spot is %.0f cm from the car body"), Gap);
		VehicleCheck(Gap > 20.f, "driver is placed outside the car body, not inside it");
	}
	if (PC && PC->GetHudWidget()) { PC->GetHudWidget()->Refresh(); VehicleCheck(!PC->GetHudWidget()->IsSpeedVisible(), "HUD speed hides after getting out"); }

	UE_LOG(LogTemp, Display, TEXT("TM VEHICLE RESULT: %s"), bVehicleOk ? TEXT("PASS") : TEXT("FAIL"));
	TestCar->Destroy();
	GetWorldTimerManager().SetTimer(HangoutTimer, this, &ATMGameMode::RunHangoutSelfTest, 1.5f, false);
}

// ======================================================================== hangout test
void ATMGameMode::HangoutCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM HANGOUT %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bHangoutOk &= bCond;
}

void ATMGameMode::RunHangoutSelfTest()
{
	UWorld* World = GetWorld();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	UTMHangoutSubsystem* Hang = World->GetSubsystem<UTMHangoutSubsystem>();
	HangoutCheck(Player && PC && State && Hang, "player, controller, game state and hangout system exist");
	if (!Player || !PC || !State || !Hang) { UE_LOG(LogTemp, Display, TEXT("TM HANGOUT RESULT: FAIL")); return; }
	HangoutCheck(Hang->WasDialogueLoaded() && Hang->GetLoadedRideLineCount() >= 6, "dialogue file loaded (destinations and ride lines)");

	for (TActorIterator<ATMCharacter> It(World); It; ++It)
	{
		if (*It != Player && It->CharacterId == ETMCharacterId::Asvi && It->NpcId.IsNone()) { HangoutAsvi = *It; break; }
	}
	HangoutCheck(HangoutAsvi != nullptr, "ASVI is standing in the safehouse");
	for (TActorIterator<ATMVehicle> It(World); It; ++It) { if (!It->IsOccupied()) { HangoutCar = *It; break; } }
	HangoutCheck(HangoutCar != nullptr, "the garage car exists");
	if (!HangoutAsvi || !HangoutCar) { UE_LOG(LogTemp, Display, TEXT("TM HANGOUT RESULT: FAIL")); return; }

	State->NewGame();
	State->CurrentSave->GameHour = 8.f;   // morning ride lines
	HangoutFriendBefore = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Friendship;

	// Stand in front of ASVI and talk to her.
	Player->SetActorLocationAndRotation(FVector(680.f, 250.f, 92.15f), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::ResetPhysics);
	PC->SetControlRotation(FRotator(0.f, 90.f, 0.f));
	HangoutCheck(Player->FindCompanion() == HangoutAsvi, "FindCompanion finds ASVI beside the player");
	HangoutCheck(Player->GetInteractionPrompt().ToString() == TEXT("Hang out with ASVI"), "prompt reads 'Hang out with ASVI'");
	if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->Refresh(); HangoutCheck(Hud->GetPromptText().ToString().Contains(TEXT("Hang out with ASVI")), "HUD shows 'Hang out with ASVI'"); }

	HangoutCheck(Player->TryInteract(), "Interact on ASVI opens the menu");
	UTMHangoutWidget* Menu = PC->GetHangoutMenu();
	HangoutCheck(Menu && Menu->IsInViewport() && PC->bShowMouseCursor, "destination menu is on screen in UI mode");
	if (!Menu) { UE_LOG(LogTemp, Display, TEXT("TM HANGOUT RESULT: FAIL")); return; }
	HangoutCheck(Menu->GetShownDestinationCount() == 3, "menu lists 3 destinations");
	HangoutCheck(Menu->GetDestinationLabel(0).ToString().Contains(TEXT("Tea Shop")) && Menu->IsDestinationEnabled(0), "Tea Shop is listed and enabled");
	HangoutCheck(Menu->IsDestinationEnabled(1), "Courtallam road is listed and enabled");
	HangoutCheck(Menu->GetDestinationLabel(2).ToString().Contains(TEXT("Swapn Point")) && Menu->GetDestinationLabel(2).ToString().Contains(TEXT("locked")) && !Menu->IsDestinationEnabled(2), "Swapn Point is listed but locked");
	HangoutCheck(Menu->GetReasonText(2).ToString().Contains(TEXT("not verified")), "Swapn Point shows why it is locked (location not verified)");

	HangoutCheck(!Menu->ChooseDestination(TEXT("SwapnPoint")), "choosing the locked destination is refused");
	HangoutCheck(!Menu->GetStatusText().IsEmpty() && Menu->IsInViewport() && !Hang->IsHangoutActive(), "refusal shows a message and keeps the menu open");

	HangoutCheck(Menu->ChooseDestination(TEXT("TeaShop")), "choosing Tea Shop starts the hangout");
	HangoutCheck(Hang->IsHangoutActive() && Hang->GetActiveDestinationId() == TEXT("TeaShop"), "hangout is active for Tea Shop");
	HangoutCheck(PC->GetPawn() == HangoutCar && HangoutCar->IsOccupied(), "AJAY is now driving the car");
	HangoutCheck(HangoutCar->GetPassenger() == HangoutAsvi && HangoutAsvi->IsOffstage(), "ASVI is in the passenger seat (attached to the car, off stage)");
	HangoutCheck(!Menu->IsInViewport() && !PC->bShowMouseCursor, "menu closed and controls back to gameplay");
	HangoutCheck(State->CurrentSave->CurrentObjective.ToString().Contains(TEXT("Tea Shop")), "objective says to drive ASVI to the Tea Shop");
	if (UTMHudWidget* Hud = PC->GetHudWidget())
	{
		HangoutCheck(Hud->IsSubtitleVisible() && Hud->GetSubtitleSpeaker().ToString() == TEXT("ASVI"), "boarding subtitle shown, speaker ASVI");
		HangoutCheck(Hud->GetSubtitleEnglish().ToString().Contains(TEXT("let's go")) && !Hud->GetSubtitleTamil().IsEmpty(), "subtitle has Tamil text and English translation");
	}

	// Autopilot to the marker (test only): steer towards it, throttle, then coast and brake near it.
	HangoutElapsed = 0.f;
	HangoutWaypoint = 0;
	HangoutRoute.Reset();
	GetWorldTimerManager().SetTimer(HangoutDriveTimer, this, &ATMGameMode::HangoutDriveTick, 0.2f, true);
}

void ATMGameMode::HangoutDriveTick()
{
	UTMHangoutSubsystem* Hang = GetWorld()->GetSubsystem<UTMHangoutSubsystem>();
	HangoutElapsed += 0.2f;
	if (!Hang->IsHangoutActive() || HangoutElapsed > 180.f) { HangoutFinish(); return; }

	FVector Target = FVector::ZeroVector;
	for (TActorIterator<ATMDestinationMarker> It(GetWorld()); It; ++It) { if (It->DestinationId == TEXT("TeaShop")) { Target = It->GetActorLocation(); } }
	const FVector CarLoc = HangoutCar->GetActorLocation();
	const float Dist = FVector::Dist2D(CarLoc, Target);
	// The route: out of the garage, through the gate (x 300..900), then along the REAL roads (computed from the map data).
	if (HangoutRoute.IsEmpty())
	{
		// out of the garage, through the gate on the west side of the opening, then a wide left turn onto the road (a car needs ~6 m to turn)
		HangoutRoute = { FVector(-250, -250, 0), FVector(500, -650, 0), FVector(500, -950, 0), FVector(400, -1250, 0), FVector(233, -1400, 0) };
		for (TActorIterator<ATMRealWorld> It(GetWorld()); It; ++It) { if (It->CityName == TEXT("Tenkasi")) { for (const FVector2D& P : It->GetRoute(TEXT("TeaShop"))) { HangoutRoute.Add(FVector(P.X, P.Y, 0)); } } }
	}
	// Pure pursuit: find the nearest point on the route line (searching a short window ahead), then steer at the point
	// 9 m further along the line. This follows the road's own shape instead of cutting corners into houses.
	const int32 RouteCount = HangoutRoute.Num();
	FVector Steer = Target;
	bool bOnRoute = false;
	if (HangoutWaypoint < RouteCount - 1)
	{
		float BestD = TNumericLimits<float>::Max(); int32 BestI = HangoutWaypoint; FVector BestP = HangoutRoute[HangoutWaypoint];
		for (int32 i = HangoutWaypoint; i < FMath::Min(RouteCount - 1, HangoutWaypoint + 10); ++i)
		{
			const FVector A = HangoutRoute[i], B = HangoutRoute[i + 1];
			const FVector AB = B - A; const float L2 = AB.SizeSquared2D();
			const float T = L2 > 1.f ? FMath::Clamp(FVector::DotProduct(CarLoc - A, AB) / L2, 0.f, 1.f) : 0.f;
			const FVector P = A + AB * T;
			const float D = FVector::Dist2D(CarLoc, P);
			if (D < BestD) { BestD = D; BestI = i; BestP = P; }
		}
		HangoutWaypoint = BestI;
		float Remain = 700.f; FVector P = BestP; int32 i = BestI; bOnRoute = true;
		while (true)
		{
			const FVector Next = HangoutRoute[i + 1];
			const float L = FVector::Dist2D(P, Next);
			if (L >= Remain) { Steer = P + (Next - P).GetSafeNormal2D() * Remain; break; }
			Remain -= L; P = Next; ++i;
			if (i + 1 >= RouteCount) { Steer = Target; break; }
		}
	}
	if (FMath::RoundToInt(HangoutElapsed * 5.f) % 10 == 0)   // every 2 seconds (the timer ticks every 0.2 s)
	{
		UE_LOG(LogTemp, Display, TEXT("TM HANGOUT trace t=%.1f dist=%.0f speed=%.1f km/h pos=%s"), HangoutElapsed, Dist, HangoutCar->GetSpeedKmh(), *CarLoc.ToCompactString());
		if (HangoutElapsed > 15.f && HangoutCar->GetSpeedKmh() < 3.f)
		{
			// stalled: report what is in front of the car (diagnostics only)
			FCollisionQueryParams Q(SCENE_QUERY_STAT(TMStall), true, HangoutCar);
			Q.AddIgnoredActor(HangoutCar);
			for (float Z : { 20.f, 60.f, 120.f })
			{
				FHitResult H;
				const FVector From = CarLoc + FVector(0, 0, Z - 17.f), To = From + HangoutCar->GetActorForwardVector() * 500.f;
				if (GetWorld()->LineTraceSingleByChannel(H, From, To, ECC_Visibility, Q))
				{
					UE_LOG(LogTemp, Display, TEXT("TM HANGOUT stalled: at height %.0f the car faces %s (%s) at %s, %.0f cm ahead, normal %s, yaw %.0f roll %.0f"), Z, *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent()),
						*H.ImpactPoint.ToCompactString(), H.Distance, *H.ImpactNormal.ToCompactString(), HangoutCar->GetActorRotation().Yaw, HangoutCar->GetActorRotation().Roll);
				}
				else { UE_LOG(LogTemp, Display, TEXT("TM HANGOUT stalled: at height %.0f nothing within 5 m ahead (yaw %.0f roll %.0f pitch %.0f)"), Z, HangoutCar->GetActorRotation().Yaw, HangoutCar->GetActorRotation().Roll, HangoutCar->GetActorRotation().Pitch); }
			}
		}
	}
	const float DesiredYaw = (Steer - CarLoc).Rotation().Yaw;
	const float Delta = FMath::FindDeltaAngleDegrees(HangoutCar->GetActorRotation().Yaw, DesiredYaw);
	HangoutCar->DoSteering(FMath::Clamp(Delta / 25.f, -1.f, 1.f));
	// The garage is only ~710 cm from the Tea Shop marker, so start braking late (450 cm) and only while moving
	// forward fast: braking from a standstill engages reverse by design and would back the car out again.
	// Now the Tea Shop is ~50 m away through the gate: cruise, slow down inside 1500 cm, then creep onto the pad.
	// (Only brake while moving forward fast: braking from a standstill engages reverse by design.)
	if (Dist > (bOnRoute ? 2500.f : 1500.f))   // slow down well before the pad: arrival needs less than 25 km/h
	{
		// Speed governor (~30 km/h), and no throttle while the car is pointed well away from where it must go (sharp bends).
		const bool bTurning = FMath::Abs(Delta) > 22.f;
		HangoutCar->DoThrottle((HangoutCar->GetSpeedKmh() < (bTurning ? 12.f : 26.f)) ? 0.5f : 0.f); HangoutCar->DoBrake(0.f);
	}
	else
	{
		const bool bFast = HangoutCar->GetSpeedKmh() > 20.f;
		HangoutCar->DoThrottle(bFast ? 0.f : 0.25f);
		HangoutCar->DoBrake(bFast ? 0.5f : 0.f);
	}
}

void ATMGameMode::HangoutFinish()
{
	GetWorldTimerManager().ClearTimer(HangoutDriveTimer);
	UWorld* World = GetWorld();
	UTMHangoutSubsystem* Hang = World->GetSubsystem<UTMHangoutSubsystem>();
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0));

	FVector Target = FVector::ZeroVector;
	float Radius = 0.f;
	for (TActorIterator<ATMDestinationMarker> It(World); It; ++It) { if (It->DestinationId == TEXT("TeaShop")) { Target = It->GetActorLocation(); Radius = It->Radius; } }
	const float Dist = FVector::Dist2D(HangoutCar->GetActorLocation(), Target);
	UE_LOG(LogTemp, Display, TEXT("TM HANGOUT measured: after %.1fs the car is %.0f cm from the Tea Shop marker (radius %.0f) at %.1f km/h"), HangoutElapsed, Dist, Radius, HangoutCar->GetSpeedKmh());

	HangoutCheck(!Hang->IsHangoutActive(), "arriving near the marker slowly completes the hangout");
	HangoutCheck(Dist < Radius + 50.f, "the car really is at the destination");
	HangoutCheck(HangoutCar->GetPassenger() == nullptr && !HangoutAsvi->IsHidden(), "ASVI got out of the car and is visible again");
	const float Gap = FMath::Sqrt(HangoutCar->GetComponentsBoundingBox().ComputeSquaredDistanceToPoint(HangoutAsvi->GetActorLocation()));
	UE_LOG(LogTemp, Display, TEXT("TM HANGOUT measured: ASVI stands %.0f cm from the car body; movement mode %d (1=walking 2=nav-walking 3=falling 0=none) at %s, has controller=%d"),
		Gap, (int32)HangoutAsvi->GetCharacterMovement()->MovementMode, *HangoutAsvi->GetActorLocation().ToCompactString(), HangoutAsvi->GetController() ? 1 : 0);
	HangoutCheck(Gap > 20.f && HangoutAsvi->GetCharacterMovement()->MovementMode == MOVE_Walking, "ASVI is placed beside the car, not inside it, and can stand");

	const FTMRelationship R = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
	UE_LOG(LogTemp, Display, TEXT("TM HANGOUT measured: friendship %d -> %d, trust %d, familiarity %d"), HangoutFriendBefore, R.Friendship, R.Trust, R.Familiarity);
	HangoutCheck(R.Friendship == HangoutFriendBefore + 5, "friendship with ASVI went up by 5");
	HangoutCheck(R.SharedMissions.Contains(TEXT("Hangout_TeaShop")) && State->HasStoryFlag(TEXT("Hangout_TeaShop")), "shared hangout recorded in the relationship and story flags");
	HangoutCheck(State->CurrentSave->CurrentObjective.ToString().Contains(TEXT("Enjoy")), "objective updated after arriving");
	if (PC && PC->GetHudWidget())
	{
		UTMHudWidget* Hud = PC->GetHudWidget();
		HangoutCheck(Hud->IsSubtitleVisible() && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Tea is on you")) && !Hud->GetSubtitleTamil().IsEmpty(), "arrival subtitle (Tamil + English) shown");
		HangoutCheck(Hud->IsNotificationVisible() && Hud->GetNotificationText().ToString().Contains(TEXT("Friendship")), "friendship notification shown");
	}

	HangoutCar->DoThrottle(0.f); HangoutCar->DoBrake(0.f); HangoutCar->DoSteering(0.f);
	HangoutCar->ExitVehicle();
	UE_LOG(LogTemp, Display, TEXT("TM HANGOUT RESULT: %s"), bHangoutOk ? TEXT("PASS") : TEXT("FAIL"));
	GetWorldTimerManager().SetTimer(PhoneTimer, this, &ATMGameMode::RunPhoneSelfTest, 1.5f, false);
}

// ======================================================================== phone test
void ATMGameMode::PhoneCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM PHONE %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bPhoneOk &= bCond;
}

void ATMGameMode::RunPhoneSelfTest()
{
	UWorld* World = GetWorld();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	PhoneCheck(Player && PC && State, "player, controller and game state exist");
	if (!Player || !PC || !State) { UE_LOG(LogTemp, Display, TEXT("TM PHONE RESULT: FAIL")); return; }
	State->NewGame();
	UTMHudWidget* Hud = PC->GetHudWidget();

	// ---------- AJAY's phone (Pixel-style)
	UTMPhoneWidget* P = PC->OpenPhone(ETMCharacterId::Ajay);
	PhoneCheck(P && P->IsInViewport() && PC->bShowMouseCursor, "AJAY's phone opens on screen in UI mode");
	if (!P) { UE_LOG(LogTemp, Display, TEXT("TM PHONE RESULT: FAIL")); return; }
	PhoneCheck(P->GetPhoneOwner() == ETMCharacterId::Ajay && P->GetStyleName().ToString() == TEXT("Pixel-style"), "AJAY has the Pixel-style phone");
	P->RefreshClock();
	PhoneCheck(P->GetCurrentScreen() == ETMPhoneScreen::Home && P->GetStatusBarTime().ToString() == TEXT("08:00"), "home screen shows the game clock (08:00)");
	PhoneCheck(P->GetHomeMessagesLabel().ToString() == TEXT("Messages (3)"), "Messages icon shows 3 unread");

	// Contacts: exact names (naming rule) and calls
	PhoneCheck(P->GetContactCount() == 4, "AJAY has 4 contacts");
	PhoneCheck(P->GetContactName(0).ToString() == TEXT("ASVI") && P->GetContactName(1).ToString() == TEXT("AFI")
		&& P->GetContactName(2).ToString() == TEXT("Sheru Bhai") && P->GetContactName(3).ToString() == TEXT("Thaluk Pulak Thallaki Mama"), "contact names are exactly ASVI, AFI, Sheru Bhai, Thaluk Pulak Thallaki Mama");
	P->OpenScreen(ETMPhoneScreen::Contacts);
	PhoneCheck(!P->CallContact(TEXT("Afi")) && P->GetCallStatus().ToString().Contains(TEXT("no answer")), "calling AFI: no answer (her storyline is not built yet)");

	// Messages
	P->OpenScreen(ETMPhoneScreen::Messages);
	PhoneCheck(P->GetMessageRowCount() == 3 && State->GetUnreadMessageCount() == 0, "Messages lists 3 messages and marks them read");
	PhoneCheck(P->GetHomeMessagesLabel().ToString() == TEXT("Messages"), "unread badge clears after reading");

	// Notifications
	State->AddMessage(TEXT("Asvi"), FText::FromString(TEXT("Test message")));
	P->OpenScreen(ETMPhoneScreen::Notifications);
	PhoneCheck(P->GetNotificationsSummary().ToString() == TEXT("1 unread message"), "Notifications counts the new unread message");
	P->OpenScreen(ETMPhoneScreen::Messages);   // read it again

	// Calendar
	P->OpenScreen(ETMPhoneScreen::Calendar);
	PhoneCheck(P->GetCalendarSummary().ToString() == TEXT("Day 1, 08:00"), "Calendar shows Day 1, 08:00");

	// Camera + Gallery
	P->OpenScreen(ETMPhoneScreen::Camera);
	const FString Photo = P->TakePhoto();
	PhoneCheck(Photo.EndsWith(TEXT("Photo_001.png")) && State->CurrentSave->PhotoFiles.Num() == 1, "Camera records a photo (Photo_001.png)");
	PhoneCheck(P->GetCameraStatus().ToString().Contains(TEXT("Photo saved (1 total)")), "Camera shows 'Photo saved (1 total)'");
	P->OpenScreen(ETMPhoneScreen::Gallery);
	PhoneCheck(P->GetGalleryCountText().ToString() == TEXT("1 photo"), "Gallery counts 1 photo");

	// Map + waypoint on the HUD
	Player->SetActorLocation(FVector(0.f, 0.f, 120.f));   // the hangout test leaves the player on a destination
	P->OpenScreen(ETMPhoneScreen::Map);
	PhoneCheck(P->GetMapEntryCount() >= 4, "Map lists the destinations, home and the garage");
	PhoneCheck(P->SetWaypointTo(0) && State->bHasWaypoint, "tapping a map entry sets a waypoint");
	if (Hud)
	{
		Hud->Refresh();
		PhoneCheck(Hud->IsWaypointVisible() && Hud->GetWaypointText().ToString().StartsWith(TEXT("Waypoint:")) && Hud->GetWaypointText().ToString().EndsWith(TEXT(" m")), "HUD shows the waypoint and its distance");
		PhoneCheck(Hud->GetMinimap() && Hud->GetMinimap()->IsShowingWaypoint(), "the radar shows the waypoint diamond too");
		PhoneCheck(Hud->GetMinimap() && Hud->GetMinimap()->GetLoadedLineCount() > 500 && Hud->GetMinimap()->GetVisibleLineCount() > 10, "the radar has loaded the real roads and many are inside its circle at the start");
		if (UTMMinimap* Rd = Hud->GetMinimap())
		{
			UE_LOG(LogTemp, Display, TEXT("TM MAPICONS people=%d shops=%d places=%d cars=%d home=%d"), Rd->CountIcons(ETMMapIcon::Person), Rd->CountIcons(ETMMapIcon::Shop), Rd->CountIcons(ETMMapIcon::Place), Rd->CountIcons(ETMMapIcon::Car), Rd->CountIcons(ETMMapIcon::Home));
			PhoneCheck(!Rd->IsWaypointOwnPin() && !Rd->GetWaypointName().IsEmpty(), "a phone Map pick is a named yellow-diamond waypoint, not your own pin");
			PhoneCheck(Rd->AreIconsShown() && Rd->CountIcons(ETMMapIcon::Person) >= 3, "the map has icons for the people you can talk to");
			PhoneCheck(Rd->CountIcons(ETMMapIcon::Shop) >= 1, "the map has an icon for the tea stall");
			PhoneCheck(Rd->CountIcons(ETMMapIcon::Place) >= 1, "the map has icons for the hangout places");
			PhoneCheck(Rd->CountIcons(ETMMapIcon::Home) == 1 && Rd->CountVisibleIcons(ETMMapIcon::Home) == 1, "the home icon is on the radar when the player is at the safehouse");
			bool bNoPlayer = true;
			for (const FTMMapIcon& I : Rd->GetIcons()) { if (I.Kind == ETMMapIcon::Person && I.Label == Player->NpcName.ToString() && Player->NpcName.ToString().Len() > 0) { bNoPlayer = false; } }
			PhoneCheck(bNoPlayer, "the player is not drawn as a person icon");
		}
	}
	P->ClearWaypoint();
	if (Hud) { Hud->Refresh(); PhoneCheck(!Hud->IsWaypointVisible() && Hud->GetMinimap() && !Hud->GetMinimap()->IsShowingWaypoint(), "clearing the waypoint hides it on the HUD and the radar"); }

	// Full-screen map (M key)
	PC->ToggleMap();   // the phone is still open: the map must not open over it
	PhoneCheck(!PC->GetFullMap() || !PC->GetFullMap()->IsInViewport(), "the map does not open over the phone");
	P->ClosePhone();
	PC->ToggleMap();
	UTMFullMapWidget* FM = PC->GetFullMap();
	PhoneCheck(FM && FM->IsInViewport() && PC->bShowMouseCursor, "M opens the full-screen map in UI mode");
	if (FM && FM->GetMapView())
	{
		UTMMinimap* MV = FM->GetMapView();
		PhoneCheck(MV->bFullscreen && FMath::IsNearlyEqual(MV->GetViewRadiusCm(), UTMMinimap::DefaultFullRadiusCm) && MV->GetVisibleLineCount() > 10, "the map starts centred on the player with roads in view");
		MV->ZoomBy(3.f);
		const float Zin = MV->GetViewRadiusCm();
		MV->ZoomBy(-6.f);
		PhoneCheck(Zin < UTMMinimap::DefaultFullRadiusCm && MV->GetViewRadiusCm() > UTMMinimap::DefaultFullRadiusCm, "the wheel zooms in and out");
		MV->ZoomBy(100.f);
		PhoneCheck(FMath::IsNearlyEqual(MV->GetViewRadiusCm(), UTMMinimap::MinFullRadiusCm), "zoom stops at the closest limit");
		MV->ZoomBy(-100.f);
		PhoneCheck(FMath::IsNearlyEqual(MV->GetViewRadiusCm(), UTMMinimap::MaxFullRadiusCm), "zoom stops at the widest limit");
		MV->PanWorld(FVector2D(1000.f, -500.f));
		PhoneCheck(MV->GetPanCm().Equals(FVector2D(1000.f, -500.f)), "dragging pans the view");
		MV->ResetView();
		PhoneCheck(MV->GetPanCm().IsNearlyZero() && FMath::IsNearlyEqual(MV->GetViewRadiusCm(), UTMMinimap::DefaultFullRadiusCm), "double-click re-centres and resets the zoom");
		PhoneCheck(MV->AreIconsShown() && FM->GetIconsLabel().ToString() == TEXT("Icons: ON"), "the full map shows icons by default");
		FM->ToggleIcons();
		PhoneCheck(!MV->AreIconsShown() && Hud && Hud->GetMinimap() && !Hud->GetMinimap()->AreIconsShown() && FM->GetIconsLabel().ToString() == TEXT("Icons: OFF"), "the Icons button hides them on the map and on the radar (one switch)");
		FM->ToggleIcons();
		PhoneCheck(MV->AreIconsShown(), "and shows them again");
		MV->SetMapWaypoint(FVector2D(5000.f, 6000.f));
		PhoneCheck(State->bHasWaypoint && State->WaypointName.ToString() == TEXT("Map marker") && FMath::IsNearlyEqual(State->WaypointLocation.X, 5000.f) && !FM->GetInfoText().IsEmpty(), "clicking the map sets a 'Map marker' waypoint");
		PhoneCheck(MV->IsWaypointOwnPin() && MV->GetWaypointName() == TEXT("Map marker"), "a click on the map makes your own pin (cyan ring), named 'Map marker'");
		MV->ClearMapWaypoint();
		PhoneCheck(!State->bHasWaypoint && MV->GetWaypointName().IsEmpty() && !MV->IsWaypointOwnPin(), "right-click clears the waypoint");
	}
	PC->ToggleMap();
	PhoneCheck(!PC->GetFullMap()->IsInViewport() && !PC->bShowMouseCursor, "M again closes the map and returns to the game");
	P = PC->OpenPhone(ETMCharacterId::Ajay);   // the phone tests below carry on with the phone open
	if (!P) { UE_LOG(LogTemp, Display, TEXT("TM PHONE RESULT: FAIL")); return; }

	// Music (placeholder) and Settings
	P->OpenScreen(ETMPhoneScreen::Music);
	PhoneCheck(P->GetMusicText().ToString().Contains(TEXT("No music")), "Music honestly says there is no music yet");
	P->OpenScreen(ETMPhoneScreen::Settings);
	P->ToggleTamilSubtitles();
	PhoneCheck(!State->bShowTamilSubtitles && P->GetSettingsTamilLabel().ToString() == TEXT("Tamil subtitles: OFF"), "Settings can switch Tamil subtitles off");
	if (Hud)
	{
		Hud->ShowSubtitle(FText::FromString(TEXT("ASVI")), FText::FromString(TEXT("tamil-line")), FText::FromString(TEXT("english-line")), 2.f);
		PhoneCheck(Hud->GetSubtitleTamil().IsEmpty() && Hud->GetSubtitleEnglish().ToString() == TEXT("english-line"), "with Tamil off the HUD shows only the English subtitle");
	}
	P->ToggleTamilSubtitles();
	PhoneCheck(State->bShowTamilSubtitles, "Tamil subtitles switched back on");
	PhoneCheck(P->GetSettingsVoiceLabel().ToString() == TEXT("Voices: ON") && P->GetSettingsVolumeLabel().ToString() == TEXT("Voice volume: 100%"), "Settings shows Voices ON at 100%");
	P->ToggleVoices();
	PhoneCheck(!State->bVoiceEnabled && P->GetSettingsVoiceLabel().ToString() == TEXT("Voices: OFF"), "Settings can switch the voices off");
	P->ToggleVoices();
	P->CycleVoiceVolume();
	PhoneCheck(FMath::IsNearlyEqual(State->VoiceVolume, 0.75f) && P->GetSettingsVolumeLabel().ToString() == TEXT("Voice volume: 75%"), "the volume steps down to 75%");
	P->CycleVoiceVolume(); P->CycleVoiceVolume(); P->CycleVoiceVolume();
	PhoneCheck(FMath::IsNearlyEqual(State->VoiceVolume, 1.0f) && State->bVoiceEnabled, "the volume wraps from 25% back to 100%, voices on again");
	// the settings are saved to their own file and come back after a restart (a restart is simulated by resetting the values and reloading)
	{
		PhoneCheck(State->SettingsSlot == TEXT("TMSettings_Test"), "the test uses its own settings file, not the player's");
		P->ToggleVoices();   // voices off (saved by the button)
		P->CycleVoiceVolume();   // 75%
		P->ToggleEnglishSubtitles();   // English off
		State->bShowMapIcons = false; State->bShowTamilSubtitles = false;
		PhoneCheck(State->SaveSettings(), "the settings file is written");
		State->bVoiceEnabled = true; State->VoiceVolume = 1.f; State->bShowEnglishSubtitles = true; State->bShowMapIcons = true; State->bShowTamilSubtitles = true;   // "a fresh start"
		PhoneCheck(State->LoadSettings(), "the settings file is read back");
		PhoneCheck(!State->bVoiceEnabled && FMath::IsNearlyEqual(State->VoiceVolume, 0.75f) && !State->bShowEnglishSubtitles && !State->bShowMapIcons && !State->bShowTamilSubtitles, "all five settings come back as they were left");
		State->bVoiceEnabled = true; State->VoiceVolume = 1.f; State->bShowEnglishSubtitles = true; State->bShowMapIcons = true; State->bShowTamilSubtitles = true;
		State->SaveSettings();
	}

	// Navigation
	P->GoHome();
	PhoneCheck(P->GetCurrentScreen() == ETMPhoneScreen::Home, "Home button returns to the home screen");
	P->OpenScreen(ETMPhoneScreen::Map);
	P->GoBackOrClose();
	PhoneCheck(P->GetCurrentScreen() == ETMPhoneScreen::Home && P->IsInViewport(), "Back from an app goes home and keeps the phone open");
	P->GoBackOrClose();
	PhoneCheck(!P->IsInViewport() && !PC->bShowMouseCursor, "Back from home closes the phone and returns to gameplay");
	PC->TogglePhone(ETMCharacterId::Ajay);
	PhoneCheck(PC->GetPhone() && PC->GetPhone()->IsInViewport(), "the phone key opens it again");
	PC->TogglePhone(ETMCharacterId::Ajay);
	PhoneCheck(!PC->GetPhone()->IsInViewport(), "and closes it");

	// ---------- Calling ASVI opens the hangout menu
	P = PC->OpenPhone(ETMCharacterId::Ajay);
	P->OpenScreen(ETMPhoneScreen::Contacts);
	PhoneCheck(P->CallContact(TEXT("Asvi")), "calling ASVI connects");
	PhoneCheck(!P->IsInViewport() && PC->GetHangoutMenu() && PC->GetHangoutMenu()->IsInViewport() && PC->GetHangoutMenu()->GetShownDestinationCount() == 3, "the phone closes and the hangout destination menu opens");
	if (Hud) { PhoneCheck(Hud->IsSubtitleVisible() && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Hello Ajay")) && !Hud->GetSubtitleTamil().IsEmpty(), "ASVI answers with a Tamil line and English subtitle"); }
	PC->GetHangoutMenu()->CloseMenu();

	// ---------- ASVI's phone (Realme-style) looks and behaves differently
	UTMPhoneWidget* PA = PC->OpenPhone(ETMCharacterId::Asvi);
	PhoneCheck(PA && PA->GetPhoneOwner() == ETMCharacterId::Asvi && PA->GetStyleName().ToString() == TEXT("Realme-style"), "ASVI has the Realme-style phone");
	if (PA)
	{
		const FLinearColor AjayScreen = FLinearColor(0.96f, 0.97f, 0.99f), AsviScreen = PA->GetScreenColor();
		PhoneCheck(AsviScreen.GetLuminance() < 0.2f && AjayScreen.GetLuminance() > 0.8f, "AJAY's phone is light, ASVI's is dark");
		PhoneCheck(PA->GetContactCount() == 2 && PA->GetContactName(0).ToString() == TEXT("AJAY") && PA->GetContactName(1).ToString() == TEXT("AFI"), "ASVI's contacts are AJAY and AFI");
		PhoneCheck(!PA->CallContact(TEXT("Ajay")), "ASVI calling AJAY: no answer (not built)");
		PA->ClosePhone();
	}
	State->NewGame();
	UE_LOG(LogTemp, Display, TEXT("TM PHONE RESULT: %s"), bPhoneOk ? TEXT("PASS") : TEXT("FAIL"));
	GetWorldTimerManager().SetTimer(MissionTimer, this, &ATMGameMode::RunMissionSelfTest, 1.5f, false);
}

// ======================================================================== mission test (Chapter 1)
void ATMGameMode::MissionCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM MISSION %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bMissionOk &= bCond;
}

namespace
{
	void PlacePlayer(ATMCharacter* P, const FVector& L, float Yaw)
	{
		P->SetActorLocationAndRotation(L, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::ResetPhysics);
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(0.f, Yaw, 0.f)); }
	}

	// The real-map positions are not hard-coded in the tests: they are looked up from the placed actors.
	ATMCharacter* FindNpc(UWorld* W, FName Id)
	{
		for (TActorIterator<ATMCharacter> It(W); It; ++It) { if (It->NpcId == Id) { return *It; } }
		return nullptr;
	}
	FVector MarkerLoc(UWorld* W, FName Id)
	{
		for (TActorIterator<ATMDestinationMarker> It(W); It; ++It) { if (It->DestinationId == Id) { return It->GetActorLocation(); } }
		return FVector::ZeroVector;
	}
	FVector ActorLocOf(const AActor* A) { return A ? A->GetActorLocation() : FVector::ZeroVector; }
	/** Puts the player Dist cm from Target in direction Dir (2D), facing Target. */
	void StandNear(ATMCharacter* P, const FVector& Target, const FVector& Dir, float Dist)
	{
		const FVector D = Dir.GetSafeNormal2D();
		FVector L = Target + D * Dist; L.Z = 95.f;
		PlacePlayer(P, L, (-D).Rotation().Yaw);
	}
}

void ATMGameMode::RunMissionSelfTest()
{
	UWorld* World = GetWorld();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	UTMMissionSubsystem* Mis = World->GetSubsystem<UTMMissionSubsystem>();
	UTMHangoutSubsystem* Hang = World->GetSubsystem<UTMHangoutSubsystem>();
	MissionCheck(Player && PC && State && Mis && Hang, "player, controller, game state, mission and hangout systems exist");
	if (!Player || !PC || !State || !Mis || !Hang) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	UTMHudWidget* Hud = PC->GetHudWidget();
	auto Pump = [Mis]() { Mis->Evaluate(); Mis->Evaluate(); };   // first pass begins a step, second completes it

	MissionCheck(Mis->WasLoaded() && Mis->GetMissionCount() == 47, "chapters 1 to 9 data loaded: 47 missions (45 + Afi Tailors and The Survey Office)");
	MissionCheck(Mis->GetStepCount(TEXT("M1_01")) == 3 && Mis->GetStepCount(TEXT("M1_02")) == 3 && Mis->GetStepCount(TEXT("M1_03")) == 2
		&& Mis->GetStepCount(TEXT("M1_04")) == 3 && Mis->GetStepCount(TEXT("M1_05")) == 1, "step counts 3,3,2,3,1");
	MissionCheck(Mis->GetMissionTitle(TEXT("M1_01")).ToString() == TEXT("Oru Nalla Kaalai") && Mis->GetMissionTitle(TEXT("M1_05")).ToString() == TEXT("Garage Day"), "mission titles");

	State->NewGame();
	MissionCheck(Mis->GetActiveMissionId().IsNone(), "no mission is active on a fresh game");
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")), "without a mission an NPC still has her idle line");
	Mis->SkipScene();
	MissionCheck(!State->HasStoryFlag(TEXT("Talked_Rahmath")), "the idle line does not set the mission flag");
	MissionCheck(!Mis->TalkTo(TEXT("Nobody")), "an unknown NPC has nothing to say");

	// ---------- M1_01 Oru Nalla Kaalai
	MissionCheck(Mis->StartMission(TEXT("M1_01")) && Mis->GetActiveMissionId() == TEXT("M1_01"), "M1_01 starts and is the active mission");
	Pump();
	MissionCheck(Mis->GetCurrentStepText().ToString().StartsWith(TEXT("Open your phone")) && State->CurrentSave->CurrentObjective.EqualTo(Mis->GetCurrentStepText()), "step 1 sets the HUD objective: open your phone");
	if (Hud) { Hud->Refresh(); MissionCheck(Hud->IsNotificationVisible() && Hud->GetNotificationText().ToString().Contains(TEXT("Press P")), "a hint is shown for the first step"); }
	MissionCheck(Mis->GetStepIndex(TEXT("M1_01")) == 0, "the step does not complete by itself");
	UTMPhoneWidget* P = PC->OpenPhone(ETMCharacterId::Ajay);
	P->OpenScreen(ETMPhoneScreen::Messages);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_01")) == 1, "reading messages on the phone completes step 1");
	P->ClosePhone();
	MissionCheck(State->bHasWaypoint && State->WaypointName.ToString() == TEXT("Your wardrobe"), "step 2 puts a waypoint on AJAY's wardrobe");
	State->StepClothing(ETMCharacterId::Ajay, TEXT("Top"), 1);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_01")) == 2 && State->bHasWaypoint && State->WaypointName.ToString() == TEXT("ASVI"), "changing clothes completes step 2; waypoint moves to ASVI");
	bool bPadShown = false, bPadHiddenElsewhere = true;
	for (TActorIterator<ATMDestinationMarker> It(World); It; ++It) { if (It->DestinationId == TEXT("M_AsviMeet")) { bPadShown = !It->IsHidden(); } if (It->DestinationId == TEXT("M_GarageParking")) { bPadHiddenElsewhere = It->IsHidden(); } }
	MissionCheck(bPadShown && bPadHiddenElsewhere, "only the pad for the current step is visible (ASVI's pad yes, garage pad no)");
	PlacePlayer(Player, FVector(600.f, 330.f, 95.f), 90.f);
	Pump();
	MissionCheck(Mis->IsScenePlaying() && Hud && Hud->IsSubtitleVisible() && Hud->GetSubtitleSpeaker().ToString() == TEXT("ASVI") && !Hud->GetSubtitleTamil().IsEmpty(), "meeting ASVI plays her morning scene (Tamil + English)");
	MissionCheck(Mis->IsMissionCompleted(TEXT("M1_01")) && State->CurrentSave->Money == 550 && Mis->GetActiveMissionId() == TEXT("M1_02"), "M1_01 complete: Rs. 50 reward, M1_02 starts");
	Mis->SkipScene();

	// ---------- M1_02 Tea Time
	Pump();
	MissionCheck(Mis->GetCurrentStepText().ToString().StartsWith(TEXT("Walk to the Tea Shop")) && State->WaypointName.ToString() == TEXT("Tea Shop"), "M1_02 sends you to the Tea Shop with a waypoint");
	// The hangout test left the car at the Tea Shop; in the story it is in the garage, so put it back (a car next to an NPC wins the "nearest target" choice).
	if (HangoutCar) { HangoutCar->SetActorTransform(FTransform(FRotator(0.f, -90.f, 0.f), FVector(-250.f, 260.f, 40.f)), false, nullptr, ETeleportType::TeleportPhysics); }
	ATMCharacter* RahmathNpc = FindNpc(World, TEXT("Rahmath"));
	ATMCharacter* SheruNpc = FindNpc(World, TEXT("Sheru"));
	ATMCharacter* MamaNpc = FindNpc(World, TEXT("Mama"));
	MissionCheck(RahmathNpc && SheruNpc && MamaNpc, "Modi, Sheru Bhai and Mama are placed on the real map");
	if (!RahmathNpc || !SheruNpc || !MamaNpc) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	PlacePlayer(Player, MarkerLoc(World, TEXT("TeaShop")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_02")) == 1, "reaching the Tea Shop completes step 1");
	StandNear(Player, RahmathNpc->GetActorLocation(), RahmathNpc->GetActorForwardVector(), 130.f);
	ATMCharacter* Talker = Player->FindTalker();
	MissionCheck(Talker && Talker->NpcId == TEXT("Rahmath") && Player->GetInteractionPrompt().ToString() == TEXT("Talk to Modi"), "Modi is found and the prompt reads 'Talk to Modi'");
	MissionCheck(Player->TryInteract() && Mis->IsScenePlaying() && Hud && Hud->GetSubtitleSpeaker().ToString() == TEXT("Modi"), "talking to her plays the tea scene");
	Mis->SkipScene();
	MissionCheck(State->HasStoryFlag(TEXT("Talked_Rahmath")), "the scene sets Talked_Rahmath");
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_02")) == 2, "step 2 (talk to Modi) complete");
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("order at the counter")), "talking again gives her idle line (pointing to the counter), not the scene again");
	Mis->SkipScene();
	StandNear(Player, SheruNpc->GetActorLocation(), SheruNpc->GetActorForwardVector(), 130.f);
	UE_LOG(LogTemp, Display, TEXT("TM MISSION debug: at Sheru, prompt='%s' talker=%s interactable=%s vehicle=%s companion=%s"), *Player->GetInteractionPrompt().ToString(),
		Player->FindTalker() ? *Player->FindTalker()->NpcId.ToString() : TEXT("none"), Player->FindInteractable() ? *Player->FindInteractable()->GetName() : TEXT("none"),
		Player->FindVehicle() ? *Player->FindVehicle()->GetName() : TEXT("none"), Player->FindCompanion() ? *Player->FindCompanion()->GetName() : TEXT("none"));
	MissionCheck(Player->FindTalker() && Player->FindTalker()->NpcId == TEXT("Sheru") && Player->TryInteract(), "Sheru Bhai can be talked to");
	Mis->SkipScene();
	Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M1_02")) && State->CurrentSave->Money == 650 && Mis->GetActiveMissionId() == TEXT("M1_03"), "M1_02 complete: Rs. 100 reward, M1_03 starts");
	MissionCheck(State->CurrentSave->Messages.Last().Text.ToString().Contains(TEXT("Mama needs us")), "M1_03 sends ASVI's text message");

	// ---------- M1_03 Oru Ride (start the ride; the car is teleported onto the field pad, phase B checks the arrival)
	MissionCheck(Hang->GetDestinations().Num() == 4, "the hangout menu now lists Thaluk Mama's field (4 destinations)");
	Pump();
	MissionCheck(State->WaypointName.ToString() == TEXT("ASVI"), "step 1 points at ASVI");
	for (TActorIterator<ATMCharacter> It(World); It; ++It) { if (*It != Player && It->CharacterId == ETMCharacterId::Asvi && It->NpcId.IsNone()) { HangoutAsvi = *It; } }
	MissionCheck(HangoutAsvi && HangoutCar, "ASVI and the car are available for the ride");
	if (!HangoutAsvi || !HangoutCar) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	HangoutAsvi->SetActorLocationAndRotation(FVector(680.f, 350.f, 92.f), FRotator(0.f, -90.f, 0.f), false, nullptr, ETeleportType::ResetPhysics);
	HangoutAsvi->SetActorHiddenInGame(false);
	HangoutCar->SetActorTransform(FTransform(FRotator(0.f, -90.f, 0.f), FVector(-250.f, 260.f, 40.f)), false, nullptr, ETeleportType::TeleportPhysics);
	PlacePlayer(Player, FVector(540.f, 170.f, 95.f), 90.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_03")) == 1, "standing next to ASVI completes step 1");
	FText Err;
	MissionCheck(Hang->BeginHangout(TEXT("MamaField"), Player, HangoutAsvi, Err), "the ride to Thaluk Mama's field can be started");
	HangoutCar->SetActorTransform(FTransform(FRotator(0.f, 0.f, 0.f), MarkerLoc(World, TEXT("MamaField")) + FVector(0.f, 0.f, 40.f)), false, nullptr, ETeleportType::TeleportPhysics);
	HangoutCar->GetMesh()->WakeAllRigidBodies();
	GetWorldTimerManager().SetTimer(MissionTimer, this, &ATMGameMode::RunMissionPhaseB, 2.5f, false);
}

void ATMGameMode::RunMissionPhaseB()
{
	UWorld* World = GetWorld();
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	UTMMissionSubsystem* Mis = World->GetSubsystem<UTMMissionSubsystem>();
	UTMHangoutSubsystem* Hang = World->GetSubsystem<UTMHangoutSubsystem>();
	UTMHudWidget* Hud = PC ? PC->GetHudWidget() : nullptr;
	auto Pump = [Mis]() { Mis->Evaluate(); Mis->Evaluate(); };

	MissionCheck(!Hang->IsHangoutActive() && State->HasStoryFlag(TEXT("Hangout_MamaField")), "the car reached the field pad and the hangout completed");
	Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M1_03")) && State->CurrentSave->Money == 800 && Mis->GetActiveMissionId() == TEXT("M1_04"), "M1_03 complete: Rs. 150 reward, M1_04 starts");
	MissionCheck(State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).SharedMissions.Contains(TEXT("M1_03")), "M1_03 is recorded as a shared mission with ASVI");

	HangoutCar->ExitVehicle();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	MissionCheck(Player != nullptr, "AJAY is on foot at the field");
	if (!Player) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }

	// ---------- M1_04 The Stake
	Pump();
	ATMCharacter* MamaNpc = FindNpc(World, TEXT("Mama"));
	ATMSurveyStake* StakeActor = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It) { if (It->ActorHasTag(TEXT("SurveyStake"))) { StakeActor = *It; } }
	MissionCheck(MamaNpc && StakeActor, "Mama and the survey stake are placed on the real farmland");
	if (!MamaNpc || !StakeActor) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	const FVector AwayFromMama = (StakeActor->GetActorLocation() - MamaNpc->GetActorLocation()).GetSafeNormal2D();   // stand on the far side of the stake
	StandNear(Player, MamaNpc->GetActorLocation(), MamaNpc->GetActorForwardVector(), 130.f);
	MissionCheck(Player->FindTalker() && Player->FindTalker()->NpcId == TEXT("Mama") && Player->TryInteract() && Hud && Hud->GetSubtitleSpeaker().ToString() == TEXT("Thaluk Pulak Thallaki Mama"), "Thaluk Pulak Thallaki Mama talks about the stake");
	Mis->SkipScene();
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_04")) == 1, "talking to Mama completes step 1");
	StandNear(Player, StakeActor->GetActorLocation(), AwayFromMama, 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Examine survey stake"), "the stake shows 'Examine survey stake'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Sri Vengai Developers")), "examining it reads 'Sri Vengai Developers' (Tamil + English)");
	Mis->SkipScene();
	MissionCheck(State->HasStoryFlag(TEXT("Stake_Examined")) && Hud && Hud->IsNotificationVisible() && Hud->GetNotificationText().ToString().Contains(TEXT("Clue")), "the clue is announced and Stake_Examined is set");
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_04")) == 2, "examining the stake completes step 2");
	UTMPhoneWidget* P = PC->OpenPhone(ETMCharacterId::Ajay);
	PlacePlayer(Player, FVector(600.f, -700.f, 95.f), 90.f);
	P->TakePhoto();
	MissionCheck(!State->HasStoryFlag(TEXT("Photo_Stake")), "a photo taken far from the stake does not count");
	StandNear(Player, StakeActor->GetActorLocation(), AwayFromMama, 150.f);
	P->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Stake")), "a photo taken next to the stake counts");
	P->ClosePhone();
	Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M1_04")) && State->HasStoryFlag(TEXT("Clue_SriVengai")) && State->CurrentSave->Money == 1000 && Mis->GetActiveMissionId() == TEXT("M1_05"), "M1_04 complete: Rs. 200, clue flag, M1_05 starts");

	// ---------- M1_05 Garage Day
	PlacePlayer(Player, FVector(-250.f, 300.f, 95.f), -90.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_05")) == 0, "walking into the garage does not finish the mission (the car must be parked there)");
	HangoutCar->SetActorTransform(FTransform(FRotator(0.f, -90.f, 0.f), FVector(-250.f, 300.f, 40.f)), false, nullptr, ETeleportType::TeleportPhysics);
	MissionCheck(HangoutCar->EnterVehicle(Player), "AJAY gets in the car in the garage");
	Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M1_05")) && State->HasStoryFlag(TEXT("Chapter1_Complete")) && State->CurrentSave->Money == 1250, "M1_05 complete: Rs. 250, Chapter1_Complete set");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M1_06"), "finishing Garage Day starts Afi Tailors (M1_06)");
	MissionCheck(State->DoesSlotExist(0), "completing the garage mission autosaved to slot 0");
	Mis->SkipScene();
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && Mis->IsMissionCompleted(TEXT("M1_05")) && State->HasStoryFlag(TEXT("Clue_SriVengai")) && State->CurrentSave->Money == 1250 && Mis->GetActiveMissionId() == TEXT("M1_06"), "after reloading the save, missions, clue flag and money are back and Afi Tailors is the active mission");
	HangoutCar->ExitVehicle();

	// ---------- M1_06 Afi Tailors and M1_07 The Survey Office (AFI and AC join the story; rewards are 0, so the money checks below do not change)
	Pump();
	ATMCharacter* AfiNpc = FindNpc(World, TEXT("Afi"));
	ATMCharacter* AcNpc = FindNpc(World, TEXT("AC"));
	MissionCheck(AfiNpc && AcNpc && MarkerLoc(World, TEXT("M_AfiShop")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_SurveyOffice")) != FVector::ZeroVector, "AFI's tailoring shop and AC's survey office are placed with their people and pads");
	if (!AfiNpc || !AcNpc) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(Mis->GetStepCount(TEXT("M1_06")) == 3 && Mis->GetStepCount(TEXT("M1_07")) == 2, "step counts 3,2");
	bool bAfiText = false;
	for (const FTMPhoneMessage& Msg : State->CurrentSave->Messages) { if (Msg.Sender == TEXT("Afi") && Msg.Text.ToString().Contains(TEXT("strange letter"))) { bAfiText = true; } }
	MissionCheck(bAfiText, "Afi texted when M1_06 started");
	MissionCheck(FVector::Dist2D(AfiNpc->GetActorLocation(), ActorLocOf(FindNpc(World, TEXT("Rahmath")))) < 3500.f, "Afi's shop is a short walk from the tea stall");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_AfiShop")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_06")) == 1, "reaching Afi's shop completes step 1");
	StandNear(Player, AfiNpc->GetActorLocation(), AfiNpc->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Afi")) && Hud && Hud->GetSubtitleSpeaker().ToString() == TEXT("AFI") && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Did something tear")), "AFI greets you at her shop");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Talked_Afi")) && Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 2, "AFI shows the Sri Vengai letter and asks what you will tell her (2 answers)");
	MissionCheck(Mis->MakeChoice(0), "you promise to stand with her");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Afi_Together")) && !State->HasStoryFlag(TEXT("Afi_Careful")) && Mis->IsMissionCompleted(TEXT("M1_06")) && State->CurrentSave->Money == 1250 && Mis->GetActiveMissionId() == TEXT("M1_07"), "M1_06 complete (no reward), Afi_Together set, M1_07 starts");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_SurveyOffice")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M1_07")) == 1, "reaching the survey office completes step 1");
	StandNear(Player, AcNpc->GetActorLocation(), AcNpc->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("AC")) && Hud && Hud->GetSubtitleSpeaker().ToString() == TEXT("AC") && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Afi called")), "AC greets you");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M1_07")) && State->HasStoryFlag(TEXT("Met_AC")) && Mis->GetActiveMissionId() == TEXT("M2_01") && State->CurrentSave->Money == 1250, "AC says SV-114 is not in the register: M1_07 complete, Met_AC set, Chapter 2 starts");
	MissionCheck(State->DoesSlotExist(0), "M1_07 autosaved to slot 0");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && Mis->IsMissionCompleted(TEXT("M1_07")) && State->HasStoryFlag(TEXT("Afi_Together")) && State->HasStoryFlag(TEXT("Met_AC")) && State->CurrentSave->Money == 1250 && Mis->GetActiveMissionId() == TEXT("M2_01"), "after reloading the save, AFI's answer, Met_AC and Chapter 2 are back");
	MissionCheck(Mis->TalkTo(TEXT("Afi")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("stitched kurtas")), "while M2_01 is active AFI talks about the festival kurtas");
	Mis->SkipScene();
	MissionCheck(Mis->TalkTo(TEXT("Afi")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Cloth does not stitch itself")), "after that she has her usual idle line");
	Mis->SkipScene();

	// ======================= Chapter 2: Namma Ooru (festival, cricket, water, forged notice, Murugesan)
	auto Score = [State](const TCHAR* N) { return State->CurrentSave->StoryScores.FindRef(FName(N)); };
	Pump();
	ATMCharacter* RahmathC2 = FindNpc(World, TEXT("Rahmath"));
	ATMCharacter* Karthik = FindNpc(World, TEXT("Karthik"));
	ATMCharacter* Selvam = FindNpc(World, TEXT("Selvam"));
	ATMCharacter* Murugesan = FindNpc(World, TEXT("Murugesan"));
	ATMSurveyStake* NoticeBoard = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It) { if (It->ActorHasTag(TEXT("ForgedNotice"))) { NoticeBoard = *It; } }
	MissionCheck(RahmathC2 && Karthik && Selvam && Murugesan && NoticeBoard, "Captain Dhoni, Clerk Munisaami, Aadithya and the forged notice board are placed on the real map");
	if (!RahmathC2 || !Karthik || !Selvam || !Murugesan || !NoticeBoard) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(Mis->GetStepCount(TEXT("M2_01")) == 3 && Mis->GetStepCount(TEXT("M2_02")) == 3 && Mis->GetStepCount(TEXT("M2_03")) == 3
		&& Mis->GetStepCount(TEXT("M2_04")) == 3 && Mis->GetStepCount(TEXT("M2_05")) == 5 && Mis->GetStepCount(TEXT("M2_06")) == 2
		&& Mis->GetStepCount(TEXT("M2_07")) == 3, "Chapter 2 step counts 3,3,3,3,5,2,3");
	ATMSurveyStake* OldPapers = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It) { if (It->ActorHasTag(TEXT("OldPapers"))) { OldPapers = *It; } }
	ATMCharacter* MamaC2 = FindNpc(World, TEXT("Mama"));
	MissionCheck(OldPapers && MamaC2, "Mama's old land papers are placed next to his hut");
	if (!OldPapers || !MamaC2) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(MarkerLoc(World, TEXT("M_OldBusStand")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_TempleGate")) != FVector::ZeroVector
		&& MarkerLoc(World, TEXT("M_CricketGround")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_PumpHouse")) != FVector::ZeroVector, "the four Chapter 2 mission pads exist");

	// ---------- M2_01 Festival Ready
	MissionCheck(Mis->GetCurrentStepText().ToString().StartsWith(TEXT("Talk to Modi")), "M2_01 starts by talking to Modi");
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("festival")), "Modi talks about the temple festival");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Festival_Briefed")) && Mis->GetStepIndex(TEXT("M2_01")) == 1, "the festival briefing completes step 1");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_OldBusStand")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_01")) == 2, "reaching the Old Bus Stand completes step 2 (lights collected)");
	Mis->SkipScene();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_TempleGate")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	Mis->SkipScene();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M2_01")) && State->CurrentSave->Money == 1350 && Mis->GetActiveMissionId() == TEXT("M2_02"), "M2_01 complete: Rs. 100 reward, M2_02 starts");
	MissionCheck(State->OwnsClothing(TEXT("Ajay_GreyTShirt")) && State->OwnsClothing(TEXT("Asvi_Shorts")) && State->OwnsClothing(TEXT("Ajay_Shorts")), "M2_01 also unlocks new clothes (grey T-shirt, shorts) in the wardrobe");

	// ---------- M2_02 Cricket at Dusk (a decision)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_CricketGround")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_02")) == 1 && !Mis->IsChoicePending(), "reaching the cricket ground completes step 1; no decision yet");
	StandNear(Player, Karthik->GetActorLocation(), Karthik->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Karthik")), "Captain Dhoni explains the match");
	Pump();
	MissionCheck(!Mis->IsChoicePending(), "the decision waits until the conversation is over");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_02")) == 2 && Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 2 && PC->bShowMouseCursor, "the cricket decision appears with 2 answers and the mouse cursor");
	MissionCheck(!Mis->MakeChoice(7) && !Mis->MakeChoice(-1) && Mis->IsChoicePending(), "an invalid answer is refused");
	MissionCheck(Mis->MakeChoice(1) && !Mis->IsChoicePending() && !PC->bShowMouseCursor, "answer 2 (ask Sheru to have a word) is accepted and the decision closes");
	MissionCheck(State->HasStoryFlag(TEXT("Cricket_Rigged")) && !State->HasStoryFlag(TEXT("Cricket_Fair")) && Score(TEXT("Loyalty")) == 1 && Score(TEXT("Profit")) == 1, "its flag and scores (Loyalty +1, Profit +1) are recorded");
	Pump();
	MissionCheck(!Mis->IsMissionCompleted(TEXT("M2_02")), "the mission waits for the answer's scene to finish");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M2_02")) && State->HasStoryFlag(TEXT("Cricket_Played")) && State->CurrentSave->Money == 1500 && Mis->GetActiveMissionId() == TEXT("M2_03"), "M2_02 complete: Rs. 150 reward, M2_03 starts");

	// ---------- M2_03 Dry Taps (three answers)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_PumpHouse")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_03")) == 1, "reaching the pump house completes step 1");
	StandNear(Player, Selvam->GetActorLocation(), Selvam->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Selvam")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("company")), "Clerk Munisaami says the valve is locked on the company's order");
	Mis->SkipScene(); Pump(); Pump();
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the water decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(0) && State->HasStoryFlag(TEXT("Water_Rallied")) && Score(TEXT("Community")) == 2, "answer 1 (rally the neighbours): Community +2");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M2_03")) && State->HasStoryFlag(TEXT("Water_Dispute_Handled")) && State->CurrentSave->Money == 1650 && Mis->GetActiveMissionId() == TEXT("M2_04"), "M2_03 complete: Rs. 150 reward, M2_04 starts");

	// ---------- M2_04 The Notice (examine, photograph, show Rahmath)
	Pump();
	MissionCheck(Mis->TalkTo(TEXT("AC")) && Hud && Hud->GetSubtitleSpeaker().ToString() == TEXT("AC") && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("serial number")), "AC has looked at the notice's serial number (optional talk while M2_04 is active)");
	Mis->SkipScene(); Pump();
	const FVector NoticeAway = FVector(0.f, 1.f, 0.f);
	StandNear(Player, NoticeBoard->GetActorLocation(), NoticeAway, 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Read the notice"), "the board shows 'Read the notice'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("214/B")), "reading it shows Survey 214/B");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Notice_Read")) && Mis->GetStepIndex(TEXT("M2_04")) == 1, "reading the notice completes step 1");
	UTMPhoneWidget* P2 = PC->OpenPhone(ETMCharacterId::Ajay);
	PlacePlayer(Player, FVector(600.f, -700.f, 95.f), 90.f);
	P2->TakePhoto();
	MissionCheck(!State->HasStoryFlag(TEXT("Photo_Notice")), "a photo taken far from the notice does not count");
	StandNear(Player, NoticeBoard->GetActorLocation(), NoticeAway, 150.f);
	P2->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Notice")), "a photo taken next to the notice counts (Photo_Notice)");
	P2->ClosePhone();
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_04")) == 2, "photographing the notice completes step 2");
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("214/B")), "Modi recognises Survey 214/B as Mama's field");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M2_04")) && State->HasStoryFlag(TEXT("Clue_ForgedNotice")) && State->CurrentSave->Money == 1850 && Mis->GetActiveMissionId() == TEXT("M2_05"), "M2_04 complete: Rs. 200, Clue_ForgedNotice, M2_05 starts");

	// ---------- M2_05 Mama Knows (a second ride to Mama's field, then his old papers)
	Pump();
	MissionCheck(!State->HasStoryFlag(TEXT("Hangout_MamaField")), "M2_05 clears the old Chapter 1 ride flag, so the ride to Mama's field has to be done again");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_AsviMeet")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_05")) == 1, "going home to ASVI completes step 1 of M2_05");
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_05")) == 1, "the ride step does not complete by itself from the earlier ride");
	State->SetStoryFlag(TEXT("Hangout_MamaField"));   // stands in for the finished car ride (the real ride is tested in M1_03)
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_05")) == 2, "arriving at Mama's field (Hangout_MamaField) completes step 2");
	StandNear(Player, MamaC2->GetActorLocation(), MamaC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Mama")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("notice")), "Thaluk Mama talks about the notice that never reached him");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Talked_Mama_Notice")) && Mis->GetStepIndex(TEXT("M2_05")) == 3, "talking to Mama completes step 3");
	StandNear(Player, OldPapers->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Read the old land papers"), "the papers show 'Read the old land papers'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("patta")), "reading them shows the old patta");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Papers_Read")) && Mis->GetStepIndex(TEXT("M2_05")) == 4, "reading the papers completes step 4");
	UTMPhoneWidget* P3 = PC->OpenPhone(ETMCharacterId::Ajay);
	PlacePlayer(Player, FVector(600.f, -700.f, 95.f), 90.f);
	P3->TakePhoto();
	MissionCheck(!State->HasStoryFlag(TEXT("Photo_Papers")), "a photo taken far from the papers does not count");
	StandNear(Player, OldPapers->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	P3->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Papers")), "a photo taken next to the papers counts (Photo_Papers)");
	P3->ClosePhone();
	Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M2_05")) && State->HasStoryFlag(TEXT("Clue_OldPapers")) && State->CurrentSave->Money == 2000 && Mis->GetActiveMissionId() == TEXT("M2_06"), "M2_05 complete: Rs. 150, Clue_OldPapers, M2_06 starts");
	MissionCheck(State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).SharedMissions.Contains(TEXT("M2_05")), "M2_05 is recorded as a shared mission with ASVI");

	// ---------- M2_06 The Town Remembers (people react to the earlier decisions)
	Pump();
	StandNear(Player, Karthik->GetActorLocation(), Karthik->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Karthik")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("glaring")), "Dhoni reacts to the rigged match (Cricket_Rigged): the other village is glaring");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Talked_Karthik_Again")) && Mis->GetStepIndex(TEXT("M2_06")) == 1, "talking to Dhoni completes step 1");
	StandNear(Player, Selvam->GetActorLocation(), Selvam->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Selvam")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("water has been coming")), "Munisaami reacts to the neighbours' rally (Water_Rallied): the water is flowing");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M2_06")) && State->HasStoryFlag(TEXT("Town_Reacted")) && State->CurrentSave->Money == 2100 && Mis->GetActiveMissionId() == TEXT("M2_07"), "M2_06 complete: Rs. 100, Town_Reacted, M2_07 starts");

	// ---------- M2_07 Namma Ooru (festival night)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_TempleGate")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M2_07")) == 1 && Mis->IsScenePlaying(), "arriving at the festival plays the night scene");
	Mis->SkipScene();
	StandNear(Player, Murugesan->GetActorLocation(), Murugesan->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Murugesan")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Sri Vengai")), "Aadithya introduces himself as Sri Vengai's agent and offers an envelope");
	Mis->SkipScene(); Pump(); Pump();
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the final decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(1) && State->HasStoryFlag(TEXT("Murugesan_Recorded")) && State->HasStoryFlag(TEXT("Clue_OldPapers")) && State->HasStoryFlag(TEXT("Town_Reacted")) && Score(TEXT("Law")) == 2 && Score(TEXT("Truth")) == 1, "answer 2 (record him): Law +2, Truth +1");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M2_07")) && State->HasStoryFlag(TEXT("Chapter2_Complete")) && State->CurrentSave->Money == 2400, "M2_07 complete: Rs. 300, Chapter2_Complete set");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M3_01") && State->DoesSlotExist(0), "finishing Chapter 2 starts Chapter 3 (M3_01 The Night Bus) and autosaves");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter2_Complete")) && State->HasStoryFlag(TEXT("Cricket_Rigged")) && State->HasStoryFlag(TEXT("Water_Rallied"))
		&& State->HasStoryFlag(TEXT("Murugesan_Recorded")) && Score(TEXT("Community")) == 2 && Score(TEXT("Law")) == 2 && Score(TEXT("Loyalty")) == 1 && State->CurrentSave->Money == 2400, "after reloading, every Chapter 2 decision, score and the money are back");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M3_01"), "the reloaded save continues with M3_01 active");

	// ======================= Chapter 3: Madurai Nights (night bus, showroom, theatre, chase, morning edition)
	Pump();
	ATMCharacter* Priya = FindNpc(World, TEXT("Priya"));
	ATMCharacter* Raghavan = FindNpc(World, TEXT("Raghavan"));
	ATMCharacter* Balan = FindNpc(World, TEXT("Balan"));
	ATMCharacter* PriyaSafe = FindNpc(World, TEXT("PriyaSafe"));
	ATMSurveyStake* Ledger = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It) { if (It->ActorHasTag(TEXT("ShowroomLedger"))) { Ledger = *It; } }
	MissionCheck(Priya && Raghavan && Balan && PriyaSafe && Ledger, "Kaviya, Vishwa, Balan, Kaviya at the safehouse and the dispatch ledger are placed in Madurai");
	if (!Priya || !Raghavan || !Balan || !PriyaSafe || !Ledger) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(Mis->GetStepCount(TEXT("M3_01")) == 2 && Mis->GetStepCount(TEXT("M3_02")) == 5 && Mis->GetStepCount(TEXT("M3_03")) == 2
		&& Mis->GetStepCount(TEXT("M3_04")) == 2 && Mis->GetStepCount(TEXT("M3_05")) == 4, "Chapter 3 step counts 2,5,2,2,4");
	MissionCheck(MarkerLoc(World, TEXT("M_MaduraiArrival")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_Showroom")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_Theatre")) != FVector::ZeroVector
		&& MarkerLoc(World, TEXT("M_Market")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_ChaseSpawn")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_Safehouse")) != FVector::ZeroVector, "the six Madurai mission pads exist");
	MissionCheck(MarkerLoc(World, TEXT("M_MaduraiArrival")).X > 4000000.f && FVector::Dist2D(Priya->GetActorLocation(), MarkerLoc(World, TEXT("M_MaduraiArrival"))) < 3000.f, "Madurai places stand on the real Madurai map far from Tenkasi, Kaviya near the bus stand");

	// ---------- M3_01 The Night Bus (travel step)
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_OldBusStand")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M3_01")) == 1 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_MaduraiArrival"))) < 400.f, "boarding the night bus moves the player to Periyar Bus Stand in Madurai");
	MissionCheck(Mis->IsScenePlaying(), "the bus scene plays on arrival");
	Mis->SkipScene();
	StandNear(Player, Priya->GetActorLocation(), Priya->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Priya")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("journalist")), "Kaviya introduces herself as a journalist");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M3_01")) && State->CurrentSave->Money == 2500 && Mis->GetActiveMissionId() == TEXT("M3_02"), "M3_01 complete: Rs. 100, M3_02 starts");

	// ---------- M3_02 Sri Vengai Motors (decision, ledger, photo)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_Showroom")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M3_02")) == 1, "reaching the showroom completes step 1");
	StandNear(Player, Raghavan->GetActorLocation(), Raghavan->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Raghavan")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Welcome")), "Manager Vishwa welcomes you");
	Mis->SkipScene(); Pump(); Pump();
	const int32 TruthBefore = Score(TEXT("Truth")), LawBefore = Score(TEXT("Law"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the showroom decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(2) && State->HasStoryFlag(TEXT("Showroom_Sneak")) && Score(TEXT("Truth")) == TruthBefore + 2 && Score(TEXT("Law")) == LawBefore - 1, "answer 3 (sneak a look): Truth +2, Law -1");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M3_02")) == 3, "the decision completes step 3");
	StandNear(Player, Ledger->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Read the dispatch ledger"), "the ledger shows 'Read the dispatch ledger'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("214/B")), "reading it shows Mama's survey number in the buyer list");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Ledger_Read")) && Mis->GetStepIndex(TEXT("M3_02")) == 4, "reading the ledger completes step 4");
	UTMPhoneWidget* P4 = PC->OpenPhone(ETMCharacterId::Ajay);
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_MaduraiArrival")) + FVector(3000.f, 0.f, 94.f), 90.f);
	P4->TakePhoto();
	MissionCheck(!State->HasStoryFlag(TEXT("Photo_Ledger")), "a photo taken away from the ledger does not count");
	StandNear(Player, Ledger->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	P4->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Ledger")), "a photo taken next to the ledger counts (Photo_Ledger)");
	P4->ClosePhone(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M3_02")) && State->HasStoryFlag(TEXT("Clue_Ledger")) && State->CurrentSave->Money == 2700 && Mis->GetActiveMissionId() == TEXT("M3_03"), "M3_02 complete: Rs. 200, Clue_Ledger, M3_03 starts");

	// ---------- M3_03 Interval at the Theatre (the clerk reacts to how you got the ledger)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_Theatre")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M3_03")) == 1, "reaching the theatre completes step 1");
	StandNear(Player, Balan->GetActorLocation(), Balan->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Balan")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("without Vishwa knowing")), "Clerk Balan reacts to the sneaky way you got the ledger (Showroom_Sneak)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M3_03")) && State->HasStoryFlag(TEXT("Clue_Registry")) && State->CurrentSave->Money == 2850 && Mis->GetActiveMissionId() == TEXT("M3_04"), "M3_03 complete: Rs. 150, Clue_Registry, M3_04 starts");

	// ---------- M3_04 Market Run (the chase)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_Market")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M3_04")) == 1 && Mis->GetPursuerCount() == 2, "arriving at the market starts the chase with 2 pursuers");
	const FVector Chaser0 = Mis->GetPursuerLocation(0);
	Mis->TickPursuit(1.0f);
	MissionCheck(Mis->GetPursuerLocation(0).Equals(Chaser0, 1.f), "the pursuers wait while the market scene is on screen");
	Mis->SkipScene();
	const float D0 = FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation());
	for (int32 k = 0; k < 10; ++k) { Mis->TickPursuit(0.1f); }
	const float D1 = FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation());
	MissionCheck(D1 < D0 - 300.f, "the pursuers run towards the player (about 4.8 m per second)");
	for (int32 k = 0; k < 200 && Mis->GetCaughtCount() == 0; ++k) { Mis->TickPursuit(0.1f); }
	MissionCheck(Mis->GetCaughtCount() == 1 && Score(TEXT("ChaseCaught")) == 1, "standing still, they catch the player (counted)");
	MissionCheck(FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation()) > 1000.f && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_Market"))) < 200.f, "being caught puts the player back at the start and the pursuers back at theirs");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_Safehouse")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetPursuerCount() == 0 && State->HasStoryFlag(TEXT("Escaped_Market")) && Mis->IsScenePlaying(), "reaching the safehouse ends the chase and plays the arrival scene");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M3_04")) && State->HasStoryFlag(TEXT("Chase_Survived")) && State->CurrentSave->Money == 3050 && Mis->GetActiveMissionId() == TEXT("M3_05"), "M3_04 complete: Rs. 200, Chase_Survived, M3_05 starts");

	// ---------- M3_05 The Morning Edition (talk, decision, bus home, Rahmath reacts)
	Pump();
	StandNear(Player, PriyaSafe->GetActorLocation(), PriyaSafe->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("PriyaSafe")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("ledger photo")), "Kaviya talks about the evidence at the safehouse");
	Mis->SkipScene(); Pump(); Pump();
	const int32 CommBefore = Score(TEXT("Community"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the Chapter 3 decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(0) && State->HasStoryFlag(TEXT("Priya_Print")) && Score(TEXT("Community")) == CommBefore + 1, "answer 1 (print everything): flag and Community +1");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M3_05")) == 2, "the decision completes step 2");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_MaduraiArrival")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M3_05")) == 3 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("TeaShop"))) < 400.f, "the morning bus takes the player back to Tenkasi (tea shop)");
	Mis->SkipScene();
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Pazhani")), "Modi reacts to Kaviya's printed story (Priya_Print)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M3_05")) && State->HasStoryFlag(TEXT("Chapter3_Complete")) && State->CurrentSave->Money == 3350, "M3_05 complete: Rs. 300, Chapter3_Complete set");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M4_01") && State->DoesSlotExist(0), "finishing Chapter 3 starts Chapter 4 (M4_01 Nellai Junction) and autosaves");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter3_Complete")) && State->HasStoryFlag(TEXT("Showroom_Sneak")) && State->HasStoryFlag(TEXT("Priya_Print"))
		&& State->HasStoryFlag(TEXT("Murugesan_Recorded")) && State->CurrentSave->Money == 3350, "after reloading, the Chapter 2 and Chapter 3 decisions and the money are back");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M4_01"), "the reloaded save continues with M4_01 active");

	// ======================= Chapter 4: Nellai Chronicles (bus, registry, hospital, Collectorate, chase, last bus)
	Pump();
	ATMCharacter* Kareem = FindNpc(World, TEXT("Kareem"));
	ATMCharacter* Gopal = FindNpc(World, TEXT("Gopal"));
	ATMCharacter* Fathima = FindNpc(World, TEXT("Fathima"));
	ATMCharacter* Subbiah = FindNpc(World, TEXT("Subbiah"));
	ATMCharacter* KareemSafe = FindNpc(World, TEXT("KareemSafe"));
	ATMSurveyStake* NRegister = nullptr; ATMSurveyStake* NAdmission = nullptr; ATMSurveyStake* NVisitors = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("NellaiRegister"))) { NRegister = *It; }
		if (It->ActorHasTag(TEXT("NellaiAdmission"))) { NAdmission = *It; }
		if (It->ActorHasTag(TEXT("NellaiVisitors"))) { NVisitors = *It; }
	}
	MissionCheck(Kareem && Gopal && Fathima && Subbiah && KareemSafe && NRegister && NAdmission && NVisitors, "Prabakar, Shyam, Raakamma, Akilesh, Prabakar's auto and the three registers are placed in Tirunelveli");
	if (!Kareem || !Gopal || !Fathima || !Subbiah || !KareemSafe || !NRegister || !NAdmission || !NVisitors) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(Mis->GetStepCount(TEXT("M4_01")) == 2 && Mis->GetStepCount(TEXT("M4_02")) == 5 && Mis->GetStepCount(TEXT("M4_03")) == 5
		&& Mis->GetStepCount(TEXT("M4_04")) == 5 && Mis->GetStepCount(TEXT("M4_05")) == 5, "Chapter 4 step counts 2,5,5,5,5");
	MissionCheck(MarkerLoc(World, TEXT("M_NellaiArrival")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_Records")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_Hospital")) != FVector::ZeroVector
		&& MarkerLoc(World, TEXT("M_Collectorate")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_NellaiRoad")) != FVector::ZeroVector
		&& MarkerLoc(World, TEXT("M_NellaiChaseSpawn")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_NellaiSafe")) != FVector::ZeroVector, "the seven Tirunelveli mission pads exist");
	MissionCheck(MarkerLoc(World, TEXT("M_NellaiArrival")).X < -300000.f && FVector::Dist2D(Kareem->GetActorLocation(), MarkerLoc(World, TEXT("M_NellaiArrival"))) < 3000.f, "Tirunelveli places stand on the real Tirunelveli map, Prabakar near the junction");

	// ---------- M4_01 Nellai Junction (travel step)
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_OldBusStand")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M4_01")) == 1 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_NellaiArrival"))) < 400.f, "boarding the morning bus moves the player to Nellai Junction");
	MissionCheck(Mis->IsScenePlaying(), "the bus scene plays on arrival");
	Mis->SkipScene();
	StandNear(Player, Kareem->GetActorLocation(), Kareem->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Kareem")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Madurai paper")), "Prabakar has read Kaviya's printed story (Priya_Print)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M4_01")) && State->CurrentSave->Money == 3450 && Mis->GetActiveMissionId() == TEXT("M4_02"), "M4_01 complete: Rs. 100, M4_02 starts");

	// ---------- M4_02 The Registry (decision, register, photo)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_Records")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M4_02")) == 1, "reaching the Sub-Registrar office completes step 1");
	StandNear(Player, Gopal->GetActorLocation(), Gopal->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Gopal")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Madurai story")), "Record-keeper Shyam recognises the Madurai story");
	Mis->SkipScene(); Pump(); Pump();
	const int32 ProfitB = Score(TEXT("Profit")), LawB = Score(TEXT("Law"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the registry decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(0) && State->HasStoryFlag(TEXT("Register_Fee")) && Score(TEXT("Profit")) == ProfitB + 1 && Score(TEXT("Law")) == LawB - 1, "answer 1 (pay the fee): Profit +1, Law -1");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M4_02")) == 3, "the decision completes step 3");
	StandNear(Player, NRegister->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Read the old register"), "the register shows 'Read the old register'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("214/B")), "reading it shows Mama's survey number sold on a power of attorney");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Register_Read")) && Mis->GetStepIndex(TEXT("M4_02")) == 4, "reading the register completes step 4");
	UTMPhoneWidget* P5 = PC->OpenPhone(ETMCharacterId::Ajay);
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_NellaiArrival")) + FVector(3000.f, 0.f, 94.f), 90.f);
	P5->TakePhoto();
	MissionCheck(!State->HasStoryFlag(TEXT("Photo_Register")), "a photo taken away from the register does not count");
	StandNear(Player, NRegister->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	P5->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Register")), "a photo taken next to the register counts (Photo_Register)");
	P5->ClosePhone(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M4_02")) && State->HasStoryFlag(TEXT("Clue_Register")) && State->CurrentSave->Money == 3650 && Mis->GetActiveMissionId() == TEXT("M4_03"), "M4_02 complete: Rs. 200, Clue_Register, M4_03 starts");

	// ---------- M4_03 The Ward Register (Fathima reacts to the fee)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_Hospital")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M4_03")) == 1, "reaching the hospital completes step 1");
	StandNear(Player, Fathima->GetActorLocation(), Fathima->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Fathima")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Afi said you would come")) && Mis->GetSceneEnglishLine(TEXT("Fathima_Meet_Fee"), 2).ToString().Contains(TEXT("paid Shyam")), "Nurse Raakamma says Afi is her cousin, then reacts to the fee you paid (Register_Fee)");
	Mis->SkipScene(); Pump();
	StandNear(Player, NAdmission->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("ICU")), "reading the admission register shows Hameed was in the ICU");
	Mis->SkipScene(); Pump();
	MissionCheck(State->HasStoryFlag(TEXT("Admission_Read")) && Mis->GetStepIndex(TEXT("M4_03")) == 3, "reading it completes step 3");
	UTMPhoneWidget* P6 = PC->OpenPhone(ETMCharacterId::Ajay);
	P6->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Admission")), "a photo taken next to the admission register counts (Photo_Admission)");
	P6->ClosePhone(); Pump(); Pump();
	const int32 LoyB = Score(TEXT("Loyalty"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "Raakamma's decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(1) && State->HasStoryFlag(TEXT("Fathima_Quiet")) && Score(TEXT("Loyalty")) == LoyB + 2, "answer 2 (keep her name out): Loyalty +2");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M4_03")) && State->HasStoryFlag(TEXT("Clue_Admission")) && State->CurrentSave->Money == 3800 && Mis->GetActiveMissionId() == TEXT("M4_04"), "M4_03 complete: Rs. 150, Clue_Admission, M4_04 starts");

	// ---------- M4_04 The Collectorate (visitors' register, confrontation)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_Collectorate")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M4_04")) == 1, "reaching the Collectorate completes step 1");
	StandNear(Player, Subbiah->GetActorLocation(), Subbiah->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Subbiah")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("asking questions")), "Deputy Collector Akilesh brushes you off");
	Mis->SkipScene(); Pump();
	StandNear(Player, NVisitors->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Mookaiyan")), "the visitors' register shows Mookaiyan and Pazhani visiting Akilesh");
	Mis->SkipScene(); Pump();
	UTMPhoneWidget* P7 = PC->OpenPhone(ETMCharacterId::Ajay);
	P7->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Visitors")), "a photo taken next to the visitors' register counts (Photo_Visitors)");
	P7->ClosePhone(); Pump(); Pump();
	const int32 LawB2 = Score(TEXT("Law")), TruthB2 = Score(TEXT("Truth"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the Akilesh decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(1) && State->HasStoryFlag(TEXT("Subbiah_Record")) && Score(TEXT("Law")) == LawB2 + 2 && Score(TEXT("Truth")) == TruthB2 + 1, "answer 2 (record him): Law +2, Truth +1");
	Mis->SkipScene(); Pump();
	MissionCheck(FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_NellaiRoad"))) < 400.f, "after the confrontation the player is on the Nellai chase road");
	MissionCheck(Mis->IsMissionCompleted(TEXT("M4_04")) && State->HasStoryFlag(TEXT("Clue_Subbiah")) && State->CurrentSave->Money == 4050 && Mis->GetActiveMissionId() == TEXT("M4_05"), "M4_04 complete: Rs. 250, Clue_Subbiah, M4_05 starts");

	// ---------- M4_05 The Last Bus (chase, Kareem, bus home, Rahmath reacts)
	Pump(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M4_05")) == 1 && Mis->GetPursuerCount() == 3 && Mis->IsScenePlaying(), "the men appear: step 2 starts the chase with 3 pursuers and a scene");
	const FVector NChaser0 = Mis->GetPursuerLocation(0);
	Mis->TickPursuit(1.0f);
	MissionCheck(Mis->GetPursuerLocation(0).Equals(NChaser0, 1.f), "the pursuers wait while the scene is on screen");
	Mis->SkipScene();
	const float ND0 = FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation());
	for (int32 k = 0; k < 10; ++k) { Mis->TickPursuit(0.1f); }
	MissionCheck(FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation()) < ND0 - 300.f, "the pursuers run towards the player");
	const int32 CaughtB = Score(TEXT("ChaseCaught")), CaughtN = Mis->GetCaughtCount();
	for (int32 k = 0; k < 300 && Mis->GetCaughtCount() == CaughtN; ++k) { Mis->TickPursuit(0.1f); }
	MissionCheck(Mis->GetCaughtCount() == CaughtN + 1 && Score(TEXT("ChaseCaught")) == CaughtB + 1, "standing still, they catch the player (counted)");
	MissionCheck(FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation()) > 1000.f, "being caught puts the pursuers back at their start");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_NellaiSafe")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetPursuerCount() == 0 && State->HasStoryFlag(TEXT("Escaped_Nellai")) && Mis->IsScenePlaying(), "reaching Prabakar's auto ends the chase and plays the scene");
	Mis->SkipScene(); Pump();
	StandNear(Player, KareemSafe->GetActorLocation(), KareemSafe->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("KareemSafe")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("recorded him")), "Prabakar reacts to the recording (Subbiah_Record)");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_NellaiArrival")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M4_05")) == 4 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("TeaShop"))) < 400.f, "the last bus takes the player back to Tenkasi (tea shop)");
	Mis->SkipScene();
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Recording it")), "Modi reacts to the recording (Subbiah_Record)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M4_05")) && State->HasStoryFlag(TEXT("Chapter4_Complete")) && State->CurrentSave->Money == 4350, "M4_05 complete: Rs. 300, Chapter4_Complete set");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M5_01") && State->DoesSlotExist(0), "finishing Chapter 4 starts Chapter 5 (M5_01 A Good Piece of News) and autosaves");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter4_Complete")) && State->HasStoryFlag(TEXT("Subbiah_Record")) && State->HasStoryFlag(TEXT("Fathima_Quiet"))
		&& State->HasStoryFlag(TEXT("Register_Fee")) && State->HasStoryFlag(TEXT("Priya_Print")) && State->CurrentSave->Money == 4350, "after reloading, the Chapter 3 and Chapter 4 decisions and the money are back");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M5_01"), "the reloaded save continues with M5_01 active");

	// ======================= Chapter 5: Nambikkai (Kalasalingam: ASVI's presentation, the fellowship, the friendship test)
	Pump();
	ATMCharacter* AsviCampus = FindNpc(World, TEXT("AsviCampus"));
	ATMCharacter* AsviCanteen = FindNpc(World, TEXT("AsviCanteen"));
	ATMCharacter* Prof = FindNpc(World, TEXT("Prof"));
	ATMCharacter* AsviAud = FindNpc(World, TEXT("AsviAud"));
	ATMCharacter* AsviLawn = FindNpc(World, TEXT("AsviLawn"));
	ATMCharacter* SheruC5 = FindNpc(World, TEXT("Sheru"));
	ATMSurveyStake* Bench = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It) { if (It->ActorHasTag(TEXT("CampusBench"))) { Bench = *It; } }
	MissionCheck(AsviCampus && AsviCanteen && Prof && AsviAud && AsviLawn && SheruC5 && Bench, "ASVI (four places), Prof. Gold King, Sheru Bhai and the old bench are placed");
	if (!AsviCampus || !AsviCanteen || !Prof || !AsviAud || !AsviLawn || !SheruC5 || !Bench) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(Mis->GetStepCount(TEXT("M5_01")) == 3 && Mis->GetStepCount(TEXT("M5_02")) == 4 && Mis->GetStepCount(TEXT("M5_03")) == 4
		&& Mis->GetStepCount(TEXT("M5_04")) == 3 && Mis->GetStepCount(TEXT("M5_05")) == 2, "Chapter 5 step counts 3,4,4,3,2");
	MissionCheck(MarkerLoc(World, TEXT("M_KalGate")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_KalCanteen")) != FVector::ZeroVector
		&& MarkerLoc(World, TEXT("M_KalAud")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_KalLawn")) != FVector::ZeroVector, "the four Kalasalingam mission pads exist");
	MissionCheck(MarkerLoc(World, TEXT("M_KalGate")).X > 3000000.f && FVector::Dist2D(AsviCampus->GetActorLocation(), MarkerLoc(World, TEXT("M_KalGate"))) < 3000.f, "campus places stand on the real Kalasalingam map, ASVI at the gate");

	// ---------- M5_01 A Good Piece of News (ASVI at home, bus to the campus)
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_AsviMeet")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M5_01")) == 1 && Mis->IsScenePlaying() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("catch our breath")), "ASVI tells her news at home (scene on reaching her)");
	Mis->SkipScene();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_OldBusStand")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M5_01")) == 2 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_KalGate"))) < 400.f, "the bus takes the player to the university gate");
	Mis->SkipScene();
	StandNear(Player, AsviCampus->GetActorLocation(), AsviCampus->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("AsviCampus")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("knots")), "ASVI is nervous at the gate");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M5_01")) && State->CurrentSave->Money == 4450 && Mis->GetActiveMissionId() == TEXT("M5_02"), "M5_01 complete: Rs. 100, M5_02 starts");

	// ---------- M5_02 Campus Memories (shared with ASVI)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KalCanteen")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M5_02")) == 1, "reaching the canteen completes step 1");
	StandNear(Player, AsviCanteen->GetActorLocation(), AsviCanteen->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("AsviCanteen")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("same bench")), "ASVI remembers the exam-week bench");
	Mis->SkipScene(); Pump();
	StandNear(Player, Bench->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Look at the old bench"), "the bench shows 'Look at the old bench'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Exam week")), "the bench still has the old scratch");
	Mis->SkipScene(); Pump();
	UTMPhoneWidget* P8 = PC->OpenPhone(ETMCharacterId::Ajay);
	P8->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Bench")), "a photo taken next to the bench counts (Photo_Bench)");
	P8->ClosePhone(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M5_02")) && State->HasStoryFlag(TEXT("Memory_Kept")) && State->CurrentSave->Money == 4600 && Mis->GetActiveMissionId() == TEXT("M5_03"), "M5_02 complete: Rs. 150, Memory_Kept, M5_03 starts");

	// ---------- M5_03 The Presentation (the fellowship decision)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KalAud")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M5_03")) == 1, "reaching the auditorium completes step 1");
	StandNear(Player, Prof->GetActorLocation(), Prof->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Prof")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("ten minutes late")), "the strict professor scolds ASVI's lateness");
	Mis->SkipScene(); Pump();
	StandNear(Player, AsviAud->GetActorLocation(), AsviAud->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("AsviAud")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("clapped")), "ASVI reports that the presentation went well");
	Mis->SkipScene(); Pump(); Pump();
	const int32 CommB5 = Score(TEXT("Community")), LoyB5 = Score(TEXT("Loyalty"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the fellowship decision appears with 3 answers");
	const FTMRelationship BondB5 = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
	MissionCheck(Mis->MakeChoice(1) && State->HasStoryFlag(TEXT("Asvi_Stay")) && Score(TEXT("Community")) == CommB5 + 1 && Score(TEXT("Loyalty")) == LoyB5 - 1, "answer 2 (ask her to stay): Community +1, Loyalty -1");
	MissionCheck(State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Friendship == BondB5.Friendship + 1 && State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Trust == BondB5.Trust - 4, "asking her to stay: friendship +1, trust -4 (she feels held back)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M5_03")) && State->HasStoryFlag(TEXT("Asvi_Presented")) && State->CurrentSave->Money == 4750 && Mis->GetActiveMissionId() == TEXT("M5_04"), "M5_03 complete: Rs. 150, Asvi_Presented, M5_04 starts");

	// ---------- M5_04 The Lawn at Dusk (the friendship test)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KalLawn")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M5_04")) == 1, "reaching the lawn completes step 1");
	StandNear(Player, AsviLawn->GetActorLocation(), AsviLawn->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("AsviLawn")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("should stay")), "ASVI is hurt that you asked her to stay (Asvi_Stay)");
	Mis->SkipScene(); Pump(); Pump();
	const int32 LoyB6 = Score(TEXT("Loyalty"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the reconciliation decision appears with 3 answers");
	const FTMRelationship BondB6 = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
	MissionCheck(Mis->MakeChoice(0) && State->HasStoryFlag(TEXT("Reconcile_Apology")) && Score(TEXT("Loyalty")) == LoyB6 + 2, "answer 1 (apologise): Loyalty +2");
	MissionCheck(State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Friendship >= BondB6.Friendship + 5 && State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Trust >= BondB6.Trust + 5, "apologising: friendship +5, trust +5 (and the shared mission that follows adds more)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M5_04")) && State->HasStoryFlag(TEXT("Friendship_Tested")) && State->CurrentSave->Money == 4900 && Mis->GetActiveMissionId() == TEXT("M5_05"), "M5_04 complete: Rs. 150, Friendship_Tested, M5_05 starts");

	// ---------- M5_05 Nambikkai (bus home, Sheru reacts)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KalGate")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M5_05")) == 1 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("TeaShop"))) < 400.f, "the last bus takes the player back to Tenkasi (tea shop)");
	Mis->SkipScene();
	StandNear(Player, SheruC5->GetActorLocation(), SheruC5->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Sheru")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("very quiet")), "Sheru Bhai noticed ASVI was quiet (Asvi_Stay)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M5_05")) && State->HasStoryFlag(TEXT("Chapter5_Complete")) && State->CurrentSave->Money == 5200, "M5_05 complete: Rs. 300, Chapter5_Complete set");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M6_01") && State->DoesSlotExist(0), "finishing Chapter 5 starts Chapter 6 (M6_01 Trucks at Night) and autosaves");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter5_Complete")) && State->HasStoryFlag(TEXT("Asvi_Stay")) && State->HasStoryFlag(TEXT("Reconcile_Apology"))
		&& State->HasStoryFlag(TEXT("Subbiah_Record")) && State->CurrentSave->Money == 5200, "after reloading, the Chapter 4 and Chapter 5 decisions and the money are back");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M6_01"), "the reloaded save continues with M6_01 active");

	// ======================= Chapter 6: The Hidden Network (Veerankulam warehouse and yard, night road, the betrayal)
	Pump();
	ATMCharacter* Mani = FindNpc(World, TEXT("Mani"));
	ATMCharacter* Durai = FindNpc(World, TEXT("Durai"));
	ATMCharacter* Raja = FindNpc(World, TEXT("Raja"));
	ATMCharacter* BalanSafe = FindNpc(World, TEXT("BalanSafe"));
	ATMSurveyStake* VLedger = nullptr; ATMSurveyStake* VYardLog = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("VeerLedger"))) { VLedger = *It; }
		if (It->ActorHasTag(TEXT("VeerYardLog"))) { VYardLog = *It; }
	}
	MissionCheck(Mani && Durai && Raja && BalanSafe && VLedger && VYardLog, "Billa Ram, Aandi Karuppan, Juvan, Balan at the lit house and the two books are placed in Veerankulam");
	if (!Mani || !Durai || !Raja || !BalanSafe || !VLedger || !VYardLog) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(Mis->GetStepCount(TEXT("M6_01")) == 3 && Mis->GetStepCount(TEXT("M6_02")) == 5 && Mis->GetStepCount(TEXT("M6_03")) == 4
		&& Mis->GetStepCount(TEXT("M6_04")) == 2 && Mis->GetStepCount(TEXT("M6_05")) == 5, "Chapter 6 step counts 3,5,4,2,5");
	MissionCheck(MarkerLoc(World, TEXT("M_VeerArrival")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_VeerWare")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_VeerYard")) != FVector::ZeroVector
		&& MarkerLoc(World, TEXT("M_VeerRoad")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_VeerChaseSpawn")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_VeerSafe")) != FVector::ZeroVector, "the six Veerankulam mission pads exist");
	MissionCheck(MarkerLoc(World, TEXT("M_VeerArrival")).X > 3400000.f && FVector::Dist2D(Mani->GetActorLocation(), MarkerLoc(World, TEXT("M_VeerArrival"))) < 3000.f, "Veerankulam stands on the Virudhunagar map, Billa Ram near the junction");

	// ---------- M6_01 Trucks at Night
	StandNear(Player, SheruC5->GetActorLocation(), SheruC5->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Sheru")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("lorries come and go")), "Sheru Bhai tells you about the night lorries");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_OldBusStand")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M6_01")) == 2 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_VeerArrival"))) < 400.f, "the night bus takes the player to Veerankulam");
	Mis->SkipScene();
	StandNear(Player, Mani->GetActorLocation(), Mani->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Mani")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("three months")), "Billa Ram describes the warehouse");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M6_01")) && State->CurrentSave->Money == 5300 && Mis->GetActiveMissionId() == TEXT("M6_02"), "M6_01 complete: Rs. 100, M6_02 starts");

	// ---------- M6_02 The Warehouse
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_VeerWare")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M6_02")) == 1, "reaching the warehouse completes step 1");
	StandNear(Player, Durai->GetActorLocation(), Durai->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Durai")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("private warehouse")), "Watchman Aandi Karuppan turns you away");
	Mis->SkipScene(); Pump(); Pump();
	const int32 CommB7 = Score(TEXT("Community")), TruthB7 = Score(TEXT("Truth"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the warehouse decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(2) && State->HasStoryFlag(TEXT("Warehouse_Honest")) && Score(TEXT("Community")) == CommB7 + 1 && Score(TEXT("Truth")) == TruthB7 + 1, "answer 3 (ask honestly): Community +1, Truth +1");
	Mis->SkipScene(); Pump();
	StandNear(Player, VLedger->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Read the account book"), "the book shows 'Read the account book'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Madurai office")), "reading it shows the shipments and the monthly payments to B.");
	Mis->SkipScene(); Pump();
	UTMPhoneWidget* P9 = PC->OpenPhone(ETMCharacterId::Ajay);
	P9->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Warehouse")), "a photo taken next to the book counts (Photo_Warehouse)");
	P9->ClosePhone(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M6_02")) && State->HasStoryFlag(TEXT("Clue_Warehouse")) && State->CurrentSave->Money == 5500 && Mis->GetActiveMissionId() == TEXT("M6_03"), "M6_02 complete: Rs. 200, Clue_Warehouse, M6_03 starts");

	// ---------- M6_03 The Dispatch Yard
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_VeerYard")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M6_03")) == 1, "reaching the yard completes step 1");
	StandNear(Player, Raja->GetActorLocation(), Raja->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Raja")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Who sent you")), "Dispatcher Juvan is hostile");
	Mis->SkipScene(); Pump();
	StandNear(Player, VYardLog->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Madurai friend")), "the lorry log says a Madurai friend (B.) confirmed your coming");
	Mis->SkipScene(); Pump();
	UTMPhoneWidget* P10 = PC->OpenPhone(ETMCharacterId::Ajay);
	P10->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Yard")), "a photo taken next to the lorry log counts (Photo_Yard)");
	P10->ClosePhone(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M6_03")) && State->HasStoryFlag(TEXT("Clue_Yard")) && State->CurrentSave->Money == 5650 && Mis->GetActiveMissionId() == TEXT("M6_04"), "M6_03 complete: Rs. 150, Clue_Yard, M6_04 starts");

	// ---------- M6_04 The Night Road (the third chase)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_VeerRoad")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M6_04")) == 1 && Mis->GetPursuerCount() == 4 && Mis->IsScenePlaying(), "walking down the road: the men appear, 4 pursuers start the chase");
	const FVector VChaser0 = Mis->GetPursuerLocation(0);
	Mis->TickPursuit(1.0f);
	MissionCheck(Mis->GetPursuerLocation(0).Equals(VChaser0, 1.f), "the pursuers wait while the scene is on screen");
	Mis->SkipScene();
	const float VD0 = FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation());
	for (int32 k = 0; k < 10; ++k) { Mis->TickPursuit(0.1f); }
	MissionCheck(FVector::Dist2D(Mis->GetPursuerLocation(0), Player->GetActorLocation()) < VD0 - 300.f, "the pursuers run towards the player");
	const int32 CaughtB2 = Score(TEXT("ChaseCaught")), CaughtN2 = Mis->GetCaughtCount();
	for (int32 k = 0; k < 300 && Mis->GetCaughtCount() == CaughtN2; ++k) { Mis->TickPursuit(0.1f); }
	MissionCheck(Mis->GetCaughtCount() == CaughtN2 + 1 && Score(TEXT("ChaseCaught")) == CaughtB2 + 1, "standing still, they catch the player (counted)");
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_VeerSafe")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetPursuerCount() == 0 && State->HasStoryFlag(TEXT("Escaped_Veer")) && Mis->IsScenePlaying(), "reaching the lit house ends the chase and plays the scene");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M6_04")) && State->HasStoryFlag(TEXT("Chase_Survived_Ch6")) && State->CurrentSave->Money == 5900 && Mis->GetActiveMissionId() == TEXT("M6_05"), "M6_04 complete: Rs. 250, Chase_Survived_Ch6, M6_05 starts");

	// ---------- M6_05 The Betrayal (two decisions, bus home, Rahmath reacts)
	Pump();
	StandNear(Player, BalanSafe->GetActorLocation(), BalanSafe->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("BalanSafe")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("follow us")), "Balan is the traitor: Ajay asks how they followed you");
	Mis->SkipScene(); Pump(); Pump();
	const int32 LoyB8 = Score(TEXT("Loyalty"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the Balan decision appears with 3 answers");
	const int32 CommBal = Score(TEXT("Community"));
	MissionCheck(Mis->MakeChoice(0) && State->HasStoryFlag(TEXT("Betrayal_Forgive")) && Score(TEXT("Loyalty")) == LoyB8 + 2, "answer 1 (forgive him): Loyalty +2");
	MissionCheck(Score(TEXT("Community")) == CommBal + 1, "forgiving Balan also gives Community +1 (so a community-minded player keeps the People's Victory open)");
	Mis->SkipScene(); Pump(); Pump();
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the evidence decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(1) && State->HasStoryFlag(TEXT("Evidence_Protect")) && Score(TEXT("Loyalty")) == LoyB8 + 4, "answer 2 (protect Balan's family first): Loyalty +2 again");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M6_05")) >= 3 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("TeaShop"))) < 400.f, "the midnight bus takes the player back to Tenkasi (tea shop)");
	Mis->SkipScene();
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("forgave Balan")), "Modi reacts to you forgiving Balan (Betrayal_Forgive)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M6_05")) && State->HasStoryFlag(TEXT("Chapter6_Complete")) && State->CurrentSave->Money == 6200, "M6_05 complete: Rs. 300, Chapter6_Complete set");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M7_01"), "finishing Chapter 6 starts Chapter 7 (M7_01 The Coast)");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter6_Complete")) && State->HasStoryFlag(TEXT("Betrayal_Forgive")) && State->HasStoryFlag(TEXT("Evidence_Protect"))
		&& State->HasStoryFlag(TEXT("Asvi_Stay")) && State->CurrentSave->Money == 6200, "after reloading, the Chapter 5 and Chapter 6 decisions and the money are back");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M7_01"), "the reloaded save continues with M7_01 active");

	// ======================= Chapter 7: Kadalpuram (Kanyakumari harbour, Sunrise Point, sunset viewpoint)
	Pump();
	ATMCharacter* Clara = FindNpc(World, TEXT("SisterClara"));
	ATMCharacter* Yesudas = FindNpc(World, TEXT("Yesudas"));
	ATMCharacter* Varman = FindNpc(World, TEXT("Varman"));
	ATMCharacter* Joseph = FindNpc(World, TEXT("Joseph"));
	ATMCharacter* JosephSunset = FindNpc(World, TEXT("JosephSunset"));
	ATMCharacter* AsviCoast = FindNpc(World, TEXT("AsviCoast"));
	ATMSurveyStake* HarbourLease = nullptr;
	for (TActorIterator<ATMSurveyStake> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("HarbourLease"))) { HarbourLease = *It; }
	}
	MissionCheck(Clara && Yesudas && Varman && Joseph && JosephSunset && AsviCoast && HarbourLease, "Sister Mahi, Dr. Diwakar, Mookaiyan, Arunachalam (twice), ASVI at the coast and the harbour lease are placed in Kadalpuram");
	if (!Clara || !Yesudas || !Varman || !Joseph || !JosephSunset || !AsviCoast || !HarbourLease) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	ATMCharacter* Jill = FindNpc(World, TEXT("Jill"));
	ATMCharacter* Jung = FindNpc(World, TEXT("Jung"));
	ATMCharacter* Jak = FindNpc(World, TEXT("Jak"));
	MissionCheck(Jill && Jung && Jak, "Mookaiyan's henchmen Jill, Jung and Jak stand at Sunrise Point");
	if (Jill && Jung && Jak)
	{
		MissionCheck(FVector::Dist2D(Jak->GetActorLocation(), Varman->GetActorLocation()) < 2500.f && FVector::Dist2D(Jill->GetActorLocation(), Jak->GetActorLocation()) > 300.f, "the three henchmen stand behind Mookaiyan, apart from each other");
		StandNear(Player, Jak->GetActorLocation(), Jak->GetActorForwardVector(), 130.f);
		MissionCheck(Mis->TalkTo(TEXT("Jak")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Doom")), "Jak names Doom, Mookaiyan's main boss (only a mention, Doom never appears)");
		Mis->SkipScene(); Pump();
	}
	MissionCheck(Mis->GetStepCount(TEXT("M7_01")) == 4 && Mis->GetStepCount(TEXT("M7_02")) == 5 && Mis->GetStepCount(TEXT("M7_03")) == 3
		&& Mis->GetStepCount(TEXT("M7_04")) == 3 && Mis->GetStepCount(TEXT("M7_05")) == 6, "Chapter 7 step counts 4,5,3,3,6");
	MissionCheck(MarkerLoc(World, TEXT("M_KanArrival")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_KanSchool")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_KanHarbour")) != FVector::ZeroVector
		&& MarkerLoc(World, TEXT("M_KanSunrise")) != FVector::ZeroVector && MarkerLoc(World, TEXT("M_KanSunset")) != FVector::ZeroVector, "the five Kanyakumari mission pads exist");
	MissionCheck(MarkerLoc(World, TEXT("M_KanArrival")).X < -3000000.f && FVector::Dist2D(Clara->GetActorLocation(), MarkerLoc(World, TEXT("M_KanSchool"))) < 3000.f, "Kadalpuram stands on the Kanyakumari map, Sister Mahi at the school");

	// ---------- M7_01 The Coast
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Balan's family safe")), "Modi asks after Balan's family (Betrayal_Forgive) and sends you to the coast");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_OldBusStand")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_01")) == 2 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_KanArrival"))) < 400.f, "the morning bus takes the player to Kanyakumari");
	Mis->SkipScene();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KanSchool")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_01")) == 3, "reaching the harbour school completes step 3");
	StandNear(Player, Clara->GetActorLocation(), Clara->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("SisterClara")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Asvi once told me")), "Sister Mahi explains the harbour lease");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M7_01")) && State->CurrentSave->Money == 6300 && Mis->GetActiveMissionId() == TEXT("M7_02"), "M7_01 complete: Rs. 100, M7_02 starts");

	// ---------- M7_02 The Harbour
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KanHarbour")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_02")) == 1, "reaching the harbour completes step 1");
	StandNear(Player, Yesudas->GetActorLocation(), Yesudas->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Yesudas")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("three generations")), "Dr. Diwakar tells you about the safety fence");
	Mis->SkipScene(); Pump(); Pump();
	const int32 CommC7 = Score(TEXT("Community"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the rally decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(0) && State->HasStoryFlag(TEXT("Rally_Gather")) && Score(TEXT("Community")) == CommC7 + 2, "answer 1 (gather every boat owner): Community +2");
	Mis->SkipScene(); Pump();
	StandNear(Player, HarbourLease->GetActorLocation(), FVector(0.f, 1.f, 0.f), 150.f);
	MissionCheck(Player->GetInteractionPrompt().ToString() == TEXT("Read the harbour lease"), "the lease shows 'Read the harbour lease'");
	MissionCheck(Player->TryInteract() && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("99 years")), "reading it shows the 99-year lease signed by Akilesh");
	Mis->SkipScene(); Pump();
	UTMPhoneWidget* P11 = PC->OpenPhone(ETMCharacterId::Ajay);
	P11->TakePhoto();
	MissionCheck(State->HasStoryFlag(TEXT("Photo_Lease")), "a photo taken next to the lease counts (Photo_Lease)");
	P11->ClosePhone(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M7_02")) && State->HasStoryFlag(TEXT("Clue_Lease")) && State->CurrentSave->Money == 6500 && Mis->GetActiveMissionId() == TEXT("M7_03"), "M7_02 complete: Rs. 200, Clue_Lease, M7_03 starts");

	// ---------- M7_03 Sunrise Point (Varman's offer, his first line depends on how you handled the evidence)
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KanSunrise")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_03")) == 1, "reaching Sunrise Point completes step 1");
	StandNear(Player, Varman->GetActorLocation(), Varman->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Varman")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("held the evidence")), "Mookaiyan mentions that you held the evidence back (Evidence_Protect)");
	Mis->SkipScene(); Pump(); Pump();
	const int32 CommV = Score(TEXT("Community")), LawV = Score(TEXT("Law"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the Mookaiyan decision appears with 3 answers");
	MissionCheck(Mis->MakeChoice(2) && State->HasStoryFlag(TEXT("Varman_Counter")) && Score(TEXT("Community")) == CommV + 1 && Score(TEXT("Law")) == LawV + 1, "answer 3 (half for the co-op): Community +1, Law +1");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M7_03")) && State->HasStoryFlag(TEXT("Clue_Varman")) && State->CurrentSave->Money == 6750 && Mis->GetActiveMissionId() == TEXT("M7_04"), "M7_03 complete: Rs. 250, Clue_Varman, M7_04 starts");

	// ---------- M7_04 Sunset (taxi, ASVI reacts to the Chapter 5 decision, farewell decision)
	Pump();
	StandNear(Player, Joseph->GetActorLocation(), Joseph->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Joseph")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("I drive a taxi")), "Arunachalam offers a taxi to the sunset viewpoint");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_04")) == 1 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_KanSunset"))) < 400.f, "the taxi takes the player to the sunset viewpoint");
	StandNear(Player, AsviCoast->GetActorLocation(), AsviCoast->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("AsviCoast")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("asking me to stay")), "ASVI at sunset remembers you asked her to stay (Asvi_Stay)");
	Mis->SkipScene(); Pump(); Pump();
	const int32 LoyS = Score(TEXT("Loyalty")), CommS = Score(TEXT("Community"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 3, "the sunset decision appears with 3 answers");
	const FTMRelationship BondS = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
	MissionCheck(Mis->MakeChoice(1) && State->HasStoryFlag(TEXT("Sunset_Follow")) && Score(TEXT("Loyalty")) == LoyS + 1 && Score(TEXT("Community")) == CommS + 1, "answer 2 (I will come in a year): Loyalty +1, Community +1");
	MissionCheck(State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Friendship == BondS.Friendship + 4 && State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Trust == BondS.Trust + 5, "promising to come in a year: friendship +4, trust +5");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M7_04")) && State->CurrentSave->Money == 6900 && Mis->GetActiveMissionId() == TEXT("M7_05"), "M7_04 complete: Rs. 150, M7_05 starts");

	// ---------- M7_05 Kadalpuram (everyone reacts to the Varman answer, night bus, Rahmath)
	Pump();
	StandNear(Player, JosephSunset->GetActorLocation(), JosephSunset->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("JosephSunset")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("before dark")), "Arunachalam offers to drive back to the harbour");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_05")) == 1 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("M_KanHarbour"))) < 400.f, "the taxi takes the player back to the harbour");
	StandNear(Player, Yesudas->GetActorLocation(), Yesudas->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Yesudas")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("half for the cooperative")), "Dr. Diwakar reacts to the co-op counter-offer (Varman_Counter)");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KanSchool")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_05")) == 3, "walking back to the school completes step 3");
	StandNear(Player, Clara->GetActorLocation(), Clara->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("SisterClara")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Half a share")), "Sister Mahi reacts to the counter-offer and points to Tenkasi");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_KanArrival")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M7_05")) >= 5 && FVector::Dist2D(Player->GetActorLocation(), MarkerLoc(World, TEXT("TeaShop"))) < 400.f, "the night bus takes the player back to Tenkasi (tea shop)");
	Mis->SkipScene();
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("fishermen's co-op")), "Modi reacts to the co-op counter-offer (Varman_Counter)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M7_05")) && State->HasStoryFlag(TEXT("Chapter7_Complete")) && State->CurrentSave->Money == 7200, "M7_05 complete: Rs. 300, Chapter7_Complete set");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M8_01"), "finishing Chapter 7 starts Chapter 8 (M8_01 Festival Eve)");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter7_Complete")) && State->HasStoryFlag(TEXT("Varman_Counter")) && State->HasStoryFlag(TEXT("Sunset_Follow"))
		&& State->HasStoryFlag(TEXT("Betrayal_Forgive")) && State->CurrentSave->Money == 7200, "after reloading, the Chapter 6 and Chapter 7 decisions and the money are back");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M8_01"), "the reloaded save continues with M8_01 active");

	// ======================= Chapter 8: Then Mann (the Tenkasi festival, the final decision, the six endings)
	Pump();
	ATMCharacter* FPriya = FindNpc(World, TEXT("PriyaFest"));
	ATMCharacter* FYesudas = FindNpc(World, TEXT("YesudasFest"));
	ATMCharacter* FBalan = FindNpc(World, TEXT("BalanFest"));
	ATMCharacter* FAsvi = FindNpc(World, TEXT("AsviFest"));
	ATMCharacter* FMama = FindNpc(World, TEXT("MamaFest"));
	ATMCharacter* FVarman = FindNpc(World, TEXT("VarmanFest"));
	ATMCharacter* FMurugesan = FindNpc(World, TEXT("Murugesan"));
	ATMCharacter* FKarthik = FindNpc(World, TEXT("Karthik"));
	ATMCharacter* FSelvam = FindNpc(World, TEXT("Selvam"));
	MissionCheck(FPriya && FYesudas && FBalan && FAsvi && FMama && FVarman && FMurugesan && FKarthik && FSelvam, "the festival guests (Kaviya, Dr. Diwakar, Balan, ASVI, Mama, Mookaiyan) stand at the Tenkasi temple gate");
	if (!FPriya || !FYesudas || !FBalan || !FAsvi || !FMama || !FVarman || !FMurugesan || !FKarthik || !FSelvam) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	ATMCharacter* FJill = FindNpc(World, TEXT("JillFest"));
	ATMCharacter* FJung = FindNpc(World, TEXT("JungFest"));
	ATMCharacter* FJak = FindNpc(World, TEXT("JakFest"));
	MissionCheck(FJill && FJung && FJak, "Jill, Jung and Jak are at the Tenkasi festival too");
	if (FJung)
	{
		StandNear(Player, FJung->GetActorLocation(), FJung->GetActorForwardVector(), 130.f);
		MissionCheck(Mis->TalkTo(TEXT("JungFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Doom")), "Jung hints that Doom planned for the festival");
		Mis->SkipScene(); Pump();
	}
	MissionCheck(Mis->GetStepCount(TEXT("M8_01")) == 3 && Mis->GetStepCount(TEXT("M8_02")) == 5 && Mis->GetStepCount(TEXT("M8_03")) == 5
		&& Mis->GetStepCount(TEXT("M8_04")) == 3 && Mis->GetStepCount(TEXT("M8_05")) == 3, "Chapter 8 step counts 3,5,5,3,3");
	MissionCheck(FVector::Dist2D(FVarman->GetActorLocation(), MarkerLoc(World, TEXT("M_TempleGate"))) < 6000.f && FVector::Dist2D(FPriya->GetActorLocation(), FVarman->GetActorLocation()) > 500.f, "the guests stand around the temple gate pad, apart from each other");

	// ---------- M8_01 Festival Eve
	StandNear(Player, SheruC5->GetActorLocation(), SheruC5->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Sheru")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("half for the fishermen")), "Sheru Bhai reacts to the co-op counter-offer (Varman_Counter)");
	Mis->SkipScene(); Pump();
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("whole town is coming home")), "Modi says everyone is coming home");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_TempleGate")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->IsScenePlaying() && Mis->IsMissionCompleted(TEXT("M8_01")) && State->CurrentSave->Money == 7300 && Mis->GetActiveMissionId() == TEXT("M8_02"), "reaching the temple gate plays the arrival scene: M8_01 complete, Rs. 100, M8_02 starts");
	Mis->SkipScene(); Pump();

	// ---------- M8_02 Everyone Comes Home (each guest's line reads an earlier decision)
	StandNear(Player, FPriya->GetActorLocation(), FPriya->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("PriyaFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("held the evidence back")), "Kaviya reacts to you holding the evidence back (Evidence_Protect)");
	Mis->SkipScene(); Pump();
	StandNear(Player, FYesudas->GetActorLocation(), FYesudas->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("YesudasFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("half a share for the co-op")), "Dr. Diwakar reacts to the co-op demand (Varman_Counter)");
	Mis->SkipScene(); Pump();
	StandNear(Player, FBalan->GetActorLocation(), FBalan->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("BalanFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("forgiving me")), "Balan thanks you for forgiving him (Betrayal_Forgive)");
	Mis->SkipScene(); Pump();
	StandNear(Player, FMurugesan->GetActorLocation(), FMurugesan->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Murugesan")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("admit my mistake")), "Aadithya will speak before the town");
	Mis->SkipScene(); Pump();
	ATMCharacter* FAfi = FindNpc(World, TEXT("AfiFest"));
	ATMCharacter* FAc = FindNpc(World, TEXT("ACFest"));
	MissionCheck(FAfi && FAc, "AFI and AC are at the festival too");
	if (FAfi && FAc)
	{
		StandNear(Player, FAfi->GetActorLocation(), FAfi->GetActorForwardVector(), 130.f);
		MissionCheck(Mis->TalkTo(TEXT("AfiFest")) && Hud && (State->HasStoryFlag(TEXT("Afi_Together")) ? Hud->GetSubtitleEnglish().ToString().Contains(TEXT("in my shop")) : Hud->GetSubtitleEnglish().ToString().Contains(TEXT("stage banner")) || Hud->GetSubtitleEnglish().ToString().Contains(TEXT("do not sign"))), "AFI remembers your answer in her shop (you promised to stand with her)");
		Mis->SkipScene(); Pump();
		StandNear(Player, FAc->GetActorLocation(), FAc->GetActorForwardVector(), 130.f);
		MissionCheck(Mis->TalkTo(TEXT("ACFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("survey maps")), "AC brought the old survey maps for the stage");
		Mis->SkipScene(); Pump();
		MissionCheck(!Mis->IsMissionCompleted(TEXT("M8_02")), "talking to AFI and AC does not finish M8_02 (it still needs the five guests)");
	}
	StandNear(Player, FMama->GetActorLocation(), FMama->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("MamaFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("field papers")), "Mama asks you to show his field papers");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M8_02")) && State->HasStoryFlag(TEXT("Everyone_Home")) && State->CurrentSave->Money == 7500 && Mis->GetActiveMissionId() == TEXT("M8_03"), "M8_02 complete: Rs. 200, Everyone_Home, M8_03 starts");

	// ---------- M8_03 The Town Remembers
	Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_CricketGround")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M8_03")) == 1, "reaching the cricket ground completes step 1");
	StandNear(Player, FKarthik->GetActorLocation(), FKarthik->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Karthik")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("know what happened in that match")), "Dhoni remembers the rigged match (Cricket_Rigged)");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_PumpHouse")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M8_03")) == 3, "reaching the pump house completes step 3");
	StandNear(Player, FSelvam->GetActorLocation(), FSelvam->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Selvam")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("rallied the neighbours")), "Munisaami remembers the neighbours' rally (Water_Rallied)");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_TempleGate")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M8_03")) && State->CurrentSave->Money == 7650 && Mis->GetActiveMissionId() == TEXT("M8_04"), "M8_03 complete: Rs. 150, M8_04 starts");
	Mis->SkipScene(); Pump();

	// ---------- M8_04 The Festival Stage (the final decision)
	StandNear(Player, FVarman->GetActorLocation(), FVarman->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("VarmanFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Half a share")), "Mookaiyan remembers the co-op demand (Varman_Counter) and makes his last offer");
	Mis->SkipScene(); Pump(); Pump();
	const int32 ProfitF = Score(TEXT("Profit"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 4, "the festival decision appears with 4 answers");
	MissionCheck(!State->HasStoryFlag(TEXT("TookOverCompany")) && !State->HasStoryFlag(TEXT("AlliesKept")), "no ending flag exists before the decision");
	MissionCheck(Mis->MakeChoice(2) && State->HasStoryFlag(TEXT("Festival_Deal")) && Score(TEXT("Profit")) == ProfitF + 2, "answer 3 (sign the settlement): Profit +2");
	MissionCheck(State->HasStoryFlag(TEXT("AcceptedPayoff")) && State->HasStoryFlag(TEXT("TookOverCompany")) && State->HasStoryFlag(TEXT("AlliesKept")) && !State->HasStoryFlag(TEXT("EvidencePublic")),
		"with the co-op stake the settlement becomes a take-over (TookOverCompany, AcceptedPayoff, AlliesKept derived)");
	Mis->SkipScene(); Pump();
	StandNear(Player, FVarman->GetActorLocation(), FVarman->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("VarmanFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Take the keys")), "Mookaiyan hands over the company keys (TookOverCompany)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M8_04")) && State->HasStoryFlag(TEXT("Festival_Decided")) && State->CurrentSave->Money == 7900 && Mis->GetActiveMissionId() == TEXT("M8_05"), "M8_04 complete: Rs. 250, Festival_Decided, M8_05 starts");

	// ---------- M8_05 Then Mann (ASVI, the tea stall, the ending)
	Pump();
	StandNear(Player, FAsvi->GetActorLocation(), FAsvi->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("AsviFest")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("in a year")), "ASVI remembers your sunset promise (Sunset_Follow)");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("TeaShop")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M8_05")) == 2, "walking back to the tea stall completes step 2");
	StandNear(Player, SheruC5->GetActorLocation(), SheruC5->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Sheru")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Tea is on me")), "Sheru Bhai sits you down");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsScenePlaying() && State->HasStoryFlag(TEXT("Ending_NewOwner")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("took over Sri Vengai")), "the campaign resolves to THE NEW OWNER and its ending scene plays");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M8_05")) && State->HasStoryFlag(TEXT("Chapter8_Complete")) && State->CurrentSave->Money == 8400, "M8_05 complete: Rs. 500, Chapter8_Complete set");
	{
		const FTMRelationship BondEnd = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
		UE_LOG(LogTemp, Display, TEXT("TM BOND at the end of the test path: friendship %d trust %d shared missions %d"), BondEnd.Friendship, BondEnd.Trust, BondEnd.SharedMissions.Num());
	}
	MissionCheck(State->HasStoryFlag(TEXT("Ending_NewOwner")) && Mis->GetActiveMissionId() == TEXT("M9_01") && State->CurrentSave->CurrentObjective.ToString().Contains(TEXT("Sheru")), "the ending is kept as a flag and the Chapter 9 epilogue starts (M9_01)");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter8_Complete")) && State->HasStoryFlag(TEXT("Ending_NewOwner")) && State->HasStoryFlag(TEXT("Festival_Deal")) && State->CurrentSave->Money == 8400,
		"after reloading, the ending, the festival decision and the money are back");
	MissionCheck(Mis->GetActiveMissionId() == TEXT("M9_01"), "the reloaded save continues with M9_01 active");

	// ---------- voice lines (the recordings are not made yet; this tests the playback pipeline with a 1.2 s test tone)
	{
		UTMVoiceSubsystem* Voice = World->GetSubsystem<UTMVoiceSubsystem>();
		MissionCheck(Voice != nullptr, "the voice subsystem exists");
		if (Voice)
		{
			MissionCheck(UTMVoiceSubsystem::MakeLineId(TEXT("chapter7"), TEXT("Varman_Meet"), 0) == TEXT("VO_chapter7_Varman_Meet_00"), "line IDs match docs/voice/Voice_Script.csv");
			MissionCheck(Voice->HasLine(TEXT("_selftest"), TEXT("VO__selftest_beep_00")) && !Voice->HasLine(TEXT("chapter7"), TEXT("VO_chapter7_Varman_Meet_00")), "the imported test tone is found by its ID; unrecorded lines are not");
			const float Len = Voice->PlayLine(TEXT("_selftest"), TEXT("VO__selftest_beep_00"));
			MissionCheck(Len > 1.0f && Len < 1.5f && Voice->IsPlaying(), "the test recording plays and reports its length (about 1.2 s)");
			Voice->StopLine();
			MissionCheck(!Voice->IsPlaying(), "stopping ends the line");
			State->bVoiceEnabled = false;
			MissionCheck(Voice->PlayLine(TEXT("_selftest"), TEXT("VO__selftest_beep_00")) == 0.f && !Voice->IsPlaying(), "with voices switched off nothing plays");
			State->bVoiceEnabled = true;

			// a scene line with a (pretend) 9 second recording: the voice starts, the subtitle waits for it, skipping stops it
			USoundBase* Beep = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Voice/_selftest/VO__selftest_beep_00.VO__selftest_beep_00"));
			MissionCheck(Beep != nullptr, "the test tone loads as a sound asset");
			Voice->RegisterTestLine(TEXT("VO_chapter7_Jill_Idle_00"), Beep, 9.f);
			MissionCheck(Mis->PlayScene(TEXT("Jill_Idle")) && Voice->IsPlaying() && Voice->GetPlayingId() == TEXT("VO_chapter7_Jill_Idle_00") && FMath::IsNearlyEqual(Mis->GetCurrentLineSeconds(), 9.6f, 0.01f),
				"a scene line plays its recording and the subtitle waits for it (9.6 s)");
			Mis->SkipScene();
			MissionCheck(!Voice->IsPlaying(), "skipping the scene stops the voice");
			MissionCheck(Mis->PlayScene(TEXT("Jung_Idle")) && !Voice->IsPlaying() && FMath::IsNearlyEqual(Mis->GetCurrentLineSeconds(), 5.2f, 0.01f), "a line without a recording is a plain 5.2 s subtitle");
			Mis->SkipScene();
			int32 Voiced = 0, Total = 0;
			Mis->CountVoicedLines(Voiced, Total);
			MissionCheck(Voiced == 1 && Total > 600, "the coverage report counts 1 voiced line of all the scene lines");
			Voice->ClearTestLines();
		}
	}

	// ======================= Chapter 9: Epilogue (Doom), played from the NewOwner / Festival_Deal path just reloaded
	Pump();
	ATMCharacter* DoomN = FindNpc(World, TEXT("Doom"));
	ATMCharacter* JillG = FindNpc(World, TEXT("JillGround"));
	MissionCheck(DoomN && JillG && FVector::Dist2D(DoomN->GetActorLocation(), MarkerLoc(World, TEXT("M_CricketGround"))) < 3500.f, "Doom and Jill wait at the cricket ground");
	if (!DoomN || !JillG) { UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: FAIL")); return; }
	MissionCheck(Mis->GetStepCount(TEXT("M9_01")) == 3 && Mis->GetStepCount(TEXT("M9_02")) == 4 && Mis->GetStepCount(TEXT("M9_03")) == 3, "Chapter 9 step counts 3,4,3");
	StandNear(Player, SheruC5->GetActorLocation(), SheruC5->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Sheru")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Sri Vengai board")), "Sheru reads the ending reached (NewOwner) and mentions the black envelope");
	Mis->SkipScene(); Pump();
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("black D")), "Modi shows the envelope signed D");
	Mis->SkipScene(); Pump();
	PlacePlayer(Player, MarkerLoc(World, TEXT("M_CricketGround")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M9_01")) && State->CurrentSave->Money == 8550 && Mis->GetActiveMissionId() == TEXT("M9_02"), "M9_01 complete: Rs. 150, M9_02 starts");
	StandNear(Player, JillG->GetActorLocation(), JillG->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("JillGround")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("Boss Doom")), "Jill takes you to Doom");
	Mis->SkipScene(); Pump();
	StandNear(Player, DoomN->GetActorLocation(), DoomN->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Doom")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("A man who signs")), "Doom reads your festival answer (Festival_Deal)");
	Mis->SkipScene(); Pump();
	const int32 ProfitD = Score(TEXT("Profit"));
	MissionCheck(Mis->IsChoicePending() && Mis->GetChoiceOptionCount() == 4, "the Doom decision appears with 4 answers");
	MissionCheck(Mis->MakeChoice(3) && State->HasStoryFlag(TEXT("Doom_Join")) && Score(TEXT("Profit")) == ProfitD + 3, "answer 4 (take his offer): Profit +3");
	Mis->SkipScene(); Pump();
	StandNear(Player, DoomN->GetActorLocation(), DoomN->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Doom")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("wise answer")), "Doom reacts to your answer (Doom_Join)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M9_02")) && State->HasStoryFlag(TEXT("Doom_Met")) && State->CurrentSave->Money == 8850 && Mis->GetActiveMissionId() == TEXT("M9_03"), "M9_02 complete: Rs. 300, Doom_Met, M9_03 starts");
	PlacePlayer(Player, MarkerLoc(World, TEXT("TeaShop")) + FVector(0.f, 0.f, 94.f), 0.f);
	Pump();
	MissionCheck(Mis->GetStepIndex(TEXT("M9_03")) == 1, "walking back to the tea stall completes step 1");
	StandNear(Player, RahmathC2->GetActorLocation(), RahmathC2->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Rahmath")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("carries a secret")), "Modi notices the secret (Doom_Join)");
	Mis->SkipScene(); Pump();
	StandNear(Player, SheruC5->GetActorLocation(), SheruC5->GetActorForwardVector(), 130.f);
	MissionCheck(Mis->TalkTo(TEXT("Sheru")) && Hud && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("hiding something")), "Sheru closes the epilogue (Doom_Join)");
	Mis->SkipScene(); Pump();
	MissionCheck(Mis->IsMissionCompleted(TEXT("M9_03")) && State->HasStoryFlag(TEXT("Chapter9_Complete")) && State->CurrentSave->Money == 9250, "M9_03 complete: Rs. 400, Chapter9_Complete set");
	MissionCheck(State->CurrentSave->CurrentObjective.ToString().Contains(TEXT("Doom is still out there")) && Mis->GetActiveMissionId().IsNone(), "the objective says the epilogue is complete");
	State->NewGame();
	MissionCheck(State->LoadFromSlot(0) && State->HasStoryFlag(TEXT("Chapter9_Complete")) && State->HasStoryFlag(TEXT("Doom_Join")) && State->HasStoryFlag(TEXT("Ending_NewOwner")) && State->CurrentSave->Money == 9250,
		"after reloading, the epilogue answer, the ending and the money are back");

	// ---------- all six endings (and the two fall-backs) reached through the real finale step, from prepared campaign states
	auto EndingFrom = [&](const TCHAR* Label, TFunction<void()> Setup, const TCHAR* Key)
	{
		State->NewGame();
		Setup();
		Mis->StartMission(TEXT("M8_05"));
		State->AddStoryScore(TEXT("Step_M8_05"), 2);   // the first two steps done: only "sit down with Sheru" is left
		Mis->Evaluate();
		StandNear(Player, SheruC5->GetActorLocation(), SheruC5->GetActorForwardVector(), 130.f);
		Mis->TalkTo(TEXT("Sheru"));
		Mis->SkipScene(); Pump();
		const FString KeyFlag = FString::Printf(TEXT("Ending_%s"), Key);
		const bool bOk = State->HasStoryFlag(FName(*KeyFlag)) && Mis->IsMissionCompleted(TEXT("M8_05"));
		MissionCheck(bOk, TCHAR_TO_UTF8(*FString::Printf(TEXT("%s -> %s"), Label, *KeyFlag)));
		Mis->SkipScene(); Pump();
	};
	EndingFrom(TEXT("read the evidence aloud with Community 10"), [&]() { State->SetStoryFlag(TEXT("Festival_Public")); State->AddStoryScore(TEXT("Community"), 10); }, TEXT("PeoplesVictory"));
	EndingFrom(TEXT("sign the settlement with Profit 10 (no co-op stake)"), [&]() { State->SetStoryFlag(TEXT("Festival_Deal")); State->AddStoryScore(TEXT("Profit"), 10); }, TEXT("TheDeal"));
	EndingFrom(TEXT("hand it to the court with Law 10"), [&]() { State->SetStoryFlag(TEXT("Festival_Court")); State->AddStoryScore(TEXT("Law"), 10); }, TEXT("TheLaw"));
	EndingFrom(TEXT("read the evidence aloud but Community only 3"), [&]() { State->SetStoryFlag(TEXT("Festival_Public")); State->AddStoryScore(TEXT("Community"), 3); }, TEXT("LostOpportunity"));
	EndingFrom(TEXT("read the evidence aloud after exposing Balan (allies lost)"), [&]() { State->SetStoryFlag(TEXT("Festival_Public")); State->SetStoryFlag(TEXT("Betrayal_Expose")); State->AddStoryScore(TEXT("Community"), 10); }, TEXT("LostOpportunity"));
	EndingFrom(TEXT("sign the settlement while holding the co-op stake"), [&]() { State->SetStoryFlag(TEXT("Festival_Deal")); State->SetStoryFlag(TEXT("Varman_Counter")); }, TEXT("NewOwner"));
	EndingFrom(TEXT("walk away with the deepest bond, Loyalty 8"), [&]()
	{
		State->SetStoryFlag(TEXT("Festival_Friends")); State->AddStoryScore(TEXT("Loyalty"), 8);
		State->ModifyRelationship(TEXT("Ajay"), TEXT("Asvi"), 40, 40, 0);
		for (int32 k = 0; k < 5; ++k) { State->RecordSharedMission(TEXT("Ajay"), TEXT("Asvi"), FName(*FString::Printf(TEXT("Shared_Ch8_%d"), k))); }
	}, TEXT("TrueFriendship"));
	EndingFrom(TEXT("walk away without the deep bond"), [&]() { State->SetStoryFlag(TEXT("Festival_Friends")); State->AddStoryScore(TEXT("Loyalty"), 8); }, TEXT("LostOpportunity"));
	State->DeleteSlot(0);
	HangoutCar->ExitVehicle();
	State->NewGame();
	UE_LOG(LogTemp, Display, TEXT("TM MISSION RESULT: %s"), bMissionOk ? TEXT("PASS") : TEXT("FAIL"));
	GetWorldTimerManager().SetTimer(TeaTimer, this, &ATMGameMode::RunTeaShopSelfTest, 1.0f, false);
}

// ======================================================================== tea shop test
void ATMGameMode::TeaCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM TEA %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bTeaOk &= bCond;
}

void ATMGameMode::RunTeaShopSelfTest()
{
	UWorld* World = GetWorld();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	TeaCheck(Player && PC && State, "player, controller and game state exist");
	if (!Player || !PC || !State) { UE_LOG(LogTemp, Display, TEXT("TM TEA RESULT: FAIL")); return; }
	UTMHudWidget* Hud = PC->GetHudWidget();
	State->NewGame();

	ATMTeaCounter* Counter = nullptr;
	for (TActorIterator<ATMTeaCounter> It(World); It; ++It) { Counter = *It; }
	TeaCheck(Counter != nullptr, "the tea stall counter exists in the map");
	if (!Counter) { UE_LOG(LogTemp, Display, TEXT("TM TEA RESULT: FAIL")); return; }
	if (HangoutCar) { HangoutCar->SetActorTransform(FTransform(FRotator(0.f, -90.f, 0.f), FVector(-250.f, 260.f, 40.f)), false, nullptr, ETeleportType::TeleportPhysics); }
	StandNear(Player, Counter->GetActorLocation(), Counter->GetActorForwardVector(), 220.f);   // in front of the counter, facing it
	TeaCheck(Player->FindInteractable() == Counter && Player->GetInteractionPrompt().ToString() == TEXT("Order tea"), "standing at the counter the prompt reads 'Order tea'");
	if (Hud) { Hud->Refresh(); TeaCheck(Hud->IsPromptVisible() && Hud->GetPromptText().ToString().Contains(TEXT("Order tea")), "the HUD shows '[E] Order tea'"); }

	TeaCheck(Player->TryInteract(), "Interact opens the tea menu");
	UTMTeaShopWidget* Shop = PC->GetTeaShop();
	TeaCheck(Shop && Shop->IsInViewport() && PC->bShowMouseCursor, "the menu is on screen in UI mode");
	if (!Shop) { UE_LOG(LogTemp, Display, TEXT("TM TEA RESULT: FAIL")); return; }
	TeaCheck(Shop->WasMenuLoaded() && Shop->GetItemCount() == 4, "menu loaded from teashop.json: 4 items");
	TeaCheck(Shop->GetShopName().ToString() == TEXT("RAHMATH BEGUM'S TEA STALL"), "the stall is named for Modi");
	TeaCheck(Shop->GetItemLabel(0).ToString().Contains(TEXT("Tea (chai)")) && Shop->GetItemLabel(0).ToString().Contains(TEXT("Rs. 10")) && !Shop->GetItemTamil(0).IsEmpty(), "item 1 shows name, price and a Tamil name");
	TeaCheck(Shop->GetMoneyText().ToString() == TEXT("You have Rs. 500"), "the menu shows your money (Rs. 500)");

	TeaCheck(Shop->BuyItem(TEXT("Tea")) && State->CurrentSave->Money == 490, "buying tea costs Rs. 10");
	TeaCheck(Shop->GetStatusText().ToString().Contains(TEXT("You had Tea")) && Shop->GetMoneyText().ToString() == TEXT("You have Rs. 490"), "the menu confirms it and updates the money");
	TeaCheck(FMath::IsNearlyEqual(State->CurrentSave->GameHour, 8.25f, 0.01f), "the clock moves forward 15 minutes (08:15)");
	TeaCheck(State->HasStoryFlag(TEXT("Bought_Tea")) && State->CurrentSave->StoryScores.FindRef(TEXT("TeasBought")) == 1, "the purchase is recorded (flag and count)");
	TeaCheck(!Shop->BuyItem(TEXT("Biryani")) && State->CurrentSave->Money == 490, "an item that is not on the menu is refused");
	State->CurrentSave->Money = 5;
	TeaCheck(!Shop->BuyItem(TEXT("StrongTea")) && State->CurrentSave->Money == 5 && Shop->GetStatusText().ToString().Contains(TEXT("Not enough money")), "too little money: refused with a message, nothing charged");
	TeaCheck(Shop->BuyItem(TEXT("Vadai")) == false, "even the Rs. 8 vadai is refused at Rs. 5");
	State->CurrentSave->Money = 500;

	// Treat ASVI: she must be nearby
	for (TActorIterator<ATMCharacter> It(World); It; ++It) { if (*It != Player && It->CharacterId == ETMCharacterId::Asvi && It->NpcId.IsNone()) { HangoutAsvi = *It; } }
	TeaCheck(HangoutAsvi != nullptr, "ASVI exists");
	if (!HangoutAsvi) { UE_LOG(LogTemp, Display, TEXT("TM TEA RESULT: FAIL")); return; }
	HangoutAsvi->SetActorHiddenInGame(false);
	HangoutAsvi->SetActorLocationAndRotation(FVector(900000.f, 900000.f, 92.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);
	const int32 FriendBefore = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi")).Friendship;
	TeaCheck(!Shop->TreatAsvi() && Shop->GetStatusText().ToString().Contains(TEXT("not here")) && State->CurrentSave->Money == 500, "treating ASVI is refused when she is far away");
	HangoutAsvi->SetActorLocationAndRotation(Counter->GetActorLocation() + Counter->GetActorForwardVector() * 600.f + FVector(0.f, 0.f, 92.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);
	TeaCheck(Shop->TreatAsvi() && State->CurrentSave->Money == 480, "treating ASVI when she is near costs Rs. 20");
	const FTMRelationship R = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
	TeaCheck(R.Friendship == FriendBefore + 3, "friendship with ASVI goes up by 3");
	TeaCheck(Hud && Hud->IsSubtitleVisible() && Hud->GetSubtitleSpeaker().ToString() == TEXT("ASVI") && !Hud->GetSubtitleTamil().IsEmpty() && Hud->GetSubtitleEnglish().ToString().Contains(TEXT("tea is really good")), "ASVI thanks you (Tamil + English subtitle)");
	TeaCheck(!Shop->TreatAsvi() && Shop->GetStatusText().ToString().Contains(TEXT("already")) && State->CurrentSave->Money == 480, "a second treat on the same day is refused");
	State->CurrentSave->Day += 1;
	TeaCheck(Shop->TreatAsvi() && State->CurrentSave->Money == 460, "the next day she can be treated again");

	Shop->CloseShop();
	TeaCheck(!Shop->IsInViewport() && !PC->bShowMouseCursor, "closing the menu returns to gameplay");
	State->NewGame();
	UE_LOG(LogTemp, Display, TEXT("TM TEA RESULT: %s"), bTeaOk ? TEXT("PASS") : TEXT("FAIL"));
	GetWorldTimerManager().SetTimer(RealismTimer, this, &ATMGameMode::RunRealismSelfTest, 1.0f, false);
}

// ======================================================================== realism test (doors, heights, wheels, title screen)
void ATMGameMode::RealismCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM REALISM %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bRealismOk &= bCond;
}

void ATMGameMode::RunRealismSelfTest()
{
	UWorld* World = GetWorld();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ATMPlayerController* PC = Cast<ATMPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	UTMGameStateSubsystem* State = GetGameInstance()->GetSubsystem<UTMGameStateSubsystem>();
	UTMMissionSubsystem* Mis = World->GetSubsystem<UTMMissionSubsystem>();
	RealismCheck(Player && PC && State && Mis, "player, controller, game state and missions exist");
	if (!Player || !PC || !State || !Mis) { UE_LOG(LogTemp, Display, TEXT("TM REALISM RESULT: FAIL")); return; }

	// ---------- automatic doors (no button)
	ATMDoor* Front = nullptr; int32 AutoDoors = 0, DoorCount = 0;
	for (TActorIterator<ATMDoor> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("Door_Front")) && !It->ActorHasTag(TEXT("Door_Garage")) && !It->ActorHasTag(TEXT("Door_Kitchen")) && !It->ActorHasTag(TEXT("Door_Bathroom")) && !It->ActorHasTag(TEXT("Door_AjayRoom")) && !It->ActorHasTag(TEXT("Door_AsviRoom"))) { continue; }
		++DoorCount; if (It->bAutoOpen) { ++AutoDoors; }
		if (It->ActorHasTag(TEXT("Door_Front"))) { Front = *It; }
	}
	RealismCheck(DoorCount == 6 && AutoDoors == 6 && Front, "all 6 house doors exist and are automatic");
	if (!Front) { UE_LOG(LogTemp, Display, TEXT("TM REALISM RESULT: FAIL")); return; }
	// keep ASVI and the car away from the door so only the player matters
	for (TActorIterator<ATMCharacter> It(World); It; ++It) { if (*It != Player) { It->SetActorLocation(FVector(5000.f, 5000.f, 200.f), false, nullptr, ETeleportType::ResetPhysics); } }
	for (TActorIterator<ATMVehicle> It(World); It; ++It) { It->SetActorTransform(FTransform(FRotator(0.f, -90.f, 0.f), FVector(-250.f, 260.f, 40.f)), false, nullptr, ETeleportType::TeleportPhysics); }

	PlacePlayer(Player, FVector(550.f, -1500.f, 95.f), 90.f);
	Front->SetOpen(false);
	Front->TickDoor(0.2f);
	RealismCheck(!Front->IsOpen() && FMath::IsNearlyZero(Front->GetSwingYaw()), "with nobody near, the front door stays shut");
	PlacePlayer(Player, FVector(550.f, -110.f, 95.f), 90.f);
	RealismCheck(Player->FindInteractable() != Front && Player->GetInteractionPrompt().ToString() != TEXT("Open door"), "an automatic door shows no 'Open door' prompt (there is no button)");
	Front->TickDoor(0.05f);
	RealismCheck(Front->IsOpen() && Front->GetSwingYaw() > 1.f && Front->GetSwingYaw() < 80.f, "walking up to it, the door starts to swing (not an instant pop)");
	Front->TickDoor(1.0f);
	RealismCheck(FMath::IsNearlyEqual(Front->GetSwingYaw(), 90.f, 0.5f), "and it ends fully open (90 degrees), swinging away from you into the house");
	{
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(TMAutoDoorTest), false, Player);
		const bool bBlocked = World->SweepSingleByChannel(Hit, FVector(600.f, -100.f, 95.f), FVector(570.f, 300.f, 95.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(35.f, 90.f), Q);
		RealismCheck(!bBlocked, "the open doorway lets a walking capsule straight through");
	}
	PlacePlayer(Player, FVector(550.f, -2000.f, 95.f), 90.f);
	Front->TickDoor(0.5f);
	RealismCheck(Front->IsOpen(), "after you leave it stays open for a moment");
	Front->TickDoor(1.5f);
	Front->TickDoor(1.5f);
	RealismCheck(!Front->IsOpen() && FMath::IsNearlyZero(Front->GetSwingYaw(), 0.5f), "then it swings shut by itself");
	PlacePlayer(Player, FVector(550.f, 160.f, 95.f), -90.f);   // inside the house, coming out
	Front->TickDoor(0.05f); Front->TickDoor(1.5f);
	UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: door swing coming from inside = %.1f degrees (open=%d)"), Front->GetSwingYaw(), Front->IsOpen() ? 1 : 0);
	RealismCheck(Front->GetSwingYaw() < -80.f, "coming from inside, the door swings the other way (outwards), away from you");
	Front->SetOpen(false);

	// ---------- heights
	ATMCharacter* Asvi = nullptr;
	for (TActorIterator<ATMCharacter> It(World); It; ++It) { if (*It != Player && It->CharacterId == ETMCharacterId::Asvi && It->NpcId.IsNone()) { Asvi = *It; } }
	RealismCheck(Asvi != nullptr && Player->CharacterId == ETMCharacterId::Ajay, "AJAY (player) and ASVI exist");
	if (Asvi)
	{
		const float AjayH = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), AsviH = Asvi->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: capsule half-height AJAY %.1f cm, ASVI %.1f cm"), AjayH, AsviH);
		RealismCheck(AsviH < AjayH - 4.f && AsviH > AjayH * 0.85f, "ASVI is a little shorter than AJAY (about 8%)");
		RealismCheck(Asvi->GetActorScale3D().Z < 1.f && FMath::IsNearlyEqual(Player->GetActorScale3D().Z, 1.f), "ASVI's body is scaled down, AJAY's is not");
	}

	// ---------- wheels: each wheel's axle must lie across the car, not tilted
	for (TActorIterator<ATMVehicle> It(World); It; ++It)
	{
		int32 Aligned = 0;
		for (UStaticMeshComponent* W : It->GetWheelVisuals())
		{
			const float Across = FMath::Abs(FVector::DotProduct(W->GetRightVector(), It->GetActorRightVector()));
			UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: %s axle alignment with the car's side axis = %.3f"), *W->GetName(), Across);
			if (Across > 0.98f) { ++Aligned; }
		}
		RealismCheck(Aligned == 4, "all four wheel axles lie across the car (the wheels are upright, not rolled over)");
		break;
	}

	// ---------- the real map: streamed buildings, solid, and not on the roads
	{
		ATMRealWorld* RW = nullptr;
		for (TActorIterator<ATMRealWorld> It(World); It; ++It) { if (It->CityName == TEXT("Tenkasi")) { RW = *It; } }
		RealismCheck(RW && RW->IsBuilt(), "the real-map world (Tenkasi) is built");
		if (RW)
		{
			UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: %d building outlines in %d squares of the binary file, %d loaded now in %d squares"),
				RW->GetFootprintCount(), RW->GetSquareCount(), RW->GetLoadedBuildingCount(), RW->GetLoadedCellCount());
			RealismCheck(RW->IsFromBinaryFile() && RW->GetFootprintCount() >= 1000 && RW->GetFillerHouseCount() == 0, "thousands of real building outlines, read from the compact binary file, no generated filler");
			RealismCheck(RW->GetLoadedCellCount() > 0, "buildings around the start are loaded");

			// streaming: jump 4 km away, the old squares unload and new ones load
			FVector2D FarCentre;
			int32 FarIdx = -1; float BestD = 0.f;
			for (int32 i = 0; i < RW->GetSquareCount(); i += 5) { FVector2D C; if (RW->GetSampleBuildingWorld(i, C) && FVector2D::Distance(C, FVector2D(600, 200)) > BestD && FVector2D::Distance(C, FVector2D(600, 200)) < 450000.f) { BestD = FVector2D::Distance(C, FVector2D(600, 200)); FarIdx = i; } }
			if (FarIdx >= 0 && RW->GetSampleBuildingWorld(FarIdx, FarCentre))
			{
				const int32 CellsBefore = RW->GetLoadedCellCount();
				const FVector Far(FarCentre.X, FarCentre.Y, 95.f);
				PlacePlayer(Player, Far + FVector(0, 0, 600), 0.f);
				RW->EnsureLoadedAround(Far, 40000.f);
				RealismCheck(RW->GetLoadedCellCount() > CellsBefore, "jumping far away loads the buildings there");
				// the building is solid: a ray from above hits its roof
				FHitResult Hit; FCollisionQueryParams Q(SCENE_QUERY_STAT(TMBuildingProbe), true);
				Q.AddIgnoredActor(Player);
				const bool bHit = World->LineTraceSingleByChannel(Hit, Far + FVector(0, 0, 3000), Far - FVector(0, 0, 100), ECC_Visibility, Q);
				RealismCheck(bHit && Hit.GetActor() == RW && Hit.ImpactPoint.Z > 200.f && Hit.ImpactPoint.Z < 1200.f, "a real building footprint is solid (a ray from above hits its roof)");
				UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: roof hit z=%.0f cm at %s"), bHit ? Hit.ImpactPoint.Z : -1.f, *FarCentre.ToString());
				// streaming out: after the tick logic runs near the origin again the far squares unload
				PlacePlayer(Player, FVector(600.f, -700.f, 95.f), 90.f);
				RW->EnsureLoadedAround(FVector(600, -700, 0), 60000.f);
				for (int32 k = 0; k < 6; ++k) { RW->Tick(0.25f); }
				RealismCheck(!RW->IsLoadedAt(FarCentre) && RW->IsLoadedAt(FVector2D(600.f, -700.f)), "coming back, the far squares are unloaded again and the ones near the house are loaded");
			}

			// walking the whole drive route (garage -> gate -> real roads -> tea stall) must never hit a building
			TArray<FVector> Path = { FVector(-250, -250, 95), FVector(600, -700, 95) };
			for (const FVector2D& P2 : RW->GetRoute(TEXT("TeaShop"))) { Path.Add(FVector(P2.X, P2.Y, 95)); }
			int32 Blocked = 0, Segments = 0;
			FCollisionQueryParams SweepQ(SCENE_QUERY_STAT(TMRouteWalk), false, Player);
			for (int32 i = 0; i + 1 < Path.Num(); ++i)
			{
				if (i % 8 == 0) { RW->EnsureLoadedAround(Path[i], 25000.f); }
				FHitResult H;
				if (World->SweepSingleByChannel(H, Path[i], Path[i + 1], FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(35.f, 90.f), SweepQ)) { ++Blocked; UE_LOG(LogTemp, Display, TEXT("TM REALISM route blocked at %s by %s"), *Path[i].ToCompactString(), *GetNameSafe(H.GetActor())); }
				++Segments;
			}
			UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: walked %d route segments, %d blocked"), Segments, Blocked);
			RealismCheck(Segments > 50 && Blocked == 0, "a person can walk the whole 772 m route to the tea stall along the real roads without hitting a building");
		}
	}

	// ---------- a second city: Tirunelveli, built from the same compact binary format, placed at its real bearing, distance shortened
	{
		ATMRealWorld *Tenkasi = nullptr, *Tvl = nullptr;
		for (TActorIterator<ATMRealWorld> It(World); It; ++It) { if (It->CityName == TEXT("Tenkasi")) { Tenkasi = *It; } else if (It->CityName == TEXT("Tirunelveli")) { Tvl = *It; } }
		RealismCheck(Tenkasi && Tvl && Tvl->IsBuilt() && Tvl->IsFromBinaryFile(), "Tirunelveli exists as a second city built from a binary building file");
		if (Tenkasi && Tvl)
		{
			const float KmApart = FVector::Dist2D(Tenkasi->GetActorLocation(), Tvl->GetActorLocation()) / 100000.f;
			UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: Tirunelveli has %d buildings in %d squares, %d roads (%d segments), built in %.0f ms; it is %.1f km from Tenkasi in the game (51 km in reality)"),
				Tvl->GetFootprintCount(), Tvl->GetSquareCount(), Tvl->GetRoadCount(), Tvl->GetRoadSegmentCount(), Tvl->GetBuildMilliseconds(), KmApart);
			RealismCheck(Tvl->GetFootprintCount() > 100000 && Tvl->GetRoadCount() > 3000, "Tirunelveli has more than 100,000 real building outlines and thousands of real roads");
			RealismCheck(KmApart > 19.f && KmApart < 22.f, "it is placed about 20 km from Tenkasi (the real 51 km times 0.4)");

			// go there: its buildings stream in, Tenkasi's stream out
			const TArray<FVector2D> Road = Tvl->GetSampleRoadWorld();
			RealismCheck(Road.Num() >= 30, "a long real road of Tirunelveli is available for the walk test");
			if (Road.Num() >= 30)
			{
				const FVector Start(Road[0].X, Road[0].Y, 95.f);
				PlacePlayer(Player, Start, 0.f);
				const int32 TenkasiBefore = Tenkasi->GetLoadedCellCount();
				for (int32 k = 0; k < 40; ++k) { Tenkasi->Tick(0.25f); Tvl->Tick(0.25f); }
				UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: in Tirunelveli: %d squares loaded there (%d buildings), Tenkasi has %d squares loaded (was %d)"),
					Tvl->GetLoadedCellCount(), Tvl->GetLoadedBuildingCount(), Tenkasi->GetLoadedCellCount(), TenkasiBefore);
				RealismCheck(Tvl->GetLoadedCellCount() >= 8 && Tvl->GetLoadedBuildingCount() > 500, "arriving in Tirunelveli, its buildings stream in around you");
				RealismCheck(Tenkasi->GetLoadedCellCount() == 0, "and Tenkasi's buildings are unloaded (only one city's buildings are in memory)");
				FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(TMCityProbe), true); Q.AddIgnoredActor(Player);
				FVector2D SampleB;
				bool bRoof = false;
				for (int32 n = 0; n < Tvl->GetSquareCount() && !bRoof; n += 37)
				{
					if (!Tvl->GetSampleBuildingWorld(n, SampleB)) { continue; }
					Tvl->EnsureLoadedAround(FVector(SampleB.X, SampleB.Y, 0.f), 20000.f);
					const FVector Top(SampleB.X, SampleB.Y, 3000.f);
					bRoof = World->LineTraceSingleByChannel(H, Top, Top - FVector(0, 0, 3100), ECC_Visibility, Q) && H.GetActor() == Tvl && H.ImpactPoint.Z > 200.f;
				}
				RealismCheck(bRoof, "a Tirunelveli building is solid (a ray from above hits its roof)");
				int32 Blocked = 0, Segs = 0;
				FCollisionQueryParams SQ(SCENE_QUERY_STAT(TMCityWalk), false, Player);
				for (int32 i = 0; i + 1 < FMath::Min(Road.Num(), 60); ++i)
				{
					if (i % 6 == 0) { Tvl->EnsureLoadedAround(FVector(Road[i].X, Road[i].Y, 0.f), 25000.f); }
					FHitResult SH;
					if (World->SweepSingleByChannel(SH, FVector(Road[i].X, Road[i].Y, 95.f), FVector(Road[i + 1].X, Road[i + 1].Y, 95.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(35.f, 90.f), SQ)) { ++Blocked; }
					++Segs;
				}
				UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: walked %d segments of a Tirunelveli road, %d blocked"), Segs, Blocked);
				RealismCheck(Segs >= 20 && Blocked == 0, "a person can walk along a long real Tirunelveli road without hitting a building");
				// back home: Tenkasi loads again
				PlacePlayer(Player, FVector(600.f, -700.f, 95.f), 90.f);
				for (int32 k = 0; k < 40; ++k) { Tenkasi->Tick(0.25f); Tvl->Tick(0.25f); }
				RealismCheck(Tenkasi->GetLoadedCellCount() >= 8 && Tvl->GetLoadedCellCount() == 0, "back in Tenkasi its buildings load again and Tirunelveli's unload");
			}
		}
	}

	// ---------- the shortened highway between Tenkasi and Tirunelveli
	{
		TArray<ATMRealWorld*> Cities, Hwys;
		for (TActorIterator<ATMRealWorld> It(World); It; ++It)
		{
			if (It->CityName.StartsWith(TEXT("Highway"))) { Hwys.Add(*It); } else { Cities.Add(*It); }
		}
		RealismCheck(Cities.Num() == 8, "eight cities exist (Tenkasi, Tirunelveli, Madurai, Sivaganga, Virudhunagar, Kalasalingam, Thoothukudi, Kanyakumari)");
		RealismCheck(Hwys.Num() == 7, "seven shortened highways join them");
		int32 TotalBlocked = 0;
		for (ATMRealWorld* Hwy : Hwys)
		{
			RealismCheck(Hwy->IsBuilt() && Hwy->GetRoadCount() == 1, "a highway exists as one road");
			const TArray<FVector2D> H = Hwy->GetSampleRoadWorld();
			double LenCm = 0.0;
			for (int32 i = 0; i + 1 < H.Num(); ++i) { LenCm += FVector2D::Distance(H[i], H[i + 1]); }
			UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: %s has %d points, %.2f km long"), *Hwy->CityName, H.Num(), LenCm / 100000.0);
			RealismCheck(H.Num() >= 30 && LenCm > 20000.0, "the highway is longer than 200 m");
			int32 Blocked = 0;
			FCollisionQueryParams SQ(SCENE_QUERY_STAT(TMHighway), false, Player);
			for (int32 i = 0; i + 1 < H.Num(); ++i)
			{
				if (i % 4 == 0) { for (ATMRealWorld* C : Cities) { C->EnsureLoadedAround(FVector(H[i].X, H[i].Y, 0.f), 25000.f); } }
				FHitResult SH;
				if (World->SweepSingleByChannel(SH, FVector(H[i].X, H[i].Y, 120.f), FVector(H[i + 1].X, H[i + 1].Y, 120.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(110.f, 100.f), SQ))
				{
					++Blocked;
					UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: %s segment %d blocked at (%.0f, %.0f) by %s"), *Hwy->CityName, i, SH.ImpactPoint.X, SH.ImpactPoint.Y, SH.GetActor() ? *SH.GetActor()->GetActorLabel() : TEXT("?"));
				}
			}
			TotalBlocked += Blocked;
		}
		RealismCheck(TotalBlocked == 0, "a car-size sweep along every highway meets no building");
	}

	// ---------- the cutscene player (videos themselves are made outside the game; these checks need no video file)
	{
		UTMCutsceneSubsystem* Cs = World->GetSubsystem<UTMCutsceneSubsystem>();
		RealismCheck(Cs != nullptr, "the cutscene player exists");
		if (Cs)
		{
			RealismCheck(UTMCutsceneSubsystem::FileNameFor(TEXT("C01")) == TEXT("C01_oru_nalla_kaalai.mp4") && UTMCutsceneSubsystem::FileNameFor(TEXT("C05")) == TEXT("C05_garage_day.mp4")
				&& UTMCutsceneSubsystem::FileNameFor(TEXT("C09")).IsEmpty(), "cutscene ids map to the file names agreed with the video makers");
			RealismCheck(UTMCutsceneSubsystem::IsDisabledByCommandLine(), "cutscenes are switched off during automated runs");
			RealismCheck(!Cs->Play(TEXT("C01")) && !Cs->IsPlaying(), "an automated run never starts a video");
			RealismCheck(!Cs->Play(TEXT("C01"), true, TEXT("D:/no/such/video.mp4")) && !Cs->IsPlaying() && Cs->GetStartedCount() == 0, "a missing video file is skipped, the game is not blocked and nothing is playing");
			Cs->Skip();
			RealismCheck(!Cs->IsPlaying(), "skip with nothing playing does nothing");
			UTMMissionSubsystem* MisSub = World->GetSubsystem<UTMMissionSubsystem>();
			RealismCheck(MisSub && MisSub->GetCutsceneOnStart(TEXT("M1_01")) == TEXT("C01") && MisSub->GetCutsceneOnStart(TEXT("M1_04")) == TEXT("C04") && MisSub->GetCutsceneOnStart(TEXT("M1_05")) == TEXT("C05")
				&& MisSub->GetStepCutscene(TEXT("M1_02"), 0) == TEXT("C02") && MisSub->GetStepCutscene(TEXT("M1_03"), 0) == TEXT("C03"), "the five videos are attached to their Chapter 1 moments in the mission data");
		}
	}

	// ---------- people and landmarks of the cities
	{
		int32 People = 0, WithMesh = 0, Animating = 0, Walkers = 0, Landmarks = 0;
		for (TActorIterator<ATMAmbientNpc> It(World); It; ++It)
		{
			++People;
			if (It->HasMesh()) { ++WithMesh; }
			if (It->IsAnimating()) { ++Animating; }
			if (It->PoseKind == 2 && !It->WalkTo.IsNearlyZero()) { ++Walkers; }
		}
		for (TActorIterator<AActor> It(World); It; ++It) { if (It->GetActorLabel().StartsWith(TEXT("LM_")) && It->GetActorLabel().EndsWith(TEXT("_Name"))) { ++Landmarks; } }
		UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: %d background people (%d with a body, %d animating, %d walkers), %d named landmarks"), People, WithMesh, Animating, Walkers, Landmarks);
		RealismCheck(People >= 150, "at least 150 background people stand, sit or walk in the cities");
		RealismCheck(WithMesh == People && Animating == People, "every one has a body and a running animation");
		RealismCheck(Walkers > 20, "many of them walk a path");
		RealismCheck(Landmarks >= 30, "at least 30 named real landmarks are placed in the cities");
		for (const TCHAR* Needed : { TEXT("Kalasalingam_University"), TEXT("Vivekananda_Rock"), TEXT("Thiruvalluvar_Statue"), TEXT("Madurai_Junction"), TEXT("Our_Lady_of_Snows"), TEXT("Tuticorin_Port"), TEXT("Meenakshi") })
		{
			bool bFound = false;
			for (TActorIterator<AActor> It(World); It && !bFound; ++It) { const FString L = It->GetActorLabel(); bFound = L.StartsWith(TEXT("LM_")) && L.EndsWith(TEXT("_Name")) && L.Contains(Needed); }
			if (!bFound) { UE_LOG(LogTemp, Display, TEXT("TM REALISM measured: landmark %s is MISSING"), Needed); }
			RealismCheck(bFound, "each required landmark (Kalasalingam University, Vivekananda Rock, Thiruvalluvar Statue, Madurai Junction, Basilica, Port, Meenakshi temple) is placed");
		}
	}

	// ---------- wardrobe: garments are separate meshes that follow the body skeleton
	State->NewGame();
	{
		UTMOutfitComponent* Out = Player->Outfit;
		RealismCheck(Out != nullptr, "AJAY has an outfit component");
		RealismCheck(TMWardrobe::CatalogueCount() >= 17 && TMWardrobe::PaletteSize() == 16, "the wardrobe catalogue (17+ items) and the 16-colour palette are loaded");
		int32 MeshesOk = 0;
		for (const TCHAR* G : { TEXT("TShirt"), TEXT("Shirt"), TEXT("Jeans"), TEXT("Trousers"), TEXT("Shorts"), TEXT("Shoes") })
		{
			for (const bool bMale : { true, false }) { if (StaticLoadObject(USkeletalMesh::StaticClass(), nullptr, *TMWardrobe::GarmentMeshPath(FName(G), bMale))) { ++MeshesOk; } }
		}
		RealismCheck(MeshesOk == 12, "all 12 garment meshes (6 shapes x male/female body) load");
		if (Out)
		{
			Out->Refresh();
			USkeletalMeshComponent* Body = Player->GetMesh();
			RealismCheck(Out->GetPieceMeshName(TEXT("Top")) == TEXT("GM_Manny_TShirt") && Out->GetPieceMeshName(TEXT("Bottom")) == TEXT("GM_Manny_Jeans") && !Out->IsWearing(TEXT("Shoes")),
				"AJAY starts in the casual shirt and jeans, no shoes (each is its own mesh)");
			USkeletalMeshComponent* Top = Out->GetPiece(TEXT("Top"));
			RealismCheck(Top && Top->GetAttachParent() == Body && Top->LeaderPoseComponent.Get() == Body, "the shirt is attached to the body and follows its skeleton");
			if (Top)
			{
				const FBox BB = Body->Bounds.GetBox(), TB = Top->Bounds.GetBox();
				RealismCheck(TB.Min.X >= BB.Min.X - 5.f && TB.Max.X <= BB.Max.X + 5.f && TB.Min.Y >= BB.Min.Y - 5.f && TB.Max.Y <= BB.Max.Y + 5.f && TB.Min.Z >= BB.Min.Z - 5.f && TB.Max.Z <= BB.Max.Z + 5.f,
					"the shirt is fitted to the body (its box lies within the body box plus 5 cm)");
				RealismCheck(FVector::Dist(Body->GetBoneLocation(TEXT("hand_l")), Top->GetBoneLocation(TEXT("hand_l"))) < 0.5f && FVector::Dist(Body->GetBoneLocation(TEXT("calf_r")), Top->GetBoneLocation(TEXT("calf_r"))) < 0.5f,
					"the garment's bones sit exactly on the body's bones");
			}
			// change items, colours, mix and match
			State->UnlockClothing(TEXT("Ajay_FestivalShirt")); State->UnlockClothing(TEXT("Ajay_Shorts")); State->UnlockClothing(TEXT("Ajay_Sneakers")); State->UnlockClothing(TEXT("Ajay_MysteryShirt"));
			State->EquipClothing(ETMCharacterId::Ajay, TEXT("Top"), TEXT("Ajay_FestivalShirt"));
			Out->Refresh();
			RealismCheck(Out->GetPieceMeshName(TEXT("Top")) == TEXT("GM_Manny_Shirt") && Out->GetPieceColor(TEXT("Top")).Equals(FLinearColor(FColor::FromHex(TEXT("#8C1B2B"))), 0.01f), "equipping the festival shirt swaps the top to the long-sleeve shirt in maroon");
			State->EquipClothing(ETMCharacterId::Ajay, TEXT("Bottom"), TEXT("Ajay_Shorts"));
			State->EquipClothing(ETMCharacterId::Ajay, TEXT("Shoes"), TEXT("Ajay_Sneakers"));
			Out->Refresh();
			RealismCheck(Out->GetPieceMeshName(TEXT("Bottom")) == TEXT("GM_Manny_Shorts") && Out->GetPieceMeshName(TEXT("Shoes")) == TEXT("GM_Manny_Shoes") && Out->GetPieceMeshName(TEXT("Top")) == TEXT("GM_Manny_Shirt"), "shorts and sneakers can be mixed with the shirt (each slot changes alone)");
			State->StepSlotColour(ETMCharacterId::Ajay, TEXT("Bottom"), +1);
			Out->Refresh();
			RealismCheck(Out->GetPieceColor(TEXT("Bottom")).Equals(TMWardrobe::PaletteColor(0), 0.01f) && Out->GetPieceColor(TEXT("Top")).Equals(FLinearColor(FColor::FromHex(TEXT("#8C1B2B"))), 0.01f), "changing the bottom's colour leaves the top's colour alone");
			State->StepSlotColour(ETMCharacterId::Ajay, TEXT("Bottom"), -1);
			RealismCheck(State->GetSlotColour(ETMCharacterId::Ajay, TEXT("Bottom")) == -1, "stepping the colour back returns to the item's own colour");
			State->StepSlotColour(ETMCharacterId::Ajay, TEXT("Top"), +1); State->StepSlotColour(ETMCharacterId::Ajay, TEXT("Top"), +1);
			State->EquipClothing(ETMCharacterId::Ajay, TEXT("Top"), TEXT("Ajay_CasualShirt"));
			RealismCheck(State->GetSlotColour(ETMCharacterId::Ajay, TEXT("Top")) == -1, "a different item starts in its own colour (the colour override is reset)");
			// saved and restored
			State->StepSlotColour(ETMCharacterId::Ajay, TEXT("Top"), +1); State->StepSlotColour(ETMCharacterId::Ajay, TEXT("Top"), +1); State->StepSlotColour(ETMCharacterId::Ajay, TEXT("Top"), +1);   // palette index 2 (grey)
			RealismCheck(State->SaveToSlot(7), "the outfit is saved to a slot");
			State->NewGame();
			Out->Refresh();
			RealismCheck(Out->GetPieceMeshName(TEXT("Bottom")) == TEXT("GM_Manny_Jeans") && !Out->IsWearing(TEXT("Shoes")), "New Game puts AJAY back in jeans without shoes");
			RealismCheck(State->LoadFromSlot(7), "the slot loads");
			Out->Refresh();
			RealismCheck(Out->GetPieceMeshName(TEXT("Bottom")) == TEXT("GM_Manny_Shorts") && Out->GetPieceMeshName(TEXT("Shoes")) == TEXT("GM_Manny_Shoes") && Out->GetPieceColor(TEXT("Top")).Equals(TMWardrobe::PaletteColor(2), 0.01f), "loading the save brings back the shorts, shoes and the grey top");
			State->DeleteSlot(7);
			// an owned item with no catalogue entry draws nothing and does not crash
			State->EquipClothing(ETMCharacterId::Ajay, TEXT("Top"), TEXT("Ajay_MysteryShirt"));
			Out->Refresh();
			RealismCheck(!Out->IsWearing(TEXT("Top")), "an item without a catalogue entry is listed but draws nothing");
			// the wardrobe screen's colour row drives the same data
			if (UTMWardrobeWidget* W = CreateWidget<UTMWardrobeWidget>(PC, UTMWardrobeWidget::StaticClass()))
			{
				State->NewGame();
				W->SetCharacter(ETMCharacterId::Ajay);
				RealismCheck(W->GetColourText(TEXT("Top")).ToString() == TEXT("Original"), "the wardrobe's Top colour row starts at 'Original'");
				W->StepColour(TEXT("Top"), +1);
				RealismCheck(W->GetColourText(TEXT("Top")).ToString() == TEXT("White") && State->GetSlotColour(ETMCharacterId::Ajay, TEXT("Top")) == 0, "its > button moves to the first palette colour (White)");
				Out->Refresh();
				RealismCheck(Out->GetPieceColor(TEXT("Top")).Equals(TMWardrobe::PaletteColor(0), 0.01f), "and the shirt on the character turns white");
			}
			State->NewGame();
			Out->Refresh();
		}
		// ASVI wears the female-body set; story NPCs keep their plain look
		ATMCharacter* AsviChar = nullptr; ATMCharacter* RahmathChar = nullptr;
		for (TActorIterator<ATMCharacter> It(World); It; ++It)
		{
			if (*It != Player && It->CharacterId == ETMCharacterId::Asvi && It->NpcId.IsNone()) { AsviChar = *It; }
			if (It->NpcId == TEXT("Rahmath")) { RahmathChar = *It; }
		}
		RealismCheck(AsviChar && AsviChar->Outfit, "ASVI is in the world with an outfit component");
		if (AsviChar && AsviChar->Outfit)
		{
			AsviChar->Outfit->Refresh();
			RealismCheck(AsviChar->Outfit->GetPieceMeshName(TEXT("Top")) == TEXT("GM_Quinn_TShirt") && AsviChar->Outfit->GetPieceMeshName(TEXT("Bottom")) == TEXT("GM_Quinn_Jeans"), "ASVI wears the teal top and jeans cut for her body (Quinn set)");
			RealismCheck(AsviChar->GetActorScale3D().X < 0.95f, "and she is still shorter than AJAY");
		}
		if (RahmathChar && RahmathChar->Outfit) { RahmathChar->Outfit->Refresh(); }
		RealismCheck(RahmathChar && RahmathChar->Outfit && RahmathChar->Outfit->IsWearing(TEXT("Top")) && RahmathChar->Outfit->IsWearing(TEXT("Bottom")), "Modi (a story NPC) is dressed with her own top and trousers (not the saved wardrobe of the player)");
	}

	// ---------- title screen
	State->NewGame();
	UTMStartScreenWidget* Start = PC->OpenStartScreen();
	RealismCheck(Start && Start->IsInViewport() && PC->bShowMouseCursor, "the title screen opens in UI mode");
	if (Start)
	{
		RealismCheck(Start->HasPoster(), "the poster image loads from Content/UI");
		RealismCheck(Start->GetTitleText().ToString() == TEXT("GTA THENNADU") && Start->GetPlayLabel().ToString() == TEXT("PLAY"), "it shows the game name and a PLAY button");
		RealismCheck(PC->GetHudWidget() && FMath::IsNearlyZero(PC->GetHudWidget()->GetRenderOpacity()), "the HUD is hidden behind the title screen");
		RealismCheck(Mis->GetActiveMissionId().IsNone(), "no mission has started yet");
		Start->Play();
		RealismCheck(!Start->IsInViewport() && !PC->bShowMouseCursor, "PLAY closes the title screen and gives control back");
		RealismCheck(PC->GetHudWidget() && FMath::IsNearlyEqual(PC->GetHudWidget()->GetRenderOpacity(), 1.f), "the HUD is back");
		RealismCheck(Mis->GetActiveMissionId() == TEXT("M1_01"), "PLAY begins Chapter 1 (M1_01)");
		Start->Play();   // pressing it twice must be harmless
		RealismCheck(Mis->GetActiveMissionId() == TEXT("M1_01") && Mis->GetStepIndex(TEXT("M1_01")) == 0, "a second PLAY does not restart the mission");
	}
	State->NewGame();
	UE_LOG(LogTemp, Display, TEXT("TM REALISM RESULT: %s"), bRealismOk ? TEXT("PASS") : TEXT("FAIL"));
}


// ======================================================================== hero models (local-only assets, run with -TMHeroTest)
void ATMGameMode::HeroCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM HERO %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bHeroOk &= bCond;
}

void ATMGameMode::RunHeroSelfTest()
{
	UWorld* World = GetWorld();
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	HeroCheck(Player != nullptr, "the player exists");
	if (!Player) { UE_LOG(LogTemp, Display, TEXT("TM HERO RESULT: FAIL")); return; }
	HeroCheck(!ATMCharacter::bForceMannequins, "mannequins are not forced in this run");
	HeroCheck(Player->IsHeroModel() && Player->GetBodyMeshName() == TEXT("SKM_Hero_Ajay"), "AJAY is drawn with the hero model");
	USkeletalMeshComponent* Body = Player->GetMesh();
	UTMHeroAnimInstance* AI = Body ? Cast<UTMHeroAnimInstance>(Body->GetAnimInstance()) : nullptr;
	HeroCheck(AI && AI->HasAllClips(), "AJAY has the hero animation instance with idle, walk and run clips");
	int32 Mats = 0, Good = 0;
	for (int32 i = 0; Body && i < Body->GetNumMaterials(); ++i) { ++Mats; if (UMaterialInterface* M = Body->GetMaterial(i)) { Good += M->GetName().StartsWith(TEXT("MI_")) ? 1 : 0; } }
	HeroCheck(Mats == 5 && Good == Mats, "all 5 of AJAY's material slots use the hero material instances");
	HeroCheck(FMath::IsNearlyEqual(Player->GetActorScale3D().Z, 1.f), "the hero keeps actor scale 1 (heights are built in)");
	const FBox AB = Body->Bounds.GetBox();
	HeroCheck(AB.GetSize().Z > 170.f && AB.GetSize().Z < 200.f, "AJAY is between 1.70 m and 2.00 m tall including hair");

	// ASVI, a short distance away, as the hangout companion would be
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATMCharacter* Asvi = World->SpawnActor<ATMCharacter>(ATMCharacter::StaticClass(), Player->GetActorLocation() + FVector(0, 250, 0), FRotator::ZeroRotator, SP);
	if (Asvi) { Asvi->SetCharacterId(ETMCharacterId::Asvi); }
	HeroCheck(Asvi && Asvi->IsHeroModel() && Asvi->GetBodyMeshName() == TEXT("SKM_Hero_Asvi"), "ASVI is drawn with the hero model");
	if (Asvi)
	{
		const FBox SB = Asvi->GetMesh()->Bounds.GetBox();
		HeroCheck(SB.GetSize().Z < AB.GetSize().Z && SB.GetSize().Z > 0.85f * AB.GetSize().Z, "ASVI is a little shorter than AJAY (not scaled twice)");
	}
	// A story NPC with an ASVI body keeps the mannequin (hero models are only for the two playable-story characters)
	ATMCharacter* Npc = World->SpawnActor<ATMCharacter>(ATMCharacter::StaticClass(), Player->GetActorLocation() + FVector(0, -250, 0), FRotator::ZeroRotator, SP);
	if (Npc) { Npc->NpcId = TEXT("TestNpc"); Npc->SetCharacterId(ETMCharacterId::Afi); }
	HeroCheck(Npc && !Npc->IsHeroModel() && Npc->GetBodyMeshName() == TEXT("SKM_Quinn_Simple"), "AFI (a story NPC) keeps the Quinn mannequin");

	// Pose after a moment: a hand must hang well below the shoulder (the bind pose is a T-pose with the hand at shoulder height)
	TWeakObjectPtr<ATMCharacter> WA(Player), WS(Asvi);
	GetWorldTimerManager().SetTimer(HeroTimer, FTimerDelegate::CreateWeakLambda(this, [this, WA, WS]()
	{
		auto HandDrop = [](ATMCharacter* C) -> float
		{
			USkeletalMeshComponent* B = C ? C->GetMesh() : nullptr;
			if (!B) { return -1.f; }
			B->RefreshBoneTransforms();
			return B->GetSocketLocation(TEXT("LeftArm")).Z - B->GetSocketLocation(TEXT("LeftHand")).Z;
		};
		ATMCharacter* P = WA.Get();
		const float DropA = HandDrop(P), DropS = HandDrop(WS.Get());
		UE_LOG(LogTemp, Display, TEXT("TM HERO measured: AJAY hand drop %.1f cm, ASVI hand drop %.1f cm"), DropA, DropS);
		HeroCheck(DropA > 25.f, "AJAY's idle pose has the arm hanging (animation is playing, not the T-pose)");
		HeroCheck(DropS > 25.f, "ASVI's idle pose has the arm hanging");
		// Blending: pretend speeds and read the weights the instance chose (the real movement depends on what is in front of the player)
		UTMHeroAnimInstance* A2 = P ? Cast<UTMHeroAnimInstance>(P->GetMesh()->GetAnimInstance()) : nullptr;
		if (A2) { A2->SetSpeedOverride(300.f); }
		FTimerHandle Walk, Run;
		GetWorldTimerManager().SetTimer(Walk, FTimerDelegate::CreateWeakLambda(this, [this, WA]()
		{
			ATMCharacter* P3 = WA.Get();
			UTMHeroAnimInstance* A3 = P3 ? Cast<UTMHeroAnimInstance>(P3->GetMesh()->GetAnimInstance()) : nullptr;
			UE_LOG(LogTemp, Display, TEXT("TM HERO measured: speed %.0f, walk weight %.2f, run weight %.2f"), A3 ? A3->GetSpeed() : -1.f, A3 ? A3->GetWalkWeight() : -1.f, A3 ? A3->GetRunWeight() : -1.f);
			HeroCheck(A3 && A3->GetWalkWeight() > 0.99f && A3->GetRunWeight() > 0.3f && A3->GetRunWeight() < 0.99f, "at 300 cm/s the instance is fully walking and part way to the run take");
			if (A3) { A3->SetSpeedOverride(600.f); }
		}), 0.6f, false);
		GetWorldTimerManager().SetTimer(Run, FTimerDelegate::CreateWeakLambda(this, [this, WA]()
		{
			ATMCharacter* P3 = WA.Get();
			UTMHeroAnimInstance* A3 = P3 ? Cast<UTMHeroAnimInstance>(P3->GetMesh()->GetAnimInstance()) : nullptr;
			UE_LOG(LogTemp, Display, TEXT("TM HERO measured: speed %.0f, walk weight %.2f, run weight %.2f"), A3 ? A3->GetSpeed() : -1.f, A3 ? A3->GetWalkWeight() : -1.f, A3 ? A3->GetRunWeight() : -1.f);
			HeroCheck(A3 && A3->GetRunWeight() > 0.99f, "at 600 cm/s the instance is fully running");
			if (A3) { A3->SetSpeedOverride(-1.f); }
			UE_LOG(LogTemp, Display, TEXT("TM HERO RESULT: %s"), bHeroOk ? TEXT("PASS") : TEXT("FAIL"));
		}), 1.2f, false);
	}), 2.0f, false);
}

// ---------------------------------------------------------------- the faces, skin and dress of the non-hero people
void ATMGameMode::LookCheck(bool bCond, const char* What)
{
	UE_LOG(LogTemp, Display, TEXT("TM LOOK %s: %s"), bCond ? TEXT("ok  ") : TEXT("FAIL"), UTF8_TO_TCHAR(What));
	bLookOk &= bCond;
}

void ATMGameMode::RunLookSelfTest()
{
	UWorld* World = GetWorld();
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Make = [&](FName Id, ETMCharacterId Body, float X) -> ATMCharacter*
	{
		ATMCharacter* N = World->SpawnActor<ATMCharacter>(FVector(X, 6000.f, 200.f), FRotator::ZeroRotator, SP);
		if (N) { N->NpcId = Id; N->SetCharacterId(Body); }
		return N;
	};
	TWeakObjectPtr<ATMCharacter> Mama = Make(TEXT("Mama"), ETMCharacterId::Ajay, 6000.f);
	TWeakObjectPtr<ATMCharacter> Rahmath = Make(TEXT("Rahmath"), ETMCharacterId::Afi, 6300.f);
	TWeakObjectPtr<ATMCharacter> Gopal = Make(TEXT("Gopal"), ETMCharacterId::Ajay, 6600.f);
	TWeakObjectPtr<ATMCharacter> Ajay = Make(NAME_None, ETMCharacterId::Ajay, 6900.f);
	LookCheck(Mama.IsValid() && Rahmath.IsValid() && Gopal.IsValid(), "three test people spawned");

	// the data is deterministic and has variety
	const FTMNpcLook A1 = TMNpcLooks::Make(TEXT("Gopal"), ETMCharacterId::Ajay, false), A2 = TMNpcLooks::Make(TEXT("Gopal"), ETMCharacterId::Ajay, false);
	LookCheck(A1.Skin.Equals(A2.Skin) && A1.TopColour.Equals(A2.TopColour) && A1.HairStyle == A2.HairStyle, "a person's look is the same every time");
	int32 DistinctSkins = 0; TArray<FLinearColor> Seen;
	for (const TCHAR* Id : { TEXT("Mani"), TEXT("Durai"), TEXT("Raja"), TEXT("Subbiah"), TEXT("Kareem"), TEXT("Gopal"), TEXT("Raghavan"), TEXT("Balan"), TEXT("Jill"), TEXT("Jung") })
	{
		const FLinearColor S = TMNpcLooks::Make(Id, ETMCharacterId::Ajay, false).Skin;
		bool bNew = true; for (const FLinearColor& O : Seen) { if (O.Equals(S, 0.001f)) { bNew = false; } }
		if (bNew) { Seen.Add(S); ++DistinctSkins; }
	}
	LookCheck(DistinctSkins >= 3, "ten different people have at least three different skin tones");

	FTimerHandle T;
	GetWorldTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(this, [this, Mama, Rahmath, Gopal, Ajay]()
	{
		ATMCharacter* M = Mama.Get(); ATMCharacter* R = Rahmath.Get(); ATMCharacter* G = Gopal.Get();
		LookCheck(M && R && G, "the test people still exist");
		if (!(M && R && G)) { UE_LOG(LogTemp, Display, TEXT("TM LOOK RESULT: FAIL")); return; }
		for (ATMCharacter* C : { M, R, G })
		{
			const FString Who = C->NpcId.ToString();
			UTMLookComponent* L = C->FaceLook;
			UE_LOG(LogTemp, Display, TEXT("TM LOOK measured: %s has %d face/hair parts, body skin %s"), *Who, L ? L->GetPartCount() : -1, L ? *L->GetSkinColour().ToString() : TEXT("-"));
			LookCheck(L && L->HasPart("EyeWhiteL") && L->HasPart("EyeWhiteR") && L->HasPart("IrisL") && L->HasPart("IrisR"), "has two eyes (white and iris)");
			LookCheck(L && L->HasPart("Nose") && L->HasPart("LipUpper") && L->HasPart("LipLower") && L->HasPart("BrowL") && L->HasPart("BrowR") && L->HasPart("EarL"), "has a nose, mouth, brows and ears");
			LookCheck(L && L->HasPart("LidUpperL") && L->HasPart("LidUpperR") && L->HasPart("PupilL") && L->HasPart("NostrilL") && L->HasPart("MouthLine"), "has eyelids, pupils, nostrils and a mouth line");
			if (L && L->GetPart("LidUpperL"))
			{
				L->SetEyelidClosure(0.f); const float OpenZ = L->GetPart("LidUpperL")->GetComponentLocation().Z;
				L->SetEyelidClosure(1.f); const float ShutZ = L->GetPart("LidUpperL")->GetComponentLocation().Z;
				L->SetEyelidClosure(0.f);
				UE_LOG(LogTemp, Display, TEXT("TM LOOK measured: %s eyelid drops %.2f cm when it blinks"), *Who, OpenZ - ShutZ);
				LookCheck(OpenZ - ShutZ > 0.8f && OpenZ - ShutZ < 3.f, "the upper eyelid comes down about a centimetre and a half when the eye closes");
			}
			UMaterialInterface* Mat0 = C->GetMesh()->GetMaterial(0);
			LookCheck(Mat0 && Mat0->GetBaseMaterial() && Mat0->GetBaseMaterial()->GetName() == TEXT("M_NpcSkin"), "the body wears the skin material (not the mannequin grey)");
			FLinearColor Skin = FLinearColor::Black;
			if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Mat0)) { Mid->GetVectorParameterValue(TEXT("Color"), Skin); }
			LookCheck(L && Skin.Equals(L->GetSkinColour(), 0.001f) && Skin.R > 0.05f, "the skin colour is the person's own, not black or default");
			LookCheck(C->Outfit && C->Outfit->IsWearing("Top") && C->Outfit->IsWearing("Bottom") && C->Outfit->IsWearing("Shoes"), "wears a top, trousers and shoes");
		}
		LookCheck(M->FaceLook->HasPart("Moustache") && M->FaceLook->HasPart("HairBack") && !M->FaceLook->HasPart("HairCrown"), "Mama has a moustache and receding grey hair (no crown)");
		LookCheck(R->FaceLook->HasPart("Bindi") && R->FaceLook->HasPart("HairBun"), "Rahmath has a bindi and her hair in a bun");
		LookCheck(Ajay.IsValid() && Ajay->FaceLook && Ajay->FaceLook->GetPartCount() > 0 && Ajay->FaceLook->HasPart("Beard"), "a mannequin AJAY (what a fresh checkout shows) gets a face with his stubble beard");
		if (Ajay.IsValid()) { Ajay->Destroy(); }
		LookCheck(FMath::Abs(M->GetActorScale3D().Z - 1.f) < 0.01f, "adding a face does not change the person's scale");
		UE_LOG(LogTemp, Display, TEXT("TM LOOK RESULT: %s"), bLookOk ? TEXT("PASS") : TEXT("FAIL"));
		M->Destroy(); R->Destroy(); G->Destroy();
	}), 1.5f, false);
}

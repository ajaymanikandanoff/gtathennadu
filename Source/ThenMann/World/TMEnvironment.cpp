#include "World/TMEnvironment.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Materials/MaterialInterface.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

ATMEnvironment::ATMEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ATMEnvironment* ATMEnvironment::EnsureFor(UWorld* World, float Hour)
{
	if (!World) { return nullptr; }
	for (TActorIterator<ATMEnvironment> It(World); It; ++It) { It->SetHour(Hour); return *It; }
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATMEnvironment* E = World->SpawnActor<ATMEnvironment>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (E) { E->SetHour(Hour); }
	return E;
}

void ATMEnvironment::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

void ATMEnvironment::Build()
{
	if (bBuilt) { return; }
	bBuilt = true;
	UWorld* World = GetWorld();
	if (!World) { return; }

	// ---- sun: the level's own directional light (spawn one if a map has none)
	for (TActorIterator<ADirectionalLight> It(World); It; ++It) { Sun = *It; break; }
	if (!Sun)
	{
		Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 2000), FRotator(-30.f, 60.f, 0.f));
	}
	if (Sun)
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		if (L)
		{
			L->SetMobility(EComponentMobility::Movable);
			L->SetAtmosphereSunLight(true);
			L->SetAtmosphereSunLightIndex(0);
			L->SetCastShadows(true);
			L->DynamicShadowDistanceMovableLight = 25000.f;     // 250 m of cascaded shadows, enough for a street; further away the shadows fade
			L->DynamicShadowCascades = 4;
			L->CascadeDistributionExponent = 3.0f;
			L->ShadowSlopeBias = 0.35f;
			L->SetLightSourceAngle(0.5f);                     // the real sun's disc: soft shadow edges
			L->SetIntensity(8.f);
		}
	}

	// the huge ground box under everything gets the grass surface
	if (UMaterialInterface* Grass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/PBR/MI_PBR_Grass.MI_PBR_Grass")))
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorLabel() == TEXT("GroundPlane"))
			{
				if (UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(It->GetRootComponent())) { SM->SetMaterial(0, Grass); }
			}
		}
	}

	// ---- sky atmosphere, sky light
	bool bAtmos = false;
	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It) { bAtmos = true; break; }
	if (!bAtmos) { World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator); }
	// keep the level's own sky light (it lights the shadow side); capture it again once the atmosphere exists
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		if (USkyLightComponent* S = It->GetLightComponent()) { S->SetIntensity(2.5f); S->RecaptureSky(); }
		break;
	}

	// ---- volumetric clouds (the engine's simple cloud material); off with -TMNoClouds
	if (!FParse::Param(FCommandLine::Get(), TEXT("TMNoClouds")))
	{
		bool bHave = false;
		for (TActorIterator<AVolumetricCloud> It(World); It; ++It) { bHave = true; break; }
		if (!bHave)
		{
			if (AVolumetricCloud* C = World->SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator))
			{
				UVolumetricCloudComponent* CC = C->FindComponentByClass<UVolumetricCloudComponent>();
				UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
				if (CC && M)
				{
					CC->SetMaterial(M);
					CC->SetLayerBottomAltitude(4.f);
					CC->SetLayerHeight(6.f);
					bHave = true;
				}
			}
		}
		bHasClouds = bHave;
	}

	// ---- height fog: thin haze that thickens with distance and gives depth to the streets
	bool bFog = false;
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		bFog = true;
		if (UExponentialHeightFogComponent* F = It->GetComponent()) { F->SetFogDensity(0.004f); F->SetFogHeightFalloff(0.25f); }
		break;
	}
	if (!bFog)
	{
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 0), FRotator::ZeroRotator))
		{
			UExponentialHeightFogComponent* F = Fog->GetComponent();
			F->SetFogDensity(0.004f);
			F->SetFogHeightFalloff(0.25f);
			F->SetFogInscatteringColor(FLinearColor(0.55f, 0.65f, 0.85f));
			F->SetStartDistance(2500.f);
			F->SetFogMaxOpacity(0.85f);
			bFog = true;
		}
	}
	bHasFog = bFog;

	// ---- the camera look
	APostProcessVolume* PP = nullptr;
	for (TActorIterator<APostProcessVolume> It(World); It; ++It) { if (It->bUnbound) { PP = *It; break; } }
	if (!PP) { PP = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator); }
	if (PP)
	{
		PP->bUnbound = true;
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_BloomIntensity = true;           S.BloomIntensity = 0.55f;
		S.bOverride_VignetteIntensity = true;        S.VignetteIntensity = 0.35f;
		S.bOverride_FilmGrainIntensity = true;       S.FilmGrainIntensity = 0.06f;
		S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = 0.55f;
		S.bOverride_AmbientOcclusionRadius = true;   S.AmbientOcclusionRadius = 120.f;
		S.bOverride_MotionBlurAmount = true;         S.MotionBlurAmount = 0.2f;
		S.bOverride_ColorSaturation = true;          S.ColorSaturation = FVector4(1.06, 1.06, 1.06, 1.0);
		S.bOverride_ColorContrast = true;            S.ColorContrast = FVector4(1.05, 1.05, 1.05, 1.0);
		S.bOverride_FilmSlope = true;                S.FilmSlope = 0.9f;
		S.bOverride_FilmToe = true;                  S.FilmToe = 0.55f;
		S.bOverride_FilmShoulder = true;             S.FilmShoulder = 0.26f;
		S.bOverride_LensFlareIntensity = true;       S.LensFlareIntensity = 0.4f;
		bHasPost = true;
	}
	SetHour(CurrentHour);
}

void ATMEnvironment::SetHour(float Hour)
{
	CurrentHour = FMath::Fmod(FMath::Max(Hour, 0.f), 24.f);
	// elevation: 0 at 06:00 and 18:30, highest (68 deg, southern India is near the tropic) at 12:15, negative at night
	const float DayLen = 12.5f;
	const float T = (CurrentHour - 6.f) / DayLen;            // 0..1 across the day
	SunElevation = (T >= 0.f && T <= 1.f) ? FMath::Sin(T * PI) * 68.f : -12.f;
	if (Sun)
	{
		const float Azimuth = 90.f + T * 180.f;              // rises in the east, sets in the west (yaw is degrees from +X)
		// the light travels from the sun towards the ground: pitch = -elevation
		Sun->SetActorRotation(FRotator(-FMath::Max(SunElevation, -5.f), Azimuth, 0.f));
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			const float Warm = FMath::Clamp(1.f - SunElevation / 35.f, 0.f, 1.f);       // golden near the horizon
			L->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.97f, 0.92f), FLinearColor(1.f, 0.62f, 0.32f), Warm).ToFColor(true));
			L->SetIntensity(SunElevation > 0.f ? FMath::Lerp(1.5f, 7.f, FMath::Clamp(SunElevation / 30.f, 0.f, 1.f)) : 0.3f);
		}
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It) { if (USkyLightComponent* S = It->GetLightComponent()) { S->RecaptureSky(); } break; }
	}
}

void ATMEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UTMGameStateSubsystem* State = GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	if (State && State->CurrentSave)
	{
		const float H = State->CurrentSave->GameHour;
		if (FMath::Abs(H - CurrentHour) > 0.05f) { SetHour(H); }
	}
}

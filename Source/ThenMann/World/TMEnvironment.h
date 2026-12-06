#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TMEnvironment.generated.h"

class ADirectionalLight;

/**
 * Sky, sun, clouds, fog and the camera "look" (post process) of the open world. The level only has a plain sun, sky light and sky atmosphere;
 * this actor (spawned by the game mode) tunes them and adds what is missing: volumetric clouds, height fog and an unbound post-process volume
 * (bloom, soft vignette, light film grain, subtle ambient occlusion, a gentle filmic grade).
 * The sun's height follows the in-game hour (sunrise 06:00, noon 12:00, sunset 18:30, the sky is already dark outside those).
 * Not done: no night sky (stars/moon lights), no weather, no Lumen (the buildings are procedural meshes, which Lumen cannot light properly).
 */
UCLASS()
class THENMANN_API ATMEnvironment : public AActor
{
	GENERATED_BODY()

public:
	ATMEnvironment();

	/** Game hour 0..24 -> sun position and light colour. Safe to call every few seconds. */
	UFUNCTION(BlueprintCallable, Category = "Environment") void SetHour(float Hour);

	UFUNCTION(BlueprintPure, Category = "Environment") float GetHour() const { return CurrentHour; }
	/** Sun height above the horizon in degrees (negative = below), for tests. */
	UFUNCTION(BlueprintPure, Category = "Environment") float GetSunElevation() const { return SunElevation; }
	UFUNCTION(BlueprintPure, Category = "Environment") bool HasClouds() const { return bHasClouds; }
	UFUNCTION(BlueprintPure, Category = "Environment") bool HasFog() const { return bHasFog; }
	UFUNCTION(BlueprintPure, Category = "Environment") bool HasPostProcess() const { return bHasPost; }

	/** Spawns (or returns) the environment of this world and sets the hour. */
	static ATMEnvironment* EnsureFor(UWorld* World, float Hour);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Build();

	UPROPERTY(Transient) TObjectPtr<ADirectionalLight> Sun;
	float CurrentHour = 8.f;
	float SunElevation = 0.f;
	float NextPoll = 0.f;
	bool bBuilt = false;
	bool bHasClouds = false;
	bool bHasFog = false;
	bool bHasPost = false;
};

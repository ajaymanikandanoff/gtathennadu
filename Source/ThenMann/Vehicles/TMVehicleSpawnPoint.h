#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TMVehicleSpawnPoint.generated.h"

class ATMVehicle;

/**
 * Place this in a map where a car should be parked. At game start it spawns the car here, so the
 * physics body begins awake and settles onto its wheels. (A car saved directly into the map starts
 * asleep, hovering, with its wheels in the air.) Arrow shows which way the car faces.
 */
UCLASS()
class THENMANN_API ATMVehicleSpawnPoint : public AActor
{
	GENERATED_BODY()

public:
	ATMVehicleSpawnPoint();

	virtual void BeginPlay() override;

	/** Which car to spawn. Defaults to the sports car. */
	UPROPERTY(EditAnywhere, Category = "Vehicle")
	TSubclassOf<ATMVehicle> VehicleClass;

	/** The car is dropped from this height (cm) above the spawn point so it lands on its wheels. */
	UPROPERTY(EditAnywhere, Category = "Vehicle")
	float DropHeight = 60.f;

	UFUNCTION(BlueprintPure, Category = "Vehicle")
	ATMVehicle* GetSpawnedVehicle() const { return SpawnedVehicle; }

private:
	UPROPERTY(Transient)
	TObjectPtr<ATMVehicle> SpawnedVehicle;
};

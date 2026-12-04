#pragma once

#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "TMVehicleWheels.generated.h"

/** Front wheel of the sports car (steering, strong brakes). Values from Epic's vehicle template. */
UCLASS()
class THENMANN_API UTMWheelFront : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	UTMWheelFront()
	{
		// Axle role (from Epic's template base class): front axle, steered. Without these the
		// wheel is not connected to steering at all.
		AxleType = EAxleType::Front;
		bAffectedBySteering = true;
		MaxSteerAngle = 40.f;

		WheelRadius = 39.0f;
		WheelWidth = 35.0f;
		FrictionForceMultiplier = 3.0f;
		MaxBrakeTorque = 4500.0f;
		MaxHandBrakeTorque = 6000.0f;
	}
};

/** Rear wheel of the sports car (no steering, handbrake). */
UCLASS()
class THENMANN_API UTMWheelRear : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	UTMWheelRear()
	{
		// Rear axle: driven by the engine and held by the handbrake (rear-wheel drive).
		AxleType = EAxleType::Rear;
		bAffectedByHandbrake = true;
		bAffectedByEngine = true;

		WheelRadius = 40.0f;
		WheelWidth = 40.0f;
		FrictionForceMultiplier = 4.0f;
		SlipThreshold = 100.0f;
		SkidThreshold = 100.0f;
		MaxSteerAngle = 0.0f;
		MaxHandBrakeTorque = 6000.0f;
	}
};

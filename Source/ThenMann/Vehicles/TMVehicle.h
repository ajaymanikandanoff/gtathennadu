#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "TMVehicle.generated.h"

class ATMCharacter;
class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UChaosWheeledVehicleMovementComponent;

/**
 * Drivable car (Chaos vehicle). Placeholder sports car from Epic's vehicle template.
 * Walk up and press E to get in; E again to get out. W/S throttle and brake or reverse,
 * A/D steer, Space handbrake, R reset upright. Controller: triggers, left stick, A, X, Y.
 */
UCLASS()
class THENMANN_API ATMVehicle : public AWheeledVehiclePawn
{
	GENERATED_BODY()

public:
	ATMVehicle();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void UnPossessed() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Seat positions in the car's own frame (cm). Driver on the left, passenger on the right; the occupant slides in over the sill and is then hidden (opaque windows, no seated pose). */
	UPROPERTY(EditAnywhere, Category = "Seats") FVector DriverSeat = FVector(-10.f, -42.f, 14.f);
	UPROPERTY(EditAnywhere, Category = "Seats") FVector PassengerSeat = FVector(-10.f, 42.f, 14.f);
	/** Seconds the get-in slide takes. */
	UPROPERTY(EditAnywhere, Category = "Seats") float BoardingSeconds = 0.75f;
	/** True while someone is still sliding into a seat (for tests and the tour). */
	UFUNCTION(BlueprintPure, Category = "Vehicle") bool IsBoarding() const { return Boarders.Num() > 0; }
	/** True when the occupant is at rest in their seat (visible, attached). */
	UFUNCTION(BlueprintPure, Category = "Vehicle") bool IsSeatedAtRest(const ATMCharacter* Who) const;

	UFUNCTION(BlueprintPure, Category = "Vehicle") FText GetPrompt() const;
	UFUNCTION(BlueprintPure, Category = "Vehicle") bool IsOccupied() const { return Driver != nullptr; }
	UFUNCTION(BlueprintPure, Category = "Vehicle") ATMCharacter* GetDriver() const { return Driver; }
	UFUNCTION(BlueprintPure, Category = "Vehicle") float GetSpeedKmh() const;
	/** The four wheel meshes (FL, FR, BL, BR) for diagnostics and tests. */
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetWheelVisuals() const { return WheelVisuals; }

	/** Hides the character, parks them in the car and hands control to the car. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle") bool EnterVehicle(ATMCharacter* NewDriver);
	/** Puts the driver on a free spot beside the car and gives control back. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle") bool ExitVehicle();

	/**
	 * Passenger seat. NOTE: there is no seated pose or passenger mesh yet, so the passenger rides hidden
	 * inside the car and is placed on a free spot beside it when they get out.
	 */
	UFUNCTION(BlueprintCallable, Category = "Vehicle") bool SeatPassenger(ATMCharacter* NewPassenger);
	UFUNCTION(BlueprintCallable, Category = "Vehicle") bool UnseatPassenger();
	UFUNCTION(BlueprintPure, Category = "Vehicle") ATMCharacter* GetPassenger() const { return Passenger; }

	UFUNCTION(BlueprintCallable, Category = "Vehicle") void DoSteering(float Value);
	UFUNCTION(BlueprintCallable, Category = "Vehicle") void DoThrottle(float Value);
	UFUNCTION(BlueprintCallable, Category = "Vehicle") void DoBrake(float Value);
	UFUNCTION(BlueprintCallable, Category = "Vehicle") void DoHandbrake(bool bOn);
	UFUNCTION(BlueprintCallable, Category = "Vehicle") void DoResetVehicle();

protected:
	void BuildInputAssets();
	void OnSteering(const struct FInputActionValue& Value);
	void OnThrottle(const struct FInputActionValue& Value);
	void OnBrake(const struct FInputActionValue& Value);
	void OnHandbrakePressed();
	void OnHandbrakeReleased();
	void OnExitPressed();
	void OnResetPressed();
	void OnMapPressed();
public:
	/** Holds the car still (handbrake, inputs ignored) while the full-screen map is open. */
	void SetMapHold(bool bHold);
	bool IsMapHeld() const { return bMapHold; }
protected:

	bool FindExitSpot(FVector& OutSpot) const;
	bool FindExitSpotFor(const ATMCharacter* Who, float StandZ, FVector& OutSpot, bool bPreferRight = false) const;
	void FlipCheck();
	void WakeUp();

	/** Logs the first few things the car's body collides with (what is it resting on?). */
	UFUNCTION()
	void OnVehicleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	int32 LoggedHits = 0;
	FTimerHandle FlipTimer;
	FTimerHandle WakeTimer;
	bool bPrevFlipped = false;
	UChaosWheeledVehicleMovementComponent* Movement() const;

	/** Visible parts. The skeletal mesh is only the physics skeleton; body, glass and wheels are static meshes. */
	UPROPERTY(VisibleAnywhere, Category = "Visual") TObjectPtr<class UStaticMeshComponent> BodyVisual;
	UPROPERTY(VisibleAnywhere, Category = "Visual") TObjectPtr<UStaticMeshComponent> GlassVisual;
	UPROPERTY(VisibleAnywhere, Category = "Visual") TArray<TObjectPtr<UStaticMeshComponent>> WheelVisuals;

	UPROPERTY(VisibleAnywhere, Category = "Camera") TObjectPtr<USpringArmComponent> ChaseArm;
	UPROPERTY(VisibleAnywhere, Category = "Camera") TObjectPtr<UCameraComponent> ChaseCamera;

	/** One person sliding from where they stood into a seat (car-relative positions). */
	struct FBoarder { TWeakObjectPtr<ATMCharacter> Who; FVector From; FQuat FromRot; FVector To; float Elapsed = 0.f; };
	TArray<FBoarder> Boarders;
	void BeginBoarding(ATMCharacter* Who, const FVector& SeatRel);
	void LeaveSeat(ATMCharacter* Who);

	UPROPERTY(Transient) TObjectPtr<ATMCharacter> Driver;
	float DriverEntryZ = 0.f;
	UPROPERTY(Transient) TObjectPtr<ATMCharacter> Passenger;
	float PassengerEntryZ = 0.f;

	UPROPERTY(Transient) TObjectPtr<UInputAction> SteeringAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ThrottleAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BrakeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HandbrakeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ExitAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ResetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MapAction;
	/** True while the full-screen map is open: the car is held with the handbrake and ignores driving keys. */
	bool bMapHold = false;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> DriveMapping;
};

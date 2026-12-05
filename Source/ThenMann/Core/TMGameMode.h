#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TMGameMode.generated.h"

UCLASS()
class THENMANN_API ATMGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATMGameMode();

protected:
	virtual void BeginPlay() override;

private:
	/** Runtime checks for the interaction system; started with -TMSelfTest. */
	void RunInteractionSelfTest();

	/** Drives a real car through enter, accelerate, steer, brake and exit; started after the interaction test. */
	void RunVehicleSelfTest();
	void VehiclePhase1();
	void VehiclePhase2();
	void VehiclePhase3();
	void VehiclePhase4();
	void VehiclePhase5();
	void VehicleTrace();
	float TestMinFwd = 0.f;
	FTimerHandle VehicleTraceTimer;
	float TestSpeed = 0.f;
	void VehicleCheck(bool bCond, const char* What);
	void VehicleDiagnostics(const TCHAR* When);
	void VehicleDiagnosticsFor(class ATMVehicle* Car, const TCHAR* When);
	FTimerHandle VehicleTimer;
	UPROPERTY(Transient) TObjectPtr<class ATMVehicle> TestCar;
	/** Phone apps, both phone styles, call-ASVI link; starts after the hangout test. */
	void RunPhoneSelfTest();
	void PhoneCheck(bool bCond, const char* What);
	FTimerHandle PhoneTimer;
	bool bPhoneOk = true;

	/** Scripted "hang out with ASVI" run: talk, pick a destination, drive there, arrive. Starts after the vehicle test. */
	void RunHangoutSelfTest();
	void HangoutDriveTick();
	void HangoutFinish();
	void HangoutCheck(bool bCond, const char* What);
	FTimerHandle HangoutTimer;
	FTimerHandle HangoutDriveTimer;
	bool bHangoutOk = true;
	int32 HangoutFriendBefore = 0;
	float HangoutElapsed = 0.f;
	int32 HangoutWaypoint = 0;
	UPROPERTY(Transient) TObjectPtr<class ATMCharacter> HangoutAsvi;
	UPROPERTY(Transient) TObjectPtr<class ATMVehicle> HangoutCar;
	FVector TestStart = FVector::ZeroVector;
	float TestYaw = 0.f;
	bool bVehicleOk = true;

	/** `-TMTour`: teleports through key spots, saves screenshots (with UI) to Saved/Tour, then exits. */
	void TourStep();
	void TourShoot();
	FTimerHandle TourTimer;
	int32 TourIndex = 0;
};

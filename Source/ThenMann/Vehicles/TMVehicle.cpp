#include "Vehicles/TMVehicle.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Characters/TMCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/TMPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Vehicles/TMVehicleWheels.h"

ATMVehicle::ATMVehicle()
{
	PrimaryActorTick.bCanEverTick = true;

	// --- body, animation (Epic sports car assets copied to /Game/Vehicles/SportsCar) ---
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Vehicles/SportsCar/SKM_SportsCar.SKM_SportsCar"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> BodyAnim(TEXT("/Game/Vehicles/SportsCar/ABP_SportsCar"));
	if (BodyMesh.Succeeded()) { GetMesh()->SetSkeletalMesh(BodyMesh.Object); }
	if (BodyAnim.Succeeded())
	{
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetMesh()->SetAnimInstanceClass(BodyAnim.Class);
	}
	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->SetCollisionProfileName(FName("Vehicle"));

	// --- visible parts (Epic's template attaches these in its Blueprint; physics ignores them) ---
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyAsset(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar.SM_SportsCar"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GlassAsset(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Glass.SM_SportsCar_Glass"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WheelAsset(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Wheel.SM_SportsCar_Wheel"));
	auto MakeVisual = [this](const TCHAR* Name, UStaticMesh* PartAsset, FName Bone) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(GetMesh(), Bone);
		C->SetStaticMesh(PartAsset);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		return C;
	};
	if (BodyAsset.Succeeded()) { BodyVisual = MakeVisual(TEXT("BodyVisual"), BodyAsset.Object, NAME_None); }
	if (GlassAsset.Succeeded()) { GlassVisual = MakeVisual(TEXT("GlassVisual"), GlassAsset.Object, NAME_None); }
	if (WheelAsset.Succeeded())
	{
		const TCHAR* WheelNames[4] = { TEXT("WheelVisualFL"), TEXT("WheelVisualFR"), TEXT("WheelVisualBL"), TEXT("WheelVisualBR") };
		const FName WheelBones[4] = { FName("Phys_Wheel_FL"), FName("Phys_Wheel_FR"), FName("Phys_Wheel_BL"), FName("Phys_Wheel_BR") };
		for (int32 i = 0; i < 4; ++i)
		{
			UStaticMeshComponent* W = MakeVisual(WheelNames[i], WheelAsset.Object, WheelBones[i]);
			// The wheel mesh's axle is its own Y axis (thin side, 17 cm vs 39 cm). The Phys_Wheel bones have their axle along
			// bone X, which points to the car's LEFT on all four wheels. A 90 degree twist lines the two up; the sign makes
			// the wheel face point outwards on each side (measured from the bone axes, not guessed).
			W->SetRelativeRotation(FRotator(0.f, (i % 2 == 0) ? -90.f : 90.f, 0.f));
			WheelVisuals.Add(W);
		}
	}

	// --- chase camera (as in Epic's template) ---
	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(GetMesh());
	ChaseArm->TargetArmLength = 650.0f;
	ChaseArm->SocketOffset.Z = 150.0f;
	ChaseArm->bDoCollisionTest = false;
	ChaseArm->bInheritPitch = false;
	ChaseArm->bInheritRoll = false;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraRotationLagSpeed = 2.0f;
	ChaseArm->CameraLagMaxDistance = 50.0f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm);

	// --- tuning from Epic's sports car setup ---
	UChaosWheeledVehicleMovementComponent* M = Movement();
	M->ChassisHeight = 144.0f;
	M->DragCoefficient = 0.31f;
	M->bLegacyWheelFrictionPosition = true;

	M->WheelSetups.SetNum(4);
	M->WheelSetups[0].WheelClass = UTMWheelFront::StaticClass(); M->WheelSetups[0].BoneName = FName("Phys_Wheel_FL");
	M->WheelSetups[1].WheelClass = UTMWheelFront::StaticClass(); M->WheelSetups[1].BoneName = FName("Phys_Wheel_FR");
	M->WheelSetups[2].WheelClass = UTMWheelRear::StaticClass();  M->WheelSetups[2].BoneName = FName("Phys_Wheel_BL");
	M->WheelSetups[3].WheelClass = UTMWheelRear::StaticClass();  M->WheelSetups[3].BoneName = FName("Phys_Wheel_BR");
	for (FChaosWheelSetup& W : M->WheelSetups) { W.AdditionalOffset = FVector::ZeroVector; }

	M->EngineSetup.MaxTorque = 750.0f;
	M->EngineSetup.MaxRPM = 7000.0f;
	M->EngineSetup.EngineIdleRPM = 900.0f;
	M->EngineSetup.EngineBrakeEffect = 0.2f;
	M->EngineSetup.EngineRevUpMOI = 5.0f;
	M->EngineSetup.EngineRevDownRate = 600.0f;
	// Torque curve (RPM -> fraction of max torque); Epic's template keeps this in a curve asset.
	FRichCurve* Torque = M->EngineSetup.TorqueCurve.GetRichCurve();
	Torque->Reset();
	Torque->AddKey(0.f, 0.55f);
	Torque->AddKey(2000.f, 0.85f);
	Torque->AddKey(4000.f, 1.0f);
	Torque->AddKey(6000.f, 0.9f);
	Torque->AddKey(7000.f, 0.65f);

	M->TransmissionSetup.bUseAutomaticGears = true;
	M->TransmissionSetup.bUseAutoReverse = true;
	M->TransmissionSetup.FinalRatio = 2.81f;
	M->TransmissionSetup.ChangeUpRPM = 6000.0f;
	M->TransmissionSetup.ChangeDownRPM = 2000.0f;
	M->TransmissionSetup.GearChangeTime = 0.2f;
	M->TransmissionSetup.TransmissionEfficiency = 0.9f;
	M->TransmissionSetup.ForwardGearRatios = { 4.25f, 2.52f, 1.66f, 1.22f, 1.0f };
	M->TransmissionSetup.ReverseGearRatios = { 4.04f };

	M->SteeringSetup.SteeringType = ESteeringType::Ackermann;
	M->SteeringSetup.AngleRatio = 0.7f;
	// Steering lock versus forward speed. The curve's X axis is MPH (not km/h). Keyboard steering is
	// all-or-nothing, so lock must drop quickly with speed or the car rolls over: full 40 degree lock
	// at 30 km/h on grippy tyres is about 2 g of sideways force. These values keep it near 0.6-0.9 g.
	FRichCurve* Steer = M->SteeringSetup.SteeringCurve.GetRichCurve();
	Steer->Reset();
	Steer->AddKey(0.f, 1.0f);     //  0 mph
	Steer->AddKey(10.f, 0.55f);   // 16 km/h
	Steer->AddKey(20.f, 0.30f);   // 32 km/h
	Steer->AddKey(40.f, 0.10f);   // 64 km/h
	Steer->AddKey(60.f, 0.045f);  // 97 km/h
	Steer->AddKey(90.f, 0.02f);   // 145 km/h
}

UChaosWheeledVehicleMovementComponent* ATMVehicle::Movement() const
{
	return CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
}

void ATMVehicle::BeginPlay()
{
	Super::BeginPlay();
	Movement()->SetHandbrakeInput(true);   // parked until someone gets in
	GetMesh()->SetNotifyRigidBodyCollision(true);
	GetMesh()->OnComponentHit.AddDynamic(this, &ATMVehicle::OnVehicleHit);
	GetWorldTimerManager().SetTimer(FlipTimer, this, &ATMVehicle::FlipCheck, 3.0f, true);

	// A car spawned in the first moments of a level can fall asleep in mid-air: until the physics thread has
	// produced wheel data the sleep check sees "0 of 0 wheels in the air" and counts the car as grounded and at
	// rest. Wake it once, shortly after spawning, when real wheel data exists, so it drops onto its wheels.
	GetWorldTimerManager().SetTimer(WakeTimer, this, &ATMVehicle::WakeUp, 0.4f, false);
}

void ATMVehicle::OnVehicleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (LoggedHits++ < 8)
	{
		UE_LOG(LogTemp, Display, TEXT("TM VEHICLE hit #%d: %s (%s) at %s normal %s, my body %s"), LoggedHits,
			*GetNameSafe(OtherActor), *GetNameSafe(OtherComp), *Hit.ImpactPoint.ToCompactString(), *Hit.ImpactNormal.ToCompactString(),
			*Hit.MyBoneName.ToString());
	}
}

void ATMVehicle::WakeUp()
{
	Movement()->SetSleeping(false);
	GetMesh()->WakeAllRigidBodies();
}

void ATMVehicle::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(FlipTimer);
	Super::EndPlay(Reason);
}

void ATMVehicle::FlipCheck()
{
	// If the car is upside down (or on its side past ~100 degrees) on two checks in a row, set it upright.
	const float UpDot = FVector::DotProduct(FVector::UpVector, GetMesh()->GetUpVector());
	if (UpDot < -0.2f)
	{
		if (bPrevFlipped) { DoResetVehicle(); bPrevFlipped = false; return; }
		bPrevFlipped = true;
	}
	else
	{
		bPrevFlipped = false;
	}
}

FText ATMVehicle::GetPrompt() const
{
	return NSLOCTEXT("TMVehicle", "Drive", "Drive car");
}

float ATMVehicle::GetSpeedKmh() const
{
	return FMath::Abs(Movement()->GetForwardSpeed()) * 0.036f;   // cm/s -> km/h
}

// ---------------------------------------------------------------- enter / exit
bool ATMVehicle::EnterVehicle(ATMCharacter* NewDriver)
{
	if (!NewDriver || Driver) { return false; }
	AController* C = NewDriver->GetController();
	if (!C) { return false; }

	Driver = NewDriver;
	DriverEntryZ = NewDriver->GetActorLocation().Z;
	NewDriver->LockedInteractable = nullptr;
	NewDriver->GetCharacterMovement()->StopMovementImmediately();
	NewDriver->GetCharacterMovement()->DisableMovement();
	NewDriver->SetActorEnableCollision(false);
	BeginBoarding(NewDriver, DriverSeat);   // stays visible: slides into the driver's seat

	Movement()->SetHandbrakeInput(false);
	C->Possess(this);
	return true;
}

bool ATMVehicle::FindExitSpot(FVector& OutSpot) const
{
	return FindExitSpotFor(Driver, DriverEntryZ, OutSpot);
}

void ATMVehicle::BeginBoarding(ATMCharacter* Who, const FVector& SeatRel)
{
	Who->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	USceneComponent* Root = Who->GetRootComponent();
	FBoarder B;
	B.Who = Who;
	B.From = Root->GetRelativeLocation();
	B.FromRot = Root->GetRelativeRotation().Quaternion();
	B.To = SeatRel;
	Boarders.Add(B);
}

void ATMVehicle::LeaveSeat(ATMCharacter* Who)
{
	Boarders.RemoveAll([Who](const FBoarder& B) { return B.Who.Get() == Who; });
	if (Who) { Who->SetActorHiddenInGame(false); }
}

bool ATMVehicle::IsSeatedAtRest(const ATMCharacter* Who) const
{
	if (!Who || Who->GetAttachParentActor() != this) { return false; }
	for (const FBoarder& B : Boarders) { if (B.Who.Get() == Who) { return false; } }
	return true;
}

void ATMVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 i = Boarders.Num() - 1; i >= 0; --i)
	{
		FBoarder& B = Boarders[i];
		ATMCharacter* Who = B.Who.Get();
		if (!Who || Who->GetAttachParentActor() != this) { Boarders.RemoveAt(i); continue; }
		B.Elapsed += DeltaSeconds;
		const float T = FMath::Clamp(B.Elapsed / FMath::Max(0.05f, BoardingSeconds), 0.f, 1.f);
		const float A = FMath::SmoothStep(0.f, 1.f, T);
		FVector Loc = FMath::Lerp(B.From, B.To, A);
		Loc.Z += FMath::Sin(PI * A) * 25.f;   // ducks in over the sill
		Who->GetRootComponent()->SetRelativeLocationAndRotation(Loc, FQuat::Slerp(B.FromRot, FQuat::Identity, A));
		if (T >= 1.f)
		{
			// Settled in. This car's windows are opaque and the mannequins have no seated pose, so once inside they are not drawn
			// (a standing figure would stick out of the low roof).
			Who->SetActorHiddenInGame(true);
			Boarders.RemoveAt(i);
		}
	}
}

bool ATMVehicle::FindExitSpotFor(const ATMCharacter* Who, float StandZ, FVector& OutSpot, bool bPreferRight) const
{
	const FVector Loc = GetActorLocation();
	const FVector Right = GetActorRightVector();
	const FVector Fwd = GetActorForwardVector();
	const float S = bPreferRight ? 1.f : -1.f;
	const FVector Candidates[] = { Loc + Right * 260.f * S, Loc - Right * 260.f * S, Loc - Fwd * 330.f, Loc + Fwd * 330.f };

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TMExitSpot), false, this);
	if (Driver) { Params.AddIgnoredActor(Driver); }
	if (Passenger) { Params.AddIgnoredActor(Passenger); }
	if (Who) { Params.AddIgnoredActor(Who); }
	// A few cm of clearance: a character standing exactly on the ground (capsule bottom at z=0) would otherwise
	// count as overlapping the floor, make every side spot look blocked, and be dropped from above the car.
	for (const FVector& C : Candidates)
	{
		const FVector Spot(C.X, C.Y, StandZ + 6.f);
		// Test with this character's own capsule: ASVI is shorter than AJAY, and a taller test capsule would poke into the road.
		const float Radius = Who ? Who->GetCapsuleComponent()->GetScaledCapsuleRadius() + 3.f : 38.f;
		const float HalfHeight = Who ? Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f : 92.f;
		if (!GetWorld()->OverlapAnyTestByChannel(Spot, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
		{
			OutSpot = Spot;
			return true;
		}
	}
	OutSpot = FVector(Loc.X, Loc.Y, StandZ + 250.f);   // last resort: above the car
	return false;
}

bool ATMVehicle::ExitVehicle()
{
	if (!Driver) { return false; }
	ATMCharacter* D = Driver;
	AController* C = GetController();
	Driver = nullptr;

	Movement()->SetThrottleInput(0.f);
	Movement()->SetBrakeInput(0.f);
	Movement()->SetHandbrakeInput(true);

	FVector Spot;
	FindExitSpot(Spot);
	LeaveSeat(D);
	D->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	D->SetActorLocationAndRotation(Spot, FRotator(0.f, GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::ResetPhysics);
	D->SetActorHiddenInGame(false);
	D->SetActorEnableCollision(true);
	D->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (C) { C->Possess(D); }
	return true;
}

// ---------------------------------------------------------------- passenger
bool ATMVehicle::SeatPassenger(ATMCharacter* NewPassenger)
{
	if (!NewPassenger || Passenger || NewPassenger == Driver) { return false; }
	Passenger = NewPassenger;
	PassengerEntryZ = NewPassenger->GetActorLocation().Z;
	NewPassenger->GetCharacterMovement()->StopMovementImmediately();
	NewPassenger->GetCharacterMovement()->DisableMovement();
	NewPassenger->SetActorEnableCollision(false);
	BeginBoarding(NewPassenger, PassengerSeat);      // stays visible: slides into the passenger seat
	return true;
}

bool ATMVehicle::UnseatPassenger()
{
	if (!Passenger) { return false; }
	ATMCharacter* P = Passenger;
	FVector Spot;
	FindExitSpotFor(P, PassengerEntryZ, Spot, /*bPreferRight*/ true);
	Passenger = nullptr;
	LeaveSeat(P);
	P->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	P->SetActorLocationAndRotation(Spot, FRotator(0.f, GetActorRotation().Yaw + 90.f, 0.f), false, nullptr, ETeleportType::ResetPhysics);
	P->SetActorHiddenInGame(false);
	P->SetActorEnableCollision(true);
	P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	return true;
}

// ---------------------------------------------------------------- driving
void ATMVehicle::DoSteering(float Value) { Movement()->SetSteeringInput(Value); }

void ATMVehicle::DoThrottle(float Value)
{
	Movement()->SetThrottleInput(Value);
	if (Value > 0.f) { Movement()->SetBrakeInput(0.f); }
}

void ATMVehicle::DoBrake(float Value)
{
	Movement()->SetBrakeInput(Value);
	if (Value > 0.f) { Movement()->SetThrottleInput(0.f); }
}

void ATMVehicle::DoHandbrake(bool bOn) { Movement()->SetHandbrakeInput(bOn); }

void ATMVehicle::DoResetVehicle()
{
	FRotator Upright = GetActorRotation();
	Upright.Pitch = 0.f;
	Upright.Roll = 0.f;
	SetActorTransform(FTransform(Upright, GetActorLocation() + FVector(0, 0, 60), FVector::OneVector), false, nullptr, ETeleportType::TeleportPhysics);
	GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
}

// ---------------------------------------------------------------- input
void ATMVehicle::BuildInputAssets()
{
	auto Make = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		return A;
	};
	SteeringAction = Make(TEXT("IA_Steer"), EInputActionValueType::Axis1D);
	ThrottleAction = Make(TEXT("IA_Throttle"), EInputActionValueType::Axis1D);
	BrakeAction = Make(TEXT("IA_Brake"), EInputActionValueType::Axis1D);
	HandbrakeAction = Make(TEXT("IA_Handbrake"), EInputActionValueType::Boolean);
	ExitAction = Make(TEXT("IA_ExitCar"), EInputActionValueType::Boolean);
	ResetAction = Make(TEXT("IA_ResetCar"), EInputActionValueType::Boolean);
	MapAction = Make(TEXT("IA_MapCar"), EInputActionValueType::Boolean);

	DriveMapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Drive"));
	DriveMapping->MapKey(SteeringAction, EKeys::D);
	DriveMapping->MapKey(SteeringAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(this));
	DriveMapping->MapKey(SteeringAction, EKeys::Gamepad_LeftX);
	DriveMapping->MapKey(ThrottleAction, EKeys::W);
	DriveMapping->MapKey(ThrottleAction, EKeys::Gamepad_RightTriggerAxis);
	DriveMapping->MapKey(BrakeAction, EKeys::S);
	DriveMapping->MapKey(BrakeAction, EKeys::Gamepad_LeftTriggerAxis);
	DriveMapping->MapKey(HandbrakeAction, EKeys::SpaceBar);
	DriveMapping->MapKey(HandbrakeAction, EKeys::Gamepad_FaceButton_Bottom);
	DriveMapping->MapKey(ExitAction, EKeys::E);
	DriveMapping->MapKey(ExitAction, EKeys::Gamepad_FaceButton_Left);
	DriveMapping->MapKey(ResetAction, EKeys::R);
	DriveMapping->MapKey(ResetAction, EKeys::Gamepad_FaceButton_Top);
	DriveMapping->MapKey(MapAction, EKeys::M);
	DriveMapping->MapKey(MapAction, EKeys::Gamepad_DPad_Down);
}

void ATMVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInputAssets();

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Sub->AddMappingContext(DriveMapping, 1);
			}
		}
	}

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(SteeringAction, ETriggerEvent::Triggered, this, &ATMVehicle::OnSteering);
		EIC->BindAction(SteeringAction, ETriggerEvent::Completed, this, &ATMVehicle::OnSteering);
		EIC->BindAction(ThrottleAction, ETriggerEvent::Triggered, this, &ATMVehicle::OnThrottle);
		EIC->BindAction(ThrottleAction, ETriggerEvent::Completed, this, &ATMVehicle::OnThrottle);
		EIC->BindAction(BrakeAction, ETriggerEvent::Triggered, this, &ATMVehicle::OnBrake);
		EIC->BindAction(BrakeAction, ETriggerEvent::Completed, this, &ATMVehicle::OnBrake);
		EIC->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &ATMVehicle::OnHandbrakePressed);
		EIC->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &ATMVehicle::OnHandbrakeReleased);
		EIC->BindAction(ExitAction, ETriggerEvent::Started, this, &ATMVehicle::OnExitPressed);
		EIC->BindAction(ResetAction, ETriggerEvent::Started, this, &ATMVehicle::OnResetPressed);
		EIC->BindAction(MapAction, ETriggerEvent::Started, this, &ATMVehicle::OnMapPressed);
	}
}

void ATMVehicle::UnPossessed()
{
	// Remove our driving controls so the character's controls are not mixed with them.
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (DriveMapping) { Sub->RemoveMappingContext(DriveMapping); }
			}
		}
	}
	Super::UnPossessed();
}

void ATMVehicle::OnSteering(const FInputActionValue& Value) { if (!bMapHold) { DoSteering(Value.Get<float>()); } }
void ATMVehicle::OnThrottle(const FInputActionValue& Value) { if (!bMapHold) { DoThrottle(Value.Get<float>()); } }
void ATMVehicle::OnBrake(const FInputActionValue& Value) { if (!bMapHold) { DoBrake(Value.Get<float>()); } }
void ATMVehicle::OnHandbrakePressed() { if (!bMapHold) { DoHandbrake(true); } }
void ATMVehicle::OnHandbrakeReleased() { if (!bMapHold) { DoHandbrake(false); } }
void ATMVehicle::OnExitPressed() { if (!bMapHold) { ExitVehicle(); } }
void ATMVehicle::OnResetPressed() { if (!bMapHold) { DoResetVehicle(); } }
void ATMVehicle::OnMapPressed() { if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetController())) { PC->ToggleMap(); } }

void ATMVehicle::SetMapHold(bool bHold)
{
	bMapHold = bHold;
	Movement()->SetThrottleInput(0.f);
	Movement()->SetBrakeInput(0.f);
	Movement()->SetSteeringInput(0.f);
	Movement()->SetHandbrakeInput(bHold);   // parked while the map is open; released when it closes
}

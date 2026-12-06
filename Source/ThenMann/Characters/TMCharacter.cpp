#include "Characters/TMCharacter.h"
#include "Characters/TMOutfitComponent.h"
#include "Characters/TMLookComponent.h"
#include "Characters/TMHeroAnimInstance.h"
#include "Animation/AnimSequence.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/OverlapResult.h"
#include "Core/TMPlayerController.h"
#include "EngineUtils.h"
#include "Vehicles/TMVehicle.h"
#include "Interaction/TMInteractable.h"
#include "Missions/TMMissionSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

bool ATMCharacter::bForceMannequins = false;

ATMCharacter::ATMCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(35.f, 90.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->JumpZVelocity = 420.f;
	Move->AirControl = 0.35f;
	Move->MaxWalkSpeed = WalkSpeed;
	Move->BrakingDecelerationWalking = 1500.f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 350.f;
	CameraBoom->SocketOffset = FVector(0.f, 40.f, 60.f);
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	Outfit = CreateDefaultSubobject<UTMOutfitComponent>(TEXT("Outfit"));
	FaceLook = CreateDefaultSubobject<UTMLookComponent>(TEXT("FaceLook"));
}

void ATMCharacter::SetCharacterId(ETMCharacterId NewId)
{
	CharacterId = NewId;
	ApplyCharacterLook();
}

FString ATMCharacter::GetBodyMeshName() const
{
	const USkeletalMeshComponent* M = GetMesh();
	return (M && M->GetSkeletalMeshAsset()) ? M->GetSkeletalMeshAsset()->GetName() : FString();
}

bool ATMCharacter::TryApplyHeroLook()
{
	// The hero models were made outside this repo (Blender + Avaturn, see docs/ASSET_LICENSES.md) and are not committed to git, so they may be missing.
	if (bForceMannequins || (CharacterId != ETMCharacterId::Ajay && CharacterId != ETMCharacterId::Asvi)) { return false; }
	if (!NpcId.IsNone() && !(CharacterId == ETMCharacterId::Asvi && NpcId.ToString().StartsWith(TEXT("Asvi")))) { return false; }   // story NPCs have their own looks; only the NPC copies of ASVI (campus, canteen, coast...) are the real ASVI
	const TCHAR* Who = (CharacterId == ETMCharacterId::Ajay) ? TEXT("Ajay") : TEXT("Asvi");
	const FString Dir = FString::Printf(TEXT("/Game/Characters/Heroes/Hero_%s/"), Who);
	auto Path = [&](const TCHAR* Name) { return FString::Printf(TEXT("%s%s.%s"), *Dir, Name, Name); };
	USkeletalMeshComponent* Body = GetMesh();
	USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, *Path(*FString::Printf(TEXT("SKM_Hero_%s"), Who)));
	UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, *Path(*FString::Printf(TEXT("A_Hero_%s_Idle"), Who)));
	UAnimSequence* Walk = LoadObject<UAnimSequence>(nullptr, *Path(*FString::Printf(TEXT("A_Hero_%s_Walk"), Who)));
	UAnimSequence* Run = LoadObject<UAnimSequence>(nullptr, *Path(*FString::Printf(TEXT("A_Hero_%s_Run"), Who)));
	if (!Body || !Skel || !Idle || !Walk || !Run) { return false; }

	// The hero is already built to its own height (ASVI is 0.92 of AJAY in the file), so the actor keeps scale 1.
	SetActorScale3D(FVector::OneVector);
	Body->SetSkeletalMesh(Skel);
	Body->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	Body->SetRelativeRotation(FRotator(0.f, HeroMeshYaw, 0.f));
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UTMHeroAnimInstance::StaticClass());
	if (UTMHeroAnimInstance* AI = Cast<UTMHeroAnimInstance>(Body->GetAnimInstance())) { AI->SetClips(Idle, Walk, Run); }
	// Materials: MI_<slot name> next to the mesh (tools/import_heroes.py makes them; the slot names come from the Blender material names).
	for (const FName Slot : Body->GetMaterialSlotNames())
	{
		FString Clean = Slot.ToString(); Clean.ReplaceInline(TEXT("."), TEXT("_"));
		if (UMaterialInterface* MI = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%sMaterials/MI_%s.MI_%s"), *Dir, *Clean, *Clean))) { Body->SetMaterialByName(Slot, MI); }
		else { UE_LOG(LogTemp, Warning, TEXT("TM: no hero material for slot %s"), *Slot.ToString()); }
	}
	bHeroModel = true;
	return true;
}

void ATMCharacter::ApplyCharacterLook()
{
	bHeroModel = false;
	if (TryApplyHeroLook()) { return; }
	// Placeholder bodies: Epic's Manny (male) and Quinn (female) mannequins. Real likenesses of
	// AJAY/ASVI/AFI need a separate photo-based pipeline; this only makes characters visible,
	// distinct from each other and animated.
	const bool bMale = (CharacterId == ETMCharacterId::Ajay);
	// ASVI is a little shorter than AJAY (the owner's request). The whole actor is scaled so the collision capsule matches the body.
	SetActorScale3D(FVector(CharacterId == ETMCharacterId::Asvi ? AsviHeightScale : 1.f));
	// Epic's mannequin assets reference each other under /Game/Characters/Mannequins, so they must live there.
	const TCHAR* MeshPath = bMale ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")
	                              : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple");
	const TCHAR* MaterialPath =
		CharacterId == ETMCharacterId::Ajay ? TEXT("/Game/Characters/Mannequins/Materials/Manny/MI_Manny_01_New.MI_Manny_01_New") :
		CharacterId == ETMCharacterId::Asvi ? TEXT("/Game/Characters/Mannequins/Materials/Quinn/MI_Quinn_01.MI_Quinn_01") :
		                                      TEXT("/Game/Characters/Mannequins/Materials/Quinn/MI_Quinn_02.MI_Quinn_02");

	USkeletalMeshComponent* Body = GetMesh();
	USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, MeshPath);
	if (!Body || !Skel)
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: could not load body mesh %s"), MeshPath);
		return;
	}

	Body->SetSkeletalMesh(Skel);
	Body->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, MaterialPath))
	{
		for (int32 i = 0; i < Body->GetNumMaterials(); ++i) { Body->SetMaterial(i, Mat); }
	}

	if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
	{
		Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		Body->SetAnimInstanceClass(Anim);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: could not load animation blueprint ABP_Unarmed"));
	}
}

void ATMCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyCharacterLook();
	UE_LOG(LogTemp, Display, TEXT("TM: Spawned character %s at %s"), *GetCharacterDisplayName().ToString(), *GetActorLocation().ToString());
}

void ATMCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FocusedInteractable = LockedInteractable ? LockedInteractable.Get() : FindInteractable();
}

ATMInteractable* ATMCharacter::FindInteractable() const
{
	const UWorld* World = GetWorld();
	if (!World) { return nullptr; }

	const FVector Forward = GetActorForwardVector();
	const FVector Origin = GetActorLocation();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TMInteract), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(Overlaps, Origin + Forward * 60.f, FQuat::Identity, ECC_Visibility,
		FCollisionShape::MakeSphere(InteractRange), Params);

	ATMInteractable* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (const FOverlapResult& O : Overlaps)
	{
		ATMInteractable* Candidate = Cast<ATMInteractable>(O.GetActor());
		if (!Candidate || !Candidate->CanInteract(this)) { continue; }

		const FVector ToCandidate = Candidate->GetActorLocation() - Origin;
		const float Dist = ToCandidate.Size2D();
		// Must be roughly in front (or very close) of the character.
		if (Dist > 40.f && FVector::DotProduct(Forward.GetSafeNormal2D(), ToCandidate.GetSafeNormal2D()) < 0.2f) { continue; }
		if (Dist < BestDist) { BestDist = Dist; Best = Candidate; }
	}
	return Best;
}

namespace
{
	float DistanceToVehicle(const ATMVehicle* V, const FVector& P)
	{
		return FMath::Sqrt(V->GetComponentsBoundingBox().ComputeSquaredDistanceToPoint(P));
	}
}

ATMVehicle* ATMCharacter::FindVehicle() const
{
	const UWorld* World = GetWorld();
	if (!World) { return nullptr; }

	ATMVehicle* Best = nullptr;
	float BestDist = 180.f;   // cm from the car's bounding box
	for (TActorIterator<ATMVehicle> It(World); It; ++It)
	{
		if (It->IsOccupied()) { continue; }
		const float D = DistanceToVehicle(*It, GetActorLocation());
		if (D < BestDist) { BestDist = D; Best = *It; }
	}
	return Best;
}

bool ATMCharacter::IsOffstage() const
{
	const AActor* Parent = GetAttachParentActor();
	return IsHidden() || (Parent && Parent->IsA<ATMVehicle>());
}

bool ATMCharacter::IsHangoutPartner() const
{
	// A non-player ASVI can be asked to hang out.
	return CharacterId == ETMCharacterId::Asvi && NpcId.IsNone() && !IsPlayerControlled() && !IsOffstage();   // story NPCs that look like ASVI (campus scenes) have an NpcId and are not the hangout companion
}

ATMCharacter* ATMCharacter::FindCompanion() const
{
	const UWorld* World = GetWorld();
	if (!World) { return nullptr; }
	ATMCharacter* Best = nullptr;
	float BestDist = 220.f;   // cm, centre to centre
	for (TActorIterator<ATMCharacter> It(World); It; ++It)
	{
		if (*It == this || !It->IsHangoutPartner()) { continue; }
		const float D = (It->GetActorLocation() - GetActorLocation()).Size2D();
		if (D < BestDist) { BestDist = D; Best = *It; }
	}
	return Best;
}

ATMCharacter* ATMCharacter::FindTalker() const
{
	const UWorld* World = GetWorld();
	if (!World) { return nullptr; }
	ATMCharacter* Best = nullptr;
	float BestDist = 220.f;   // cm, centre to centre
	for (TActorIterator<ATMCharacter> It(World); It; ++It)
	{
		if (*It == this || !It->IsTalkNpc()) { continue; }
		const float D = (It->GetActorLocation() - GetActorLocation()).Size2D();
		if (D < BestDist) { BestDist = D; Best = *It; }
	}
	return Best;
}

namespace
{
	enum class EUseTarget : uint8 { None, Interactable, Vehicle, Companion, Talker };

	/** Picks the nearest of: something to use, a car to get in, a companion to talk to, a story NPC to talk to. */
	EUseTarget ChooseTarget(const ATMCharacter* Me, ATMInteractable*& OutI, ATMVehicle*& OutV, ATMCharacter*& OutC, ATMCharacter*& OutT)
	{
		OutI = Me->FindInteractable();
		OutV = Me->FindVehicle();
		OutC = Me->FindCompanion();
		OutT = Me->FindTalker();
		const FVector P = Me->GetActorLocation();
		float BestDist = TNumericLimits<float>::Max();
		EUseTarget Best = EUseTarget::None;
		if (OutI) { const float D = (OutI->GetActorLocation() - P).Size2D(); if (D < BestDist) { BestDist = D; Best = EUseTarget::Interactable; } }
		if (OutV) { const float D = DistanceToVehicle(OutV, P); if (D < BestDist) { BestDist = D; Best = EUseTarget::Vehicle; } }
		if (OutC) { const float D = (OutC->GetActorLocation() - P).Size2D(); if (D < BestDist) { BestDist = D; Best = EUseTarget::Companion; } }
		if (OutT) { const float D = (OutT->GetActorLocation() - P).Size2D(); if (D < BestDist) { BestDist = D; Best = EUseTarget::Talker; } }
		return Best;
	}
}

FText ATMCharacter::GetInteractionPrompt() const
{
	if (LockedInteractable) { return LockedInteractable->GetPrompt(); }
	ATMInteractable* I; ATMVehicle* V; ATMCharacter* C; ATMCharacter* T;
	switch (ChooseTarget(this, I, V, C, T))
	{
	case EUseTarget::Interactable: return I->GetPrompt();
	case EUseTarget::Vehicle: return V->GetPrompt();
	case EUseTarget::Companion: return FText::Format(NSLOCTEXT("TMHangout", "HangOut", "Hang out with {0}"), C->GetCharacterDisplayName());
	case EUseTarget::Talker: return FText::Format(NSLOCTEXT("TMMission", "TalkTo", "Talk to {0}"), T->NpcName);
	default: return FText::GetEmpty();
	}
}

bool ATMCharacter::TryInteract()
{
	if (LockedInteractable)
	{
		return LockedInteractable->Interact(this);
	}
	ATMInteractable* I; ATMVehicle* V; ATMCharacter* C; ATMCharacter* T;
	switch (ChooseTarget(this, I, V, C, T))
	{
	case EUseTarget::Interactable: return I->Interact(this);
	case EUseTarget::Vehicle: return V->EnterVehicle(this);
	case EUseTarget::Talker:
		if (UWorld* W = GetWorld()) { if (UTMMissionSubsystem* M = W->GetSubsystem<UTMMissionSubsystem>()) { return M->TalkTo(T->NpcId); } }
		return false;
	case EUseTarget::Companion:
		if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetController())) { return PC->OpenHangoutMenu(C) != nullptr; }
		return false;
	default: return false;
	}
}

void ATMCharacter::UnPossessed()
{
	// Remove walking controls while another pawn (a car) is in control.
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (DefaultMapping) { Sub->RemoveMappingContext(DefaultMapping); }
			}
		}
	}
	Super::UnPossessed();
}

FText ATMCharacter::GetCharacterDisplayName() const
{
	switch (CharacterId)
	{
	case ETMCharacterId::Asvi: return TMNames::Asvi;
	case ETMCharacterId::Afi:  return TMNames::Afi;
	default:                   return TMNames::Ajay;
	}
}

void ATMCharacter::BuildInputAssets()
{
	MoveAction = NewObject<UInputAction>(this, TEXT("IA_Move"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LookAction = NewObject<UInputAction>(this, TEXT("IA_Look"));
	LookAction->ValueType = EInputActionValueType::Axis2D;
	JumpAction = NewObject<UInputAction>(this, TEXT("IA_Jump"));
	JumpAction->ValueType = EInputActionValueType::Boolean;
	SprintAction = NewObject<UInputAction>(this, TEXT("IA_Sprint"));
	SprintAction->ValueType = EInputActionValueType::Boolean;
	InteractAction = NewObject<UInputAction>(this, TEXT("IA_Interact"));
	InteractAction->ValueType = EInputActionValueType::Boolean;
	PhoneAction = NewObject<UInputAction>(this, TEXT("IA_Phone"));
	PhoneAction->ValueType = EInputActionValueType::Boolean;
	MapAction = NewObject<UInputAction>(this, TEXT("IA_Map"));
	MapAction->ValueType = EInputActionValueType::Boolean;

	DefaultMapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));

	auto Swizzle = [this]() { UInputModifierSwizzleAxis* M = NewObject<UInputModifierSwizzleAxis>(this); M->Order = EInputAxisSwizzle::YXZ; return M; };
	auto NegateAll = [this]() { return NewObject<UInputModifierNegate>(this); };
	auto NegateY = [this]()
	{
		UInputModifierNegate* M = NewObject<UInputModifierNegate>(this);
		M->bX = false; M->bY = true; M->bZ = false;
		return M;
	};

	// Movement: W/S forward-back, A/D left-right, gamepad left stick.
	DefaultMapping->MapKey(MoveAction, EKeys::W).Modifiers.Add(Swizzle());
	{
		FEnhancedActionKeyMapping& S = DefaultMapping->MapKey(MoveAction, EKeys::S);
		S.Modifiers.Add(Swizzle());
		S.Modifiers.Add(NegateAll());
	}
	DefaultMapping->MapKey(MoveAction, EKeys::D);
	DefaultMapping->MapKey(MoveAction, EKeys::A).Modifiers.Add(NegateAll());
	DefaultMapping->MapKey(MoveAction, EKeys::Gamepad_Left2D);

	// Look: mouse and gamepad right stick.
	DefaultMapping->MapKey(LookAction, EKeys::Mouse2D).Modifiers.Add(NegateY());
	DefaultMapping->MapKey(LookAction, EKeys::Gamepad_Right2D).Modifiers.Add(NegateY());

	// Jump and sprint.
	DefaultMapping->MapKey(JumpAction, EKeys::SpaceBar);
	DefaultMapping->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	DefaultMapping->MapKey(SprintAction, EKeys::LeftShift);
	DefaultMapping->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	DefaultMapping->MapKey(InteractAction, EKeys::E);
	DefaultMapping->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Left);
	DefaultMapping->MapKey(PhoneAction, EKeys::P);
	DefaultMapping->MapKey(PhoneAction, EKeys::Gamepad_DPad_Up);
	DefaultMapping->MapKey(MapAction, EKeys::M);
	DefaultMapping->MapKey(MapAction, EKeys::Gamepad_DPad_Down);
}

void ATMCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	BuildInputAssets();

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->AddMappingContext(DefaultMapping, 0);
			}
		}
	}

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATMCharacter::Move);
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATMCharacter::Look);
		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ATMCharacter::SprintStarted);
		EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ATMCharacter::SprintStopped);
		EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ATMCharacter::InteractPressed);
		EIC->BindAction(PhoneAction, ETriggerEvent::Started, this, &ATMCharacter::PhonePressed);
		EIC->BindAction(MapAction, ETriggerEvent::Started, this, &ATMCharacter::MapPressed);
	}
}

void ATMCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (Controller == nullptr) { return; }

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

void ATMCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ATMCharacter::InteractPressed() { TryInteract(); }

void ATMCharacter::PhonePressed()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetController())) { PC->TogglePhone(CharacterId); }
}

void ATMCharacter::MapPressed()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetController())) { PC->ToggleMap(); }
}

void ATMCharacter::SprintStarted() { GetCharacterMovement()->MaxWalkSpeed = SprintSpeed; }
void ATMCharacter::SprintStopped() { GetCharacterMovement()->MaxWalkSpeed = WalkSpeed; }

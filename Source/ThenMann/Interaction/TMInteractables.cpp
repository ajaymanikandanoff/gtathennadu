#include "Interaction/TMInteractables.h"
#include "Characters/TMCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Vehicles/TMVehicle.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/TMPlayerController.h"
#include "Missions/TMMissionSubsystem.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "UI/TMWardrobeWidget.h"

namespace
{
	UTMGameStateSubsystem* GetState(const UObject* Ctx)
	{
		if (const UWorld* World = Ctx ? Ctx->GetWorld() : nullptr)
		{
			if (UGameInstance* GI = World->GetGameInstance())
			{
				return GI->GetSubsystem<UTMGameStateSubsystem>();
			}
		}
		return nullptr;
	}
}

// ------------------------------------------------------------------ Door
ATMDoor::ATMDoor()
{
	// Door root is a plain scene; the panel hangs off a hinge that rotates.
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("DoorRoot"));
	Mesh->SetupAttachment(nullptr);
	RootComponent = Root;

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);
	Mesh->SetupAttachment(Hinge);

	ConfigureDoor(Width, OpenYaw);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // only automatic doors need to tick
}

void ATMDoor::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(bAutoOpen);
}

void ATMDoor::TickDoor(float DeltaSeconds)
{
	if (bAutoOpen)
	{
		// Closed panel centre (so the test does not depend on the swing), and anyone on this floor within reach.
		const FVector Panel = GetActorLocation() + GetActorForwardVector() * (Width * 0.5f);
		const float Radius = bOpen ? AutoOpenRadius + 80.f : AutoOpenRadius;   // a little hysteresis so it does not flutter
		bool bNear = false;
		FVector Nearest = FVector::ZeroVector;
		float NearestDist = TNumericLimits<float>::Max();
		for (TActorIterator<ATMCharacter> It(GetWorld()); It; ++It)
		{
			if (It->IsHidden()) { continue; }
			const FVector D = It->GetActorLocation() - Panel;
			if (D.Size2D() < Radius && FMath::Abs(D.Z - 92.f) < 160.f && D.Size2D() < NearestDist) { bNear = true; Nearest = D; NearestDist = D.Size2D(); }
		}
		for (TActorIterator<ATMVehicle> It(GetWorld()); It; ++It)
		{
			const FVector D = It->GetActorLocation() - Panel;
			if (D.Size2D() < Radius + 200.f && FMath::Abs(D.Z) < 250.f && D.Size2D() < NearestDist) { bNear = true; Nearest = D; NearestDist = D.Size2D(); }
		}
		if (bNear)
		{
			IdleTime = 0.f;
			if (!bOpen)
			{
				// Swing away from whoever is coming, so the door never hits them in the face.
				const float Side = FVector::DotProduct(Nearest, GetActorRightVector());
				TargetYaw = (Side >= 0.f ? -1.f : 1.f) * FMath::Abs(OpenYaw);
				bOpen = true;
			}
		}
		else
		{
			IdleTime += DeltaSeconds;
			if (IdleTime >= CloseDelay) { TargetYaw = 0.f; bOpen = false; }
		}
	}
	if (!FMath::IsNearlyEqual(CurrentYaw, TargetYaw))
	{
		CurrentYaw = FRotator::NormalizeAxis(FMath::FixedTurn(CurrentYaw, TargetYaw, SwingSpeed * DeltaSeconds));   // keep it in -180..180
		Hinge->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
	}
}

void ATMDoor::ConfigureDoor(float NewWidth, float NewOpenYaw)
{
	Width = NewWidth;
	OpenYaw = NewOpenYaw;
	Mesh->SetRelativeLocation(FVector(Width * 0.5f, 0.f, Height * 0.5f));
	Mesh->SetRelativeScale3D(FVector(Width / 100.f, 0.15f, Height / 100.f));
}

void ATMDoor::SetOpen(bool bNewOpen)
{
	bOpen = bNewOpen;
	CurrentYaw = TargetYaw = bOpen ? OpenYaw : 0.f;
	Hinge->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
}

FText ATMDoor::GetPrompt() const
{
	return bOpen ? NSLOCTEXT("TMInteraction", "CloseDoor", "Close door") : NSLOCTEXT("TMInteraction", "OpenDoor", "Open door");
}

void ATMDoor::OnInteract(ATMCharacter* Who)
{
	SetOpen(!bOpen);
}

// ------------------------------------------------------------------ Sofa
FText ATMSofa::GetPrompt() const
{
	return Sitter ? NSLOCTEXT("TMInteraction", "StandUp", "Stand up") : NSLOCTEXT("TMInteraction", "SitDown", "Sit down");
}

bool ATMSofa::CanInteract(const ATMCharacter* Who) const
{
	return Who != nullptr && (Sitter == nullptr || Sitter == Who);
}

void ATMSofa::OnInteract(ATMCharacter* Who)
{
	if (Sitter == Who)
	{
		Who->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Who->LockedInteractable = nullptr;
		Sitter = nullptr;
		return;
	}
	Sitter = Who;
	Who->LockedInteractable = this;
	Who->GetCharacterMovement()->StopMovementImmediately();
	Who->GetCharacterMovement()->DisableMovement();
}

// ------------------------------------------------------------------ Bed
FText ATMBed::GetPrompt() const
{
	return NSLOCTEXT("TMInteraction", "Sleep", "Sleep until morning (saves game)");
}

void ATMBed::OnInteract(ATMCharacter* Who)
{
	if (UTMGameStateSubsystem* State = GetState(this))
	{
		State->SleepUntilMorning(AutosaveSlot);
	}
}

// ------------------------------------------------------------------ Wardrobe
FText ATMWardrobe::GetPrompt() const
{
	return NSLOCTEXT("TMInteraction", "ChangeOutfit", "Change outfit");
}

bool ATMWardrobe::CanInteract(const ATMCharacter* Who) const
{
	// Each wardrobe belongs to one character.
	return Who != nullptr && Who->CharacterId == WardrobeOwner;
}

bool ATMWardrobe::IsUiOpen() const
{
	return ActiveWidget != nullptr && ActiveWidget->IsInViewport();
}

void ATMWardrobe::OnInteract(ATMCharacter* Who)
{
	ATMPlayerController* PC = Who ? Cast<ATMPlayerController>(Who->GetController()) : nullptr;
	if (PC && !IsUiOpen())
	{
		ActiveWidget = CreateWidget<UTMWardrobeWidget>(PC, UTMWardrobeWidget::StaticClass());
		if (ActiveWidget)
		{
			ActiveWidget->SetCharacter(WardrobeOwner);
			ActiveWidget->AddToViewport(10);
			PC->EnterUIMode();
		}
	}
}

// ------------------------------------------------------------------ Television
FText ATMTelevision::GetPrompt() const
{
	return bOn ? NSLOCTEXT("TMInteraction", "TVOff", "Turn TV off") : NSLOCTEXT("TMInteraction", "TVOn", "Turn TV on");
}

void ATMTelevision::OnInteract(ATMCharacter* Who)
{
	bOn = !bOn;
}

FText ATMTeaCounter::GetPrompt() const
{
	return NSLOCTEXT("TMInteraction", "OrderTea", "Order tea");
}

void ATMTeaCounter::OnInteract(ATMCharacter* Who)
{
	if (ATMPlayerController* PC = Who ? Cast<ATMPlayerController>(Who->GetController()) : nullptr) { PC->OpenTeaShop(); }
}

FText ATMSurveyStake::GetPrompt() const
{
	return PromptText.IsEmpty() ? NSLOCTEXT("TMInteraction", "ExamineStake", "Examine survey stake") : PromptText;
}

void ATMSurveyStake::OnInteract(ATMCharacter* Who)
{
	if (UWorld* W = GetWorld())
	{
		if (UTMMissionSubsystem* M = W->GetSubsystem<UTMMissionSubsystem>()) { M->PlayScene(SceneId); }
	}
}

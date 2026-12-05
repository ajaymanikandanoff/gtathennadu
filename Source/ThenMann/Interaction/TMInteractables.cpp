#include "Interaction/TMInteractables.h"
#include "Characters/TMCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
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
	Hinge->SetRelativeRotation(FRotator(0.f, bOpen ? OpenYaw : 0.f, 0.f));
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
	return NSLOCTEXT("TMInteraction", "ExamineStake", "Examine survey stake");
}

void ATMSurveyStake::OnInteract(ATMCharacter* Who)
{
	if (UWorld* W = GetWorld())
	{
		if (UTMMissionSubsystem* M = W->GetSubsystem<UTMMissionSubsystem>()) { M->PlayScene(SceneId); }
	}
}

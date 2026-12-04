#include "Interaction/TMInteractable.h"
#include "Characters/TMCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ATMInteractable::ATMInteractable()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Mesh->SetStaticMesh(Cube.Object);
	}
}

FText ATMInteractable::GetPrompt() const
{
	return NSLOCTEXT("TMInteraction", "Default", "Interact");
}

bool ATMInteractable::CanInteract(const ATMCharacter* Who) const
{
	return Who != nullptr;
}

bool ATMInteractable::Interact(ATMCharacter* Who)
{
	if (!CanInteract(Who)) { return false; }
	OnInteract(Who);
	return true;
}

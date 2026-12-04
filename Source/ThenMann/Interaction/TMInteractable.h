#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TMInteractable.generated.h"

class ATMCharacter;
class UStaticMeshComponent;

/** Base for anything the player can use with the Interact key (door, sofa, bed, wardrobe...). */
UCLASS(Abstract)
class THENMANN_API ATMInteractable : public AActor
{
	GENERATED_BODY()

public:
	ATMInteractable();

	/** Text for the on-screen prompt, e.g. "Open door". */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	virtual FText GetPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	virtual bool CanInteract(const ATMCharacter* Who) const;

	/** Entry point used by the player. Checks CanInteract, then runs OnInteract. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	bool Interact(ATMCharacter* Who);

protected:
	virtual void OnInteract(ATMCharacter* Who) {}

	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

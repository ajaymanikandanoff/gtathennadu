#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TMDestinationMarker.generated.h"

class UStaticMeshComponent;

/**
 * A place you can drive ASVI to. Place one in a map and give it the same DestinationId as an entry in
 * Content/Dialogue/hangout.json (name, locked state and dialogue come from that file).
 * Draws a flat yellow pad the size of the arrival radius and a thin pillar.
 */
UCLASS()
class THENMANN_API ATMDestinationMarker : public AActor
{
	GENERATED_BODY()

public:
	ATMDestinationMarker();
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hangout") FName DestinationId;
	/** Arrival happens when the car is within this distance (cm) of the marker and moving slowly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hangout") float Radius = 350.f;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Hangout") TObjectPtr<UStaticMeshComponent> Pad;
	UPROPERTY(VisibleAnywhere, Category = "Hangout") TObjectPtr<UStaticMeshComponent> Pillar;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TMAmbientNpc.generated.h"

class USkeletalMeshComponent;

enum class ETMAmbientPose : uint8 { Stand, Sit, Walk };

/**
 * A background person for the cities: stands, sits or walks a short back-and-forth path on a real road.
 * Uses the CC0 low-poly people imported from the Scitizia pack (Content/Imported/People, see docs/ASSET_LICENSES.md).
 * Not a story character: no dialogue, no collision with the player's car (it is a visual stand-in).
 */
UCLASS()
class THENMANN_API ATMAmbientNpc : public AActor
{
	GENERATED_BODY()

public:
	ATMAmbientNpc();
	virtual void Tick(float DeltaSeconds) override;

	/** Body name from Content/Imported/People (dito, bento, multidao_12 ...). */
	UPROPERTY(EditAnywhere, Category = "Ambient") FString Body = TEXT("multidao_12");
	/** 0 stand, 1 sit, 2 walk. */
	UPROPERTY(EditAnywhere, Category = "Ambient") int32 PoseKind = 0;
	/** For walkers: the other end of the path (world cm). The walker goes between its spawn point and this point. */
	UPROPERTY(EditAnywhere, Category = "Ambient") FVector WalkTo = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Ambient") float WalkSpeed = 130.f;

	/** Loads the mesh and the pose animation. Called on spawn by the map script and again at BeginPlay. */
	UFUNCTION(BlueprintCallable, Category = "Ambient") void Setup();
	UFUNCTION(BlueprintPure, Category = "Ambient") bool HasMesh() const;
	UFUNCTION(BlueprintPure, Category = "Ambient") bool IsAnimating() const;

	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Mesh;
	FVector A, B;
	bool bToB = true;
	bool bSetUp = false;
};

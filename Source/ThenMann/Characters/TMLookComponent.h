#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TMLookComponent.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Gives a mannequin-bodied character a skin colour, eyes (white, iris), brows, nose, mouth, ears, hair, beard and a bindi, from FTMNpcLook.
 * The face parts are small engine-shape meshes (sphere, cube) attached to the mannequin's head bone, so they turn and bob with the head.
 * The clothes are UTMOutfitComponent's job. Not used for the photo-based hero models (their faces are painted into their textures).
 * It re-checks 4 times a second (the body mesh can change when the character id is set), so nothing has to call it.
 */
UCLASS(ClassGroup = (TM), meta = (BlueprintSpawnableComponent))
class THENMANN_API UTMLookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTMLookComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Builds (or rebuilds) the look now. */
	void Refresh();
	int32 GetPartCount() const { return Parts.Num(); }
	FLinearColor GetSkinColour() const { return Skin; }
	bool HasPart(FName Name) const;

private:
	void Clear();
	/** Adds an engine-shape part at an offset in head space (forward, right, up in cm from the head centre) with radii/half sizes in cm. */
	UStaticMeshComponent* AddPart(FName Name, bool bCube, FVector Offset, FVector Radii, const FLinearColor& Colour, FRotator Rot = FRotator::ZeroRotator);

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UStaticMeshComponent>> ByName;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SkinMidPtr;
	FLinearColor Skin = FLinearColor::White;
	TWeakObjectPtr<UObject> BuiltFor;
	uint8 BuiltId = 255;
	FName BuiltNpc;
	FTransform HeadRef;       // the head bone in the mesh's reference pose, in mesh component space
	FVector HeadCentre = FVector::ZeroVector;
};

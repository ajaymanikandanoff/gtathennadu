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
 * The eyes are alive: skin eyelids that blink every few seconds, pupils, and irises that glance around and follow the player when he or she is close.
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
	UStaticMeshComponent* GetPart(FName Name) const { const TObjectPtr<UStaticMeshComponent>* P = ByName.Find(Name); return P ? P->Get() : nullptr; }
	/** Closes the eyelids at once (0 = open, 1 = shut); the animation takes over again on the next tick. For the self-test and cutscenes. */
	void SetEyelidClosure(float Closure);
	float GetEyelidClosure() const { return Closure; }
	/** Where the irises point now, in head-space cm of shift (right, up). */
	FVector2D GetGaze() const { return GazeNow; }

private:
	void Clear();
	void Place(UStaticMeshComponent* P, FVector Offset, FVector Radii, FRotator Rot);
	void ApplyEyes();
	FVector2D WantedGaze(float DeltaTime);

	struct FAnimPart { TWeakObjectPtr<UStaticMeshComponent> Part; FVector Open = FVector::ZeroVector; FVector Shut = FVector::ZeroVector; FVector Radii = FVector::OneVector; };
	TArray<FAnimPart> Lids, Irises;
	float Closure = 0.f;
	float BlinkClock = -1.f;       // seconds into the current blink, -1 = not blinking
	float NextBlink = 2.f;
	float Accum = 0.f;
	float NextGlance = 1.f;
	FVector2D GazeNow = FVector2D::ZeroVector, GazeIdle = FVector2D::ZeroVector;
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

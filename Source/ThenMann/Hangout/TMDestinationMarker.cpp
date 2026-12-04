#include "Hangout/TMDestinationMarker.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ATMDestinationMarker::ATMDestinationMarker()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Pad = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pad"));
	RootComponent = Pad;
	Pillar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pillar"));
	Pillar->SetupAttachment(Pad);

	for (UStaticMeshComponent* C : { Pad.Get(), Pillar.Get() })
	{
		if (Cylinder.Succeeded()) { C->SetStaticMesh(Cylinder.Object); }
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCastShadow(false);
	}
	// Pad: 100 cm cylinder scaled flat. Final size follows Radius in BeginPlay.
	Pad->SetRelativeScale3D(FVector(7.f, 7.f, 0.04f));
	Pillar->SetRelativeScale3D(FVector(0.04f, 0.04f, 60.f));   // relative to the (flat) pad; corrected in BeginPlay
}

void ATMDestinationMarker::BeginPlay()
{
	Super::BeginPlay();

	const float PadScale = (Radius * 2.f) / 100.f;
	Pad->SetWorldScale3D(FVector(PadScale, PadScale, 0.03f));
	Pillar->SetWorldScale3D(FVector(0.25f, 0.25f, 4.0f));        // 25 cm wide, 400 cm tall
	Pillar->SetWorldLocation(GetActorLocation() + FVector(0.f, 0.f, 200.f));   // centre of a 400 cm pillar standing on the pad

	// Bright yellow so it can be seen from the road. The cylinder mesh starts with the engine's grid material,
	// which has no colour parameter, so build the colour from BasicShapeMaterial (it has a "Color" parameter).
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Base)
	{
		for (UStaticMeshComponent* C : { Pad.Get(), Pillar.Get() })
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.75f, 0.05f));
			C->SetMaterial(0, M);
		}
	}
}

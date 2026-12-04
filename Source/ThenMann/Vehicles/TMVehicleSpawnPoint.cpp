#include "Vehicles/TMVehicleSpawnPoint.h"

#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Vehicles/TMVehicle.h"

ATMVehicleSpawnPoint::ATMVehicleSpawnPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

#if WITH_EDITORONLY_DATA
	UArrowComponent* Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	Arrow->SetupAttachment(Root);
	Arrow->ArrowSize = 2.0f;
	Arrow->bIsScreenSizeScaled = false;
#endif
}

void ATMVehicleSpawnPoint::BeginPlay()
{
	Super::BeginPlay();

	UClass* Class = VehicleClass ? VehicleClass.Get() : ATMVehicle::StaticClass();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	const FVector Location = GetActorLocation() + FVector(0.f, 0.f, DropHeight);
	SpawnedVehicle = GetWorld()->SpawnActor<ATMVehicle>(Class, Location, GetActorRotation(), Params);
	if (!SpawnedVehicle)
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: vehicle spawn point %s failed to spawn a car"), *GetName());
	}
}

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TMRealWorld.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

/**
 * The real Tenkasi - Courtallam map, built at run time from Content/World/tenkasi_world.json
 * (made by tools/process_osm.py from OpenStreetMap, (c) OpenStreetMap contributors, ODbL).
 *
 * REAL data: road centre lines and classes, water, farmland / orchard / wood outlines, the 43 building outlines
 * OpenStreetMap has for this area. GENERATED (not real): filler houses along roads, because OpenStreetMap has almost
 * no building outlines here. Roads and ground cover are flat and have no collision (the ground plane is the floor);
 * buildings are solid.
 */
UCLASS()
class THENMANN_API ATMRealWorld : public AActor
{
	GENERATED_BODY()

public:
	ATMRealWorld();
	virtual void BeginPlay() override;

	/** File relative to Content. */
	UPROPERTY(EditAnywhere, Category = "RealWorld") FString DataFile = TEXT("World/tenkasi_world.json");
	/** Set if surfaces turn out inside-out. */
	UPROPERTY(EditAnywhere, Category = "RealWorld") bool bFlipWinding = false;

	UFUNCTION(BlueprintPure, Category = "RealWorld") bool IsBuilt() const { return bBuilt; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetRoadCount() const { return RoadCount; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetRoadSegmentCount() const { return SegmentCount; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetRealBuildingCount() const { return RealBuildings; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetFillerHouseCount() const { return FillerHouses; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetAreaCount() const { return AreaCount; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") float GetBuildMilliseconds() const { return BuildMs; }
	/** A named anchor from the data file (tea stall, field, falls...). */
	bool GetAnchor(const FString& Name, FVector2D& Out) const;
	/** A drive route (list of road points, cm) from the safehouse gate road to a named place. */
	TArray<FVector2D> GetRoute(const FString& Name) const;

private:
	void Build();
	void AddRibbon(const TArray<FVector2D>& Pts, float Width, float Z, int32 Section);
	void AddPolygon(const TArray<FVector2D>& Poly, float Z, int32 Section);
	void AddPrism(const TArray<FVector2D>& Poly, float Height, int32 Section);
	void AddBox(FVector2D Centre, float W, float D, float YawDeg, float Height, int32 Section);
	void Commit();

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flat;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Solid;

	struct FBuf { TArray<FVector> V; TArray<int32> I; TArray<FVector> N; TArray<FVector2D> UV; };
	TMap<int32, FBuf> FlatBuf, SolidBuf;
	TMap<FString, FVector2D> Anchors;
	TMap<FString, TArray<FVector2D>> Routes;
	bool bBuilt = false;
	int32 RoadCount = 0, SegmentCount = 0, RealBuildings = 0, FillerHouses = 0, AreaCount = 0;
	float BuildMs = 0.f;
};

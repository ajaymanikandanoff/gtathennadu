#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformFile.h"
#include "TMRealWorld.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

/**
 * The real Tenkasi - Courtallam map, built at run time from Content/World/tenkasi_world.json
 * (made by tools/process_osm.py from OpenStreetMap and Google Open Buildings; see docs/ASSET_LICENSES.md).
 *
 * Roads, water, farmland, orchards and woods are flat layers (no collision; the ground plane is the floor).
 * Buildings are real outlines (OpenStreetMap, plus Google Open Buildings footprints detected from satellite images),
 * extruded to a guessed height, and STREAMED: only the 300 m squares near the player exist; others are unloaded.
 * Building heights are guesses (the data has none). If the file has no footprints, generated filler houses are used.
 */
UCLASS()
class THENMANN_API ATMRealWorld : public AActor
{
	GENERATED_BODY()

public:
	ATMRealWorld();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** File relative to Content. */
	UPROPERTY(EditAnywhere, Category = "RealWorld") FString DataFile = TEXT("World/tenkasi_world.json");
	/** Which city this actor builds. Several of these actors can exist; each is placed in the world by its own location (cm). */
	UPROPERTY(EditAnywhere, Category = "RealWorld") FString CityName = TEXT("Tenkasi");
	/** Set if surfaces turn out inside-out. */
	UPROPERTY(EditAnywhere, Category = "RealWorld") bool bFlipWinding = false;
	/** Buildings within this distance (cm) of the player are loaded. */
	UPROPERTY(EditAnywhere, Category = "RealWorld") float LoadRadius = 90000.f;

	UFUNCTION(BlueprintPure, Category = "RealWorld") bool IsBuilt() const { return bBuilt; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetRoadCount() const { return RoadCount; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetRoadSegmentCount() const { return SegmentCount; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetAreaCount() const { return AreaCount; }
	/** Real outlines in the data file (OpenStreetMap + satellite footprints). */
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetFootprintCount() const { return bFileMode ? FileBuildingCount : Footprints.Num(); }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetSquareCount() const { return bFileMode ? Directory.Num() : CellFootprints.Num(); }
	UFUNCTION(BlueprintPure, Category = "RealWorld") bool IsFromBinaryFile() const { return bFileMode; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetOsmBuildingCount() const { return OsmBuildings; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetFillerHouseCount() const { return FillerHouses; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetLoadedCellCount() const { return Loaded.Num(); }
	UFUNCTION(BlueprintPure, Category = "RealWorld") int32 GetLoadedBuildingCount() const { return LoadedBuildings; }
	UFUNCTION(BlueprintPure, Category = "RealWorld") float GetBuildMilliseconds() const { return BuildMs; }
	/** Loads every cell within Radius of Where right now (used at start-up, by tests and by the tour after a jump). */
	UFUNCTION(BlueprintCallable, Category = "RealWorld") void EnsureLoadedAround(FVector Where, float Radius);
	/** True if the 300 m square containing this point is currently loaded. */
	bool IsLoadedAt(const FVector2D& P) const { return Loaded.Contains(CellOf(P)); }
	/** The points (world cm) of one long drivable road of this city, for tests. */
	TArray<FVector2D> GetSampleRoadWorld() const;
	/** A WORLD point inside the first building of the Nth square (for tests). */
	bool GetSampleBuildingWorld(int32 Nth, FVector2D& OutWorld);
	/** A named anchor from the data file (tea stall, field, falls...). */
	bool GetAnchor(const FString& Name, FVector2D& Out) const;
	/** A drive route (list of road points, cm) from the safehouse gate road to a named place. */
	TArray<FVector2D> GetRoute(const FString& Name) const;

private:
	struct FFootprint { int32 Cls = 1; float Height = 400.f; TArray<FVector2D> P; FVector2D Centre = FVector2D::ZeroVector; };
	struct FBuf { TArray<FVector> V; TArray<int32> I; TArray<FVector> N; TArray<FVector2D> UV; TArray<FColor> C; };
	struct FCellEntry { uint32 Offset = 0, Count = 0, Length = 0; };
	/** Reads one square's buildings from the .tmb file into Out (local cm). */
	void ReadCell(FIntPoint Cell, TArray<FFootprint>& Out);
	bool HasCell(FIntPoint Cell) const { return bFileMode ? Directory.Contains(Cell) : CellFootprints.Contains(Cell); }
	static FVector2D InteriorPoint(const TArray<FVector2D>& P);

	void Build();
	void AddRibbon(const TArray<FVector2D>& Pts, float Width, float Z, int32 Section);
	void AddPolygon(const TArray<FVector2D>& Poly, float Z, int32 Section);
	/** A prism standing on ZBase. bBuilding: the walls get metre UVs (u along the wall, v up it; the roof v = -1, a roof tank v = -2) and a vertex colour
	 *  tint for M_Building (windows, stains, per-building colour). Without it the UVs are zero as before (flat colours). */
	void AddPrismTo(TMap<int32, FBuf>& Into, const TArray<FVector2D>& Poly, float Height, int32 Section, bool bBuilding = false, float ZBase = 0.f, float RoofV = -1.f, FColor Tint = FColor::White);
	/** A building as the full set: walls with windows, flat roof, a parapet round the roof and (on about a quarter of the larger ones) a water tank. */
	void AddBuildingTo(TMap<int32, FBuf>& Into, const TArray<FVector2D>& Poly, float Height, int32 Section);
	void AddBoxTo(TMap<int32, FBuf>& Into, FVector2D Centre, float W, float D, float YawDeg, float Height, int32 Section);
	void CommitFlat();
	void LoadCell(FIntPoint Cell);
	void UnloadCell(FIntPoint Cell);
	static FIntPoint CellOf(const FVector2D& P) { return FIntPoint(FMath::FloorToInt(P.X / CellSize), FMath::FloorToInt(P.Y / CellSize)); }

	static constexpr float CellSize = 30000.f;   // 300 m squares
	static constexpr int32 SolidSections = 7;

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flat;
	UPROPERTY() TMap<FIntPoint, TObjectPtr<UProceduralMeshComponent>> Loaded;
	TMap<FIntPoint, int32> LoadedCounts;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> SolidMaterials;

	TMap<int32, FBuf> FlatBuf;
	TArray<FVector2D> SampleRoadLocal;
	double SampleRoadDist = TNumericLimits<double>::Max();
	TArray<FFootprint> Footprints;       // old data files only (buildings inside the JSON)
	// binary building file (.tmb)
	bool bFileMode = false;
	TMap<FIntPoint, FCellEntry> Directory;
	TArray<FIntPoint> DirectoryOrder;
	int64 TmbDataStart = 0;
	int32 FileBuildingCount = 0;
	TUniquePtr<IFileHandle> TmbHandle;
	TMap<FIntPoint, TArray<int32>> CellFootprints;
	TMap<FString, FVector2D> Anchors;
	TMap<FString, TArray<FVector2D>> Routes;
	bool bBuilt = false;
	int32 RoadCount = 0, SegmentCount = 0, AreaCount = 0, OsmBuildings = 0, FillerHouses = 0, LoadedBuildings = 0;
	float BuildMs = 0.f;
};

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "TMMinimap.generated.h"

/** What a map icon stands for. Each has its own shape and colour so they can be told apart without text. */
UENUM(BlueprintType)
enum class ETMMapIcon : uint8
{
	Person,   // someone you can talk to (orange ring)
	Shop,     // tea stall (green square)
	Place,    // hangout destination (magenta star)
	Car,      // a parked car (blue rectangle)
	Home      // the safehouse (white house)
};

struct FTMMapIcon
{
	ETMMapIcon Kind = ETMMapIcon::Person;
	FVector2D Pos = FVector2D::ZeroVector;   // game cm
	float YawDeg = 0.f;
	FString Label;
};

/**
 * GTA-style radar for the bottom-left of the HUD. It draws the real OpenStreetMap roads and water (read at run time from
 * Content/World/*.json, loaded the first time the player comes within 8 km of a town), turns with the camera so "up" is where you
 * look, shows the player as an arrow and the current waypoint (a mission step or a phone Map pick) as a yellow diamond that sticks
 * to the edge when it is out of range. Buildings are not drawn.
 */
UCLASS()
class THENMANN_API UTMMinimap : public UWidget
{
	GENERATED_BODY()

public:
	/** Number of road/water lines currently loaded (all towns near the player). */
	UFUNCTION(BlueprintPure, Category = "HUD") int32 GetLoadedLineCount() const;
	/** Number of lines that fall inside the radar circle right now. */
	UFUNCTION(BlueprintPure, Category = "HUD") int32 GetVisibleLineCount() const;
	/** Map icons (people, tea stall, hangout places, parked cars, home) read from the live world, refreshed twice a second. */
	const TArray<FTMMapIcon>& GetIcons() const;
	UFUNCTION(BlueprintPure, Category = "HUD") int32 CountIcons(ETMMapIcon Kind) const;
	/** Number of icons of this kind that fall inside the radar circle right now. */
	int32 CountVisibleIcons(ETMMapIcon Kind) const;
	/** The Icons switch (full map button, saved in the settings file); it is one switch for the radar and the full map. */
	UFUNCTION(BlueprintPure, Category = "HUD") bool AreIconsShown() const;
	UFUNCTION(BlueprintCallable, Category = "HUD") void SetIconsShown(bool bShow);
	/** True while the waypoint diamond is drawn (a waypoint exists). */
	UFUNCTION(BlueprintPure, Category = "HUD") bool IsShowingWaypoint() const;

	/** Full-screen map mode (the M key): north-up, mouse wheel zooms, left-drag pans, click sets a waypoint, right-click clears it, double-click re-centres. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD") bool bFullscreen = false;
	UFUNCTION(BlueprintCallable, Category = "HUD") void ZoomBy(float Steps);
	UFUNCTION(BlueprintCallable, Category = "HUD") void PanWorld(FVector2D DeltaCm);
	UFUNCTION(BlueprintCallable, Category = "HUD") void ResetView();
	UFUNCTION(BlueprintPure, Category = "HUD") float GetViewRadiusCm() const { return ViewRadiusCm; }
	UFUNCTION(BlueprintPure, Category = "HUD") FVector2D GetPanCm() const { return PanCm; }
	/** Puts a waypoint "Map marker" on the given game position (cm); the HUD, radar and objective arrow follow it. */
	UFUNCTION(BlueprintCallable, Category = "HUD") void SetMapWaypoint(FVector2D WorldCm);
	UFUNCTION(BlueprintCallable, Category = "HUD") void ClearMapWaypoint();

	static constexpr float DefaultFullRadiusCm = 30000.f;
	static constexpr float MinFullRadiusCm = 4000.f;
	static constexpr float MaxFullRadiusCm = 600000.f;
	float ViewRadiusCm = DefaultFullRadiusCm;
	FVector2D PanCm = FVector2D::ZeroVector;

	/** Radar radius in metres. */
	static constexpr float RadiusCm = 18000.f;

	/** Player position and camera yaw the radar is centred on (false when there is no pawn). */
	bool GetCentre(FVector2D& OutPos, float& OutYawDeg) const;
	/** Waypoint (if any). */
	bool GetWaypoint(FVector2D& OutPos) const;
	/** The waypoint's name ("Old Bus Stand", "Map marker"...), empty when there is none. */
	FString GetWaypointName() const;
	/** True when the waypoint is the player's own pin from the full map ("Map marker"); false for a mission step or a phone Map pick. */
	bool IsWaypointOwnPin() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

	TSharedPtr<class SLeafWidget> Slate;
	mutable TArray<FTMMapIcon> Icons;
	mutable double IconsAt = -1000.0;
};

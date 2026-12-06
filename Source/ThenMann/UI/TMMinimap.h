#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "TMMinimap.generated.h"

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
	/** True while the waypoint diamond is drawn (a waypoint exists). */
	UFUNCTION(BlueprintPure, Category = "HUD") bool IsShowingWaypoint() const;

	/** Radar radius in metres. */
	static constexpr float RadiusCm = 18000.f;

	/** Player position and camera yaw the radar is centred on (false when there is no pawn). */
	bool GetCentre(FVector2D& OutPos, float& OutYawDeg) const;
	/** Waypoint (if any). */
	bool GetWaypoint(FVector2D& OutPos) const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

	TSharedPtr<class SLeafWidget> Slate;
};

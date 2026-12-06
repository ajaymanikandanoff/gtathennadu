#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TMFullMapWidget.generated.h"

class UTextBlock;
class UTMMinimap;

/**
 * The full-screen map (M key): the same real roads and water as the radar, north-up, with the player arrow and the waypoint.
 * Mouse wheel zooms, left-drag pans, a click sets the waypoint "Map marker", right-click clears it, double-click re-centres.
 * Built in code like the other UI. M or the Close button closes it.
 */
UCLASS()
class THENMANN_API UTMFullMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Map") void CloseMap();
	UFUNCTION(BlueprintPure, Category = "Map") UTMMinimap* GetMapView() const { return MapView; }
	UFUNCTION(BlueprintPure, Category = "Map") FText GetInfoText() const;
	/** The Icons button: shows or hides the people / shop / place / car / home icons on the map and the radar. */
	UFUNCTION(BlueprintCallable, Category = "Map") void ToggleIcons();
	UFUNCTION(BlueprintPure, Category = "Map") FText GetIconsLabel() const;

protected:
	UFUNCTION() void OnCloseClicked();
	UFUNCTION() void OnIconsClicked() { ToggleIcons(); }

	UPROPERTY() TObjectPtr<UTMMinimap> MapView;
	UPROPERTY() TObjectPtr<UTextBlock> InfoBlock;
	UPROPERTY() TObjectPtr<UTextBlock> IconsLabel;
};

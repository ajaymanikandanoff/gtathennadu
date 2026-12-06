#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TMHudWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UTMMinimap;

/**
 * In-game HUD (UMG, built in code): interaction prompt, health, stamina, money, day/time,
 * objective and notifications. Health/stamina are placeholders until those systems exist.
 */
UCLASS()
class THENMANN_API UTMHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Re-reads game state and the character's focus into the widgets (also called every tick). */
	UFUNCTION(BlueprintCallable, Category = "HUD") void Refresh();
	UFUNCTION(BlueprintCallable, Category = "HUD") void ShowNotification(FText Message, float Seconds = 3.f);

	UFUNCTION(BlueprintPure, Category = "HUD") FText GetPromptText() const;
	UFUNCTION(BlueprintPure, Category = "HUD") bool IsPromptVisible() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetMoneyText() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetTimeText() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetObjectiveText() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetNotificationText() const;
	UFUNCTION(BlueprintPure, Category = "HUD") bool IsNotificationVisible() const;
	/** Dialogue subtitle: speaker, Tamil line (Tamil font), English subtitle underneath. */
	UFUNCTION(BlueprintCallable, Category = "HUD") void ShowSubtitle(FText Speaker, FText Tamil, FText English, float Seconds = 5.f);
	UFUNCTION(BlueprintPure, Category = "HUD") bool IsSubtitleVisible() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetSubtitleEnglish() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetSubtitleTamil() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetSubtitleSpeaker() const;
	/** Waypoint line set from the phone's Map app, e.g. "Waypoint: Tea Shop - 215 m". Hidden when none. */
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetWaypointText() const;
	UFUNCTION(BlueprintPure, Category = "HUD") bool IsWaypointVisible() const;
	UFUNCTION(BlueprintPure, Category = "HUD") FText GetSpeedText() const;
	UFUNCTION(BlueprintPure, Category = "HUD") bool IsSpeedVisible() const;

	/** The radar at the bottom-left (roads, player arrow, waypoint diamond). */
	UFUNCTION(BlueprintPure, Category = "HUD") UTMMinimap* GetMinimap() const { return Minimap; }

protected:
	UPROPERTY() TObjectPtr<UTMMinimap> Minimap;
	UPROPERTY() TObjectPtr<UTextBlock> PromptBlock;
	UPROPERTY() TObjectPtr<UTextBlock> MoneyBlock;
	UPROPERTY() TObjectPtr<UTextBlock> TimeBlock;
	UPROPERTY() TObjectPtr<UTextBlock> ObjectiveBlock;
	UPROPERTY() TObjectPtr<UTextBlock> NotifyBlock;
	UPROPERTY() TObjectPtr<UTextBlock> SpeedBlock;
	UPROPERTY() TObjectPtr<UTextBlock> WaypointBlock;
	UPROPERTY() TObjectPtr<class UBorder> SubtitleBox;   // dark strip behind the three subtitle lines
	UPROPERTY() TObjectPtr<UTextBlock> SubtitleSpeakerBlock;
	UPROPERTY() TObjectPtr<UTextBlock> SubtitleTamilBlock;
	UPROPERTY() TObjectPtr<UTextBlock> SubtitleEnglishBlock;
	float SubtitleTimeLeft = 0.f;
	UPROPERTY() TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY() TObjectPtr<UProgressBar> StaminaBar;

	float NotifyTimeLeft = 0.f;
};

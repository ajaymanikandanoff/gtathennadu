#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TMCutsceneWidget.generated.h"

class UImage;
class UTextBlock;
class UMediaTexture;

/** Full-screen black page showing the cutscene video (fitted, never stretched) and a small "skip" hint. */
UCLASS()
class THENMANN_API UTMCutsceneWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	void SetVideo(UMediaTexture* Texture, FName CutsceneId);
	UFUNCTION(BlueprintPure, Category = "Cutscene") FText GetHintText() const;
	UFUNCTION(BlueprintPure, Category = "Cutscene") bool HasVideoTexture() const { return VideoTexture != nullptr; }

protected:
	UPROPERTY() TObjectPtr<UImage> VideoImage;
	UPROPERTY() TObjectPtr<UTextBlock> HintBlock;
	UPROPERTY() TObjectPtr<UMediaTexture> VideoTexture;
};

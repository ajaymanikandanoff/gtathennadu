#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TMStartScreenWidget.generated.h"

class UImage;
class UTextBlock;
class UButton;
class UTexture2D;

/**
 * Title screen shown when the game starts (not in test/tour runs): the poster, the game name, PLAY and QUIT.
 * The world and HUD stay hidden/paused until PLAY is pressed (mouse click, Enter or Space).
 * The poster is read from Content/UI/Poster_Thennadu.png at run time.
 */
UCLASS()
class THENMANN_API UTMStartScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Closes the screen, gives the game back to the player and begins Chapter 1 if this is a fresh game. */
	UFUNCTION(BlueprintCallable, Category = "Start") void Play();
	UFUNCTION(BlueprintCallable, Category = "Start") void QuitGame();

	UFUNCTION(BlueprintPure, Category = "Start") bool HasPoster() const { return PosterTexture != nullptr; }
	UFUNCTION(BlueprintPure, Category = "Start") FText GetTitleText() const;
	UFUNCTION(BlueprintPure, Category = "Start") FText GetPlayLabel() const;

	UFUNCTION() void OnPlay() { Play(); }
	UFUNCTION() void OnQuit() { QuitGame(); }

protected:
	UPROPERTY() TObjectPtr<UTexture2D> PosterTexture;
	UPROPERTY() TObjectPtr<UTextBlock> TitleBlock;
	UPROPERTY() TObjectPtr<UTextBlock> PlayBlock;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/TMCharacterId.h"
#include "TMPlayerController.generated.h"

class UTMHudWidget;

/** Owns the HUD widget and switches between game and UI input. */
UCLASS()
class THENMANN_API ATMPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintPure, Category = "HUD") UTMHudWidget* GetHudWidget() const { return Hud; }

	/** Opens the owner's smartphone (AJAY = Pixel-style, ASVI/AFI = Realme-style). Switches to UI input. */
	UFUNCTION(BlueprintCallable, Category = "UI") class UTMPhoneWidget* OpenPhone(ETMCharacterId PhoneOwner);
	/** Opens the phone, or closes it if it is already open. Bound to the P key / D-pad up. */
	UFUNCTION(BlueprintCallable, Category = "UI") void TogglePhone(ETMCharacterId PhoneOwner);
	UFUNCTION(BlueprintPure, Category = "UI") class UTMPhoneWidget* GetPhone() const { return Phone; }

	/** Opens the "hang out - where to?" menu for this companion (switches to UI input). */
	UFUNCTION(BlueprintCallable, Category = "UI") class UTMHangoutWidget* OpenHangoutMenu(class ATMCharacter* Companion);
	UFUNCTION(BlueprintPure, Category = "UI") class UTMHangoutWidget* GetHangoutMenu() const { return HangoutMenu; }

	/** Shows the title screen (poster + PLAY). The HUD is hidden and input is in UI mode until PLAY is pressed. */
	UFUNCTION(BlueprintCallable, Category = "UI") class UTMStartScreenWidget* OpenStartScreen();
	UFUNCTION(BlueprintPure, Category = "UI") class UTMStartScreenWidget* GetStartScreen() const { return StartScreen; }

	/** Opens Rahmath Begum's tea stall menu (switches to UI input). */
	UFUNCTION(BlueprintCallable, Category = "UI") class UTMTeaShopWidget* OpenTeaShop();
	UFUNCTION(BlueprintPure, Category = "UI") class UTMTeaShopWidget* GetTeaShop() const { return TeaShop; }

	/** Opens the full-screen map (M key / D-pad down), or closes it if it is open. It does not open over another menu. */
	UFUNCTION(BlueprintCallable, Category = "UI") void ToggleMap();
	UFUNCTION(BlueprintCallable, Category = "UI") void CloseMap();
	UFUNCTION(BlueprintPure, Category = "UI") class UTMFullMapWidget* GetFullMap() const { return FullMap; }

	/** Menu screens (wardrobe, phone...) call these. UI mode shows the mouse cursor and pauses game input. */
	UFUNCTION(BlueprintCallable, Category = "UI") void EnterUIMode();
	UFUNCTION(BlueprintCallable, Category = "UI") void ExitUIMode();

protected:
	UPROPERTY() TObjectPtr<UTMHudWidget> Hud;
	UPROPERTY() TObjectPtr<class UTMHangoutWidget> HangoutMenu;
	UPROPERTY() TObjectPtr<class UTMPhoneWidget> Phone;
	UPROPERTY() TObjectPtr<class UTMTeaShopWidget> TeaShop;
	UPROPERTY() TObjectPtr<class UTMStartScreenWidget> StartScreen;
	UPROPERTY() TObjectPtr<class UTMFullMapWidget> FullMap;
};

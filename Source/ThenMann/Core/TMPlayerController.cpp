#include "Core/TMPlayerController.h"
#include "Characters/TMCharacter.h"
#include "Misc/CommandLine.h"
#include "UI/TMHangoutWidget.h"
#include "UI/TMStartScreenWidget.h"
#include "UI/TMFullMapWidget.h"
#include "Vehicles/TMVehicle.h"
#include "UI/TMPhoneWidget.h"
#include "UI/TMTeaShopWidget.h"
#include "UI/TMHudWidget.h"

void ATMPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		Hud = CreateWidget<UTMHudWidget>(this, UTMHudWidget::StaticClass());
		if (Hud) { Hud->AddToViewport(0); }
		// Normal play opens on the title screen. Test and tour runs go straight into the world.
		const bool bAutomation = FParse::Param(FCommandLine::Get(), TEXT("TMSelfTest")) || FParse::Param(FCommandLine::Get(), TEXT("TMTour"));
		if (!bAutomation) { OpenStartScreen(); }
	}
}

UTMStartScreenWidget* ATMPlayerController::OpenStartScreen()
{
	if (StartScreen && StartScreen->IsInViewport()) { return StartScreen; }
	StartScreen = CreateWidget<UTMStartScreenWidget>(this, UTMStartScreenWidget::StaticClass());
	if (StartScreen)
	{
		StartScreen->AddToViewport(100);
		if (Hud) { Hud->SetRenderOpacity(0.f); }
		EnterUIMode();
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(StartScreen->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	return StartScreen;
}

UTMPhoneWidget* ATMPlayerController::OpenPhone(ETMCharacterId PhoneOwner)
{
	if (Phone && Phone->IsInViewport()) { return Phone; }
	Phone = CreateWidget<UTMPhoneWidget>(this, UTMPhoneWidget::StaticClass());
	if (Phone)
	{
		Phone->SetOwner(PhoneOwner);
		Phone->AddToViewport(20);
		EnterUIMode();
	}
	return Phone;
}

void ATMPlayerController::TogglePhone(ETMCharacterId PhoneOwner)
{
	if (Phone && Phone->IsInViewport()) { Phone->ClosePhone(); }
	else { OpenPhone(PhoneOwner); }
}

UTMHangoutWidget* ATMPlayerController::OpenHangoutMenu(ATMCharacter* Companion)
{
	if (HangoutMenu && HangoutMenu->IsInViewport()) { return HangoutMenu; }
	HangoutMenu = CreateWidget<UTMHangoutWidget>(this, UTMHangoutWidget::StaticClass());
	if (HangoutMenu)
	{
		HangoutMenu->SetCompanion(Companion);
		HangoutMenu->AddToViewport(10);
		EnterUIMode();
	}
	return HangoutMenu;
}

UTMTeaShopWidget* ATMPlayerController::OpenTeaShop()
{
	if (TeaShop && TeaShop->IsInViewport()) { return TeaShop; }
	TeaShop = CreateWidget<UTMTeaShopWidget>(this, UTMTeaShopWidget::StaticClass());
	if (TeaShop)
	{
		TeaShop->AddToViewport(10);
		EnterUIMode();
	}
	return TeaShop;
}

void ATMPlayerController::ToggleMap()
{
	if (FullMap && FullMap->IsInViewport()) { CloseMap(); return; }
	if (bShowMouseCursor) { return; }   // another menu (phone, shop, title screen) is open
	FullMap = CreateWidget<UTMFullMapWidget>(this, UTMFullMapWidget::StaticClass());
	if (FullMap)
	{
		FullMap->AddToViewport(15);
		EnterUIMode();
		if (ATMVehicle* Car = Cast<ATMVehicle>(GetPawn())) { Car->SetMapHold(true); }
	}
}

void ATMPlayerController::CloseMap()
{
	if (FullMap && FullMap->IsInViewport())
	{
		FullMap->RemoveFromParent();
		ExitUIMode();
		if (ATMVehicle* Car = Cast<ATMVehicle>(GetPawn())) { Car->SetMapHold(false); }
	}
}

void ATMPlayerController::EnterUIMode()
{
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
}

void ATMPlayerController::ExitUIMode()
{
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
}

#include "Core/TMPlayerController.h"
#include "Characters/TMCharacter.h"
#include "UI/TMHangoutWidget.h"
#include "UI/TMHudWidget.h"

void ATMPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		Hud = CreateWidget<UTMHudWidget>(this, UTMHudWidget::StaticClass());
		if (Hud) { Hud->AddToViewport(0); }
	}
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

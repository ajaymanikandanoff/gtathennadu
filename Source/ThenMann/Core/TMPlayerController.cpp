#include "Core/TMPlayerController.h"
#include "Characters/TMCharacter.h"
#include "UI/TMHangoutWidget.h"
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
	}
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

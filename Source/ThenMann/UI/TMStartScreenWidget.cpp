#include "UI/TMStartScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/TMNames.h"
#include "Core/TMPlayerController.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Input/Events.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"
#include "Missions/TMMissionSubsystem.h"
#include "UI/TMFonts.h"
#include "UI/TMHudWidget.h"

namespace
{
	UTextBlock* StartText(UWidgetTree* Tree, const FString& Content, int32 Size, FLinearColor Color = FLinearColor::White, bool bTamil = false)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = bTamil ? TMFonts::Tamil(Size) : T->GetFont();
		if (!bTamil) { Font.Size = Size; }
		T->SetFont(Font);
		T->SetText(FText::FromString(Content));
		T->SetColorAndOpacity(FSlateColor(Color));
		return T;
	}
}

bool UTMStartScreenWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }
	SetIsFocusable(true);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("StartRoot"));
	WidgetTree->RootWidget = Root;

	// Dark purple backdrop, the same mood as the poster's sky.
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
	Backdrop->SetBrushColor(FLinearColor(0.045f, 0.02f, 0.08f, 1.f));
	UCanvasPanelSlot* BackSlot = Root->AddChildToCanvas(Backdrop);
	BackSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackSlot->SetOffsets(FMargin(0.f));

	// Poster (portrait): fitted into the left 56% of the screen, never cropped or stretched.
	PosterTexture = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("UI/Poster_Thennadu.png"));
	if (PosterTexture)
	{
		UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Fit->SetStretch(EStretch::ScaleToFit);
		UImage* Poster = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Poster->SetBrushFromTexture(PosterTexture, true);
		Fit->AddChild(Poster);
		UCanvasPanelSlot* PosterSlot = Root->AddChildToCanvas(Fit);
		PosterSlot->SetAnchors(FAnchors(0.f, 0.f, 0.56f, 1.f));
		PosterSlot->SetOffsets(FMargin(16.f));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: start screen poster missing (Content/UI/Poster_Thennadu.png)"));
	}

	// Right side: title, buttons.
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* ColSlot = Root->AddChildToCanvas(Column);
	ColSlot->SetAnchors(FAnchors(0.6f, 0.5f));
	ColSlot->SetAlignment(FVector2D(0.f, 0.5f));
	ColSlot->SetAutoSize(true);

	Column->AddChildToVerticalBox(StartText(WidgetTree, TEXT("JX PRODUCTIONS PRESENTS"), 16, FLinearColor(0.8f, 0.75f, 0.9f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	TitleBlock = StartText(WidgetTree, TMNames::GameTitle.ToString(), 54, FLinearColor(1.f, 0.78f, 0.2f));
	Column->AddChildToVerticalBox(TitleBlock);
	Column->AddChildToVerticalBox(StartText(WidgetTree, TEXT("AJAY & ASVI"), 26, FLinearColor(1.f, 0.6f, 0.75f)))->SetPadding(FMargin(0.f, 4.f, 0.f, 40.f));

	UButton* Play = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UVerticalBox* PlayContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	PlayBlock = StartText(WidgetTree, TEXT("PLAY"), 34, FLinearColor::White);
	PlayContent->AddChildToVerticalBox(PlayBlock)->SetHorizontalAlignment(HAlign_Center);
	PlayContent->AddChildToVerticalBox(StartText(WidgetTree, TEXT("விளையாடு"), 18, FLinearColor(1.f, 0.85f, 0.5f), true))->SetHorizontalAlignment(HAlign_Center);
	Play->AddChild(PlayContent);
	Play->OnClicked.AddDynamic(this, &UTMStartScreenWidget::OnPlay);
	Column->AddChildToVerticalBox(Play)->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	UButton* Quit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Quit->AddChild(StartText(WidgetTree, TEXT("QUIT"), 24, FLinearColor(0.85f, 0.85f, 0.85f)));
	Quit->OnClicked.AddDynamic(this, &UTMStartScreenWidget::OnQuit);
	Column->AddChildToVerticalBox(Quit);

	Column->AddChildToVerticalBox(StartText(WidgetTree, TEXT("Enter or Space = Play.   Early build: Chapter 1 only."), 15, FLinearColor(0.7f, 0.65f, 0.8f)))->SetPadding(FMargin(0.f, 30.f, 0.f, 0.f));
	// Required credit for the map data (OpenStreetMap, ODbL).
	Column->AddChildToVerticalBox(StartText(WidgetTree, TEXT("Map data (c) OpenStreetMap contributors, ODbL.  Building outlines: Google Open Buildings (CC BY 4.0)."), 13, FLinearColor(0.6f, 0.58f, 0.7f)))->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	return true;
}

FReply UTMStartScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom) { Play(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UTMStartScreenWidget::Play()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer()))
	{
		PC->ExitUIMode();
		if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->SetRenderOpacity(1.f); }
	}
	RemoveFromParent();
	if (UWorld* W = GetWorld())
	{
		if (UTMMissionSubsystem* Mis = W->GetSubsystem<UTMMissionSubsystem>()) { Mis->StartChapterIfFresh(); }
	}
}

void UTMStartScreenWidget::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

FText UTMStartScreenWidget::GetTitleText() const { return TitleBlock ? TitleBlock->GetText() : FText::GetEmpty(); }
FText UTMStartScreenWidget::GetPlayLabel() const { return PlayBlock ? PlayBlock->GetText() : FText::GetEmpty(); }

#include "UI/TMCutsceneWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Cutscenes/TMCutsceneSubsystem.h"
#include "Input/Events.h"
#include "MediaTexture.h"

bool UTMCutsceneWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }
	SetIsFocusable(true);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CutsceneRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Black = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Black"));
	Black->SetBrushColor(FLinearColor::Black);
	UCanvasPanelSlot* BlackSlot = Root->AddChildToCanvas(Black);
	BlackSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BlackSlot->SetOffsets(FMargin(0.f));

	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	Fit->SetStretch(EStretch::ScaleToFit);
	VideoImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Video"));
	VideoImage->SetDesiredSizeOverride(FVector2D(1920.f, 1080.f));
	Fit->AddChild(VideoImage);
	UCanvasPanelSlot* FitSlot = Root->AddChildToCanvas(Fit);
	FitSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	FitSlot->SetOffsets(FMargin(0.f));

	HintBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Hint"));
	FSlateFontInfo Font = HintBlock->GetFont();
	Font.Size = 16;
	HintBlock->SetFont(Font);
	HintBlock->SetText(FText::FromString(TEXT("Press Space, Enter or click to skip")));
	HintBlock->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.55f)));
	UCanvasPanelSlot* HintSlot = Root->AddChildToCanvas(HintBlock);
	HintSlot->SetAnchors(FAnchors(1.f, 1.f));
	HintSlot->SetAlignment(FVector2D(1.f, 1.f));
	HintSlot->SetPosition(FVector2D(-24.f, -18.f));
	HintSlot->SetAutoSize(true);
	return true;
}

void UTMCutsceneWidget::SetVideo(UMediaTexture* Texture, FName)
{
	VideoTexture = Texture;
	if (VideoImage && Texture) { VideoImage->SetBrushResourceObject(Texture); VideoImage->SetDesiredSizeOverride(FVector2D(1920.f, 1080.f)); }
}

FText UTMCutsceneWidget::GetHintText() const { return HintBlock ? HintBlock->GetText() : FText::GetEmpty(); }

FReply UTMCutsceneWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::SpaceBar || K == EKeys::Enter || K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Bottom || K == EKeys::Gamepad_Special_Right)
	{
		if (UWorld* W = GetWorld()) { if (UTMCutsceneSubsystem* Sub = W->GetSubsystem<UTMCutsceneSubsystem>()) { Sub->Skip(); } }
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UTMCutsceneWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (UWorld* W = GetWorld()) { if (UTMCutsceneSubsystem* Sub = W->GetSubsystem<UTMCutsceneSubsystem>()) { Sub->Skip(); } }
	return FReply::Handled();
}

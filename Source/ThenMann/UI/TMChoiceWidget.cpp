#include "UI/TMChoiceWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Input/Events.h"
#include "Missions/TMMissionSubsystem.h"
#include "UI/TMFonts.h"

namespace
{
	UTextBlock* ChoiceText(UWidgetTree* Tree, const FText& Content, int32 Size, FLinearColor Color, bool bTamil)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = bTamil ? TMFonts::Tamil(Size) : T->GetFont();
		if (!bTamil) { Font.Size = Size; }
		T->SetFont(Font);
		T->SetText(Content);
		T->SetColorAndOpacity(FSlateColor(Color));
		T->SetAutoWrapText(true);
		return T;
	}
}

bool UTMChoiceWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }
	SetIsFocusable(true);
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ChoiceRoot"));
	WidgetTree->RootWidget = Root;
	return true;
}

void UTMChoiceWidget::ShowChoice(const FTMChoice& Choice)
{
	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root) { return; }

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ChoicePanel"));
	Panel->SetBrushColor(FLinearColor(0.03f, 0.02f, 0.06f, 0.88f));
	Panel->SetPadding(FMargin(28.f, 20.f));
	UCanvasPanelSlot* PS = Root->AddChildToCanvas(Panel);
	PS->SetAnchors(FAnchors(0.5f, 0.5f));
	PS->SetAlignment(FVector2D(0.5f, 0.5f));
	PS->SetAutoSize(true);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	PromptBlock = ChoiceText(WidgetTree, Choice.Prompt, 22, FLinearColor(1.f, 0.85f, 0.4f), false);
	PromptBlock->SetWrapTextAt(620.f);
	Column->AddChildToVerticalBox(PromptBlock);
	if (!Choice.PromptTamil.IsEmpty())
	{
		UTextBlock* Ta = ChoiceText(WidgetTree, Choice.PromptTamil, 18, FLinearColor(1.f, 0.9f, 0.7f), true);
		Ta->SetWrapTextAt(620.f);
		Column->AddChildToVerticalBox(Ta)->SetPadding(FMargin(0.f, 2.f, 0.f, 14.f));
	}

	OptionCount = FMath::Min(4, Choice.Options.Num());
	for (int32 i = 0; i < OptionCount; ++i)
	{
		UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const FText Label = FText::FromString(FString::Printf(TEXT("%d.  %s"), i + 1, *Choice.Options[i].Label.ToString()));
		UTextBlock* L = ChoiceText(WidgetTree, Label, 20, FLinearColor::White, false);
		L->SetWrapTextAt(600.f);
		Content->AddChildToVerticalBox(L);
		if (!Choice.Options[i].Tamil.IsEmpty())
		{
			UTextBlock* T = ChoiceText(WidgetTree, Choice.Options[i].Tamil, 16, FLinearColor(1.f, 0.85f, 0.5f), true);
			T->SetWrapTextAt(600.f);
			Content->AddChildToVerticalBox(T);
		}
		B->SetBackgroundColor(FLinearColor(0.22f, 0.16f, 0.38f, 1.f));
		if (UButtonSlot* BS = Cast<UButtonSlot>(B->AddChild(Content))) { BS->SetHorizontalAlignment(HAlign_Left); BS->SetPadding(FMargin(12.f, 6.f)); }
		switch (i)
		{
		case 0: B->OnClicked.AddDynamic(this, &UTMChoiceWidget::OnPick0); break;
		case 1: B->OnClicked.AddDynamic(this, &UTMChoiceWidget::OnPick1); break;
		case 2: B->OnClicked.AddDynamic(this, &UTMChoiceWidget::OnPick2); break;
		default: B->OnClicked.AddDynamic(this, &UTMChoiceWidget::OnPick3); break;
		}
		Column->AddChildToVerticalBox(B)->SetPadding(FMargin(0.f, 4.f));
	}
	Column->AddChildToVerticalBox(ChoiceText(WidgetTree, FText::FromString(TEXT("Click an answer or press its number.")), 13, FLinearColor(0.7f, 0.65f, 0.8f), false))->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
}

FReply UTMChoiceWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	int32 Index = -1;
	if (K == EKeys::One || K == EKeys::NumPadOne) { Index = 0; }
	else if (K == EKeys::Two || K == EKeys::NumPadTwo) { Index = 1; }
	else if (K == EKeys::Three || K == EKeys::NumPadThree) { Index = 2; }
	else if (K == EKeys::Four || K == EKeys::NumPadFour) { Index = 3; }
	else if (K == EKeys::Gamepad_FaceButton_Bottom) { Index = 0; }
	if (Index >= 0 && Index < OptionCount) { Pick(Index); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UTMChoiceWidget::Pick(int32 Index)
{
	if (UWorld* W = GetWorld())
	{
		if (UTMMissionSubsystem* Mis = W->GetSubsystem<UTMMissionSubsystem>()) { Mis->MakeChoice(Index); }
	}
}

FText UTMChoiceWidget::GetPromptText() const { return PromptBlock ? PromptBlock->GetText() : FText::GetEmpty(); }

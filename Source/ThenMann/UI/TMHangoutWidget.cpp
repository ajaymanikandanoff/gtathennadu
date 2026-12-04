#include "UI/TMHangoutWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/TMCharacter.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/TMPlayerController.h"
#include "Hangout/TMHangoutSubsystem.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	UTextBlock* MakeText(UWidgetTree* Tree, const FString& Content, int32 Size, FLinearColor Color = FLinearColor::White)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = T->GetFont();
		Font.Size = Size;
		T->SetFont(Font);
		T->SetText(FText::FromString(Content));
		T->SetColorAndOpacity(FSlateColor(Color));
		return T;
	}
}

bool UTMHangoutWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HangoutRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.04f, 0.05f, 0.08f, 0.92f));
	Panel->SetPadding(FMargin(24.f));
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	TitleBlock = MakeText(WidgetTree, TEXT("HANG OUT - WHERE TO?"), 28);
	Column->AddChildToVerticalBox(TitleBlock)->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	for (int32 i = 0; i < MaxSlots; ++i)
	{
		UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* L = MakeText(WidgetTree, TEXT("-"), 22);
		B->AddChild(L);
		switch (i)
		{
		case 0: B->OnClicked.AddDynamic(this, &UTMHangoutWidget::OnDest0); break;
		case 1: B->OnClicked.AddDynamic(this, &UTMHangoutWidget::OnDest1); break;
		case 2: B->OnClicked.AddDynamic(this, &UTMHangoutWidget::OnDest2); break;
		case 3: B->OnClicked.AddDynamic(this, &UTMHangoutWidget::OnDest3); break;
		default: B->OnClicked.AddDynamic(this, &UTMHangoutWidget::OnDest4); break;
		}
		UTextBlock* R = MakeText(WidgetTree, TEXT(""), 15, FLinearColor(1.f, 0.7f, 0.4f));
		Column->AddChildToVerticalBox(B)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		Column->AddChildToVerticalBox(R)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		Buttons.Add(B); Labels.Add(L); Reasons.Add(R);
	}

	UButton* Cancel = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Cancel->AddChild(MakeText(WidgetTree, TEXT("Cancel"), 20));
	Cancel->OnClicked.AddDynamic(this, &UTMHangoutWidget::OnCancel);
	Column->AddChildToVerticalBox(Cancel)->SetPadding(FMargin(0.f, 18.f, 0.f, 6.f));

	StatusBlock = MakeText(WidgetTree, TEXT(""), 16, FLinearColor(1.f, 0.6f, 0.4f));
	Column->AddChildToVerticalBox(StatusBlock);
	return true;
}

void UTMHangoutWidget::SetCompanion(ATMCharacter* NewCompanion)
{
	Companion = NewCompanion;
	Rebuild();
}

void UTMHangoutWidget::Rebuild()
{
	ShownIds.Reset();
	if (TitleBlock && Companion.IsValid())
	{
		TitleBlock->SetText(FText::Format(INVTEXT("HANG OUT WITH {0} - WHERE TO?"), Companion->GetCharacterDisplayName()));
	}
	TArray<FTMHangoutDestination> Dests;
	if (const UTMHangoutSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UTMHangoutSubsystem>() : nullptr)
	{
		Dests = Sub->GetDestinations();
	}
	for (int32 i = 0; i < MaxSlots; ++i)
	{
		const bool bUsed = Dests.IsValidIndex(i);
		Buttons[i]->SetVisibility(bUsed ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Reasons[i]->SetVisibility(bUsed && Dests[i].bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (!bUsed) { continue; }
		ShownIds.Add(Dests[i].Id);
		Labels[i]->SetText(Dests[i].bLocked ? FText::Format(INVTEXT("{0}  (locked)"), Dests[i].Name) : Dests[i].Name);
		Reasons[i]->SetText(Dests[i].LockedReason);
		Buttons[i]->SetIsEnabled(!Dests[i].bLocked);
	}
}

void UTMHangoutWidget::PickSlot(int32 ButtonIndex)
{
	if (ShownIds.IsValidIndex(ButtonIndex)) { ChooseDestination(ShownIds[ButtonIndex]); }
}

bool UTMHangoutWidget::ChooseDestination(FName DestinationId)
{
	UTMHangoutSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UTMHangoutSubsystem>() : nullptr;
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Sub || !Player || !Companion.IsValid()) { if (StatusBlock) { StatusBlock->SetText(INVTEXT("Cannot start right now.")); } return false; }

	FText Error;
	if (!Sub->BeginHangout(DestinationId, Player, Companion.Get(), Error))
	{
		if (StatusBlock) { StatusBlock->SetText(Error); }
		return false;
	}
	CloseMenu();
	return true;
}

void UTMHangoutWidget::CloseMenu()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer())) { PC->ExitUIMode(); }
	RemoveFromParent();
}

FText UTMHangoutWidget::GetDestinationLabel(int32 Index) const { return Labels.IsValidIndex(Index) ? Labels[Index]->GetText() : FText::GetEmpty(); }
bool UTMHangoutWidget::IsDestinationEnabled(int32 Index) const { return Buttons.IsValidIndex(Index) && Buttons[Index]->GetIsEnabled(); }
FText UTMHangoutWidget::GetReasonText(int32 Index) const { return Reasons.IsValidIndex(Index) ? Reasons[Index]->GetText() : FText::GetEmpty(); }
FText UTMHangoutWidget::GetTitleText() const { return TitleBlock ? TitleBlock->GetText() : FText::GetEmpty(); }
FText UTMHangoutWidget::GetStatusText() const { return StatusBlock ? StatusBlock->GetText() : FText::GetEmpty(); }

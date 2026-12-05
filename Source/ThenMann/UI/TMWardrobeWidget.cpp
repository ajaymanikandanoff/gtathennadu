#include "UI/TMWardrobeWidget.h"
#include "Characters/TMWardrobeCatalog.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/TMNames.h"
#include "Core/TMPlayerController.h"
#include "Engine/GameInstance.h"
#include "SaveSystem/TMGameStateSubsystem.h"

const FName UTMWardrobeWidget::LookName = TEXT("Look1");

namespace
{
	UTextBlock* Text(UWidgetTree* Tree, const FString& Content, int32 Size)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = T->GetFont();
		Font.Size = Size;
		T->SetFont(Font);
		T->SetText(FText::FromString(Content));
		T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		return T;
	}

	UButton* MakeButton(UWidgetTree* Tree, const FString& Label)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		B->AddChild(Text(Tree, Label, 20));
		return B;
	}

	void AddCell(UHorizontalBox* Row, UWidget* Child, float Fill, float Pad = 6.f)
	{
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Child);
		S->SetPadding(FMargin(Pad));
		S->SetSize(Fill > 0.f ? FSlateChildSize(ESlateSizeRule::Fill) : FSlateChildSize(ESlateSizeRule::Automatic));
		if (Fill > 0.f) { S->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
		S->SetVerticalAlignment(VAlign_Center);
	}
}

bool UTMWardrobeWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WardrobeRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.04f, 0.05f, 0.08f, 0.92f));
	Panel->SetPadding(FMargin(24.f));
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetSize(FVector2D(620.f, 560.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	TitleBlock = Text(WidgetTree, TEXT("WARDROBE"), 30);
	Column->AddChildToVerticalBox(TitleBlock)->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	static const TCHAR* const SlotNames[4] = { TEXT("Top"), TEXT("Bottom"), TEXT("Shoes"), TEXT("Accessory") };
	for (int32 i = 0; i < 4; ++i)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Label = Text(WidgetTree, SlotNames[i], 20);
		UButton* Prev = MakeButton(WidgetTree, TEXT("<"));
		UButton* Next = MakeButton(WidgetTree, TEXT(">"));
		UTextBlock* Item = Text(WidgetTree, TEXT("-"), 20);
		ItemBlocks.Add(FName(SlotNames[i]), Item);

		// Dynamic delegates cannot carry arguments, so each slot binds its own pair of handlers.
		switch (i)
		{
		case 0: Prev->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnTopPrev);       Next->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnTopNext); break;
		case 1: Prev->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnBottomPrev);    Next->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnBottomNext); break;
		case 2: Prev->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnShoesPrev);     Next->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnShoesNext); break;
		default: Prev->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnAccessoryPrev); Next->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnAccessoryNext); break;
		}

		// Fixed-width label column so the < > buttons line up across rows; item names centred.
		USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		LabelBox->SetWidthOverride(130.f);
		LabelBox->AddChild(Label);
		Item->SetJustification(ETextJustify::Center);

		AddCell(Row, LabelBox, 0.f);
		AddCell(Row, Prev, 0.f);
		AddCell(Row, Item, 1.f);
		AddCell(Row, Next, 0.f);
		Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 4.f));
	}

	// Colour rows: independent colour for the top, the bottom and the shoes.
	static const TCHAR* const ColSlots[3] = { TEXT("Top"), TEXT("Bottom"), TEXT("Shoes") };
	for (int32 i = 0; i < 3; ++i)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Label = Text(WidgetTree, FString(ColSlots[i]) + TEXT(" colour"), 18);
		UButton* Prev = MakeButton(WidgetTree, TEXT("<"));
		UButton* Next = MakeButton(WidgetTree, TEXT(">"));
		UTextBlock* Val = Text(WidgetTree, TEXT("-"), 18);
		ColourBlocks.Add(FName(ColSlots[i]), Val);
		switch (i)
		{
		case 0: Prev->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnTopColPrev);    Next->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnTopColNext); break;
		case 1: Prev->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnBottomColPrev); Next->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnBottomColNext); break;
		default: Prev->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnShoesColPrev);  Next->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnShoesColNext); break;
		}
		USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		LabelBox->SetWidthOverride(130.f);
		LabelBox->AddChild(Label);
		Val->SetJustification(ETextJustify::Center);
		AddCell(Row, LabelBox, 0.f);
		AddCell(Row, Prev, 0.f);
		AddCell(Row, Val, 1.f);
		AddCell(Row, Next, 0.f);
		Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 4.f));
	}

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UButton* Save = MakeButton(WidgetTree, TEXT("Save look"));
	UButton* Load = MakeButton(WidgetTree, TEXT("Load look"));
	UButton* Close = MakeButton(WidgetTree, TEXT("Close"));
	Save->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnSaveLook);
	Load->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnLoadLook);
	Close->OnClicked.AddDynamic(this, &UTMWardrobeWidget::OnClose);
	AddCell(Buttons, Save, 1.f);
	AddCell(Buttons, Load, 1.f);
	AddCell(Buttons, Close, 1.f);
	Column->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(0.f, 18.f, 0.f, 6.f));

	StatusBlock = Text(WidgetTree, TEXT(""), 16);
	Column->AddChildToVerticalBox(StatusBlock);
	return true;
}

void UTMWardrobeWidget::SetCharacter(ETMCharacterId NewCharacter)
{
	Character = NewCharacter;
	RefreshRows();
}

static UTMGameStateSubsystem* StateOf(const UUserWidget* W)
{
	const UGameInstance* GI = W->GetGameInstance();
	return GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
}

void UTMWardrobeWidget::RefreshRows()
{
	const UTMGameStateSubsystem* State = StateOf(this);
	if (!State || !TitleBlock) { return; }

	FText Name = TMNames::Ajay;
	if (Character == ETMCharacterId::Asvi) { Name = TMNames::Asvi; }
	else if (Character == ETMCharacterId::Afi) { Name = TMNames::Afi; }
	TitleBlock->SetText(FText::Format(INVTEXT("{0}'S WARDROBE"), Name));

	const FTMOutfit Outfit = State->GetCurrentOutfit(Character);
	const TPair<FName, FName> Pairs[] = {
		{ TEXT("Top"), Outfit.Top }, { TEXT("Bottom"), Outfit.Bottom }, { TEXT("Shoes"), Outfit.Shoes }, { TEXT("Accessory"), Outfit.Accessory } };
	for (const TPair<FName, FName>& P : Pairs)
	{
		if (const TObjectPtr<UTextBlock>* Block = ItemBlocks.Find(P.Key))
		{
			(*Block)->SetText(UTMGameStateSubsystem::GetClothingDisplayName(P.Value));
		}
	}
	for (const TPair<FName, TObjectPtr<UTextBlock>>& C : ColourBlocks)
	{
		if (C.Value) { C.Value->SetText(TMWardrobe::PaletteName(State->GetSlotColour(Character, C.Key))); }
	}
}

void UTMWardrobeWidget::StepColour(FName SlotName, int32 Direction)
{
	if (UTMGameStateSubsystem* State = StateOf(this))
	{
		State->StepSlotColour(Character, SlotName, Direction);
		if (StatusBlock) { StatusBlock->SetText(FText::GetEmpty()); }
		RefreshRows();
	}
}

FText UTMWardrobeWidget::GetColourText(FName SlotName) const
{
	const TObjectPtr<UTextBlock>* Block = ColourBlocks.Find(SlotName);
	return Block ? (*Block)->GetText() : FText::GetEmpty();
}

void UTMWardrobeWidget::StepSlot(FName SlotName, int32 Direction)
{
	if (UTMGameStateSubsystem* State = StateOf(this))
	{
		const FName Item = State->StepClothing(Character, SlotName, Direction);
		if (StatusBlock)
		{
			StatusBlock->SetText(Item.IsNone()
				? FText::Format(INVTEXT("No owned items for {0}."), FText::FromName(SlotName))
				: FText::GetEmpty());
		}
		RefreshRows();
	}
}

void UTMWardrobeWidget::SaveLook()
{
	if (UTMGameStateSubsystem* State = StateOf(this))
	{
		State->SaveNamedOutfit(Character, LookName);
		if (StatusBlock) { StatusBlock->SetText(INVTEXT("Look saved.")); }
	}
}

void UTMWardrobeWidget::LoadLook()
{
	if (UTMGameStateSubsystem* State = StateOf(this))
	{
		const bool bOk = State->LoadNamedOutfit(Character, LookName);
		if (StatusBlock) { StatusBlock->SetText(bOk ? INVTEXT("Look loaded.") : INVTEXT("No saved look yet.")); }
		RefreshRows();
	}
}

void UTMWardrobeWidget::CloseWardrobe()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer()))
	{
		PC->ExitUIMode();
	}
	RemoveFromParent();
}

FText UTMWardrobeWidget::GetItemText(FName SlotName) const
{
	const TObjectPtr<UTextBlock>* Block = ItemBlocks.Find(SlotName);
	return Block ? (*Block)->GetText() : FText::GetEmpty();
}

FText UTMWardrobeWidget::GetTitleText() const { return TitleBlock ? TitleBlock->GetText() : FText::GetEmpty(); }
FText UTMWardrobeWidget::GetStatusText() const { return StatusBlock ? StatusBlock->GetText() : FText::GetEmpty(); }

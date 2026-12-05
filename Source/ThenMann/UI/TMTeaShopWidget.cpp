#include "UI/TMTeaShopWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/TMCharacter.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/TMPlayerController.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UI/TMFonts.h"
#include "UI/TMHudWidget.h"

namespace
{
	UTextBlock* ShopText(UWidgetTree* Tree, const FString& Content, int32 Size, FLinearColor Color = FLinearColor::White, bool bTamil = false)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = bTamil ? TMFonts::Tamil(Size) : T->GetFont();
		if (!bTamil) { Font.Size = Size; }
		T->SetFont(Font);
		T->SetText(FText::FromString(Content));
		T->SetColorAndOpacity(FSlateColor(Color));
		return T;
	}

	UTMGameStateSubsystem* ShopStateOf(const UUserWidget* W)
	{
		UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	}
}

void UTMTeaShopWidget::LoadMenu()
{
	Items.Reset();
	FString Text;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Shop/teashop.json");
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: tea shop menu missing or invalid: %s"), *Path);
		return;
	}
	Root->TryGetStringField(TEXT("shopName"), ShopName);
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (Root->TryGetArrayField(TEXT("items"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			if (!O.IsValid() || Items.Num() >= MaxItems) { continue; }
			FItem I;
			I.Id = FName(*O->GetStringField(TEXT("id")));
			I.Name = O->GetStringField(TEXT("name"));
			O->TryGetStringField(TEXT("tamil"), I.Tamil);
			I.Price = (int32)O->GetNumberField(TEXT("price"));
			if (O->HasField(TEXT("minutes"))) { I.Minutes = (int32)O->GetNumberField(TEXT("minutes")); }
			Items.Add(I);
		}
	}
	const TSharedPtr<FJsonObject>* Treat = nullptr;
	if (Root->TryGetObjectField(TEXT("treat"), Treat))
	{
		TreatPrice = (int32)(*Treat)->GetNumberField(TEXT("price"));
		TreatFriendship = (int32)(*Treat)->GetNumberField(TEXT("friendship"));
		TreatTrust = (int32)(*Treat)->GetNumberField(TEXT("trust"));
		TreatFamiliarity = (int32)(*Treat)->GetNumberField(TEXT("familiarity"));
		TreatMaxDistance = (float)(*Treat)->GetNumberField(TEXT("maxDistance"));
		AsviTamil = FText::FromString((*Treat)->GetStringField(TEXT("asviTamil")));
		AsviEnglish = FText::FromString((*Treat)->GetStringField(TEXT("asviEnglish")));
	}
}

bool UTMTeaShopWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }
	LoadMenu();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TeaRoot"));
	WidgetTree->RootWidget = Root;
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.10f, 0.05f, 0.03f, 0.94f));
	Panel->SetPadding(FMargin(26.f));
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);
	TitleBlock = ShopText(WidgetTree, ShopName.ToUpper(), 28, FLinearColor(1.f, 0.78f, 0.35f));
	Column->AddChildToVerticalBox(TitleBlock)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	MoneyBlock = ShopText(WidgetTree, TEXT(""), 18, FLinearColor(0.8f, 0.9f, 0.7f));
	Column->AddChildToVerticalBox(MoneyBlock)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

	for (int32 i = 0; i < MaxItems; ++i)
	{
		UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Label = ShopText(WidgetTree, TEXT("-"), 22);
		UTextBlock* TamilLabel = ShopText(WidgetTree, TEXT(""), 22, FLinearColor(1.f, 0.85f, 0.5f), true);
		Row->AddChildToHorizontalBox(Label)->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
		Row->AddChildToHorizontalBox(TamilLabel);
		B->AddChild(Row);
		switch (i)
		{
		case 0: B->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnItem0); break;
		case 1: B->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnItem1); break;
		case 2: B->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnItem2); break;
		case 3: B->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnItem3); break;
		case 4: B->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnItem4); break;
		default: B->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnItem5); break;
		}
		const bool bUsed = Items.IsValidIndex(i);
		B->SetVisibility(bUsed ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (bUsed)
		{
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s   Rs. %d"), *Items[i].Name, Items[i].Price)));
			TamilLabel->SetText(FText::FromString(Items[i].Tamil));
		}
		Column->AddChildToVerticalBox(B)->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
		ItemButtons.Add(B); ItemLabels.Add(Label); ItemTamilLabels.Add(TamilLabel);
	}

	TreatButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	TreatLabelBlock = ShopText(WidgetTree, FString::Printf(TEXT("Treat ASVI to tea   Rs. %d"), TreatPrice), 22, FLinearColor(1.f, 0.7f, 0.8f));
	TreatButton->AddChild(TreatLabelBlock);
	TreatButton->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnTreat);
	Column->AddChildToVerticalBox(TreatButton)->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));

	UButton* Close = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Close->AddChild(ShopText(WidgetTree, TEXT("Close"), 20));
	Close->OnClicked.AddDynamic(this, &UTMTeaShopWidget::OnClose);
	Column->AddChildToVerticalBox(Close)->SetPadding(FMargin(0.f, 14.f, 0.f, 6.f));

	StatusBlock = ShopText(WidgetTree, TEXT(""), 16, FLinearColor(1.f, 0.75f, 0.45f));
	Column->AddChildToVerticalBox(StatusBlock);
	RefreshMoney();
	return true;
}

void UTMTeaShopWidget::SetStatus(const FString& S) { if (StatusBlock) { StatusBlock->SetText(FText::FromString(S)); } }

void UTMTeaShopWidget::RefreshMoney()
{
	const UTMGameStateSubsystem* State = ShopStateOf(this);
	if (MoneyBlock && State && State->CurrentSave) { MoneyBlock->SetText(FText::FromString(FString::Printf(TEXT("You have Rs. %d"), State->CurrentSave->Money))); }
}

void UTMTeaShopWidget::SpendTime(int32 Minutes)
{
	UTMGameStateSubsystem* State = ShopStateOf(this);
	if (!State || !State->CurrentSave) { return; }
	State->CurrentSave->GameHour += Minutes / 60.f;
	if (State->CurrentSave->GameHour >= 24.f) { State->CurrentSave->GameHour -= 24.f; State->CurrentSave->Day += 1; }
}

bool UTMTeaShopWidget::BuyItem(FName ItemId)
{
	UTMGameStateSubsystem* State = ShopStateOf(this);
	const FItem* Item = Items.FindByPredicate([ItemId](const FItem& I) { return I.Id == ItemId; });
	if (!State || !State->CurrentSave || !Item) { SetStatus(TEXT("We don't have that.")); return false; }
	if (State->CurrentSave->Money < Item->Price)
	{
		SetStatus(FString::Printf(TEXT("Not enough money for %s (Rs. %d)."), *Item->Name, Item->Price));
		return false;
	}
	State->CurrentSave->Money -= Item->Price;
	SpendTime(Item->Minutes);
	State->AddStoryScore(TEXT("TeasBought"), 1);
	State->SetStoryFlag(TEXT("Bought_Tea"));
	SetStatus(FString::Printf(TEXT("You had %s. -Rs. %d"), *Item->Name, Item->Price));
	RefreshMoney();
	return true;
}

bool UTMTeaShopWidget::TreatAsvi()
{
	UTMGameStateSubsystem* State = ShopStateOf(this);
	ATMCharacter* Player = Cast<ATMCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!State || !State->CurrentSave || !Player) { return false; }

	ATMCharacter* Asvi = nullptr;
	for (TActorIterator<ATMCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != Player && It->CharacterId == ETMCharacterId::Asvi && It->NpcId.IsNone() && !It->IsOffstage() && !It->IsPlayerControlled()) { Asvi = *It; break; }
	}
	if (!Asvi || FVector::Dist2D(Asvi->GetActorLocation(), Player->GetActorLocation()) > TreatMaxDistance)
	{
		SetStatus(TEXT("ASVI is not here. Bring her along first."));
		return false;
	}
	const FName DayFlag = FName(*FString::Printf(TEXT("TreatedAsvi_Day%d"), State->CurrentSave->Day));
	if (State->HasStoryFlag(DayFlag)) { SetStatus(TEXT("You already treated ASVI today.")); return false; }
	if (State->CurrentSave->Money < TreatPrice) { SetStatus(FString::Printf(TEXT("Not enough money (Rs. %d)."), TreatPrice)); return false; }

	State->CurrentSave->Money -= TreatPrice;
	State->SetStoryFlag(DayFlag);
	State->ModifyRelationship(TEXT("Ajay"), TEXT("Asvi"), TreatFriendship, TreatTrust, TreatFamiliarity);
	State->AddStoryScore(TEXT("TeasBought"), 2);
	SpendTime(20);
	if (const ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer()))
	{
		if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->ShowSubtitle(FText::FromString(TEXT("ASVI")), AsviTamil, AsviEnglish, 5.f); }
	}
	SetStatus(FString::Printf(TEXT("You treated ASVI. -Rs. %d. Friendship with ASVI increased."), TreatPrice));
	RefreshMoney();
	return true;
}

void UTMTeaShopWidget::CloseShop()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer())) { PC->ExitUIMode(); }
	RemoveFromParent();
}

FText UTMTeaShopWidget::GetItemLabel(int32 Index) const { return ItemLabels.IsValidIndex(Index) ? ItemLabels[Index]->GetText() : FText::GetEmpty(); }
FText UTMTeaShopWidget::GetItemTamil(int32 Index) const { return ItemTamilLabels.IsValidIndex(Index) ? ItemTamilLabels[Index]->GetText() : FText::GetEmpty(); }
FText UTMTeaShopWidget::GetShopName() const { return TitleBlock ? TitleBlock->GetText() : FText::GetEmpty(); }
FText UTMTeaShopWidget::GetMoneyText() const { return MoneyBlock ? MoneyBlock->GetText() : FText::GetEmpty(); }
FText UTMTeaShopWidget::GetStatusText() const { return StatusBlock ? StatusBlock->GetText() : FText::GetEmpty(); }
FText UTMTeaShopWidget::GetTreatLabel() const { return TreatLabelBlock ? TreatLabelBlock->GetText() : FText::GetEmpty(); }

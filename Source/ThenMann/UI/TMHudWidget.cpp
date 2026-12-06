#include "UI/TMHudWidget.h"
#include "UI/TMFonts.h"
#include "UI/TMMinimap.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/TMCharacter.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/TMInteractable.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "Vehicles/TMVehicle.h"

namespace
{
	UTextBlock* MakeText(UWidgetTree* Tree, UCanvasPanel* Root, const TCHAR* Name, int32 FontSize,
		FVector2D Anchor, FVector2D Align, FVector2D Pos)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = T->GetFont();
		Font.Size = FontSize;
		T->SetFont(Font);
		T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		T->SetShadowOffset(FVector2D(1.f, 1.f));
		T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		UCanvasPanelSlot* S = Root->AddChildToCanvas(T);
		S->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		S->SetAlignment(Align);
		S->SetPosition(Pos);
		S->SetAutoSize(true);
		return T;
	}

	UProgressBar* MakeBar(UWidgetTree* Tree, UCanvasPanel* Root, const TCHAR* Name, FLinearColor Fill, FVector2D Pos, FVector2D Size)
	{
		UProgressBar* B = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
		B->SetFillColorAndOpacity(Fill);
		B->SetPercent(1.f);
		UCanvasPanelSlot* S = Root->AddChildToCanvas(B);
		S->SetAnchors(FAnchors(0.f, 1.f));
		S->SetAlignment(FVector2D(0.f, 1.f));
		S->SetPosition(Pos);
		S->SetSize(Size);
		return B;
	}
}

bool UTMHudWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }

	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HudRoot"));
	WidgetTree->RootWidget = Root;

	TimeBlock = MakeText(WidgetTree, Root, TEXT("Time"), 22, FVector2D(0, 0), FVector2D(0, 0), FVector2D(30, 24));
	ObjectiveBlock = MakeText(WidgetTree, Root, TEXT("Objective"), 18, FVector2D(0, 0), FVector2D(0, 0), FVector2D(30, 60));
	MoneyBlock = MakeText(WidgetTree, Root, TEXT("Money"), 22, FVector2D(1, 0), FVector2D(1, 0), FVector2D(-30, 24));
	NotifyBlock = MakeText(WidgetTree, Root, TEXT("Notify"), 22, FVector2D(0.5, 0), FVector2D(0.5, 0), FVector2D(0, 70));
	PromptBlock = MakeText(WidgetTree, Root, TEXT("Prompt"), 24, FVector2D(0.5, 1), FVector2D(0.5, 1), FVector2D(0, -200));
	HealthBar = MakeBar(WidgetTree, Root, TEXT("Health"), FLinearColor(0.85f, 0.15f, 0.15f), FVector2D(30, -64), FVector2D(260, 18));
	StaminaBar = MakeBar(WidgetTree, Root, TEXT("Stamina"), FLinearColor(0.95f, 0.8f, 0.2f), FVector2D(30, -38), FVector2D(260, 12));

	// Radar, bottom-left above the health bars (roads and water of the real map, turns with the camera, shows the waypoint).
	Minimap = WidgetTree->ConstructWidget<UTMMinimap>(UTMMinimap::StaticClass(), TEXT("Minimap"));
	if (UCanvasPanelSlot* MS = Root->AddChildToCanvas(Minimap))
	{
		MS->SetAnchors(FAnchors(0.f, 1.f));
		MS->SetAlignment(FVector2D(0.f, 1.f));
		MS->SetPosition(FVector2D(30.f, -84.f));
		MS->SetSize(FVector2D(240.f, 240.f));
	}

	SpeedBlock = MakeText(WidgetTree, Root, TEXT("Speed"), 34, FVector2D(1, 1), FVector2D(1, 1), FVector2D(-40, -40));

	WaypointBlock = MakeText(WidgetTree, Root, TEXT("Waypoint"), 18, FVector2D(0, 0), FVector2D(0, 0), FVector2D(30, 92));
	WaypointBlock->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.3f)));
	WaypointBlock->SetVisibility(ESlateVisibility::Collapsed);

	// Subtitles sit at the bottom of the screen, on a dark strip: speaker, Tamil line, English line. Long lines wrap at 860 px instead of
	// running off the screen, and the strip grows upwards with the number of lines.
	SubtitleBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SubBox"));
	SubtitleBox->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.5f));
	SubtitleBox->SetPadding(FMargin(20.f, 8.f, 20.f, 10.f));
	UVerticalBox* SubLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SubLines"));
	SubtitleBox->SetContent(SubLines);
	UCanvasPanelSlot* SubSlot = Root->AddChildToCanvas(SubtitleBox);
	SubSlot->SetAnchors(FAnchors(0.5f, 1.f));
	SubSlot->SetAlignment(FVector2D(0.5f, 1.f));
	SubSlot->SetPosition(FVector2D(0.f, -28.f));
	SubSlot->SetAutoSize(true);
	auto SubLine = [&](const TCHAR* Name, int32 Size) -> UTextBlock*
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = T->GetFont(); Font.Size = Size; T->SetFont(Font);
		T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		T->SetShadowOffset(FVector2D(1.f, 1.f));
		T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		T->SetAutoWrapText(true);
		T->SetWrapTextAt(860.f);
		T->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* VS = SubLines->AddChildToVerticalBox(T);
		VS->SetHorizontalAlignment(HAlign_Center);
		return T;
	};
	SubtitleSpeakerBlock = SubLine(TEXT("SubSpeaker"), 18);
	SubtitleTamilBlock = SubLine(TEXT("SubTamil"), 24);
	SubtitleTamilBlock->SetFont(TMFonts::Tamil(24));
	SubtitleEnglishBlock = SubLine(TEXT("SubEnglish"), 20);
	SubtitleSpeakerBlock->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.3f)));
	SubtitleBox->SetVisibility(ESlateVisibility::Collapsed);

	PromptBlock->SetVisibility(ESlateVisibility::Collapsed);
	NotifyBlock->SetVisibility(ESlateVisibility::Collapsed);
	SpeedBlock->SetVisibility(ESlateVisibility::Collapsed);
	SubtitleSpeakerBlock->SetVisibility(ESlateVisibility::Collapsed);
	SubtitleTamilBlock->SetVisibility(ESlateVisibility::Collapsed);
	SubtitleEnglishBlock->SetVisibility(ESlateVisibility::Collapsed);
	return true;
}

void UTMHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (NotifyTimeLeft > 0.f)
	{
		NotifyTimeLeft -= InDeltaTime;
		if (NotifyTimeLeft <= 0.f) { NotifyBlock->SetVisibility(ESlateVisibility::Collapsed); }
	}
	if (SubtitleTimeLeft > 0.f)
	{
		SubtitleTimeLeft -= InDeltaTime;
		if (SubtitleTimeLeft <= 0.f)
		{
			SubtitleBox->SetVisibility(ESlateVisibility::Collapsed);
			SubtitleSpeakerBlock->SetVisibility(ESlateVisibility::Collapsed);
			SubtitleTamilBlock->SetVisibility(ESlateVisibility::Collapsed);
			SubtitleEnglishBlock->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	Refresh();
}

void UTMHudWidget::Refresh()
{
	if (!PromptBlock) { return; }

	// Interaction prompt: while driving, "Exit car" plus speed; on foot, whatever Interact would do.
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	FText PromptText = FText::GetEmpty();
	if (const ATMVehicle* Car = Cast<ATMVehicle>(Pawn))
	{
		PromptText = NSLOCTEXT("TMVehicle", "Exit", "Get out");
		SpeedBlock->SetText(FText::FromString(FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(Car->GetSpeedKmh()))));
		SpeedBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		SpeedBlock->SetVisibility(ESlateVisibility::Collapsed);
		if (const ATMCharacter* Character = Cast<ATMCharacter>(Pawn)) { PromptText = Character->GetInteractionPrompt(); }
	}
	if (!PromptText.IsEmpty())
	{
		PromptBlock->SetText(FText::Format(INVTEXT("[E]  {0}"), PromptText));
		PromptBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		PromptBlock->SetText(FText::GetEmpty());
		PromptBlock->SetVisibility(ESlateVisibility::Collapsed);
	}

	// Game state: money, day/time, objective.
	const UGameInstance* GI = GetGameInstance();
	const UTMGameStateSubsystem* State = GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	if (State && State->CurrentSave)
	{
		const UTMSaveGame* Save = State->CurrentSave;
		MoneyBlock->SetText(FText::FromString(FString::Printf(TEXT("Rs. %d"), Save->Money)));
		const int32 Hour = FMath::FloorToInt(Save->GameHour);
		const int32 Minute = FMath::FloorToInt((Save->GameHour - Hour) * 60.f);
		TimeBlock->SetText(FText::FromString(FString::Printf(TEXT("Day %d  %02d:%02d"), Save->Day, Hour, Minute)));
		ObjectiveBlock->SetText(Save->CurrentObjective);

		// Waypoint from the phone's Map app: distance from where you are; clears itself on arrival.
		if (State->bHasWaypoint && Pawn)
		{
			const float Metres = FVector::Dist2D(Pawn->GetActorLocation(), State->WaypointLocation) / 100.f;
			if (Metres < 3.5f) { const_cast<UTMGameStateSubsystem*>(State)->ClearWaypoint(); }
			else
			{
				WaypointBlock->SetText(FText::FromString(FString::Printf(TEXT("Waypoint: %s - %.0f m"), *State->WaypointName.ToString(), Metres)));
				WaypointBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
		}
		if (!State->bHasWaypoint) { WaypointBlock->SetVisibility(ESlateVisibility::Collapsed); }
	}
}

void UTMHudWidget::ShowNotification(FText Message, float Seconds)
{
	NotifyBlock->SetText(Message);
	NotifyBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
	NotifyTimeLeft = Seconds;
}

void UTMHudWidget::ShowSubtitle(FText Speaker, FText Tamil, FText English, float Seconds)
{
	// The phone's Settings app can switch either line off.
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UTMGameStateSubsystem* State = GI->GetSubsystem<UTMGameStateSubsystem>())
		{
			if (!State->bShowTamilSubtitles) { Tamil = FText::GetEmpty(); }
			if (!State->bShowEnglishSubtitles) { English = FText::GetEmpty(); }
			if (Tamil.IsEmpty() && English.IsEmpty()) { return; }   // both off: show no subtitle at all
		}
	}
	SubtitleSpeakerBlock->SetText(Speaker);
	SubtitleTamilBlock->SetText(Tamil);
	SubtitleEnglishBlock->SetText(English);
	SubtitleBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	SubtitleSpeakerBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
	SubtitleTamilBlock->SetVisibility(Tamil.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	SubtitleEnglishBlock->SetVisibility(English.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	SubtitleTimeLeft = Seconds;
}

bool UTMHudWidget::IsSubtitleVisible() const { return SubtitleEnglishBlock && SubtitleEnglishBlock->GetVisibility() != ESlateVisibility::Collapsed; }
FText UTMHudWidget::GetSubtitleEnglish() const { return SubtitleEnglishBlock ? SubtitleEnglishBlock->GetText() : FText::GetEmpty(); }
FText UTMHudWidget::GetSubtitleTamil() const { return SubtitleTamilBlock ? SubtitleTamilBlock->GetText() : FText::GetEmpty(); }
FText UTMHudWidget::GetSubtitleSpeaker() const { return SubtitleSpeakerBlock ? SubtitleSpeakerBlock->GetText() : FText::GetEmpty(); }

FText UTMHudWidget::GetPromptText() const { return PromptBlock ? PromptBlock->GetText() : FText::GetEmpty(); }
bool UTMHudWidget::IsPromptVisible() const { return PromptBlock && PromptBlock->GetVisibility() != ESlateVisibility::Collapsed; }
FText UTMHudWidget::GetMoneyText() const { return MoneyBlock ? MoneyBlock->GetText() : FText::GetEmpty(); }
FText UTMHudWidget::GetTimeText() const { return TimeBlock ? TimeBlock->GetText() : FText::GetEmpty(); }
FText UTMHudWidget::GetObjectiveText() const { return ObjectiveBlock ? ObjectiveBlock->GetText() : FText::GetEmpty(); }
FText UTMHudWidget::GetNotificationText() const { return NotifyBlock ? NotifyBlock->GetText() : FText::GetEmpty(); }
bool UTMHudWidget::IsNotificationVisible() const { return NotifyBlock && NotifyBlock->GetVisibility() != ESlateVisibility::Collapsed; }
FText UTMHudWidget::GetWaypointText() const { return WaypointBlock ? WaypointBlock->GetText() : FText::GetEmpty(); }
bool UTMHudWidget::IsWaypointVisible() const { return WaypointBlock && WaypointBlock->GetVisibility() != ESlateVisibility::Collapsed; }
FText UTMHudWidget::GetSpeedText() const { return SpeedBlock ? SpeedBlock->GetText() : FText::GetEmpty(); }
bool UTMHudWidget::IsSpeedVisible() const { return SpeedBlock && SpeedBlock->GetVisibility() != ESlateVisibility::Collapsed; }

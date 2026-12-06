#include "UI/TMFullMapWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Core/TMPlayerController.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "UI/TMMinimap.h"

namespace
{
	UTextBlock* MapText(UWidgetTree* Tree, UCanvasPanel* Root, const TCHAR* Name, int32 Size, FVector2D AnchorMin, FVector2D AnchorMax, FVector2D Align, FVector2D Pos)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = T->GetFont(); Font.Size = Size; T->SetFont(Font);
		T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		T->SetShadowOffset(FVector2D(1.f, 1.f));
		T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		UCanvasPanelSlot* S = Root->AddChildToCanvas(T);
		S->SetAnchors(FAnchors(AnchorMin.X, AnchorMin.Y, AnchorMax.X, AnchorMax.Y));
		S->SetAlignment(Align); S->SetPosition(Pos); S->SetAutoSize(true);
		return T;
	}
}

bool UTMFullMapWidget::Initialize()
{
	if (!Super::Initialize()) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MapRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MapDim"));
	Dim->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.03f, 1.f));
	UCanvasPanelSlot* DS = Root->AddChildToCanvas(Dim);
	DS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); DS->SetOffsets(FMargin(0.f));

	MapView = WidgetTree->ConstructWidget<UTMMinimap>(UTMMinimap::StaticClass(), TEXT("FullMap"));
	MapView->bFullscreen = true;
	UCanvasPanelSlot* MS = Root->AddChildToCanvas(MapView);
	MS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); MS->SetOffsets(FMargin(60.f, 70.f, 60.f, 70.f));

	MapText(WidgetTree, Root, TEXT("MapTitle"), 26, FVector2D(0, 0), FVector2D(0, 0), FVector2D(0, 0), FVector2D(60, 20));
	InfoBlock = MapText(WidgetTree, Root, TEXT("MapInfo"), 18, FVector2D(1, 0), FVector2D(1, 0), FVector2D(1, 0), FVector2D(-395, 28));
	InfoBlock->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.3f)));
	UTextBlock* Title = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("MapTitle")));
	if (Title) { Title->SetText(NSLOCTEXT("TMMap", "Title", "Map")); }
	UTextBlock* Help = MapText(WidgetTree, Root, TEXT("MapHelp"), 16, FVector2D(0.5, 1), FVector2D(0.5, 1), FVector2D(0.5, 1), FVector2D(0, -22));
	Help->SetText(NSLOCTEXT("TMMap", "Help", "Mouse wheel: zoom   |   Drag: move   |   Click: set waypoint   |   Right-click: clear it   |   Double-click: centre on you   |   M: close"));

	UButton* Close = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("MapClose"));
	UTextBlock* CL = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MapCloseLabel"));
	CL->SetText(NSLOCTEXT("TMMap", "Close", "Close (M)"));
	Close->AddChild(CL);
	UCanvasPanelSlot* CS = Root->AddChildToCanvas(Close);
	CS->SetAnchors(FAnchors(1.f, 0.f)); CS->SetAlignment(FVector2D(1.f, 0.f)); CS->SetPosition(FVector2D(-60.f, 18.f)); CS->SetSize(FVector2D(150.f, 38.f));
	Close->OnClicked.AddDynamic(this, &UTMFullMapWidget::OnCloseClicked);

	UButton* IconsBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("MapIcons"));
	IconsLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MapIconsLabel"));
	IconsLabel->SetText(GetIconsLabel());
	IconsBtn->AddChild(IconsLabel);
	UCanvasPanelSlot* IS = Root->AddChildToCanvas(IconsBtn);
	IS->SetAnchors(FAnchors(1.f, 0.f)); IS->SetAlignment(FVector2D(1.f, 0.f)); IS->SetPosition(FVector2D(-230.f, 18.f)); IS->SetSize(FVector2D(150.f, 38.f));
	IconsBtn->OnClicked.AddDynamic(this, &UTMFullMapWidget::OnIconsClicked);

	// legend (bottom-left, above the help line); the shapes match the ones the map draws
	UTextBlock* Legend = MapText(WidgetTree, Root, TEXT("MapLegend"), 15, FVector2D(0, 1), FVector2D(0, 1), FVector2D(0, 1), FVector2D(60, -48));
	Legend->SetText(NSLOCTEXT("TMMap", "Legend", "Orange ring: person   |   Green square: tea stall   |   Magenta star: place   |   Blue box: car   |   White house: home   |   Yellow diamond: mission / phone waypoint   |   Cyan ring: your own pin"));
	return true;
}

void UTMFullMapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!InfoBlock) { return; }
	InfoBlock->SetText(GetInfoText());
}

FText UTMFullMapWidget::GetInfoText() const
{
	const UGameInstance* GI = GetGameInstance();
	const UTMGameStateSubsystem* State = GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	const APawn* Pawn = GetOwningPlayer() ? GetOwningPlayer()->GetPawn() : nullptr;
	if (State && State->bHasWaypoint && Pawn)
	{
		return FText::FromString(FString::Printf(TEXT("Waypoint: %s - %.0f m"), *State->WaypointName.ToString(), FVector::Dist2D(Pawn->GetActorLocation(), State->WaypointLocation) / 100.f));
	}
	return FText::GetEmpty();
}

void UTMFullMapWidget::ToggleIcons()
{
	if (MapView) { MapView->SetIconsShown(!MapView->AreIconsShown()); }
	if (IconsLabel) { IconsLabel->SetText(GetIconsLabel()); }
}

FText UTMFullMapWidget::GetIconsLabel() const
{
	return (!MapView || MapView->AreIconsShown()) ? NSLOCTEXT("TMMap", "IconsOn", "Icons: ON") : NSLOCTEXT("TMMap", "IconsOff", "Icons: OFF");
}

void UTMFullMapWidget::CloseMap()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer())) { PC->CloseMap(); }
	else { RemoveFromParent(); }
}

void UTMFullMapWidget::OnCloseClicked() { CloseMap(); }

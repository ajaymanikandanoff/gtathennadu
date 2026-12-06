#include "UI/TMPhoneWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/TMCharacter.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Core/TMNames.h"
#include "Core/TMPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Hangout/TMDestinationMarker.h"
#include "Hangout/TMHangoutSubsystem.h"
#include "ImageUtils.h"
#include "Interaction/TMInteractables.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "UI/TMHudWidget.h"
#include "UnrealClient.h"

namespace
{
	UTMGameStateSubsystem* PhoneStateOf(const UUserWidget* W)
	{
		const UGameInstance* GI = W->GetGameInstance();
		return GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	}

	FText NameFor(FName Id)
	{
		if (Id == TEXT("Ajay")) { return TMNames::Ajay; }
		if (Id == TEXT("Asvi")) { return TMNames::Asvi; }
		if (Id == TEXT("Afi")) { return TMNames::Afi; }
		if (Id == TEXT("SheruBhai")) { return TMNames::SheruBhai; }
		if (Id == TEXT("ThalukMama")) { return TMNames::ThalukMama; }
		return FText::FromName(Id);
	}

	FSlateBrush RoundedBrush(const FLinearColor& Color, float Radius)
	{
		FSlateBrush B;
		B.DrawAs = ESlateBrushDrawType::RoundedBox;
		B.TintColor = FSlateColor(Color);
		B.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		B.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return B;
	}

	FString HourText(float Hour)
	{
		const int32 H = FMath::FloorToInt(Hour);
		const int32 M = FMath::FloorToInt((Hour - H) * 60.f);
		return FString::Printf(TEXT("%02d:%02d"), H, M);
	}
}

bool UTMPhoneWidget::Initialize()
{
	const bool bFirst = Super::Initialize();
	if (!bFirst) { return false; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient); }
	return true;   // the screens are built by SetOwner() because the look depends on which phone this is
}

FText UTMPhoneWidget::GetStyleName() const
{
	return PhoneOwner == ETMCharacterId::Ajay ? NSLOCTEXT("TMPhone", "PixelStyle", "Pixel-style") : NSLOCTEXT("TMPhone", "RealmeStyle", "Realme-style");
}

UTextBlock* UTMPhoneWidget::NewText(const FString& Content, int32 Size, bool bAccent, bool bSub)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = T->GetFont();
	Font.Size = Size;
	T->SetFont(Font);
	T->SetText(FText::FromString(Content));
	T->SetColorAndOpacity(FSlateColor(bAccent ? Theme.Accent : (bSub ? Theme.SubText : Theme.Text)));
	T->SetAutoWrapText(true);
	return T;
}

UButton* UTMPhoneWidget::NewButton(const FString& Label, int32 Size)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	B->SetBackgroundColor(Theme.Panel);
	UTextBlock* T = NewText(Label, Size);
	B->AddChild(T);
	return B;
}

void UTMPhoneWidget::SetOwner(ETMCharacterId NewOwner)
{
	PhoneOwner = NewOwner;
	if (!bBuilt) { BuildUI(); }
}

void UTMPhoneWidget::BuildUI()
{
	bBuilt = true;
	const bool bPixel = (PhoneOwner == ETMCharacterId::Ajay);

	// Two original looks. AJAY: light, rounded, blue. ASVI/AFI: dark, squarer, yellow.
	if (bPixel)
	{
		Theme = { FLinearColor(0.02f, 0.02f, 0.03f), FLinearColor(0.96f, 0.97f, 0.99f), FLinearColor(0.86f, 0.90f, 0.97f),
			FLinearColor(0.08f, 0.09f, 0.12f), FLinearColor(0.35f, 0.38f, 0.45f), FLinearColor(0.12f, 0.38f, 0.85f), FLinearColor::White, 22.f };
	}
	else
	{
		Theme = { FLinearColor(0.10f, 0.10f, 0.11f), FLinearColor(0.06f, 0.06f, 0.07f), FLinearColor(0.16f, 0.16f, 0.18f),
			FLinearColor(0.96f, 0.96f, 0.96f), FLinearColor(0.62f, 0.62f, 0.66f), FLinearColor(1.0f, 0.80f, 0.0f), FLinearColor::Black, 6.f };
	}

	// Who is in this phone's contact list.
	Contacts.Reset();
	if (PhoneOwner == ETMCharacterId::Ajay)
	{
		for (const TCHAR* C : { TEXT("Asvi"), TEXT("Afi"), TEXT("SheruBhai"), TEXT("ThalukMama") }) { Contacts.Add({ FName(C) }); }
	}
	else if (PhoneOwner == ETMCharacterId::Asvi) { Contacts.Add({ FName("Ajay") }); Contacts.Add({ FName("Afi") }); }
	else { Contacts.Add({ FName("Asvi") }); Contacts.Add({ FName("Ajay") }); }

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PhoneRoot"));
	WidgetTree->RootWidget = Root;

	// Phone body (bezel) on the right-hand side of the screen.
	UBorder* Body = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Body"));
	Body->SetBrush(RoundedBrush(Theme.Body, Theme.Corner + 10.f));
	Body->SetPadding(FMargin(10.f));
	UCanvasPanelSlot* BodySlot = Root->AddChildToCanvas(Body);
	BodySlot->SetAnchors(FAnchors(1.f, 0.5f));
	BodySlot->SetAlignment(FVector2D(1.f, 0.5f));
	BodySlot->SetPosition(FVector2D(-60.f, 0.f));
	BodySlot->SetSize(FVector2D(390.f, 720.f));

	UBorder* ScreenBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
	ScreenBorder->SetBrush(RoundedBrush(Theme.Screen, Theme.Corner));
	ScreenBorder->SetPadding(FMargin(12.f, 8.f, 12.f, 8.f));
	Body->SetContent(ScreenBorder);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ScreenBorder->SetContent(Column);

	// Camera hardware look: Pixel-style = long camera bar at the top; Realme-style = small punch-hole at the left.
	{
		USizeBox* Cam = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Cam->SetWidthOverride(bPixel ? 150.f : 12.f);
		Cam->SetHeightOverride(bPixel ? 10.f : 12.f);
		UBorder* CamBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		CamBorder->SetBrush(RoundedBrush(Theme.Body, 6.f));
		Cam->AddChild(CamBorder);
		UVerticalBoxSlot* CamSlot = Column->AddChildToVerticalBox(Cam);
		CamSlot->SetHorizontalAlignment(bPixel ? HAlign_Center : HAlign_Left);
		CamSlot->SetPadding(FMargin(bPixel ? 0.f : 6.f, 0.f, 0.f, 6.f));
	}

	// Status bar.
	{
		UHorizontalBox* Bar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		StatusTime = NewText(TEXT("08:00"), 16);
		Bar->AddChildToHorizontalBox(StatusTime)->SetPadding(FMargin(4.f, 0.f, 12.f, 0.f));
		UTextBlock* Style = NewText(GetStyleName().ToString(), 13, false, true);
		UHorizontalBoxSlot* StyleSlot = Bar->AddChildToHorizontalBox(Style);
		StyleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		StyleSlot->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Battery = NewText(TEXT("100%"), 14, false, true);
		Bar->AddChildToHorizontalBox(Battery)->SetPadding(FMargin(12.f, 0.f, 4.f, 0.f));
		Column->AddChildToVerticalBox(Bar)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}

	Switcher = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass());
	UVerticalBoxSlot* SwitcherSlot = Column->AddChildToVerticalBox(Switcher);
	SwitcherSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	auto Screen = [this]() -> UVerticalBox*
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Switcher->AddChild(V);
		return V;
	};
	auto Title = [this](UVerticalBox* V, const TCHAR* Text)
	{
		V->AddChildToVerticalBox(NewText(Text, 26, true))->SetPadding(FMargin(4.f, 4.f, 4.f, 12.f));
	};

	// ---- 0 Home: clock + 3x3 app grid
	{
		UVerticalBox* V = Screen();
		HomeClock = NewText(TEXT("Day 1  08:00"), 30);
		V->AddChildToVerticalBox(HomeClock)->SetPadding(FMargin(6.f, 10.f, 6.f, 20.f));
		UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
		Grid->SetSlotPadding(FMargin(6.f));
		const TCHAR* Labels[9] = { TEXT("Contacts"), TEXT("Messages"), TEXT("Alerts"), TEXT("Calendar"), TEXT("Camera"), TEXT("Gallery"), TEXT("Map"), TEXT("Music"), TEXT("Settings") };
		for (int32 i = 0; i < 9; ++i)
		{
			UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			B->SetBackgroundColor(Theme.Panel);
			UVerticalBox* Tile = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock* Glyph = NewText(FString(1, &Labels[i][0]), 34, true);
			Glyph->SetJustification(ETextJustify::Center);
			UTextBlock* Label = NewText(Labels[i], 15);
			Label->SetJustification(ETextJustify::Center);
			if (i == 1) { MessagesLabel = Label; }
			Tile->AddChildToVerticalBox(Glyph)->SetHorizontalAlignment(HAlign_Center);
			Tile->AddChildToVerticalBox(Label)->SetHorizontalAlignment(HAlign_Center);
			USizeBox* TileSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			TileSize->SetWidthOverride(92.f);
			TileSize->SetHeightOverride(94.f);
			TileSize->AddChild(Tile);
			B->AddChild(TileSize);
			switch (i)
			{
			case 0: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp0); break;
			case 1: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp1); break;
			case 2: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp2); break;
			case 3: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp3); break;
			case 4: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp4); break;
			case 5: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp5); break;
			case 6: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp6); break;
			case 7: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp7); break;
			default: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnApp8); break;
			}
			Grid->AddChildToUniformGrid(B, i / 3, i % 3);
		}
		V->AddChildToVerticalBox(Grid);
	}

	// ---- 1 Contacts (calls and texts)
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Contacts"));
		for (int32 i = 0; i < Contacts.Num() && i < 4; ++i)
		{
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UTextBlock* Name = NewText(NameFor(Contacts[i].Id).ToString(), 17);
			UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Name);
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			NameSlot->SetVerticalAlignment(VAlign_Center);
			UButton* Call = NewButton(TEXT("Call"), 16);
			UButton* Text = NewButton(TEXT("Text"), 16);
			switch (i)
			{
			case 0: Call->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnCall0); Text->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnText0); break;
			case 1: Call->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnCall1); Text->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnText1); break;
			case 2: Call->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnCall2); Text->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnText2); break;
			default: Call->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnCall3); Text->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnText3); break;
			}
			Row->AddChildToHorizontalBox(Call)->SetPadding(FMargin(6.f, 0.f));
			Row->AddChildToHorizontalBox(Text);
			V->AddChildToVerticalBox(Row)->SetPadding(FMargin(4.f, 6.f));
		}
		CallStatusBlock = NewText(TEXT(""), 15, true);
		V->AddChildToVerticalBox(CallStatusBlock)->SetPadding(FMargin(4.f, 14.f, 4.f, 0.f));
	}

	// ---- 2 Messages
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Messages"));
		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		MessagesBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(MessagesBox);
		V->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// ---- 3 Notifications ("Alerts")
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Notifications"));
		NotificationsSummaryBlock = NewText(TEXT(""), 16, false, true);
		V->AddChildToVerticalBox(NotificationsSummaryBlock)->SetPadding(FMargin(4.f, 0.f, 4.f, 10.f));
		NotificationsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		V->AddChildToVerticalBox(NotificationsBox);
	}

	// ---- 4 Calendar
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Calendar"));
		CalendarSummaryBlock = NewText(TEXT(""), 22);
		V->AddChildToVerticalBox(CalendarSummaryBlock)->SetPadding(FMargin(4.f, 0.f, 4.f, 10.f));
		CalendarBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		V->AddChildToVerticalBox(CalendarBox);
	}

	// ---- 5 Camera
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Camera"));
		V->AddChildToVerticalBox(NewText(TEXT("Frame the shot in the game world, then take a photo. The phone screen is not included."), 15, false, true))->SetPadding(FMargin(4.f, 0.f, 4.f, 14.f));
		UButton* Shoot = NewButton(TEXT("Take photo"), 22);
		Shoot->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnTakePhoto);
		V->AddChildToVerticalBox(Shoot)->SetPadding(FMargin(4.f));
		CameraStatusBlock = NewText(TEXT(""), 15, true);
		V->AddChildToVerticalBox(CameraStatusBlock)->SetPadding(FMargin(4.f, 12.f, 4.f, 0.f));
	}

	// ---- 6 Gallery (latest 4 photos)
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Gallery"));
		GalleryCountBlock = NewText(TEXT(""), 15, false, true);
		V->AddChildToVerticalBox(GalleryCountBlock)->SetPadding(FMargin(4.f, 0.f, 4.f, 8.f));
		UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
		Grid->SetSlotPadding(FMargin(4.f));
		for (int32 i = 0; i < 4; ++i)
		{
			USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Box->SetWidthOverride(160.f);
			Box->SetHeightOverride(96.f);
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Img->SetColorAndOpacity(Theme.Panel);
			Box->AddChild(Img);
			GalleryImages.Add(Img);
			Grid->AddChildToUniformGrid(Box, i / 2, i % 2);
		}
		V->AddChildToVerticalBox(Grid);
	}

	// ---- 7 Map (destinations with live distance; tap to set a waypoint)
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Map"));
		V->AddChildToVerticalBox(NewText(TEXT("Tap a place to set a waypoint. The HUD shows the distance."), 15, false, true))->SetPadding(FMargin(4.f, 0.f, 4.f, 10.f));
		for (int32 i = 0; i < 5; ++i)
		{
			UButton* B = NewButton(TEXT("-"), 17);
			UTextBlock* L = Cast<UTextBlock>(B->GetChildAt(0));
			switch (i)
			{
			case 0: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnMap0); break;
			case 1: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnMap1); break;
			case 2: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnMap2); break;
			case 3: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnMap3); break;
			default: B->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnMap4); break;
			}
			MapButtons.Add(B); MapLabels.Add(L);
			V->AddChildToVerticalBox(B)->SetPadding(FMargin(4.f, 4.f));
		}
		UButton* Clear = NewButton(TEXT("Clear waypoint"), 16);
		Clear->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnClearWaypoint);
		V->AddChildToVerticalBox(Clear)->SetPadding(FMargin(4.f, 12.f, 4.f, 0.f));
	}

	// ---- 8 Music (placeholder: there is no audio yet)
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Music"));
		MusicText = NewText(TEXT("No music yet. The game has no audio at the moment."), 17, false, true);
		V->AddChildToVerticalBox(MusicText)->SetPadding(FMargin(4.f));
	}

	// ---- 9 Settings
	{
		UVerticalBox* V = Screen();
		Title(V, TEXT("Settings"));
		UButton* TamilBtn = NewButton(TEXT("Tamil subtitles: ON"), 18);
		SettingsTamil = Cast<UTextBlock>(TamilBtn->GetChildAt(0));
		TamilBtn->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnToggleTamil);
		V->AddChildToVerticalBox(TamilBtn)->SetPadding(FMargin(4.f, 4.f));
		UButton* EnglishBtn = NewButton(TEXT("English subtitles: ON"), 18);
		SettingsEnglish = Cast<UTextBlock>(EnglishBtn->GetChildAt(0));
		EnglishBtn->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnToggleEnglish);
		V->AddChildToVerticalBox(EnglishBtn)->SetPadding(FMargin(4.f, 4.f));
		UButton* VoiceBtn = NewButton(TEXT("Voices: ON"), 18);
		SettingsVoice = Cast<UTextBlock>(VoiceBtn->GetChildAt(0));
		VoiceBtn->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnToggleVoices);
		V->AddChildToVerticalBox(VoiceBtn)->SetPadding(FMargin(4.f, 4.f));
		UButton* VolumeBtn = NewButton(TEXT("Voice volume: 100%"), 18);
		SettingsVolume = Cast<UTextBlock>(VolumeBtn->GetChildAt(0));
		VolumeBtn->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnCycleVolume);
		V->AddChildToVerticalBox(VolumeBtn)->SetPadding(FMargin(4.f, 4.f));
		V->AddChildToVerticalBox(NewText(FString::Printf(TEXT("Phone: %s"), *GetStyleName().ToString()), 15, false, true))->SetPadding(FMargin(4.f, 14.f, 4.f, 0.f));
	}

	// Navigation bar: back (closes from Home) and home.
	{
		UHorizontalBox* Nav = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UButton* Back = NewButton(TEXT("Back"), 17);
		Back->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnBack);
		UButton* Home = NewButton(TEXT("Home"), 17);
		Home->OnClicked.AddDynamic(this, &UTMPhoneWidget::OnHome);
		UHorizontalBoxSlot* BackSlot = Nav->AddChildToHorizontalBox(Back);
		BackSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BackSlot->SetPadding(FMargin(4.f));
		UHorizontalBoxSlot* HomeSlot = Nav->AddChildToHorizontalBox(Home);
		HomeSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HomeSlot->SetPadding(FMargin(4.f));
		Column->AddChildToVerticalBox(Nav)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}

	Switcher->SetActiveWidgetIndex(0);
	RefreshScreen(ETMPhoneScreen::Home);
}

// ---------------------------------------------------------------- navigation
void UTMPhoneWidget::OpenScreen(ETMPhoneScreen NewScreen)
{
	CurrentScreen = NewScreen;
	if (Switcher) { Switcher->SetActiveWidgetIndex(static_cast<int32>(NewScreen)); }
	RefreshScreen(NewScreen);
}

void UTMPhoneWidget::GoHome() { OpenScreen(ETMPhoneScreen::Home); }

void UTMPhoneWidget::GoBackOrClose()
{
	if (CurrentScreen == ETMPhoneScreen::Home) { ClosePhone(); }
	else { GoHome(); }
}

void UTMPhoneWidget::ClosePhone()
{
	if (ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer())) { PC->ExitUIMode(); }
	RemoveFromParent();
}

void UTMPhoneWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshClock();
}

void UTMPhoneWidget::RefreshClock()
{
	if (!bBuilt) { return; }
	if (const UTMGameStateSubsystem* State = PhoneStateOf(this))
	{
		const FString Time = HourText(State->CurrentSave->GameHour);
		StatusTime->SetText(FText::FromString(Time));
		HomeClock->SetText(FText::FromString(FString::Printf(TEXT("Day %d  %s"), State->CurrentSave->Day, *Time)));
	}
	RefreshHomeBadges();
}

void UTMPhoneWidget::RefreshHomeBadges()
{
	const UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State || !MessagesLabel) { return; }
	const int32 Unread = State->GetUnreadMessageCount();
	MessagesLabel->SetText(Unread > 0 ? FText::FromString(FString::Printf(TEXT("Messages (%d)"), Unread)) : FText::FromString(TEXT("Messages")));
}

void UTMPhoneWidget::RefreshScreen(ETMPhoneScreen S)
{
	RefreshHomeBadges();
	switch (S)
	{
	case ETMPhoneScreen::Messages:
		RebuildMessages();
		if (UTMGameStateSubsystem* S = PhoneStateOf(this)) { if (PhoneOwner == ETMCharacterId::Ajay) { S->SetStoryFlag(TEXT("Phone_MessagesRead")); } }   // Chapter 1 tutorial step
		break;
	case ETMPhoneScreen::Notifications: RebuildNotifications(); break;
	case ETMPhoneScreen::Calendar: RebuildCalendar(); break;
	case ETMPhoneScreen::Gallery: RebuildGallery(); break;
	case ETMPhoneScreen::Map: RebuildMap(); break;
	case ETMPhoneScreen::Settings: RefreshSettingsLabels(); break;
	case ETMPhoneScreen::Camera:
		if (CameraStatusBlock && CameraStatusBlock->GetText().IsEmpty()) { CameraStatusBlock->SetText(GetGalleryCountText()); }
		break;
	default: break;
	}
}

// ---------------------------------------------------------------- screens
void UTMPhoneWidget::RebuildMessages()
{
	UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State || !MessagesBox) { return; }
	MessagesBox->ClearChildren();
	MessageRowCount = 0;
	// Newest first. Opening Messages reads them all.
	for (int32 i = State->CurrentSave->Messages.Num() - 1; i >= 0; --i)
	{
		const FTMPhoneMessage& M = State->CurrentSave->Messages[i];
		UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Card->SetBrush(RoundedBrush(Theme.Panel, Theme.Corner * 0.6f));
		Card->SetPadding(FMargin(10.f));
		UVerticalBox* Inner = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const FString Header = FString::Printf(TEXT("%s%s   Day %d %s"), M.bRead ? TEXT("") : TEXT("* "), *NameFor(M.Sender).ToString(), M.Day, *HourText(M.Hour));
		Inner->AddChildToVerticalBox(NewText(Header, 14, true));
		Inner->AddChildToVerticalBox(NewText(M.Text.ToString(), 16));
		Card->SetContent(Inner);
		MessagesBox->AddChildToVerticalBox(Card)->SetPadding(FMargin(2.f, 4.f));
		++MessageRowCount;
	}
	State->MarkAllMessagesRead();
	RefreshHomeBadges();
}

void UTMPhoneWidget::RebuildNotifications()
{
	UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State || !NotificationsBox) { return; }
	NotificationsBox->ClearChildren();
	const int32 Unread = State->GetUnreadMessageCount();
	NotificationsSummaryBlock->SetText(FText::FromString(Unread > 0
		? FString::Printf(TEXT("%d unread message%s"), Unread, Unread == 1 ? TEXT("") : TEXT("s"))
		: FString(TEXT("No unread messages"))));

	auto AddLine = [this](const FString& S)
	{
		NotificationsBox->AddChildToVerticalBox(NewText(S, 16))->SetPadding(FMargin(4.f, 4.f));
	};
	AddLine(FString::Printf(TEXT("Objective: %s"), *State->CurrentSave->CurrentObjective.ToString()));
	const FTMRelationship R = State->GetRelationship(TEXT("Ajay"), TEXT("Asvi"));
	AddLine(FString::Printf(TEXT("Friendship with ASVI: %d / 100"), R.Friendship));
	if (State->bHasWaypoint) { AddLine(FString::Printf(TEXT("Waypoint: %s"), *State->WaypointName.ToString())); }
}

void UTMPhoneWidget::RebuildCalendar()
{
	UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State || !CalendarBox) { return; }
	CalendarBox->ClearChildren();
	CalendarSummaryBlock->SetText(FText::FromString(FString::Printf(TEXT("Day %d, %s"), State->CurrentSave->Day, *HourText(State->CurrentSave->GameHour))));
	int32 Entries = 0;
	for (const FName& Flag : State->CurrentSave->StoryFlags)
	{
		const FString S = Flag.ToString();
		if (S.StartsWith(TEXT("Hangout_")))
		{
			CalendarBox->AddChildToVerticalBox(NewText(FString::Printf(TEXT("Done: hung out with ASVI (%s)"), *S.RightChop(8)), 16))->SetPadding(FMargin(4.f, 4.f));
			++Entries;
		}
	}
	if (Entries == 0) { CalendarBox->AddChildToVerticalBox(NewText(TEXT("Nothing planned yet. Ask ASVI to hang out!"), 16, false, true))->SetPadding(FMargin(4.f)); }
}

void UTMPhoneWidget::RebuildGallery()
{
	const UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State) { return; }
	const TArray<FString>& Files = State->CurrentSave->PhotoFiles;
	GalleryCountBlock->SetText(GetGalleryCountText());
	GalleryTextures.Reset();
	for (int32 i = 0; i < GalleryImages.Num(); ++i)
	{
		const int32 FileIndex = Files.Num() - 1 - i;   // newest first
		UTexture2D* Tex = (FileIndex >= 0 && IFileManager::Get().FileExists(*Files[FileIndex])) ? FImageUtils::ImportFileAsTexture2D(Files[FileIndex]) : nullptr;
		if (Tex)
		{
			GalleryTextures.Add(Tex);
			GalleryImages[i]->SetColorAndOpacity(FLinearColor::White);
			GalleryImages[i]->SetBrushFromTexture(Tex, true);
		}
		else
		{
			GalleryImages[i]->SetBrush(FSlateBrush());
			GalleryImages[i]->SetColorAndOpacity(Theme.Panel);
		}
	}
}

void UTMPhoneWidget::RebuildMap()
{
	MapEntries.Reset();
	const UWorld* World = GetWorld();
	const UTMHangoutSubsystem* Hang = World ? World->GetSubsystem<UTMHangoutSubsystem>() : nullptr;
	const TArray<FTMHangoutDestination> Dests = Hang ? Hang->GetDestinations() : TArray<FTMHangoutDestination>();
	if (World)
	{
		for (TActorIterator<ATMDestinationMarker> It(World); It; ++It)
		{
			FText Name = FText::FromName(It->DestinationId);
			for (const FTMHangoutDestination& D : Dests) { if (D.Id == It->DestinationId) { Name = D.Name; } }
			MapEntries.Add({ Name, It->GetActorLocation() });
		}
	}
	MapEntries.Add({ NSLOCTEXT("TMPhone", "Home", "Home (safehouse gate)"), FVector(600.f, -700.f, 0.f) });
	MapEntries.Add({ NSLOCTEXT("TMPhone", "Garage", "Garage (your car)"), FVector(-250.f, 260.f, 0.f) });

	const APawn* Pawn = GetOwningPlayerPawn();
	for (int32 i = 0; i < MapButtons.Num(); ++i)
	{
		const bool bUsed = MapEntries.IsValidIndex(i);
		MapButtons[i]->SetVisibility(bUsed ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bUsed) { continue; }
		const float Metres = Pawn ? FVector::Dist2D(Pawn->GetActorLocation(), MapEntries[i].Location) / 100.f : 0.f;
		MapLabels[i]->SetText(FText::FromString(FString::Printf(TEXT("%s\n%.0f m away"), *MapEntries[i].Name.ToString(), Metres)));
	}
}

void UTMPhoneWidget::RefreshSettingsLabels()
{
	const UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State || !SettingsTamil) { return; }
	SettingsTamil->SetText(FText::FromString(FString::Printf(TEXT("Tamil subtitles: %s"), State->bShowTamilSubtitles ? TEXT("ON") : TEXT("OFF"))));
	SettingsEnglish->SetText(FText::FromString(FString::Printf(TEXT("English subtitles: %s"), State->bShowEnglishSubtitles ? TEXT("ON") : TEXT("OFF"))));
	if (SettingsVoice) { SettingsVoice->SetText(FText::FromString(FString::Printf(TEXT("Voices: %s"), State->bVoiceEnabled ? TEXT("ON") : TEXT("OFF")))); }
	if (SettingsVolume) { SettingsVolume->SetText(FText::FromString(FString::Printf(TEXT("Voice volume: %d%%"), FMath::RoundToInt(State->VoiceVolume * 100.f)))); }
}

// ---------------------------------------------------------------- actions
FText UTMPhoneWidget::GetContactName(int32 Index) const
{
	return Contacts.IsValidIndex(Index) ? NameFor(Contacts[Index].Id) : FText::GetEmpty();
}

bool UTMPhoneWidget::CallContact(FName ContactId)
{
	const bool bKnown = Contacts.ContainsByPredicate([ContactId](const FContact& C) { return C.Id == ContactId; });
	if (!bKnown) { return false; }

	// AJAY calling ASVI: she answers, the phone closes, the hangout menu opens.
	if (PhoneOwner == ETMCharacterId::Ajay && ContactId == TEXT("Asvi"))
	{
		ATMCharacter* Asvi = nullptr;
		for (TActorIterator<ATMCharacter> It(GetWorld()); It; ++It) { if (It->IsHangoutPartner()) { Asvi = *It; break; } }
		ATMPlayerController* PC = Cast<ATMPlayerController>(GetOwningPlayer());
		if (Asvi && PC)
		{
			if (CallStatusBlock) { CallStatusBlock->SetText(FText::FromString(TEXT("Calling ASVI..."))); }
			if (const UTMHangoutSubsystem* Hang = GetWorld()->GetSubsystem<UTMHangoutSubsystem>())
			{
				const FTMHangoutLine A = Hang->GetCallAnswer();
				if (UTMHudWidget* Hud = PC->GetHudWidget()) { Hud->ShowSubtitle(TMNames::Asvi, A.Tamil, A.English, 5.5f); }
			}
			ClosePhone();
			PC->OpenHangoutMenu(Asvi);
			return true;
		}
	}
	if (CallStatusBlock) { CallStatusBlock->SetText(FText::Format(NSLOCTEXT("TMPhone", "NoAnswer", "{0}: no answer."), NameFor(ContactId))); }
	return false;
}

void UTMPhoneWidget::TextContact(FName ContactId)
{
	OpenScreen(ETMPhoneScreen::Messages);
}

FText UTMPhoneWidget::GetCallStatus() const { return CallStatusBlock ? CallStatusBlock->GetText() : FText::GetEmpty(); }

FString UTMPhoneWidget::TakePhoto()
{
	UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State) { return FString(); }
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("TMPhotos"));
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString Path = Dir / FString::Printf(TEXT("Photo_%03d.png"), State->CurrentSave->PhotoFiles.Num() + 1);
	FScreenshotRequest::RequestScreenshot(Path, /*bShowUI*/ false, /*bAddFilenameSuffix*/ false);
	State->AddPhoto(Path);
	// A photo taken near the survey stake counts as a photo of it (Chapter 1, "The Stake").
	if (const APawn* Pawn = GetOwningPlayerPawn())
	{
		for (TActorIterator<ATMSurveyStake> It(GetWorld()); It; ++It)
		{
			if (FVector::Dist(It->GetActorLocation(), Pawn->GetActorLocation()) <= It->PhotoRange) { State->SetStoryFlag(It->PhotoFlag); }
		}
	}
	if (CameraStatusBlock) { CameraStatusBlock->SetText(FText::FromString(FString::Printf(TEXT("Photo saved (%d total)."), State->CurrentSave->PhotoFiles.Num()))); }
	return Path;
}

FText UTMPhoneWidget::GetCameraStatus() const { return CameraStatusBlock ? CameraStatusBlock->GetText() : FText::GetEmpty(); }

FText UTMPhoneWidget::GetGalleryCountText() const
{
	const UTMGameStateSubsystem* State = PhoneStateOf(this);
	const int32 N = State ? State->CurrentSave->PhotoFiles.Num() : 0;
	return FText::FromString(FString::Printf(TEXT("%d photo%s"), N, N == 1 ? TEXT("") : TEXT("s")));
}

bool UTMPhoneWidget::SetWaypointTo(int32 Index)
{
	UTMGameStateSubsystem* State = PhoneStateOf(this);
	if (!State || !MapEntries.IsValidIndex(Index)) { return false; }
	State->SetWaypoint(MapEntries[Index].Name, MapEntries[Index].Location);
	return true;
}

void UTMPhoneWidget::ClearWaypoint()
{
	if (UTMGameStateSubsystem* State = PhoneStateOf(this)) { State->ClearWaypoint(); }
}

void UTMPhoneWidget::ToggleTamilSubtitles()
{
	if (UTMGameStateSubsystem* State = PhoneStateOf(this)) { State->bShowTamilSubtitles = !State->bShowTamilSubtitles; State->SaveSettings(); }
	RefreshSettingsLabels();
}

void UTMPhoneWidget::ToggleEnglishSubtitles()
{
	if (UTMGameStateSubsystem* State = PhoneStateOf(this)) { State->bShowEnglishSubtitles = !State->bShowEnglishSubtitles; State->SaveSettings(); }
	RefreshSettingsLabels();
}

void UTMPhoneWidget::ToggleVoices()
{
	if (UTMGameStateSubsystem* State = PhoneStateOf(this)) { State->bVoiceEnabled = !State->bVoiceEnabled; State->SaveSettings(); }
	RefreshSettingsLabels();
}

void UTMPhoneWidget::CycleVoiceVolume()
{
	if (UTMGameStateSubsystem* State = PhoneStateOf(this))
	{
		const int32 Pct = FMath::RoundToInt(State->VoiceVolume * 100.f);
		State->VoiceVolume = Pct > 75 ? 0.75f : (Pct > 50 ? 0.5f : (Pct > 25 ? 0.25f : 1.0f));
		State->SaveSettings();
	}
	RefreshSettingsLabels();
}

// ---------------------------------------------------------------- read-outs
FText UTMPhoneWidget::GetStatusBarTime() const { return StatusTime ? StatusTime->GetText() : FText::GetEmpty(); }
FText UTMPhoneWidget::GetSettingsVoiceLabel() const { return SettingsVoice ? SettingsVoice->GetText() : FText::GetEmpty(); }
FText UTMPhoneWidget::GetSettingsVolumeLabel() const { return SettingsVolume ? SettingsVolume->GetText() : FText::GetEmpty(); }
FText UTMPhoneWidget::GetSettingsTamilLabel() const { return SettingsTamil ? SettingsTamil->GetText() : FText::GetEmpty(); }
FText UTMPhoneWidget::GetHomeMessagesLabel() const { return MessagesLabel ? MessagesLabel->GetText() : FText::GetEmpty(); }
FText UTMPhoneWidget::GetNotificationsSummary() const { return NotificationsSummaryBlock ? NotificationsSummaryBlock->GetText() : FText::GetEmpty(); }
FText UTMPhoneWidget::GetCalendarSummary() const { return CalendarSummaryBlock ? CalendarSummaryBlock->GetText() : FText::GetEmpty(); }
FText UTMPhoneWidget::GetMusicText() const { return MusicText ? MusicText->GetText() : FText::GetEmpty(); }

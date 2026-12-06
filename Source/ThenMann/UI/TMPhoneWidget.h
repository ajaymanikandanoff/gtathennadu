#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/TMCharacterId.h"
#include "TMPhoneWidget.generated.h"

class UTextBlock;
class UButton;
class UBorder;
class UImage;
class UVerticalBox;
class UWidgetSwitcher;
class UTexture2D;

UENUM(BlueprintType)
enum class ETMPhoneScreen : uint8
{
	Home, Contacts, Messages, Notifications, Calendar, Camera, Gallery, Map, Music, Settings
};

/**
 * In-game smartphone (UMG built in code). Two original looks: AJAY's "Pixel-inspired" phone (light, rounded,
 * blue accent, camera-bar notch) and ASVI's "Realme-inspired" phone (dark, yellow accent, squarer, punch-hole camera).
 * No proprietary artwork or software is copied.
 *
 * Working apps: Contacts + Calls (calling ASVI opens the hangout menu), Messages, Notifications, Calendar,
 * Camera + Gallery (real screenshots), Map (waypoints), Settings (subtitle toggles). Music is a placeholder:
 * there is no audio yet. Call SetOwner() before adding to the viewport.
 */
UCLASS()
class THENMANN_API UTMPhoneWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Chooses the phone model (theme + contact list) and builds the screens. */
	UFUNCTION(BlueprintCallable, Category = "Phone") void SetOwner(ETMCharacterId NewOwner);
	UFUNCTION(BlueprintPure, Category = "Phone") ETMCharacterId GetPhoneOwner() const { return PhoneOwner; }
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetStyleName() const;
	UFUNCTION(BlueprintPure, Category = "Phone") FLinearColor GetAccentColor() const { return Theme.Accent; }
	UFUNCTION(BlueprintPure, Category = "Phone") FLinearColor GetScreenColor() const { return Theme.Screen; }
	/** Updates the status-bar and home-screen clock from the game state (also done every tick). */
	UFUNCTION(BlueprintCallable, Category = "Phone") void RefreshClock();

	UFUNCTION(BlueprintCallable, Category = "Phone") void OpenScreen(ETMPhoneScreen NewScreen);
	UFUNCTION(BlueprintPure, Category = "Phone") ETMPhoneScreen GetCurrentScreen() const { return CurrentScreen; }
	UFUNCTION(BlueprintCallable, Category = "Phone") void GoHome();
	UFUNCTION(BlueprintCallable, Category = "Phone") void GoBackOrClose();
	UFUNCTION(BlueprintCallable, Category = "Phone") void ClosePhone();

	// Contacts and calls
	UFUNCTION(BlueprintPure, Category = "Phone") int32 GetContactCount() const { return Contacts.Num(); }
	UFUNCTION(BlueprintPure, Category = "Phone") FName GetContactId(int32 Index) const { return Contacts.IsValidIndex(Index) ? Contacts[Index].Id : NAME_None; }
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetContactName(int32 Index) const;
	/** Calls someone. Calling ASVI from AJAY's phone closes the phone and opens the hangout menu. Returns true if the call connected. */
	UFUNCTION(BlueprintCallable, Category = "Phone") bool CallContact(FName ContactId);
	UFUNCTION(BlueprintCallable, Category = "Phone") void TextContact(FName ContactId);
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetCallStatus() const;

	// Camera / gallery
	/** Saves a screenshot (without UI) and records it. Returns the path. */
	UFUNCTION(BlueprintCallable, Category = "Phone") FString TakePhoto();
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetCameraStatus() const;
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetGalleryCountText() const;

	// Map
	UFUNCTION(BlueprintPure, Category = "Phone") int32 GetMapEntryCount() const { return MapEntries.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Phone") bool SetWaypointTo(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Phone") void ClearWaypoint();

	// Settings
	UFUNCTION(BlueprintCallable, Category = "Phone") void ToggleTamilSubtitles();
	UFUNCTION(BlueprintCallable, Category = "Phone") void ToggleEnglishSubtitles();
	UFUNCTION(BlueprintCallable, Category = "Phone") void ToggleVoices();
	/** Voice volume steps through 100%, 75%, 50%, 25%, then back to 100%. */
	UFUNCTION(BlueprintCallable, Category = "Phone") void CycleVoiceVolume();
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetSettingsVoiceLabel() const;
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetSettingsVolumeLabel() const;

	// Read-outs (UI text) used by tests and screen readers
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetStatusBarTime() const;
	UFUNCTION(BlueprintPure, Category = "Phone") int32 GetMessageRowCount() const { return MessageRowCount; }
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetSettingsTamilLabel() const;
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetHomeMessagesLabel() const;
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetNotificationsSummary() const;
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetCalendarSummary() const;
	UFUNCTION(BlueprintPure, Category = "Phone") FText GetMusicText() const;

	// Button handlers (dynamic delegates cannot carry arguments)
	UFUNCTION() void OnApp0() { OpenScreen(ETMPhoneScreen::Contacts); }
	UFUNCTION() void OnApp1() { OpenScreen(ETMPhoneScreen::Messages); }
	UFUNCTION() void OnApp2() { OpenScreen(ETMPhoneScreen::Notifications); }
	UFUNCTION() void OnApp3() { OpenScreen(ETMPhoneScreen::Calendar); }
	UFUNCTION() void OnApp4() { OpenScreen(ETMPhoneScreen::Camera); }
	UFUNCTION() void OnApp5() { OpenScreen(ETMPhoneScreen::Gallery); }
	UFUNCTION() void OnApp6() { OpenScreen(ETMPhoneScreen::Map); }
	UFUNCTION() void OnApp7() { OpenScreen(ETMPhoneScreen::Music); }
	UFUNCTION() void OnApp8() { OpenScreen(ETMPhoneScreen::Settings); }
	UFUNCTION() void OnToggleVoices() { ToggleVoices(); }
	UFUNCTION() void OnCycleVolume() { CycleVoiceVolume(); }
	UFUNCTION() void OnBack() { GoBackOrClose(); }
	UFUNCTION() void OnHome() { GoHome(); }
	UFUNCTION() void OnCall0() { CallContactAt(0); }
	UFUNCTION() void OnCall1() { CallContactAt(1); }
	UFUNCTION() void OnCall2() { CallContactAt(2); }
	UFUNCTION() void OnCall3() { CallContactAt(3); }
	UFUNCTION() void OnText0() { TextContactAt(0); }
	UFUNCTION() void OnText1() { TextContactAt(1); }
	UFUNCTION() void OnText2() { TextContactAt(2); }
	UFUNCTION() void OnText3() { TextContactAt(3); }
	UFUNCTION() void OnTakePhoto() { TakePhoto(); }
	UFUNCTION() void OnMap0() { SetWaypointTo(0); }
	UFUNCTION() void OnMap1() { SetWaypointTo(1); }
	UFUNCTION() void OnMap2() { SetWaypointTo(2); }
	UFUNCTION() void OnMap3() { SetWaypointTo(3); }
	UFUNCTION() void OnMap4() { SetWaypointTo(4); }
	UFUNCTION() void OnClearWaypoint() { ClearWaypoint(); }
	UFUNCTION() void OnToggleTamil() { ToggleTamilSubtitles(); }
	UFUNCTION() void OnToggleEnglish() { ToggleEnglishSubtitles(); }

protected:
	struct FTheme
	{
		FLinearColor Body, Screen, Panel, Text, SubText, Accent, AccentText;
		float Corner = 12.f;
	};
	struct FContact { FName Id; };
	struct FMapEntry { FText Name; FVector Location; };

	void BuildUI();
	void CallContactAt(int32 Index) { if (Contacts.IsValidIndex(Index)) { CallContact(Contacts[Index].Id); } }
	void TextContactAt(int32 Index) { if (Contacts.IsValidIndex(Index)) { TextContact(Contacts[Index].Id); } }
	void RefreshScreen(ETMPhoneScreen S);
	void RefreshHomeBadges();
	void RebuildMessages();
	void RebuildNotifications();
	void RebuildCalendar();
	void RebuildGallery();
	void RebuildMap();
	void RefreshSettingsLabels();
	UTextBlock* NewText(const FString& Content, int32 Size, bool bAccent = false, bool bSub = false);
	UButton* NewButton(const FString& Label, int32 Size = 18);
	class UUserWidget* ThisWidget() { return this; }

	FTheme Theme;
	ETMCharacterId PhoneOwner = ETMCharacterId::Ajay;
	ETMPhoneScreen CurrentScreen = ETMPhoneScreen::Home;
	TArray<FContact> Contacts;
	TArray<FMapEntry> MapEntries;
	int32 MessageRowCount = 0;
	bool bBuilt = false;

	UPROPERTY() TObjectPtr<UWidgetSwitcher> Switcher;
	UPROPERTY() TObjectPtr<UTextBlock> StatusTime;
	UPROPERTY() TObjectPtr<UTextBlock> HomeClock;
	UPROPERTY() TObjectPtr<UTextBlock> MessagesLabel;
	UPROPERTY() TObjectPtr<UTextBlock> CallStatusBlock;
	UPROPERTY() TObjectPtr<UVerticalBox> MessagesBox;
	UPROPERTY() TObjectPtr<UVerticalBox> NotificationsBox;
	UPROPERTY() TObjectPtr<UVerticalBox> CalendarBox;
	UPROPERTY() TObjectPtr<UTextBlock> CameraStatusBlock;
	UPROPERTY() TObjectPtr<UTextBlock> GalleryCountBlock;
	UPROPERTY() TArray<TObjectPtr<UImage>> GalleryImages;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> GalleryTextures;
	UPROPERTY() TArray<TObjectPtr<UButton>> MapButtons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> MapLabels;
	UPROPERTY() TObjectPtr<UTextBlock> SettingsTamil;
	UPROPERTY() TObjectPtr<UTextBlock> SettingsEnglish;
	UPROPERTY() TObjectPtr<UTextBlock> SettingsVoice;
	UPROPERTY() TObjectPtr<UTextBlock> SettingsVolume;
	UPROPERTY() TObjectPtr<UTextBlock> MusicText;
	UPROPERTY() TObjectPtr<UTextBlock> NotificationsSummaryBlock;
	UPROPERTY() TObjectPtr<UTextBlock> CalendarSummaryBlock;
};

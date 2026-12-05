#pragma once

#include "CoreMinimal.h"
#include "Interaction/TMInteractable.h"
#include "Core/TMNames.h"
#include "TMInteractables.generated.h"

class UTMWardrobeWidget;

/** Hinged door. Origin = hinge. Panel extends along local +X by Width. Closed blocks, open lets you pass. */
UCLASS()
class THENMANN_API ATMDoor : public ATMInteractable
{
	GENERATED_BODY()

public:
	ATMDoor();

	virtual FText GetPrompt() const override;
	/** An automatic door has no button: it opens by itself as you (or a car) approach. */
	virtual bool CanInteract(const ATMCharacter* Who) const override { return !bAutoOpen; }
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override { TickDoor(DeltaSeconds); }

	/** Sets panel width (cm) and rebuilds the panel transform. */
	UFUNCTION(BlueprintCallable, Category = "Door") void ConfigureDoor(float NewWidth, float NewOpenYaw = 90.f);
	/** Snaps the door open or closed at once (used by tests and map scripts). */
	UFUNCTION(BlueprintCallable, Category = "Door") void SetOpen(bool bNewOpen);
	UFUNCTION(BlueprintPure, Category = "Door") bool IsOpen() const { return bOpen; }
	/** Current swing angle in degrees (0 = closed). */
	UFUNCTION(BlueprintPure, Category = "Door") float GetSwingYaw() const { return CurrentYaw; }
	/** One update: for an automatic door, decide open/close from who is near; then swing towards the target. Runs every tick. */
	UFUNCTION(BlueprintCallable, Category = "Door") void TickDoor(float DeltaSeconds);

	/** Opens by itself when a person or car is within AutoOpenRadius of the panel, and closes CloseDelay seconds after they leave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door") bool bAutoOpen = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door") float AutoOpenRadius = 230.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door") float CloseDelay = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door") float SwingSpeed = 200.f;   // degrees per second

protected:
	virtual void OnInteract(ATMCharacter* Who) override;
	float CurrentYaw = 0.f;
	float TargetYaw = 0.f;
	float IdleTime = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(EditAnywhere, Category = "Door") float Width = 120.f;
	UPROPERTY(EditAnywhere, Category = "Door") float Height = 250.f;
	UPROPERTY(EditAnywhere, Category = "Door") float OpenYaw = 90.f;
	UPROPERTY(VisibleAnywhere, Category = "Door") bool bOpen = false;
};

/** Sofa: sit down (movement locked), interact again to stand. */
UCLASS()
class THENMANN_API ATMSofa : public ATMInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetPrompt() const override;
	virtual bool CanInteract(const ATMCharacter* Who) const override;
	UFUNCTION(BlueprintPure, Category = "Sofa") bool IsOccupied() const { return Sitter != nullptr; }

protected:
	virtual void OnInteract(ATMCharacter* Who) override;

	UPROPERTY(Transient) TObjectPtr<ATMCharacter> Sitter;
};

/** Bed: sleep until 07:00 the next day and autosave. */
UCLASS()
class THENMANN_API ATMBed : public ATMInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetPrompt() const override;

	/** Save slot used for the sleep autosave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bed") int32 AutosaveSlot = 0;

protected:
	virtual void OnInteract(ATMCharacter* Who) override;
};

/** Wardrobe: belongs to one character; cycles that character's top through owned clothing. */
UCLASS()
class THENMANN_API ATMWardrobe : public ATMInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetPrompt() const override;
	virtual bool CanInteract(const ATMCharacter* Who) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wardrobe") ETMCharacterId WardrobeOwner = ETMCharacterId::Ajay;

	/** True while the wardrobe screen opened by this wardrobe is on screen. */
	UFUNCTION(BlueprintPure, Category = "Wardrobe") bool IsUiOpen() const;
	UFUNCTION(BlueprintPure, Category = "Wardrobe") UTMWardrobeWidget* GetActiveWidget() const { return ActiveWidget; }

protected:
	virtual void OnInteract(ATMCharacter* Who) override;

	UPROPERTY(Transient) TObjectPtr<UTMWardrobeWidget> ActiveWidget;
};

/** Television: toggles on/off. */
UCLASS()
class THENMANN_API ATMTelevision : public ATMInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetPrompt() const override;
	UFUNCTION(BlueprintPure, Category = "TV") bool IsOn() const { return bOn; }

protected:
	virtual void OnInteract(ATMCharacter* Who) override;

	UPROPERTY(VisibleAnywhere, Category = "TV") bool bOn = false;
};

/** The counter of Rahmath Begum's tea stall. Interact opens the tea menu (Content/Shop/teashop.json). */
UCLASS()
class THENMANN_API ATMTeaCounter : public ATMInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetPrompt() const override;

protected:
	virtual void OnInteract(ATMCharacter* Who) override;
};

/**
 * Chapter 1 clue: a survey stake planted on Thaluk Mama's field. Examining it plays the scene named SceneId
 * (from Content/Dialogue/chapter1.json), which sets the "Stake_Examined" story flag. Photographing it with the
 * phone camera (within PhotoRange) sets "Photo_Stake".
 */
UCLASS()
class THENMANN_API ATMSurveyStake : public ATMInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetPrompt() const override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission") FName SceneId = TEXT("StakeExamine");
	/** How close (cm) the camera must be for a photo to count as a photo of the stake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission") float PhotoRange = 1500.f;
	/** Story flag set when it is photographed (default: the Chapter 1 stake). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission") FName PhotoFlag = TEXT("Photo_Stake");
	/** Prompt shown near it; empty = "Examine survey stake". The Chapter 2 forged notice board reuses this class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission") FText PromptText;

protected:
	virtual void OnInteract(ATMCharacter* Who) override;
};

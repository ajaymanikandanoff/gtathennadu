#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/TMNames.h"
#include "TMCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class ATMInteractable;
class ATMVehicle;
class UTMOutfitComponent;
class UTMLookComponent;
struct FInputActionValue;

/** Base third-person character (AJAY, ASVI, AFI derive from / configure this). */
UCLASS()
class THENMANN_API ATMCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ATMCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Nearest interactable in front of the character within InteractRange (or null). */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	ATMInteractable* FindInteractable() const;

	virtual void UnPossessed() override;

	/** Nearest free car within reach (any side, since doors are on the sides), or null. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	ATMVehicle* FindVehicle() const;

	/** True for a non-player ASVI who can be asked to hang out. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsHangoutPartner() const;

	/** Nearest hangout partner within talking distance, or null. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	ATMCharacter* FindCompanion() const;

	/** Set for story NPCs you can talk to (Rahmath, Sheru, Mama...). Dialogue comes from Content/Dialogue/chapter1.json. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character") FName NpcId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character") FText NpcName;
	/** True while hidden or sitting in a car (seated people are visible but cannot be talked to or asked to hang out). */
	UFUNCTION(BlueprintPure, Category = "Interaction") bool IsOffstage() const;
	UFUNCTION(BlueprintPure, Category = "Interaction") bool IsTalkNpc() const { return !NpcId.IsNone() && !IsPlayerControlled() && !IsOffstage(); }
	/** Nearest story NPC within talking distance, or null. */
	UFUNCTION(BlueprintCallable, Category = "Interaction") ATMCharacter* FindTalker() const;

	/** Text for whatever Interact would do right now (door, sofa, car...), or empty. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	FText GetInteractionPrompt() const;

	/** Uses the locked interactable (e.g. the sofa you are sitting on) or the one in front. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	bool TryInteract();

	/** Set by interactables that hold the character (sofa). Interact key goes to it first. */
	UPROPERTY(BlueprintReadWrite, Category = "Interaction")
	TObjectPtr<ATMInteractable> LockedInteractable;

	/** What the HUD prompt should refer to right now. */
	UPROPERTY(BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<ATMInteractable> FocusedInteractable;

	UPROPERTY(EditAnywhere, Category = "Interaction")
	float InteractRange = 180.f;

	/** Which story character this pawn represents. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	ETMCharacterId CharacterId = ETMCharacterId::Ajay;

	UFUNCTION(BlueprintPure, Category = "Character")
	FText GetCharacterDisplayName() const;

	/** ASVI's height relative to AJAY (1.0 = same). */
	static constexpr float AsviHeightScale = 0.92f;

	/** Picks this character's body, material and animation. Called at BeginPlay; safe to call again. */
	UFUNCTION(BlueprintCallable, Category = "Character")
	void ApplyCharacterLook();

	/** Changes who this pawn is (AJAY/ASVI/AFI) and refreshes the look. */
	UFUNCTION(BlueprintCallable, Category = "Character")
	void SetCharacterId(ETMCharacterId NewId);

	/** The garments this character wears (saved wardrobe outfit). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character") TObjectPtr<UTMOutfitComponent> Outfit;
	/** Skin colour, eyes, nose, mouth, hair and beard on the mannequin bodies (not the hero models). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character") TObjectPtr<UTMLookComponent> FaceLook;

	/** True when AJAY / ASVI are drawn with the photo-based hero models (Content/Characters/Heroes, local-only assets). The mannequins are used when
	 *  the assets are missing, for story NPCs, for AFI, and always when bForceMannequins is set (the self-tests that were written for the mannequins). */
	UFUNCTION(BlueprintPure, Category = "Character") bool IsHeroModel() const { return bHeroModel; }
	static bool bForceMannequins;
	/** Yaw of the hero mesh inside the capsule (the Blender files face -Y; checked in the tour screenshots). */
	static constexpr float HeroMeshYaw = -90.f;

	/** Name of the skeletal mesh asset currently shown (for tests/logging). */
	UFUNCTION(BlueprintPure, Category = "Character")
	FString GetBodyMeshName() const;

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void InteractPressed();
	void PhonePressed();
	void MapPressed();
	void SprintStarted();
	void SprintStopped();

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float WalkSpeed = 250.f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float SprintSpeed = 550.f;

private:
	bool TryApplyHeroLook();
	bool bHeroModel = false;
	void BuildInputAssets();

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PhoneAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MapAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DefaultMapping;
};

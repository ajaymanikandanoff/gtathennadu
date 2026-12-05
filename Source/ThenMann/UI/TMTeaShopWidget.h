#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TMTeaShopWidget.generated.h"

class UTextBlock;
class UButton;

/**
 * Rahmath Begum's tea stall menu (UMG, built in code). Items and prices come from Content/Shop/teashop.json.
 * Buying costs money and moves the clock forward; "Treat ASVI" (when she is nearby) costs more and raises
 * friendship and trust with her, once per day.
 */
UCLASS()
class THENMANN_API UTMTeaShopWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	UFUNCTION(BlueprintPure, Category = "TeaShop") int32 GetItemCount() const { return Items.Num(); }
	UFUNCTION(BlueprintPure, Category = "TeaShop") FName GetItemId(int32 Index) const { return Items.IsValidIndex(Index) ? Items[Index].Id : NAME_None; }
	UFUNCTION(BlueprintPure, Category = "TeaShop") int32 GetItemPrice(int32 Index) const { return Items.IsValidIndex(Index) ? Items[Index].Price : 0; }
	UFUNCTION(BlueprintPure, Category = "TeaShop") FText GetItemLabel(int32 Index) const;
	UFUNCTION(BlueprintPure, Category = "TeaShop") FText GetItemTamil(int32 Index) const;
	UFUNCTION(BlueprintPure, Category = "TeaShop") FText GetShopName() const;
	UFUNCTION(BlueprintPure, Category = "TeaShop") FText GetMoneyText() const;
	UFUNCTION(BlueprintPure, Category = "TeaShop") FText GetStatusText() const;
	UFUNCTION(BlueprintPure, Category = "TeaShop") FText GetTreatLabel() const;
	UFUNCTION(BlueprintPure, Category = "TeaShop") bool WasMenuLoaded() const { return Items.Num() > 0; }

	/** Buys one item for AJAY. False (with a message) if unknown or too expensive. */
	UFUNCTION(BlueprintCallable, Category = "TeaShop") bool BuyItem(FName ItemId);
	/** Pays for ASVI's tea. False (with a message) if she is not close, already treated today, or money is short. */
	UFUNCTION(BlueprintCallable, Category = "TeaShop") bool TreatAsvi();
	UFUNCTION(BlueprintCallable, Category = "TeaShop") void CloseShop();

	UFUNCTION() void OnItem0() { BuyAt(0); }
	UFUNCTION() void OnItem1() { BuyAt(1); }
	UFUNCTION() void OnItem2() { BuyAt(2); }
	UFUNCTION() void OnItem3() { BuyAt(3); }
	UFUNCTION() void OnItem4() { BuyAt(4); }
	UFUNCTION() void OnItem5() { BuyAt(5); }
	UFUNCTION() void OnTreat() { TreatAsvi(); }
	UFUNCTION() void OnClose() { CloseShop(); }

protected:
	struct FItem { FName Id; FString Name; FString Tamil; int32 Price = 0; int32 Minutes = 15; };
	void LoadMenu();
	void BuyAt(int32 Index) { if (Items.IsValidIndex(Index)) { BuyItem(Items[Index].Id); } }
	void SetStatus(const FString& S);
	void RefreshMoney();
	void SpendTime(int32 Minutes);

	static constexpr int32 MaxItems = 6;
	TArray<FItem> Items;
	FString ShopName = TEXT("Tea Stall");
	int32 TreatPrice = 20, TreatFriendship = 3, TreatTrust = 1, TreatFamiliarity = 2;
	float TreatMaxDistance = 1800.f;
	FText AsviTamil, AsviEnglish;

	UPROPERTY() TObjectPtr<UTextBlock> TitleBlock;
	UPROPERTY() TObjectPtr<UTextBlock> MoneyBlock;
	UPROPERTY() TObjectPtr<UTextBlock> StatusBlock;
	UPROPERTY() TObjectPtr<UTextBlock> TreatLabelBlock;
	UPROPERTY() TObjectPtr<UButton> TreatButton;
	UPROPERTY() TArray<TObjectPtr<UButton>> ItemButtons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ItemLabels;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ItemTamilLabels;
};

#include "Characters/TMOutfitComponent.h"

#include "Characters/TMCharacter.h"
#include "Characters/TMNpcLook.h"
#include "Characters/TMWardrobeCatalog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SaveSystem/TMGameStateSubsystem.h"

UTMOutfitComponent::UTMOutfitComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
}

void UTMOutfitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Refresh();
}

void UTMOutfitComponent::Refresh()
{
	const ATMCharacter* C = Cast<ATMCharacter>(GetOwner());
	if (!C || C->IsHeroModel()) { return; }   // the hero models have their clothes built in
	const USkeletalMeshComponent* Body = C->GetMesh();
	if (!C->NpcId.IsNone())
	{
		// story NPCs wear what TMNpcLook says (garment shape + colour per person), not the saved wardrobe
		if (!Body || !Body->GetSkeletalMeshAsset()) { return; }
		const bool bMaleNpc = !Body->GetSkeletalMeshAsset()->GetName().Contains(TEXT("Quinn"));
		const FTMNpcLook L = TMNpcLooks::Make(C->NpcId, C->CharacterId, !bMaleNpc);
		const TTuple<const TCHAR*, FName, FLinearColor> Parts[] = { MakeTuple(TEXT("Top"), L.TopGarment, L.TopColour), MakeTuple(TEXT("Bottom"), L.BottomGarment, L.BottomColour), MakeTuple(TEXT("Shoes"), FName("Shoes"), L.ShoeColour) };
		for (const auto& P : Parts)
		{
			FTMClothingDef D; D.Id = FName(*FString::Printf(TEXT("Npc_%s_%s"), *C->NpcId.ToString(), P.Get<0>())); D.Garment = P.Get<1>(); D.ColorA = P.Get<2>();
			ApplyDef(FName(P.Get<0>()), D.Id, &D, -1, bMaleNpc);
		}
		return;
	}
	const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UTMGameStateSubsystem* State = GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	if (!Body || !Body->GetSkeletalMeshAsset() || !State || !State->CurrentSave) { return; }

	const FTMOutfit O = State->GetCurrentOutfit(C->CharacterId);
	const bool bMale = (C->CharacterId == ETMCharacterId::Ajay);
	ApplySlot(TEXT("Top"), O.Top, O.TopColor, bMale);
	ApplySlot(TEXT("Bottom"), O.Bottom, O.BottomColor, bMale);
	ApplySlot(TEXT("Shoes"), O.Shoes, O.ShoesColor, bMale);
}

void UTMOutfitComponent::ApplySlot(const FName Slot, FName Item, int32 Colour, bool bMale)
{
	ApplyDef(Slot, Item, Item.IsNone() ? nullptr : TMWardrobe::FindClothing(Item), Colour, bMale);
}

void UTMOutfitComponent::ApplyDef(const FName Slot, FName Item, const FTMClothingDef* Def, int32 Colour, bool bMale)
{
	FWorn* Cur = Worn.Find(Slot);
	const FName WantedItem = Def ? Item : NAME_None;
	if (Cur && Cur->Item == WantedItem && Cur->Colour == Colour && Cur->bMale == bMale) { return; }

	ATMCharacter* C = Cast<ATMCharacter>(GetOwner());
	USkeletalMeshComponent* Body = C ? C->GetMesh() : nullptr;
	if (!Body) { return; }

	TObjectPtr<USkeletalMeshComponent>* Existing = Comps.Find(Slot);
	if (!Def)
	{
		if (Existing && *Existing) { (*Existing)->SetVisibility(false, true); }
		FWorn W; W.Colour = Colour; W.bMale = bMale; Worn.Add(Slot, W);
		return;
	}

	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *TMWardrobe::GarmentMeshPath(Def->Garment, bMale));
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: garment mesh missing for %s (%s)"), *Item.ToString(), *TMWardrobe::GarmentMeshPath(Def->Garment, bMale));
		FWorn W; W.Item = Item; W.Colour = Colour; W.bMale = bMale; Worn.Add(Slot, W);
		if (Existing && *Existing) { (*Existing)->SetVisibility(false, true); }
		return;
	}

	USkeletalMeshComponent* Piece = Existing ? Existing->Get() : nullptr;
	if (!Piece)
	{
		Piece = NewObject<USkeletalMeshComponent>(C, *FString::Printf(TEXT("Outfit_%s"), *Slot.ToString()));
		Piece->SetupAttachment(Body);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->RegisterComponent();
		Comps.Add(Slot, Piece);
	}
	Piece->SetSkeletalMesh(Mesh);
	Piece->SetRelativeTransform(FTransform::Identity);
	Piece->SetLeaderPoseComponent(Body);
	Piece->SetVisibility(true, true);

	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Wardrobe/Materials/M_Garment.M_Garment"));
	if (Master)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Master, this);
		const FLinearColor A = Colour >= 0 ? TMWardrobe::PaletteColor(Colour) : Def->ColorA;
		Mid->SetVectorParameterValue(TEXT("ColorA"), A);
		Mid->SetVectorParameterValue(TEXT("ColorB"), Def->ColorB);
		Mid->SetScalarParameterValue(TEXT("Pattern"), Def->Pattern);
		Mid->SetScalarParameterValue(TEXT("Scale"), Def->Scale);
		for (int32 i = 0; i < Piece->GetNumMaterials(); ++i) { Piece->SetMaterial(i, Mid); }
		Mids.Add(Slot, Mid);
	}

	FWorn W; W.Item = Item; W.Colour = Colour; W.bMale = bMale; Worn.Add(Slot, W);
}

USkeletalMeshComponent* UTMOutfitComponent::GetPiece(FName Slot) const
{
	const TObjectPtr<USkeletalMeshComponent>* P = Comps.Find(Slot);
	return P ? P->Get() : nullptr;
}

FString UTMOutfitComponent::GetPieceMeshName(FName Slot) const
{
	const USkeletalMeshComponent* P = GetPiece(Slot);
	return (P && P->IsVisible() && P->GetSkeletalMeshAsset()) ? P->GetSkeletalMeshAsset()->GetName() : FString();
}

FLinearColor UTMOutfitComponent::GetPieceColor(FName Slot) const
{
	const TObjectPtr<UMaterialInstanceDynamic>* M = Mids.Find(Slot);
	FLinearColor Out = FLinearColor::Black;
	if (M && *M) { (*M)->GetVectorParameterValue(TEXT("ColorA"), Out); }
	return Out;
}

bool UTMOutfitComponent::IsWearing(FName Slot) const { return !GetPieceMeshName(Slot).IsEmpty(); }

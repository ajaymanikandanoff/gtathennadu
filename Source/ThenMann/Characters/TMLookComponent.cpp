#include "Characters/TMLookComponent.h"

#include "Characters/TMCharacter.h"
#include "Characters/TMNpcLook.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

namespace
{
}

UTMLookComponent::UTMLookComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
}

void UTMLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Refresh();
}

bool UTMLookComponent::HasPart(FName Name) const { return ByName.Contains(Name); }

void UTMLookComponent::Clear()
{
	for (UStaticMeshComponent* P : Parts) { if (P) { P->DestroyComponent(); } }
	Parts.Reset(); ByName.Reset(); Mids.Reset();
}

UStaticMeshComponent* UTMLookComponent::AddPart(FName Name, bool bCube, FVector Offset, FVector Radii, const FLinearColor& Colour, FRotator Rot)
{
	ATMCharacter* C = Cast<ATMCharacter>(GetOwner());
	USkeletalMeshComponent* Body = C ? C->GetMesh() : nullptr;
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, bCube ? TEXT("/Engine/BasicShapes/Cube.Cube") : TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Body || !Shape || !Base) { return nullptr; }

	UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(C, *FString::Printf(TEXT("Look_%s"), *Name.ToString()));
	P->SetStaticMesh(Shape);
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetGenerateOverlapEvents(false);
	P->SetCastShadow(false);
	P->bReceivesDecals = false;
	P->SetupAttachment(Body, FName("head"));
	P->RegisterComponent();
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
	M->SetVectorParameterValue(TEXT("Color"), Colour);
	P->SetMaterial(0, M);
	Mids.Add(M);

	// head space (forward, right, up) -> mesh component space: the mannequin faces +Y there and its right hand is -X (the mesh is yawed -90 on the actor)
	const FVector CompPos = HeadCentre + FVector(-Offset.Y, Offset.X, Offset.Z);
	const FQuat CompRot = FQuat(FRotator(0.f, 90.f, 0.f)) * Rot.Quaternion();
	const FTransform Want(CompRot, CompPos, Radii / 50.f);
	P->SetRelativeTransform(Want.GetRelativeTransform(HeadRef));
	Parts.Add(P); ByName.Add(Name, P);
	return P;
}

void UTMLookComponent::Refresh()
{
	ATMCharacter* C = Cast<ATMCharacter>(GetOwner());
	if (!C) { return; }
	if (C->IsHeroModel()) { if (Parts.Num()) { Clear(); BuiltFor.Reset(); } return; }
	USkeletalMeshComponent* Body = C->GetMesh();
	USkeletalMesh* Sk = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!Sk) { return; }
	const FString MeshName = Sk->GetName();
	const bool bFemale = MeshName.Contains(TEXT("Quinn"));
	if (!bFemale && !MeshName.Contains(TEXT("Manny"))) { return; }                // only the mannequin bodies
	if (BuiltFor.Get() == Sk && BuiltId == uint8(C->CharacterId) && BuiltNpc == C->NpcId && Parts.Num() > 0)
	{
		// something else (ApplyCharacterLook) may have put the mannequin material back: keep the skin on
		if (SkinMidPtr && Body->GetNumMaterials() > 0 && Body->GetMaterial(0) != SkinMidPtr) { for (int32 i = 0; i < Body->GetNumMaterials(); ++i) { Body->SetMaterial(i, SkinMidPtr); } }
		return;
	}

	Clear();
	const FReferenceSkeleton& RS = Sk->GetRefSkeleton();
	const int32 HeadIdx = RS.FindBoneIndex(FName("head"));
	if (HeadIdx == INDEX_NONE) { return; }
	HeadRef = FTransform::Identity;
	for (int32 i = HeadIdx; i != INDEX_NONE; i = RS.GetParentIndex(i)) { HeadRef = HeadRef * RS.GetRefBonePose()[i]; }
	HeadCentre = HeadRef.GetLocation() + HeadRef.GetRotation().RotateVector(FVector(4.78f, 2.47f, 0.f));   // centre of the head capsule in the mannequin's physics asset (the head is about 27 cm tall, 21 cm deep)

	const FTMNpcLook L = TMNpcLooks::Make(C->NpcId, C->CharacterId, bFemale);
	Skin = L.Skin;

	// the whole mannequin body takes the skin colour (the garments are separate pieces on top)
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Characters/Materials/M_NpcSkin.M_NpcSkin")))
	{
		UMaterialInstanceDynamic* SkinMid = UMaterialInstanceDynamic::Create(Base, this);
		SkinMid->SetVectorParameterValue(TEXT("Color"), L.Skin);
		Mids.Add(SkinMid);
		SkinMidPtr = SkinMid;
		for (int32 i = 0; i < Body->GetNumMaterials(); ++i) { Body->SetMaterial(i, SkinMid); }
	}

	const FLinearColor White(0.82f, 0.80f, 0.76f);
	const FLinearColor Dark = L.Hair;
	// ears
	AddPart("EarL", false, FVector(-0.5f, -7.6f, -0.5f), FVector(1.0f, 1.2f, 2.3f), L.Skin);
	AddPart("EarR", false, FVector(-0.5f, 7.6f, -0.5f), FVector(1.0f, 1.2f, 2.3f), L.Skin);
	// eyes: white, then the iris on top of it
	for (int s = -1; s <= 1; s += 2)
	{
		const FString Side = s < 0 ? TEXT("L") : TEXT("R");
		AddPart(*(FString("EyeWhite") + Side), false, FVector(10.3f, 3.3f * s, 3.0f), FVector(0.85f, 1.1f, 0.85f), White);
		AddPart(*(FString("Iris") + Side), false, FVector(11.0f, 3.3f * s, 3.0f), FVector(0.4f, 0.62f, 0.62f), L.Eye);
		AddPart(*(FString("Brow") + Side), true, FVector(10.4f, 3.4f * s, 5.7f), FVector(0.45f, bFemale ? 2.0f : 2.3f, bFemale ? 0.3f : 0.45f), Dark, FRotator(0.f, 0.f, 9.f * s));
	}
	// nose and mouth
	AddPart("Nose", false, FVector(11.4f, 0.f, -1.0f), FVector(1.6f, 1.1f, 2.1f), L.Skin);
	AddPart("LipUpper", false, FVector(10.6f, 0.f, -5.3f), FVector(0.9f, 2.6f, 0.55f), L.Lip);
	AddPart("LipLower", false, FVector(10.4f, 0.f, -6.3f), FVector(0.9f, 2.2f, 0.65f), L.Lip);
	if (L.bBindi) { AddPart("Bindi", false, FVector(11.2f, 0.f, 4.4f), FVector(0.3f, 0.5f, 0.5f), FLinearColor(0.35f, 0.01f, 0.01f)); }

	// hair
	auto Crown = [&](float Up, float Height) { AddPart("HairCrown", false, FVector(-2.5f, 0.f, Up), FVector(10.4f, 8.8f, Height), L.Hair); };
	auto Back = [&](float Depth) { AddPart("HairBack", false, FVector(-6.0f, 0.f, 3.5f), FVector(Depth, 8.4f, 9.5f), L.Hair); };
	switch (L.HairStyle)
	{
	case 1:  // short crop
		Crown(8.2f, 5.8f); Back(7.0f);
		break;
	case 2:  // side-parted, with a small quiff
		Crown(8.2f, 6.0f); Back(7.0f);
		AddPart("HairQuiff", false, FVector(5.5f, 0.5f, 13.2f), FVector(5.2f, 6.2f, 2.5f), L.Hair, FRotator(-10.f, 0.f, 0.f));
		break;
	case 3:  // long and loose
		Crown(8.2f, 6.0f); Back(7.2f);
		AddPart("HairFringe", false, FVector(7.0f, 0.f, 10.6f), FVector(3.4f, 7.0f, 1.8f), L.Hair);
		AddPart("HairLong", false, FVector(-9.5f, 0.f, -8.0f), FVector(3.6f, 8.0f, 16.f), L.Hair);
		break;
	case 4:  // bun at the back
		Crown(8.2f, 6.0f); Back(7.2f);
		AddPart("HairFringe", false, FVector(7.0f, 0.f, 10.6f), FVector(3.4f, 7.0f, 1.8f), L.Hair);
		AddPart("HairBun", false, FVector(-11.0f, 0.f, 7.0f), FVector(4.4f, 4.4f, 4.4f), L.Hair);
		break;
	case 5:  // receding: grey at the sides and back, bare on top
		Back(6.5f);
		AddPart("HairSideL", false, FVector(-1.5f, -7.6f, 4.5f), FVector(3.2f, 1.3f, 4.2f), L.Hair);
		AddPart("HairSideR", false, FVector(-1.5f, 7.6f, 4.5f), FVector(3.2f, 1.3f, 4.2f), L.Hair);
		break;
	default: break;   // bald
	}

	// moustache / beard
	const FLinearColor BeardCol = L.Beard == 3 ? FMath::Lerp(L.Skin, L.Hair, 0.55f) : L.Hair;
	if (L.Beard == 1 || L.Beard == 2 || L.Beard == 3) { AddPart("Moustache", false, FVector(11.0f, 0.f, -3.4f), FVector(1.0f, 3.2f, 0.8f), BeardCol); }
	if (L.Beard == 2 || L.Beard == 3)
	{
		AddPart("Beard", false, FVector(7.5f, 0.f, -9.5f), FVector(4.4f, 6.2f, 4.0f), BeardCol);
		AddPart("SideburnL", false, FVector(2.0f, -7.4f, -3.5f), FVector(2.4f, 1.2f, 5.0f), BeardCol);
		AddPart("SideburnR", false, FVector(2.0f, 7.4f, -3.5f), FVector(2.4f, 1.2f, 5.0f), BeardCol);
	}

	BuiltFor = Sk; BuiltId = uint8(C->CharacterId); BuiltNpc = C->NpcId;
}

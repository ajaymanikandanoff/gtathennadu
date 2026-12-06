#include "Characters/TMLookComponent.h"

#include "Characters/TMCharacter.h"
#include "Characters/TMNpcLook.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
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
	PrimaryComponentTick.TickInterval = 0.f;                 // every frame: the eyes animate; the (heavy) look check below is throttled to 4 times a second
}

void UTMLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Accum += DeltaTime;
	if (Accum >= 0.25f || Parts.Num() == 0) { Accum = 0.f; Refresh(); }
	if (Lids.Num() == 0) { return; }
	const AActor* O = GetOwner();
	if (!O || !O->WasRecentlyRendered(0.5f)) { return; }       // nobody sees this face: no need to animate it

	NextBlink -= DeltaTime;
	if (BlinkClock < 0.f && NextBlink <= 0.f) { BlinkClock = 0.f; }
	if (BlinkClock >= 0.f)
	{
		BlinkClock += DeltaTime;
		Closure = BlinkClock < 0.07f ? BlinkClock / 0.07f : FMath::Max(0.f, 1.f - (BlinkClock - 0.07f) / 0.10f);   // 70 ms down, 100 ms up
		if (BlinkClock > 0.17f) { BlinkClock = -1.f; Closure = 0.f; NextBlink = FMath::FRandRange(2.5f, 6.5f); }
	}
	const FVector2D Want = WantedGaze(DeltaTime);
	GazeNow.X = FMath::FInterpTo(GazeNow.X, Want.X, DeltaTime, 12.f);
	GazeNow.Y = FMath::FInterpTo(GazeNow.Y, Want.Y, DeltaTime, 12.f);
	ApplyEyes();
}

void UTMLookComponent::SetEyelidClosure(float C) { Closure = FMath::Clamp(C, 0.f, 1.f); ApplyEyes(); }

void UTMLookComponent::ApplyEyes()
{
	for (const FAnimPart& A : Lids) { if (A.Part.IsValid()) { Place(A.Part.Get(), FMath::Lerp(A.Open, A.Shut, Closure), A.Radii, FRotator::ZeroRotator); } }
	for (const FAnimPart& A : Irises)
	{
		if (A.Part.IsValid())
		{
			const float Turn = FMath::Min(1.f, FMath::Abs(GazeNow.X) + FMath::Abs(GazeNow.Y));
			Place(A.Part.Get(), A.Open + FVector(-0.25f * Turn, GazeNow.X, GazeNow.Y), A.Radii, FRotator::ZeroRotator);
		}
	}
}

FVector2D UTMLookComponent::WantedGaze(float DeltaTime)
{
	NextGlance -= DeltaTime;
	if (NextGlance <= 0.f) { GazeIdle = FVector2D(FMath::FRandRange(-0.3f, 0.3f), FMath::FRandRange(-0.12f, 0.12f)); NextGlance = FMath::FRandRange(0.8f, 3.2f); }
	ATMCharacter* C = Cast<ATMCharacter>(GetOwner());
	USkeletalMeshComponent* Body = C ? C->GetMesh() : nullptr;
	const APawn* P = Body ? UGameplayStatics::GetPlayerPawn(this, 0) : nullptr;
	if (P && P != C && FVector::DistSquared(P->GetActorLocation(), C->GetActorLocation()) < FMath::Square(600.f))
	{
		// the player's eye position in head space (forward, right, up), through the head bone and the reference pose it was built from
		const FTransform BT = Body->GetSocketTransform(FName("head"), RTS_World);
		const FVector Origin = HeadRef.InverseTransformPosition(HeadCentre);
		const FVector Local = BT.InverseTransformPosition(P->GetPawnViewLocation()) - Origin;
		const FVector TC = HeadRef.GetRotation().RotateVector(Local);
		const float F = TC.Y, R = -TC.X, U = TC.Z;
		if (F > 0.2f * TC.Size())
		{
			const float Yaw = FMath::Clamp(FMath::Atan2(R, F), -0.7f, 0.7f);
			const float Pitch = FMath::Clamp(FMath::Atan2(U, FMath::Sqrt(F * F + R * R)), -0.4f, 0.4f);
			return FVector2D(FMath::Sin(Yaw) * 0.5f, FMath::Sin(Pitch) * 0.4f);
		}
	}
	return GazeIdle;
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

	Place(P, Offset, Radii, Rot);
	Parts.Add(P); ByName.Add(Name, P);
	return P;
}

void UTMLookComponent::Place(UStaticMeshComponent* P, FVector Offset, FVector Radii, FRotator Rot)
{
	// head space (forward, right, up) -> mesh component space: the mannequin faces +Y there and its right hand is -X (the mesh is yawed -90 on the actor)
	const FVector CompPos = HeadCentre + FVector(-Offset.Y, Offset.X, Offset.Z);
	const FQuat CompRot = FQuat(FRotator(0.f, 90.f, 0.f)) * Rot.Quaternion();
	const FTransform Want(CompRot, CompPos, Radii / 50.f);
	P->SetRelativeTransform(Want.GetRelativeTransform(HeadRef));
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
	Lids.Reset(); Irises.Reset(); Closure = 0.f; BlinkClock = -1.f; GazeNow = FVector2D::ZeroVector;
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
	const FLinearColor SocketCol = L.Skin * 0.80f;
	const float EyeY = 3.3f, EyeZ = 3.0f, EyeF = 10.3f;
	for (int s = -1; s <= 1; s += 2)
	{
		const FString Side = s < 0 ? TEXT("L") : TEXT("R");
		auto Anim = [&](TArray<FAnimPart>& Into, UStaticMeshComponent* P, FVector Open, FVector Shut, FVector Radii) { FAnimPart A; A.Part = P; A.Open = Open; A.Shut = Shut; A.Radii = Radii; Into.Add(A); };
		// a darker ring of skin round the eye (the eye socket), the eyeball with its iris and pupil, then lids of skin over it
		AddPart(*(FString("Socket") + Side), false, FVector(EyeF - 0.4f, EyeY * s, EyeZ), FVector(0.7f, 1.7f, 1.3f), SocketCol);
		AddPart(*(FString("EyeWhite") + Side), false, FVector(EyeF, EyeY * s, EyeZ), FVector(0.8f, 1.15f, 0.78f), White);
		{
			const FVector IrisAt(EyeF + 0.62f, EyeY * s, EyeZ), IrisR(0.35f, 0.62f, 0.62f);
			Anim(Irises, AddPart(*(FString("Iris") + Side), false, IrisAt, IrisR, L.Eye), IrisAt, IrisAt, IrisR);
			const FVector PupilAt(EyeF + 0.92f, EyeY * s, EyeZ), PupilR(0.12f, 0.27f, 0.27f);
			Anim(Irises, AddPart(*(FString("Pupil") + Side), false, PupilAt, PupilR, FLinearColor(0.01f, 0.01f, 0.01f)), PupilAt, PupilAt, PupilR);
		}
		{
			const FVector LidR(1.0f, 1.35f, 0.95f);
			const FVector Open(EyeF + 0.1f, EyeY * s, EyeZ + 1.42f), Shut(EyeF + 0.1f, EyeY * s, EyeZ + 0.12f);
			Anim(Lids, AddPart(*(FString("LidUpper") + Side), false, Open, LidR, L.Skin), Open, Shut, LidR);
			AddPart(*(FString("LidLower") + Side), false, FVector(EyeF + 0.05f, EyeY * s, EyeZ - 1.02f), FVector(0.95f, 1.3f, 0.5f), L.Skin);
		}
		// brows: an inner and an outer piece so they arch
		const float BrowH = bFemale ? 0.28f : 0.40f;
		AddPart(*(FString("Brow") + Side), true, FVector(10.3f, 2.4f * s, 5.7f), FVector(0.45f, 1.5f, BrowH), Dark, FRotator(0.f, 0.f, 2.f * s));
		AddPart(*(FString("BrowOuter") + Side), true, FVector(10.1f, 4.4f * s, 6.0f), FVector(0.45f, 1.2f, BrowH * 0.85f), Dark, FRotator(0.f, 0.f, -6.f * s));
	}
	// nose: bridge, tip, nostril wings, and the dark nostrils under the tip
	AddPart("NoseBridge", false, FVector(10.5f, 0.f, 0.8f), FVector(0.9f, 0.8f, 2.0f), L.Skin);
	AddPart("Nose", false, FVector(11.6f, 0.f, -1.8f), FVector(1.25f, 1.0f, 1.1f), L.Skin);
	AddPart("NoseWingL", false, FVector(11.0f, -1.05f, -2.2f), FVector(0.9f, 0.75f, 0.9f), L.Skin);
	AddPart("NoseWingR", false, FVector(11.0f, 1.05f, -2.2f), FVector(0.9f, 0.75f, 0.9f), L.Skin);
	AddPart("NostrilL", false, FVector(11.9f, -0.5f, -2.85f), FVector(0.35f, 0.3f, 0.2f), FLinearColor(0.02f, 0.01f, 0.01f));
	AddPart("NostrilR", false, FVector(11.9f, 0.5f, -2.85f), FVector(0.35f, 0.3f, 0.2f), FLinearColor(0.02f, 0.01f, 0.01f));
	// mouth: two lips with a dark line between them
	AddPart("LipUpper", false, FVector(10.6f, 0.f, -5.3f), FVector(0.75f, 2.3f, 0.4f), L.Lip);
	AddPart("LipLower", false, FVector(10.4f, 0.f, -6.3f), FVector(0.75f, 1.9f, 0.5f), L.Lip);
	AddPart("MouthLine", true, FVector(11.2f, 0.f, -5.78f), FVector(0.2f, 2.3f, 0.09f), L.Lip * 0.25f);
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

#include "Characters/TMAmbientNpc.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSingleNodeInstance.h"

ATMAmbientNpc::ATMAmbientNpc()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Mesh->SetCullDistance(60000.f);
}

void ATMAmbientNpc::BeginPlay()
{
	Super::BeginPlay();
	Setup();
}

bool ATMAmbientNpc::HasMesh() const { return Mesh && Mesh->GetSkeletalMeshAsset() != nullptr; }
bool ATMAmbientNpc::IsAnimating() const { return Mesh && Mesh->GetSingleNodeInstance() != nullptr && Mesh->IsPlaying(); }

void ATMAmbientNpc::Setup()
{
	if (bSetUp) { return; }
	const FString Base = FString::Printf(TEXT("/Game/Imported/People/%s/%s/SkeletalMeshes/"), *Body, *Body);
	USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("%s%s.%s"), *Base, *Body, *Body));
	if (!Skel)
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: ambient NPC body %s not found"), *Body);
		return;
	}
	bSetUp = true;
	Mesh->SetSkeletalMesh(Skel);
	// the imported people are about 1.7 m tall with their feet at the origin; the actor sits on the ground
	Mesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	const TCHAR* Suffix = PoseKind == 1 ? TEXT("sentar") : PoseKind == 2 ? TEXT("andar") : TEXT("parado");
	UAnimSequence* Anim = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s%s%s.%s%s"), *Base, *Body, Suffix, *Body, Suffix));
	if (Anim)
	{
		Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Mesh->PlayAnimation(Anim, true);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: ambient NPC animation %s%s not found"), *Body, Suffix);
	}
	A = GetActorLocation();
	B = WalkTo.IsNearlyZero() ? A : WalkTo;
}

void ATMAmbientNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (PoseKind != 2 || (B - A).IsNearlyZero()) { return; }
	const FVector Target = bToB ? B : A;
	FVector To = Target - GetActorLocation();
	To.Z = 0.f;
	const float Dist = To.Size();
	if (Dist < 30.f) { bToB = !bToB; return; }
	const FVector Dir = To / Dist;
	SetActorLocation(GetActorLocation() + Dir * FMath::Min(Dist, WalkSpeed * DeltaSeconds));
	SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
}

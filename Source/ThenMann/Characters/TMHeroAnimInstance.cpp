#include "Characters/TMHeroAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Animation/AnimNodeBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	// Speeds (cm/s) at which each take is "at home": below WalkAt the idle fades in, between WalkAt and RunAt walk fades to run.
	constexpr float WalkFadeStart = 5.f;     // idle -> walk
	constexpr float WalkFadeEnd = 60.f;
	constexpr float RunFadeStart = 190.f;    // walk -> run
	constexpr float RunFadeEnd = 330.f;
	// Distance one walk / run cycle (two steps) covers in the takes, used to turn speed into cycles per second.
	constexpr float WalkStride = 157.f;
	constexpr float RunStride = 262.f;
}

void FTMHeroAnimProxy::Update(float DeltaSeconds)
{
	WalkWeight = FMath::Clamp((Speed - WalkFadeStart) / (WalkFadeEnd - WalkFadeStart), 0.f, 1.f);
	RunWeight = FMath::Clamp((Speed - RunFadeStart) / (RunFadeEnd - RunFadeStart), 0.f, 1.f);

	if (Idle) { IdleTime = FMath::Fmod(IdleTime + DeltaSeconds, FMath::Max(Idle->GetPlayLength(), 0.1f)); }
	if (WalkWeight > 0.f)
	{
		const float Stride = FMath::Lerp(WalkStride, RunStride, RunWeight);
		const float Hz = FMath::Clamp(Speed / Stride, 0.35f, 2.2f);
		Phase = FMath::Frac(Phase + DeltaSeconds * Hz);
	}
}

bool FTMHeroAnimProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	if (!Idle || !Walk || !Run) { return true; }

	const FBoneContainer& BC = Output.Pose.GetBoneContainer();
	struct FSample
	{
		FCompactPose Pose; FBlendedCurve Curve; UE::Anim::FStackAttributeContainer Attr;
		FSample(const FBoneContainer& B) { Pose.SetBoneContainer(&B); Curve.InitFrom(B); }
	};
	auto Extract = [&BC](const UAnimSequence* Seq, float Time, FSample& S)
	{
		FAnimationPoseData Data(S.Pose, S.Curve, S.Attr);
		Seq->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Time), false, FDeltaTimeRecord(), true));
	};

	// The two takes to mix: idle<->walk below the run fade, walk<->run above it.
	const UAnimSequence* A = Idle; float TimeA = IdleTime;
	const UAnimSequence* B = Walk; float TimeB = Phase * Walk->GetPlayLength();
	float WeightOfA = 1.f - WalkWeight;                       // idle <-> walk
	if (RunWeight > 0.f)
	{
		A = Walk; TimeA = Phase * Walk->GetPlayLength();
		B = Run;  TimeB = Phase * Run->GetPlayLength();
		WeightOfA = 1.f - RunWeight;
	}

	FSample SA(BC);
	Extract(A, TimeA, SA);
	if (WeightOfA >= 0.999f)
	{
		Output.Pose = SA.Pose; Output.Curve = SA.Curve; return true;
	}
	FSample SB(BC);
	Extract(B, TimeB, SB);
	if (WeightOfA <= 0.001f)
	{
		Output.Pose = SB.Pose; Output.Curve = SB.Curve; return true;
	}
	FAnimationPoseData DA(SA.Pose, SA.Curve, SA.Attr), DB(SB.Pose, SB.Curve, SB.Attr);
	FAnimationPoseData Out(Output);
	FAnimationRuntime::BlendTwoPosesTogether(DA, DB, WeightOfA, Out);
	return true;
}

void UTMHeroAnimInstance::SetClips(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun)
{
	IdleClip = InIdle; WalkClip = InWalk; RunClip = InRun;
	FTMHeroAnimProxy& P = GetProxyOnGameThread<FTMHeroAnimProxy>();
	P.Idle = InIdle; P.Walk = InWalk; P.Run = InRun;
}

void UTMHeroAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	float S = 0.f;
	if (const ACharacter* C = Cast<ACharacter>(GetOwningActor()))
	{
		const UCharacterMovementComponent* M = C->GetCharacterMovement();
		if (M && !M->IsFalling()) { S = C->GetVelocity().Size2D(); }
	}
	if (SpeedOverride >= 0.f) { S = SpeedOverride; }
	Speed = S;
	FTMHeroAnimProxy& P = GetProxyOnGameThread<FTMHeroAnimProxy>();
	P.Idle = IdleClip; P.Walk = WalkClip; P.Run = RunClip;      // pushed every frame: the proxy is rebuilt when the instance is re-initialised
	P.Speed = S;
	WalkWeight = P.WalkWeight; RunWeight = P.RunWeight;
}

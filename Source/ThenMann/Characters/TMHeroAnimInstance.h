#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "TMHeroAnimInstance.generated.h"

class UAnimSequence;

/**
 * Plays the hero characters' idle / walk / run takes without an Animation Blueprint: the proxy samples the clips itself and
 * cross-fades them by the owner's ground speed (idle -> walk -> run; walk and run share one foot phase so the blend does not slip).
 * The hero skeleton is not the mannequin skeleton, so the mannequin's ABP_Unarmed cannot drive it. No jump/fall/turn takes yet:
 * in the air the character shows the idle take.
 */
struct FTMHeroAnimProxy : public FAnimInstanceProxy
{
	FTMHeroAnimProxy() = default;
	explicit FTMHeroAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	UAnimSequence* Idle = nullptr;
	UAnimSequence* Walk = nullptr;
	UAnimSequence* Run = nullptr;
	float Speed = 0.f;          // cm/s on the ground, written by the instance on the game thread
	float IdleTime = 0.f;       // seconds into the idle take
	float Phase = 0.f;          // 0..1 through one walk/run cycle (shared)

	// What the last Update decided (read for tests/logging).
	float WalkWeight = 0.f;
	float RunWeight = 0.f;
};

UCLASS()
class THENMANN_API UTMHeroAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	void SetClips(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun);

	/** Ground speed the instance last saw, and the blend it chose (for tests). */
	float GetSpeed() const { return Speed; }
	float GetWalkWeight() const { return WalkWeight; }
	float GetRunWeight() const { return RunWeight; }
	/** For tests: pretend the owner moves at this speed (cm/s); a negative value goes back to the real velocity. */
	void SetSpeedOverride(float CmPerSec) { SpeedOverride = CmPerSec; }
	bool HasAllClips() const { return IdleClip && WalkClip && RunClip; }

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FTMHeroAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete static_cast<FTMHeroAnimProxy*>(InProxy); }

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> IdleClip;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> WalkClip;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> RunClip;

	float Speed = 0.f;
	float WalkWeight = 0.f;
	float RunWeight = 0.f;
	float SpeedOverride = -1.f;
};

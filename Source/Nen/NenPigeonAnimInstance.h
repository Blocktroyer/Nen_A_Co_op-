// Nen - the pigeon's Animation Blueprint parent: tells the ABP whether the pigeon is flying

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "NenPigeon.h"
#include "NenPigeonAnimInstance.generated.h"

/**
 *  Make the pigeon's Animation Blueprint with this as its parent. Its AnimGraph:
 *    State Machine: Idle (idle loop) <-> Fly (fly loop), switched by Is Flying
 *                   Idle <-> Sit (sit loop), switched by Is Sitting (it takes off from Sit too: add Sit -> Fly)
 *      -> Slot 'DefaultSlot' (landing, take-off and idle breaks play here, from the pigeon)
 *      -> Output Pose
 */
UCLASS()
class NEN_API UNenPigeonAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** In the air: play the fly loop */
	UPROPERTY(BlueprintReadOnly, Category="Pigeon")
	bool bIsFlying = false;

	/** Settled down on the mailbox after idling a while: play the sit loop */
	UPROPERTY(BlueprintReadOnly, Category="Pigeon")
	bool bIsSitting = false;

	UPROPERTY(BlueprintReadOnly, Category="Pigeon")
	ENenPigeonState State = ENenPigeonState::Away;
};

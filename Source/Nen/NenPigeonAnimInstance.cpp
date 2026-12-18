// Nen - the pigeon's Animation Blueprint parent: tells the ABP whether the pigeon is flying

#include "NenPigeonAnimInstance.h"

void UNenPigeonAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (const ANenPigeon* Pigeon = Cast<ANenPigeon>(GetOwningActor()))
	{
		bIsFlying = Pigeon->IsFlying();
		bIsSitting = Pigeon->IsSitting();
		State = Pigeon->GetState();
	}
}

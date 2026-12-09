// Nen - flower data: what a kind of flower is, and one flower in the player's inventory

#include "NenFlowerTypes.h"

FString NenFlowerColor::ToString(ENenFlowerColor Color)
{
	switch (Color)
	{
	case ENenFlowerColor::Red:  return TEXT("red");
	case ENenFlowerColor::Blue: return TEXT("blue");
	default:                    return TEXT("white");
	}
}

ENenFlowerColor NenFlowerColor::FromString(const FString& Text)
{
	if (Text.Equals(TEXT("red"), ESearchCase::IgnoreCase))  { return ENenFlowerColor::Red; }
	if (Text.Equals(TEXT("blue"), ESearchCase::IgnoreCase)) { return ENenFlowerColor::Blue; }
	return ENenFlowerColor::White;
}

ENenFlowerColor NenFlowerColor::Random()
{
	const int32 Count = static_cast<int32>(ENenFlowerColor::Blue) + 1;
	return static_cast<ENenFlowerColor>(FMath::RandRange(0, Count - 1));
}

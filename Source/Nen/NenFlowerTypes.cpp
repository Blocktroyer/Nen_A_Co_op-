// Nen - flower data: what a kind of flower is, and one flower in the player's inventory

#include "NenFlowerTypes.h"

FString NenFlowerColor::ToString(ENenFlowerColor Color)
{
	switch (Color)
	{
	case ENenFlowerColor::Blue:   return TEXT("blue");
	case ENenFlowerColor::White:  return TEXT("white");
	default:                      return TEXT("red");
	}
}

ENenFlowerColor NenFlowerColor::FromString(const FString& Text)
{
	if (Text.Equals(TEXT("blue"), ESearchCase::IgnoreCase))   { return ENenFlowerColor::Blue; }
	if (Text.Equals(TEXT("white"), ESearchCase::IgnoreCase))  { return ENenFlowerColor::White; }
	return ENenFlowerColor::Red;
}

ENenFlowerColor NenFlowerColor::Random()
{
	const int32 Count = static_cast<int32>(ENenFlowerColor::Count);
	return static_cast<ENenFlowerColor>(FMath::RandRange(0, Count - 1));
}

// Nen - flower data: what a kind of flower is, and one flower in the player's inventory

#include "NenFlowerTypes.h"

FString NenFlowerColor::ToString(ENenFlowerColor Color)
{
	switch (Color)
	{
	case ENenFlowerColor::Blue:   return TEXT("blue");
	case ENenFlowerColor::White:  return TEXT("white");
	case ENenFlowerColor::Gold:   return TEXT("gold");
	default:                      return TEXT("red");
	}
}

ENenFlowerColor NenFlowerColor::FromString(const FString& Text)
{
	if (Text.Equals(TEXT("blue"), ESearchCase::IgnoreCase))   { return ENenFlowerColor::Blue; }
	if (Text.Equals(TEXT("white"), ESearchCase::IgnoreCase))  { return ENenFlowerColor::White; }
	if (Text.Equals(TEXT("gold"), ESearchCase::IgnoreCase))   { return ENenFlowerColor::Gold; }
	return ENenFlowerColor::Red;
}

ENenFlowerColor NenFlowerColor::Random()
{
	// Everything before Gold; Gold only comes from golden flower pickups
	return static_cast<ENenFlowerColor>(FMath::RandRange(0, static_cast<int32>(ENenFlowerColor::Gold) - 1));
}

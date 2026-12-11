// Nen - flower data: what a kind of flower is, and one flower in the player's inventory

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "NenFlowerTypes.generated.h"

class UStaticMesh;
class UTexture2D;

/**
 *  Every flower comes in one of these colours. Ordinary pickups roll red, blue or white at random;
 *  Gold is the golden flower: only golden flower pickups make it, and each one held is a mid-air flap.
 */
UENUM(BlueprintType)
enum class ENenFlowerColor : uint8
{
	Red,
	Blue,
	White,
	Gold,

	Count UMETA(Hidden)   // keep last: number of colours
};

namespace NenFlowerColor
{
	/** "red" / "blue" / "white" / "gold": how a colour is stored in letters */
	NEN_API FString ToString(ENenFlowerColor Color);
	/** Unknown or empty text is Red, so older letters (or old yellow flowers) still load */
	NEN_API ENenFlowerColor FromString(const FString& Text);
	/** Red, blue or white at random (never Gold) */
	NEN_API ENenFlowerColor Random();
	/** Gold flowers are golden flowers: each one held is a mid-air flap */
	inline bool IsGolden(ENenFlowerColor Color) { return Color == ENenFlowerColor::Gold; }
}

/**
 *  One kind of flower: a row in the flower DataTable (Project Settings -> Nen -> Flower Table).
 *  The row name is the flower's ID (e.g. "Bluebell"); it's what letters and saves store.
 */
USTRUCT(BlueprintType)
struct FNenFlowerDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	FText DisplayName;

	/** The flower's own description, shown in the inventory for any colour without its own */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower", meta=(MultiLine=true))
	FText Description;



	/**
	 *  Optional extra text per colour (what a red tulip means vs a white one), added after
	 *  Description as its own paragraph. Leave a colour out for Description alone. Use GetFlowerDescription.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower", meta=(MultiLine=true))
	TMap<ENenFlowerColor, FText> ColorDescriptions;

	/** UI icon for each colour, drawn in that colour (never tinted). Use SetFlowerIcon / GetFlowerIcon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	TMap<ENenFlowerColor, TSoftObjectPtr<UTexture2D>> ColorIcons;

	/** Used for any colour missing from ColorIcons (optional) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	TSoftObjectPtr<UTexture2D> Icon;

	/** The 3D model of the flower you pick: hidden when picked. Used by NenFlowerPickup actors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/**
	 *  Optional: the part of the plant that stays after the flower is picked (lotus pads, leaves,
	 *  a stem). Same pivot as Mesh, so export both from the same origin. Never tinted.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	TSoftObjectPtr<UStaticMesh> PlantMesh;

	/**
	 *  The petal tint for each colour, sent to the model's material ("PetalColor" vector parameter).
	 *  Only the 3D model uses it; icons have their own colours. Change them per flower.
	 *  Gold has no tint: golden flower pickups get their gold material from their Blueprint.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	TMap<ENenFlowerColor, FLinearColor> PetalTints = {
		{ ENenFlowerColor::Red,   FLinearColor(0.78f, 0.08f, 0.10f) },
		{ ENenFlowerColor::Blue,  FLinearColor(0.18f, 0.32f, 0.85f) },
		{ ENenFlowerColor::White, FLinearColor(0.92f, 0.92f, 0.88f) },
	};

};

/** One flower the player has: picked in the world, or received in a letter */
USTRUCT(BlueprintType)
struct FNenFlowerItem
{
	GENERATED_BODY()

	/** Identifies a picked flower (pass it to SendLetter to attach it). Not set on received flowers. */
	UPROPERTY(BlueprintReadOnly, Category="Flower")
	FGuid Uid;

	/** Row name in the flower table */
	UPROPERTY(BlueprintReadOnly, Category="Flower")
	FName FlowerId;

	UPROPERTY(BlueprintReadOnly, Category="Flower")
	ENenFlowerColor Color = ENenFlowerColor::Red;

	/** True if it came in a letter; the From / Note / LetterId fields are only set then */
	UPROPERTY(BlueprintReadOnly, Category="Flower")
	bool bReceived = false;

	/** The sender's name, as they signed the letter */
	UPROPERTY(BlueprintReadOnly, Category="Flower")
	FString From;

	/** What the sender wrote alongside this flower */
	UPROPERTY(BlueprintReadOnly, Category="Flower")
	FString Note;

	UPROPERTY(BlueprintReadOnly, Category="Flower")
	FString LetterId;

	/** When it was picked, or when the letter was sent (UTC) */
	UPROPERTY(BlueprintReadOnly, Category="Flower")
	FDateTime ObtainedAt;
};

/** A picked flower chosen in the compose screen, with the note to send alongside it */
USTRUCT(BlueprintType)
struct FNenFlowerDraft
{
	GENERATED_BODY()

	/** Uid of a flower in UNenFlowerSubsystem::Picked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flower")
	FGuid Uid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flower")
	FString Note;
};

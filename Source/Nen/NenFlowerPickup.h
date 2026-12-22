// Nen - a flower in the world that the player can pick

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenFlowerTypes.h"
#include "NenFlowerPickup.generated.h"

class USoundBase;
class UNenInteractableComponent;
class UNenWiggleComponent;
class UStaticMeshComponent;

/**
 *  Place one, choose its Flower Id from the dropdown (rows of the flower table), and the mesh
 *  comes from the table. Set its Color (white by default); the mesh is tinted through the
 *  material's PetalColor parameter. Interacting adds that colour of flower
 *  to the player's inventory ("Red Lily") and hides it.
 */
UCLASS()
class NEN_API ANenFlowerPickup : public AActor
{
	GENERATED_BODY()

public:

	ANenFlowerPickup();

	virtual void OnConstruction(const FTransform& Transform) override;

	UFUNCTION(BlueprintPure, Category="Flower")
	FName GetFlowerId() const { return FlowerId; }

	UFUNCTION(BlueprintPure, Category="Flower")
	ENenFlowerColor GetColor() const { return Color; }

	/** Change colour (also re-tints the mesh and updates the prompt) */
	UFUNCTION(BlueprintCallable, Category="Flower")
	void SetColor(ENenFlowerColor NewColor);

	/** Save key for one-time pickups: "<map>.<actor name>" (same in the editor, PIE and builds) */
	UFUNCTION(BlueprintPure, Category="Flower")
	FString GetPickupKey() const;

	/** Put a picked flower back: shown, its effects running again and pickable (nen.ResetLevel uses this) */
	UFUNCTION(BlueprintCallable, Category="Flower")
	virtual void ResetPickup();

	UFUNCTION(BlueprintPure, Category="Flower")
	bool IsPicked() const { return bPicked; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 *  The player pressed interact on this flower. The base version picks it straight away (Complete Pick).
	 *  Subclasses override it to do something first, like the golden flower's cutscene.
	 */
	virtual void BeginPick(AActor* Picker);

	/** Add the flower to the inventory, hide it and fire On Picked. Returns false if it couldn't be picked. */
	bool CompletePick(AActor* Picker);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Flower")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** What stays after picking (leaves, lotus pads). Empty if the flower has no Plant Mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Flower")
	TObjectPtr<UStaticMeshComponent> PlantMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Flower")
	TObjectPtr<UNenInteractableComponent> Interactable;

	/** Wiggles the flower and plant when the player walks into it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Flower")
	TObjectPtr<UNenWiggleComponent> Wiggle;

	/** Which flower this is: a row name of the flower table (Project Settings -> Nen) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower", meta=(GetOptions="GetFlowerIdOptions"))
	FName FlowerId;

	/** This flower's colour: "White Lily" in the inventory */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	ENenFlowerColor Color = ENenFlowerColor::White;

	/** Vector parameter on the mesh's material(s) that receives the petal tint */
	UPROPERTY(EditAnywhere, Category="Flower")
	FName PetalColorParameter = TEXT("PetalColor");

	/**
	 *  Tint the petals with the colour's Petal Tint. Off for golden flowers, whose gold material is set
	 *  in their Blueprint (Mesh -> Materials) and left as it is.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	bool bTintMaterial = true;

	/** Use the meshes from the flower table. Turn off to set Mesh and Plant Mesh by hand. */
	UPROPERTY(EditAnywhere, Category="Flower")
	bool bUseTableMesh = true;

	/**
	 *  Once picked, stays gone for good (saved with the inventory) instead of coming back when the
	 *  level reloads. On for golden flowers. nen.ClearFlowers brings them back.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	bool bRemoveOnceCollected = false;

	/** One of these plays when the player brushes past */
	UPROPERTY(EditAnywhere, Category="Flower|Sound")
	TArray<TObjectPtr<USoundBase>> RustleSounds;

	/** Picked: the flower goes into the inventory */
	UPROPERTY(EditAnywhere, Category="Flower|Sound")
	TObjectPtr<USoundBase> PickSound;

	/** Picked: called after the flower is added to the inventory (play a sound, a sparkle...) */
	UFUNCTION(BlueprintImplementableEvent, Category="Flower")
	void OnPicked(AActor* Picker, const FNenFlowerItem& Item);

private:

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	UFUNCTION()
	void HandleWiggle(AActor* Toucher, FVector Direction);

	int32 LastRustle = INDEX_NONE;

	UFUNCTION()
	TArray<FName> GetFlowerIdOptions() const;

	// Tint the mesh and set "Pick Red Lily" for the current FlowerId and Color
	void ApplyColor();

	// Hide the flower and everything on it (particles, lights, sounds...) except the plant, which
	// stays in the world, and stop it being interactable. ResetPickup undoes it.
	void HideFlower();

	bool bPicked = false;
	FTransform StartTransform;   // where it stood at BeginPlay (cutscenes may move or shrink it)

	// What HideFlower switched off, so ResetPickup turns back on exactly those
	TArray<TWeakObjectPtr<USceneComponent>> HiddenByPick;
	TArray<TWeakObjectPtr<UActorComponent>> DeactivatedByPick;
};

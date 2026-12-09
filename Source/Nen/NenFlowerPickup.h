// Nen - a flower in the world that the player can pick

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenFlowerTypes.h"
#include "NenFlowerPickup.generated.h"

class UNenInteractableComponent;
class UNenWiggleComponent;
class UStaticMeshComponent;

/**
 *  Place one, choose its Flower Id from the dropdown (rows of the flower table), and the mesh
 *  comes from the table. It rolls a random colour (white, red or blue) when it spawns, and tints
 *  the mesh through the material's PetalColor parameter. Interacting adds that colour of flower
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

protected:

	virtual void BeginPlay() override;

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

	/** Roll white, red or blue when the flower spawns. Turn off to always use Color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	bool bRandomColor = true;

	/** The colour shown in the editor, and the one used in game when Random Color is off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower")
	ENenFlowerColor Color = ENenFlowerColor::White;

	/** Vector parameter on the mesh's material(s) that receives the petal tint */
	UPROPERTY(EditAnywhere, Category="Flower")
	FName PetalColorParameter = TEXT("PetalColor");

	/** Use the meshes from the flower table. Turn off to set Mesh and Plant Mesh by hand. */
	UPROPERTY(EditAnywhere, Category="Flower")
	bool bUseTableMesh = true;

	/** Picked: called after the flower is added to the inventory (play a sound, a sparkle...) */
	UFUNCTION(BlueprintImplementableEvent, Category="Flower")
	void OnPicked(AActor* Picker, const FNenFlowerItem& Item);

private:

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	UFUNCTION()
	TArray<FName> GetFlowerIdOptions() const;

	// Tint the mesh and set "Pick Red Lily" for the current FlowerId and Color
	void ApplyColor();
};

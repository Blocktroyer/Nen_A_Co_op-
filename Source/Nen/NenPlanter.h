// Nen - a planter: interact, choose a flower from the inventory, and it grows here

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenFlowerTypes.h"
#include "NenPlanter.generated.h"

class UNenInteractableComponent;
class UNenDialogueComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNenFlowerPlanted, const FNenFlowerItem&, Flower);

/**
 *  Interact to open the inventory and choose a flower (picked or received). If it meets the
 *  Requirement it's planted: it leaves the inventory and grows at Plant Point, and stays after a
 *  reload. Otherwise On Wrong Flower runs, which by default plays Wrong Flower Dialogue and keeps the flower.
 *  A planter holds one flower; once planted it can't be used again.
 */
UCLASS(Blueprintable)
class NEN_API ANenPlanter : public AActor
{
	GENERATED_BODY()

public:

	ANenPlanter();

	/** What it accepts. Default: any flower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Planter")
	FNenFlowerRequirement Requirement;

	/** Saved-game id. Empty: the level and actor name, which is fine unless the actor gets renamed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Planter")
	FString PlanterId;

	UFUNCTION(BlueprintCallable, Category="Planter")
	void SetRequirement(const FNenFlowerRequirement& NewRequirement);

	UFUNCTION(BlueprintPure, Category="Planter")
	bool IsPlanted() const { return bPlanted; }

	UFUNCTION(BlueprintPure, Category="Planter")
	FNenFlowerRecord GetPlantedFlower() const { return PlantedFlower; }

	UFUNCTION(BlueprintPure, Category="Planter")
	FString GetPlanterKey() const;

	/** Open the inventory to choose a flower (what interacting does after Before Choosing Dialogue) */
	UFUNCTION(BlueprintCallable, Category="Planter")
	void OpenFlowerChoice();

	/** Check a flower against the Requirement and plant it, or run On Wrong Flower. True if planted. */
	UFUNCTION(BlueprintCallable, Category="Planter")
	bool TryPlant(const FNenFlowerItem& Flower);

	/** A flower was planted (also fired by On Flower Planted) */
	UPROPERTY(BlueprintAssignable, Category="Planter")
	FOnNenFlowerPlanted OnPlanted;

protected:

	virtual void BeginPlay() override;

	/** The chosen flower doesn't meet the Requirement. Default: plays Wrong Flower Dialogue. Override for anything else. */
	UFUNCTION(BlueprintNativeEvent, Category="Planter")
	void OnWrongFlower(const FNenFlowerItem& Flower);

	/** A flower was just planted (not called when a saved one is shown at level start) */
	UFUNCTION(BlueprintNativeEvent, Category="Planter")
	void OnFlowerPlanted(const FNenFlowerItem& Flower);

	/** Show the planted flower's meshes at Plant Point */
	void ShowPlantedFlower(FName FlowerId, ENenFlowerColor Color);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<USceneComponent> Root;

	/** The pot or bed */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Where the flower grows; move it onto the soil */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<USceneComponent> PlantPoint;

	/** The planted flower (its mesh comes from the flower table); scale it to fit */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<UStaticMeshComponent> PlantedFlowerMesh;

	/** The planted flower's leaves / stem (Plant Mesh in the flower table) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<UStaticMeshComponent> PlantedPlantMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<UNenInteractableComponent> Interactable;

	/** Said every time before the inventory opens. Empty: the inventory opens straight away. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<UNenDialogueComponent> BeforeChoosingDialogue;

	/** Said by the default On Wrong Flower. {FlowerName} is the flower chosen. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Planter")
	TObjectPtr<UNenDialogueComponent> WrongFlowerDialogue;

	/** The material parameter tinted with the flower's colour (as on flower pickups) */
	UPROPERTY(EditAnywhere, Category="Planter")
	FName PetalColorParameter = TEXT("PetalColor");

private:

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	UFUNCTION()
	void HandleFlowerChosen(const FNenFlowerItem& Flower);

	UFUNCTION()
	void HandleInventoryClosed();

	bool bPlanted = false;
	FNenFlowerRecord PlantedFlower;
	bool bChoosing = false;
	bool bHasChosen = false;
	FNenFlowerItem Chosen;
};

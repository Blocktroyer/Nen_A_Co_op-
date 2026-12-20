// Nen - the player's flowers: picked in the world, and received in letters

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "NenFlowerTypes.h"
#include "NenBackendSubsystem.h"
#include "NenFlowerSubsystem.generated.h"

// Picked flowers kept between launches (received ones always come from the mailbox)
UCLASS()
class UNenInventorySave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Version = 1;
	UPROPERTY() TArray<FNenFlowerItem> Picked;
	// Pickups that stay gone once picked (golden flowers), as "<map>.<actor name>"
	UPROPERTY() TArray<FString> CollectedPickups;
	// Flowers put in planters (Key = the planter)
	UPROPERTY() TArray<FNenFlowerRecord> Planted;
	// Received flowers that were planted, so they leave the inventory (their letters stay)
	UPROPERTY() TArray<FGuid> UsedReceived;
	// Story progress, e.g. a sobbing stone's state and the flower it asked for
	UPROPERTY() TMap<FString, FString> StoryValues;
};

class UImage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNenInventoryChanged);
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnNenPartnerFlowersFetched, bool, bOk, const FNenPartnerFlowers&, Flowers);

/**
 *  Picked flowers live here and are saved locally (one save per test window, like the login).
 *  Received flowers are read from the letters in the backend's Inbox and Trash, so they appear
 *  as soon as mail is fetched and can never get out of step with the mailbox.
 *  Send flowers with SendLetter: it attaches them to the letter and removes them once it's sent.
 *
 *  Every list (held, received, not yet picked in the level, sent, planted) is also saved on the
 *  server a moment after it changes, so the partner's game can read it (FetchPartnerFlowers).
 *  Needs Tools/sql/flower_state.sql run once on the Supabase project.
 */
UCLASS()
class NEN_API UNenFlowerSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Flowers picked in the world and not sent yet, oldest first */
	UPROPERTY(BlueprintReadOnly, Category="Nen|Flowers")
	TArray<FNenFlowerItem> Picked;

	/** Flowers that came in letters from the partner, newest first */
	UPROPERTY(BlueprintReadOnly, Category="Nen|Flowers")
	TArray<FNenFlowerItem> Received;

	/** Flowers put in planters, oldest first (Key = the planter) */
	UPROPERTY(BlueprintReadOnly, Category="Nen|Flowers")
	TArray<FNenFlowerRecord> Planted;

	/** Fires when Picked, Received or Planted changes */
	UPROPERTY(BlueprintAssignable, Category="Nen|Flowers")
	FOnNenInventoryChanged OnInventoryChanged;

	/** Picked, then Received: everything the inventory screen shows */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	TArray<FNenFlowerItem> GetAllFlowers() const;

	/** Add a picked flower and save. Returns the new item (with its Uid). */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	FNenFlowerItem AddPickedFlower(FName FlowerId, ENenFlowerColor Color);

	/**
	 *  Delete every picked flower from the local inventory, forget which one-time pickups (golden
	 *  flowers) were collected so they come back, and save. Received flowers (from mail) stay.
	 *  Returns how many flowers were removed.
	 */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	int32 ClearPickedFlowers();

	/**
	 *  Undo golden flower pickups: remove picked Gold flowers from the inventory, forget which one-time
	 *  pickups were collected, and save. Received Gold flowers (gifts in mail) stay.
	 *  Returns how many were removed. nen.ResetLevel calls this and puts the pickups back in the level.
	 */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	int32 ResetGoldenFlowers();

	/** Gold flowers held (Golden Tulip, Golden Lotus...), picked + received: the number of mid-air flaps */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	int32 GetGoldenFlowerCount() const;

	/** Has this one-time pickup (see NenFlowerPickup's Remove Once Collected) been picked already? */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	bool IsPickupCollected(const FString& PickupKey) const;

	/** Remember that a one-time pickup was picked, so it stays gone after a reload */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	void MarkPickupCollected(const FString& PickupKey);

	/**
	 *  Send a letter with picked flowers attached (the Uids of flowers in Picked; empty for no flowers).
	 *  The letter itself is the flowers' note: the receiver sees its Body on each flower.
	 *  The flowers leave the inventory once the server accepts the letter.
	 *  Fails without sending if a Uid isn't in Picked (or is listed twice).
	 */
	void SendLetter(const FString& To, const FString& Body, const FString& From,
	                const TArray<FGuid>& FlowerUids, TFunction<void(bool, const FString&)> Done);

	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	void SendLetterBP(const FString& To, const FString& Body, const FString& From,
	                  const TArray<FGuid>& FlowerUids, FOnNenBackendDone OnDone);

	// ---- planting

	/**
	 *  Put a held flower (picked or received, by its Uid) in a planter: it leaves the inventory and is
	 *  remembered as planted there. Returns false if the flower isn't held.
	 */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	bool PlantFlower(const FGuid& Uid, const FString& PlanterKey, FNenFlowerItem& OutFlower);

	/** The flower planted in this planter, if any */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers", meta=(ExpandBoolAsExecs="ReturnValue"))
	bool FindPlantedFlower(const FString& PlanterKey, FNenFlowerRecord& OutFlower) const;

	/** Forget every planted flower (they go back into the inventory) and all story progress. For testing. */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	void ResetPlantersAndStory();

	// ---- what the server knows

	/** Flower pickups call these as they appear and are picked, so the server knows what's still growing */
	void RegisterUnpickedFlower(const FString& PickupKey, FName FlowerId, ENenFlowerColor Color);
	void UnregisterUnpickedFlower(const FString& PickupKey);

	/** Flowers growing in the level now, not picked yet */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	TArray<FNenFlowerRecord> GetUnpickedFlowers() const;

	/** Flowers I've sent in letters */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	TArray<FNenFlowerRecord> GetSentFlowers() const;

	/** Save every list on the server now (it also happens by itself a moment after anything changes) */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	void UploadFlowerState();

	/** Read the partner's lists from the server. Fails if not paired, or they haven't played since flower_state.sql. */
	void FetchPartnerFlowers(TFunction<void(bool bOk, const FNenPartnerFlowers& Flowers)> Done);

	UFUNCTION(BlueprintCallable, Category="Nen|Flowers", meta=(DisplayName="Fetch Partner Flowers"))
	void FetchPartnerFlowersBP(FOnNenPartnerFlowersFetched OnDone);

	// ---- story progress (saved with the inventory)

	UFUNCTION(BlueprintCallable, Category="Nen|Story")
	void SetStoryValue(const FString& Key, const FString& Value);

	UFUNCTION(BlueprintCallable, Category="Nen|Story", meta=(ExpandBoolAsExecs="ReturnValue"))
	bool GetStoryValue(const FString& Key, FString& OutValue) const;

	/** Look up a kind of flower (name, description, icon, mesh) in the flower table */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers", meta=(ExpandBoolAsExecs="ReturnValue"))
	static bool FindFlowerDefinition(FName FlowerId, FNenFlowerDefinition& OutDefinition);

	/** Every flower ID in the flower table */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	static TArray<FName> GetAllFlowerIds();

	/** "Red" / "Blue" / "White" / "Golden" */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	static FText GetFlowerColorName(ENenFlowerColor Color);

	/** The name to show, colour first: "Red Lily". Uses the ID if the flower isn't in the table. */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	static FText GetFlowerDisplayName(FName FlowerId, ENenFlowerColor Color);

	/** The description for this colour of flower: Description, then its colour text as a new paragraph (if it has one) */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	static FText GetFlowerDescription(FName FlowerId, ENenFlowerColor Color);

	/** The icon for this colour of flower (its colour icon, or the flower's fallback Icon) */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	static TSoftObjectPtr<UTexture2D> GetFlowerIcon(FName FlowerId, ENenFlowerColor Color);

	/** The petal tint for this colour of flower, used on the 3D model's material only */
	UFUNCTION(BlueprintPure, Category="Nen|Flowers")
	static FLinearColor GetFlowerTint(FName FlowerId, ENenFlowerColor Color);

	/** Put this colour of flower's icon on an Image widget, untinted. Use it for every flower icon in the UI. */
	UFUNCTION(BlueprintCallable, Category="Nen|Flowers")
	static void SetFlowerIcon(UImage* Image, FName FlowerId, ENenFlowerColor Color);

private:

	UFUNCTION()
	void HandleInboxChanged();

	// Received = every flower attached to a letter my partner sent me (Inbox and Trash)
	void RebuildReceived();
	void Save();
	void ScheduleUpload();

	FString SaveSlot;
	TArray<FString> CollectedPickups;
	TArray<FGuid> UsedReceived;
	TMap<FString, FString> StoryValues;
	TMap<FString, FNenFlowerRecord> Unpicked;   // by pickup key
	FTimerHandle UploadTimer;
};

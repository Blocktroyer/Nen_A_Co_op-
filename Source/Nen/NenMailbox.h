// NenMailbox.h
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenMailbox.generated.h"

class USoundBase;
class UStaticMeshComponent;
class USphereComponent;
class UArrowComponent;
class ANenPigeon;
class UNenInteractableComponent;
class UNenBackendSubsystem;

/**
 * Base for every mailbox in the world. Holds no mail itself: the inbox lives in
 * UNenBackendSubsystem, and every mailbox is just a way to open it.
 * Make Blueprint children (BP_Mailbox_Forest...) for the mesh, flag animation and widget.
 *
 * Pigeon: when the player walks into Pigeon Radius, a Pigeon Class pigeon flies in from the
 * mountain peak and lands on Pigeon Land Point. It stays there until a letter is sent and the
 * mailbox is closed (call Mailbox Closed), then flies off toward the peak to deliver it.
 * If the player walks out of Pigeon Radius, it waits Pigeon Wait Time, then flies off without a
 * letter; coming back before then keeps it there. After that, walking in calls it again.
 * While it's away the pigeon is delivering: Is Pigeon Delivering is true and no new letter can
 * be written. A new pigeon comes the next time the player walks out of Pigeon Radius and back in.
 */
UCLASS(Abstract)
class NEN_API ANenMailbox : public AActor
{
	GENERATED_BODY()

public:
	ANenMailbox();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox")
	TObjectPtr<UNenInteractableComponent> Interactable;

	// Walking into this calls the pigeon
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pigeon")
	TObjectPtr<USphereComponent> PigeonRadius;

	// Where the pigeon's feet go; it faces this arrow
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pigeon")
	TObjectPtr<UArrowComponent> PigeonLandPoint;

	// The pigeon to send (a Blueprint of Nen Pigeon). None: no pigeon.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pigeon")
	TSubclassOf<ANenPigeon> PigeonClass;

	// The pigeon comes from this actor's direction and leaves toward it.
	// Empty: the first actor tagged Peak Tag (tag the summit once for every mailbox).
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Pigeon")
	TObjectPtr<AActor> FlightTarget;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pigeon")
	FName PeakTag = TEXT("MountainPeak");

	// After the player walks into Pigeon Radius, the pigeon appears after a random wait in this range
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pigeon", meta = (ClampMin = 0, Units = "s"))
	FVector2D ArrivalDelay = FVector2D(3.f, 8.f);

	// How long the pigeon waits on the mailbox after the player leaves Pigeon Radius before it flies off
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pigeon", meta = (ClampMin = 0, Units = "s"))
	float PigeonWaitTime = 5.f;

	// This mailbox's pigeon. Set it on each mailbox in the level.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pigeon")
	FText PigeonName = NSLOCTEXT("Nen", "DefaultPigeonName", "David");

	// Shown instead of the compose screen while the pigeon is delivering. {Name} is Pigeon Name.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pigeon", meta = (MultiLine = true))
	FText DeliveryMessage = NSLOCTEXT("Nen", "PigeonDelivering", "Pigeon {Name} is currently making a delivery. Please try again later.");

	// The little wooden door, when the mail screen opens and closes
	UPROPERTY(EditAnywhere, Category = "Mailbox|Sound")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditAnywhere, Category = "Mailbox|Sound")
	TObjectPtr<USoundBase> CloseSound;

	// Call when the mail screen closes. If a letter was sent while it was open, the pigeon flies off with it.
	UFUNCTION(BlueprintCallable, Category = "Mailbox")
	void MailboxClosed();

	// A letter was sent from here and the pigeon hasn't come back yet: no new letter can be written
	UFUNCTION(BlueprintPure, Category = "Pigeon")
	bool IsPigeonDelivering() const { return bDelivering; }

	// Delivery Message with this mailbox's Pigeon Name in it
	UFUNCTION(BlueprintPure, Category = "Pigeon")
	FText GetDeliveryMessage() const;

	// The mailbox whose mail screen is open (the one the player used last), or null
	UFUNCTION(BlueprintPure, Category = "Mailbox", meta = (WorldContext = "WorldContextObject"))
	static ANenMailbox* GetOpenMailbox(const UObject* WorldContextObject);

	// The pigeon on this mailbox (arriving or sitting), or null
	UFUNCTION(BlueprintPure, Category = "Pigeon")
	ANenPigeon* GetPigeon() const { return Pigeon; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Raise or lower the flag. Called on BeginPlay and whenever the inbox changes.
	UFUNCTION(BlueprintImplementableEvent, Category = "Mailbox")
	void OnUnreadChanged(bool bHasUnread);

	// The player used the mailbox: open the mail widget here.
	// The widget reads the subsystem's Inbox, and calls MarkLettersRead / SendPigeonBP.
	UFUNCTION(BlueprintImplementableEvent, Category = "Mailbox")
	void OnOpened(AActor* Interactor);

	// This player's backend (inbox, sending), or null outside of play
	UFUNCTION(BlueprintPure, Category = "Mailbox")
	UNenBackendSubsystem* GetBackend() const;

private:
	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	UFUNCTION()
	void HandleInboxChanged();

	UFUNCTION()
	void HandleLetterSent();

	UFUNCTION()
	void HandlePigeonRadiusBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandlePigeonRadiusEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void PlayerEntered();
	void SpawnPigeon();
	// Check Pigeon Radius for the player a few times a second, for a few seconds
	void StartLookingForPlayer();
	void LookForPlayer();
	bool IsPlayerInsideRadius() const;
	void SendPigeonAway();
	FVector GetPeakDirection() const;
	static bool IsPlayer(const AActor* Actor);

	UPROPERTY(Transient)
	TObjectPtr<ANenPigeon> Pigeon;

	FTimerHandle PigeonWaitTimer;
	FTimerHandle ArrivalTimer;
	FTimerHandle LookForPlayerTimer;
	int32 LookForPlayerTries = 0;
	bool bOpen = false;
	bool bDelivering = false;
	bool bSentWhileOpen = false;
	// The pigeon left during this visit: the next one comes once the player leaves and returns
	bool bWaitForNextVisit = false;
};

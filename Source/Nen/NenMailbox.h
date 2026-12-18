// NenMailbox.h
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenMailbox.generated.h"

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
 * mountain peak and lands on Pigeon Land Point. If they send a letter and close the mailbox
 * (call Mailbox Closed), it flies back toward the peak. If they're outside the radius for
 * Pigeon Leave Delay seconds in a row, it leaves too. It comes again the next time they walk in.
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

	// The pigeon leaves after the player has been outside Pigeon Radius this long without coming back
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pigeon", meta = (ClampMin = 0, Units = "s"))
	float PigeonLeaveDelay = 5.f;

	// Call when the mail screen closes. If a letter was sent while it was open, the pigeon flies off with it.
	UFUNCTION(BlueprintCallable, Category = "Mailbox")
	void MailboxClosed();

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
	void SendPigeonAway();
	FVector GetPeakDirection() const;
	static bool IsPlayer(const AActor* Actor);

	UPROPERTY(Transient)
	TObjectPtr<ANenPigeon> Pigeon;

	FTimerHandle PigeonLeaveTimer;
	bool bOpen = false;
	bool bSentWhileOpen = false;
	// The pigeon already came and went during this visit: it comes back once the player leaves and returns
	bool bWaitForNextVisit = false;
};

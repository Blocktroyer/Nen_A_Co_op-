// Nen - A Short Hike style character body

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HikeCharacter.generated.h"

class UHikeMovementComponent;
class USpringArmComponent;
class UCameraComponent;
class UNenWetnessComponent;
class UHikeAudioComponent;

/**
 *  The pawn the Hike player controller drives.
 *  Movement feel lives in UHikeMovementComponent; input lives in AHikePlayerController.
 *  The spring-arm camera here is a placeholder until the camera pass of the 3C.
 */
UCLASS()
class NEN_API AHikeCharacter : public ACharacter
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	USpringArmComponent* CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UCameraComponent* FollowCamera;

	/** Wet zones soak the hiker; movement slows as wetness rises */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UNenWetnessComponent* Wetness;

	/** Footsteps, jumps, flaps, gliding, landing and water sounds */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UHikeAudioComponent* HikeAudio;

public:

	AHikeCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category="Hike")
	UHikeMovementComponent* GetHikeMovement() const;

	// ---- intent, called by the player controller (or touch UI)

	UFUNCTION(BlueprintCallable, Category="Hike|Input")
	void HikeJumpPressed();

	UFUNCTION(BlueprintCallable, Category="Hike|Input")
	void HikeJumpReleased();

	UFUNCTION(BlueprintCallable, Category="Hike|Input")
	void SetWantsToRun(bool bRun);

	// ---- cosmetic hooks for sound / VFX / animation (fired once, not during network replays)

	/** Jumped off the ground (bWasFlap = false) or flapped with a golden flower (true) */
	UFUNCTION(BlueprintImplementableEvent, Category="Hike|Events")
	void OnHikeJump(bool bWasFlap);

	UFUNCTION(BlueprintImplementableEvent, Category="Hike|Events")
	void OnGlideChanged(bool bIsGliding);

	FORCEINLINE USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	FORCEINLINE UCameraComponent* GetFollowCamera() const { return FollowCamera; }
	FORCEINLINE UNenWetnessComponent* GetWetness() const { return Wetness; }
	FORCEINLINE UHikeAudioComponent* GetHikeAudio() const { return HikeAudio; }

protected:

	/** Prints speed / golden flowers / glide state on screen for tuning */
	UPROPERTY(EditAnywhere, Category="Hike|Debug")
	bool bShowMovementDebug = true;

	/** Adds a second debug line with the camera the player is viewing through (and the one it is blending to) */
	UPROPERTY(EditAnywhere, Category="Hike|Debug")
	bool bShowCameraDebug = true;

	/** Draws the path of every jump in the world: green rising, orange falling, cyan gliding, with the apex height */
	UPROPERTY(EditAnywhere, Category="Hike|Debug")
	bool bShowJumpArc = true;

	/** How long each jump's trail stays on screen */
	UPROPERTY(EditAnywhere, Category="Hike|Debug", meta=(ClampMin=0, Units="s", EditCondition="bShowJumpArc"))
	float JumpArcLifetime = 4.f;

private:

	void DrawMovementDebug();
	void DrawCameraDebug();
	void UpdateJumpArc();

	// jump arc tracking (debug only)
	bool bArcActive = false;
	FVector ArcStart = FVector::ZeroVector;
	FVector ArcLastPoint = FVector::ZeroVector;
	FVector ArcApex = FVector::ZeroVector;
};

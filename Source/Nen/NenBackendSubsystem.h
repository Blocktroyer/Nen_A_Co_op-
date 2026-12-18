// NenBackendSubsystem.h
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "NenWorldState.h"
#include "NenFlowerTypes.h"
#include "NenBackendSubsystem.generated.h"

class FJsonObject;

// Keeps the player's login between launches
UCLASS()
class UNenAuthSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() FString RefreshToken;
	UPROPERTY() FString UserId;
};

DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnNenBackendResult, bool, bSuccess, const FString&, Json);
DECLARE_DYNAMIC_DELEGATE_OneParam(FOnNenBackendDone, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNenInboxChanged);

// Something attached to a letter: a flower, with the short note the sender wrote for it.
// Stored in the mailbox `items` column as {"flower":"<FlowerId>","color":"red","note":"..."}.
USTRUCT(BlueprintType)
struct FNenAttachment
{
	GENERATED_BODY()
	// Row name in the flower table (Project Settings -> Nen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nen|Mail") FName FlowerId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nen|Mail") ENenFlowerColor Color = ENenFlowerColor::Red;
	// What the sender wrote alongside this flower
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nen|Mail") FString Note;
};

// One pigeon delivery (a row of the `mailbox` table)
USTRUCT(BlueprintType)
struct FNenLetter
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") FString Id;
	// The three boxes of the letter: "Dear {To},", "{Body}", "Love, {From}".
	// To and From are only the names, tidied by FormatName. From is also the name in the mail list.
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") FString To;
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") FString Body;
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") FString From;
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") TArray<FNenAttachment> Attachments;
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") FDateTime SentAt;   // UTC
	// True for letters I wrote, false for letters my partner sent me
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") bool bSentByMe = false;
	// Received letters: I've opened it (no unread icon). Sent letters: my partner has opened it.
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail") bool bRead = false;
};

UCLASS(Config = Game)
class NEN_API UNenBackendSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// First launch: anonymous sign-up. Later launches: resume the saved session.
	void Login(TFunction<void(bool)> Done);

	// POST /rest/v1/rpc/<Fn>
	void CallRpc(const FString& Fn, const FString& JsonBody, TFunction<void(bool, const FString&)> Done);
	// GET / PATCH /rest/v1/<PathAndQuery>
	void Rest(const FString& Verb, const FString& PathAndQuery, const FString& JsonBody,
			  TFunction<void(bool, const FString&)> Done);

	// Blueprint version of CallRpc
	UFUNCTION(BlueprintCallable, Category = "Nen|Backend")
	void CallRpcBP(const FString& Fn, const FString& JsonBody, FOnNenBackendResult OnDone);

	UFUNCTION(BlueprintCallable, Category = "Nen|Backend")
	void LoginBP(FOnNenBackendDone OnDone);

	// Logs in only if needed; callers that arrive while a login is running share it
	void EnsureLoggedIn(TFunction<void(bool)> Done);

	// Forget the saved login, e.g. after deleting test users in the Supabase dashboard
	UFUNCTION(BlueprintCallable, Category = "Nen|Backend")
	void ResetLogin();

	// Save slot holding this window's login: "NenAuth", "NenAuth_PIE1", "NenAuth_B"...
	FString GetAuthSlot() const { return AuthSlot; }

	// Reads this player's couple. InviteCode is set while waiting for the partner,
	// and empty once they've joined (join_couple clears it).
	void FetchCouple(TFunction<void(bool bOk, bool bHasCouple, const FString& InviteCode, bool bPartnerJoined)> Done);

	UFUNCTION(BlueprintPure, Category = "Nen|Backend") FString GetUserId() const { return UserId; }
	// Which half of the couple I am: 1 created the invite code, 2 joined with it, 0 not known yet.
	// Known once the mail or the couple has been fetched.
	UFUNCTION(BlueprintPure, Category = "Nen|Backend") int32 GetPlayerNumber() const { return PlayerNumber; }

	// Which player wrote this letter: 1, 2, or 0 if not known yet
	UFUNCTION(BlueprintPure, Category = "Nen|Mail")
	int32 GetLetterPlayerNumber(const FNenLetter& Letter) const
	{
		return PlayerNumber == 0 ? 0 : Letter.bSentByMe ? PlayerNumber : 3 - PlayerNumber;
	}

	UFUNCTION(BlueprintPure, Category = "Nen|Backend") bool IsLoggedIn() const { return !AccessToken.IsEmpty(); }

	// ---- World state (the `world` column of player_state) ----

	// This player's world as last loaded / applied
	UPROPERTY(BlueprintReadOnly, Category = "Nen|World")
	FNenWorldState World;

	// Load my world, apply the partner's pending world events, then save + acknowledge them together.
	// Call after Login() succeeds. Fails if the player isn't paired yet (no player_state row).
	void SyncWorld(TFunction<void(bool)> Done);

	UFUNCTION(BlueprintCallable, Category = "Nen|World")
	void SyncWorldBP(FOnNenBackendDone OnDone);

	// Stream flow for a level ID such as "Ravine" (0 if nothing has happened there yet)
	UFUNCTION(BlueprintPure, Category = "Nen|World")
	float GetStreamFlow(const FString& LevelId) const;

	// Fill World from a player_state row returned by GET /rest/v1/player_state
	bool ParseWorld(const TSharedPtr<FJsonObject>& PlayerStateRow);

	// Upload World and acknowledge the events that changed it, in one call (save_world RPC)
	void SaveWorld(const TArray<FString>& AppliedEventIds, TFunction<void(bool)> Done);

	// ---- Mail (pigeon deliveries) ----

	// Every letter, sent and received, newest first (bSentByMe tells them apart).
	// Reading a letter keeps it here (bRead turns true); throwing it away moves it to Trash.
	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail")
	TArray<FNenLetter> Inbox;

	UPROPERTY(BlueprintReadOnly, Category = "Nen|Mail")
	TArray<FNenLetter> Trash;

	// Fires whenever Inbox or Trash changes: fetched, sent, read, trashed or restored
	UPROPERTY(BlueprintAssignable, Category = "Nen|Mail")
	FOnNenInboxChanged OnInboxChanged;

	// I sent a letter and the server accepted it (mailboxes send their pigeon off after this)
	UPROPERTY(BlueprintAssignable, Category = "Nen|Mail")
	FOnNenInboxChanged OnLetterSent;

	// Reload Inbox and Trash from the server (signs in first if needed)
	void FetchMail(TFunction<void(bool)> Done);

	UFUNCTION(BlueprintCallable, Category = "Nen|Mail")
	void FetchMailBP(FOnNenBackendDone OnDone);

	// Send the partner a letter; it's added to the top of Inbox when the server accepts it.
	// Done gets the raw response (Supabase's error body on failure).
	// To send flowers from the inventory, use UNenFlowerSubsystem::SendLetter, which also removes them.
	void SendPigeon(const FString& To, const FString& Body, const FString& From, const TArray<FNenAttachment>& Attachments,
					TFunction<void(bool, const FString&)> Done);

	UFUNCTION(BlueprintCallable, Category = "Nen|Mail")
	void SendPigeonBP(const FString& To, const FString& Body, const FString& From, const TArray<FNenAttachment>& Attachments,
					  FOnNenBackendDone OnDone);

	// Tidy a name typed on a letter: "  mary ann," -> "Mary Ann". Also drops a greeting typed along
	// with it ("Dear sam," -> "Sam", "Love, sam" -> "Sam"), which older letters have.
	UFUNCTION(BlueprintPure, Category = "Nen|Mail")
	static FString FormatName(const FString& Name);

	// Just the capitals: the first letter of each word. The rest is left as typed.
	static FString CapitalizeName(const FString& Name);

	// Clear the unread icon on received letters (Inbox or Trash), here and on the server
	UFUNCTION(BlueprintCallable, Category = "Nen|Mail")
	void MarkLettersRead(const TArray<FString>& LetterIds);

	// Move letters (sent or received) from Inbox to Trash. Only hides them for me, not my partner.
	UFUNCTION(BlueprintCallable, Category = "Nen|Mail")
	void TrashLetters(const TArray<FString>& LetterIds);

	// Move letters from Trash back to Inbox
	UFUNCTION(BlueprintCallable, Category = "Nen|Mail")
	void RestoreLetters(const TArray<FString>& LetterIds);

	// Any unread received letter in Inbox (thrown-away letters don't raise the mailbox flag)
	UFUNCTION(BlueprintPure, Category = "Nen|Mail")
	bool HasUnreadMail() const { return GetUnreadCount() > 0; }

	UFUNCTION(BlueprintPure, Category = "Nen|Mail")
	int32 GetUnreadCount() const;

private:
	// Applies one world_events row to World. Returns false for unknown types,
	// which stay unapplied so a newer build can handle them.
	bool ApplyWorldEvent(const TSharedPtr<FJsonObject>& Event);

	// Moves letters between Inbox and Trash locally, then calls set_mail_trashed
	void SetLettersTrashed(const TArray<FString>& LetterIds, bool bTrashed);

	UPROPERTY(Config) FString ProjectUrl;
	UPROPERTY(Config) FString PublishableKey;

	FString AccessToken;
	FString RefreshToken;
	FString UserId;
	int32 PlayerNumber = 0;

	// Loads Inbox and Trash; FetchMail makes sure we're signed in and know our player number first
	void FetchLetters(TFunction<void(bool)> Done);

	FString AuthSlot = TEXT("NenAuth");
	bool bShutDown = false;   // set in Deinitialize; late HTTP replies are ignored after this
	TArray<TFunction<void(bool)>> LoginWaiters;

	void Send(const FString& Verb, const FString& Url, const FString& Body, bool bWithUser,
			  TFunction<void(bool, const FString&)> Done);
	void HandleAuthResponse(bool bOk, const FString& Json, TFunction<void(bool)> Done);
};
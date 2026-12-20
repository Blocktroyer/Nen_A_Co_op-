// Nen - the player's flowers: picked in the world, and received in letters

#include "NenFlowerSubsystem.h"
#include "NenSettings.h"
#include "NenFlowerPickup.h"
#include "EngineUtils.h"
#include "Algo/Compare.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Dom/JsonObject.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogNenFlowers, Log, All);

void UNenFlowerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// The backend picks the login slot for this window; the inventory save follows it,
	// so each PIE window / -NenProfile keeps its own flowers.
	UNenBackendSubsystem* Backend = Collection.InitializeDependency<UNenBackendSubsystem>();
	FString Suffix = Backend ? Backend->GetAuthSlot() : FString();
	Suffix.RemoveFromStart(TEXT("NenAuth"));
	SaveSlot = TEXT("NenInventory") + Suffix;

	if (const UNenInventorySave* Loaded = Cast<UNenInventorySave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0)))
	{
		Picked = Loaded->Picked;
		CollectedPickups = Loaded->CollectedPickups;
		Planted = Loaded->Planted;
		UsedReceived = Loaded->UsedReceived;
		StoryValues = Loaded->StoryValues;
	}

	if (Backend)
	{
		Backend->OnInboxChanged.AddDynamic(this, &UNenFlowerSubsystem::HandleInboxChanged);
	}
	RebuildReceived();
}

void UNenFlowerSubsystem::Deinitialize()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		GameInstance->GetTimerManager().ClearTimer(UploadTimer);
	}
	if (UNenBackendSubsystem* Backend = GetGameInstance()->GetSubsystem<UNenBackendSubsystem>())
	{
		Backend->OnInboxChanged.RemoveDynamic(this, &UNenFlowerSubsystem::HandleInboxChanged);
	}
	Super::Deinitialize();
}

TArray<FNenFlowerItem> UNenFlowerSubsystem::GetAllFlowers() const
{
	TArray<FNenFlowerItem> All = Picked;
	All.Append(Received);
	return All;
}

FNenFlowerItem UNenFlowerSubsystem::AddPickedFlower(FName FlowerId, ENenFlowerColor Color)
{
	FNenFlowerItem Item;
	Item.Uid = FGuid::NewGuid();
	Item.FlowerId = FlowerId;
	Item.Color = Color;
	Item.ObtainedAt = FDateTime::UtcNow();
	Picked.Add(Item);

	Save();
	OnInventoryChanged.Broadcast();
	return Item;
}

int32 UNenFlowerSubsystem::ClearPickedFlowers()
{
	const int32 Removed = Picked.Num();
	Picked.Reset();
	CollectedPickups.Reset();   // one-time pickups come back on the next level load
	Save();
	if (Removed > 0)
	{
		OnInventoryChanged.Broadcast();
	}
	return Removed;
}

int32 UNenFlowerSubsystem::ResetGoldenFlowers()
{
	const int32 Removed = Picked.RemoveAll([](const FNenFlowerItem& Item)
	{
		return NenFlowerColor::IsGolden(Item.Color);
	});
	CollectedPickups.Reset();
	Save();
	if (Removed > 0)
	{
		OnInventoryChanged.Broadcast();   // the controller drops the flaps
	}
	return Removed;
}

void UNenFlowerSubsystem::SendLetter(const FString& To, const FString& Body, const FString& From,
                                     const TArray<FGuid>& FlowerUids, TFunction<void(bool, const FString&)> Done)
{
	UNenBackendSubsystem* Backend = GetGameInstance()->GetSubsystem<UNenBackendSubsystem>();
	if (!Backend)
	{
		Done(false, TEXT("no backend"));
		return;
	}

	TArray<FNenAttachment> Attachments;
	TArray<FGuid> Uids;
	for (const FGuid& Uid : FlowerUids)
	{
		const FNenFlowerItem* Item = Picked.FindByPredicate([&Uid](const FNenFlowerItem& It) { return It.Uid == Uid; });
		if (!Item || Uids.Contains(Uid))
		{
			UE_LOG(LogNenFlowers, Warning, TEXT("SendLetter: flower %s isn't in the picked inventory"), *Uid.ToString());
			Done(false, TEXT("flower not in inventory"));
			return;
		}
		Uids.Add(Uid);

		// No per-flower note: the letter is the note
		FNenAttachment& Attachment = Attachments.AddDefaulted_GetRef();
		Attachment.FlowerId = Item->FlowerId;
		Attachment.Color = Item->Color;
	}

	TWeakObjectPtr<UNenFlowerSubsystem> WeakThis(this);
	Backend->SendPigeon(To, Body, From, Attachments, [WeakThis, Uids, Done](bool bOk, const FString& Json)
	{
		// Only remove the flowers once the letter is really sent, so a failed send loses nothing
		if (bOk && WeakThis.IsValid() && Uids.Num() > 0)
		{
			WeakThis->Picked.RemoveAll([&Uids](const FNenFlowerItem& Item) { return Uids.Contains(Item.Uid); });
			WeakThis->Save();
			WeakThis->OnInventoryChanged.Broadcast();
		}
		Done(bOk, Json);
	});
}

void UNenFlowerSubsystem::SendLetterBP(const FString& To, const FString& Body, const FString& From,
                                       const TArray<FGuid>& FlowerUids, FOnNenBackendDone OnDone)
{
	SendLetter(To, Body, From, FlowerUids, [OnDone](bool bOk, const FString&) { OnDone.ExecuteIfBound(bOk); });
}

bool UNenFlowerSubsystem::FindFlowerDefinition(FName FlowerId, FNenFlowerDefinition& OutDefinition)
{
	const UDataTable* Table = GetDefault<UNenSettings>()->FlowerTable.LoadSynchronous();
	const FNenFlowerDefinition* Row = Table ? Table->FindRow<FNenFlowerDefinition>(FlowerId, TEXT("FindFlowerDefinition"), false) : nullptr;
	if (!Row)
	{
		return false;
	}
	OutDefinition = *Row;
	return true;
}

TArray<FName> UNenFlowerSubsystem::GetAllFlowerIds()
{
	const UDataTable* Table = GetDefault<UNenSettings>()->FlowerTable.LoadSynchronous();
	return Table ? Table->GetRowNames() : TArray<FName>();
}

FText UNenFlowerSubsystem::GetFlowerColorName(ENenFlowerColor Color)
{
	switch (Color)
	{
	case ENenFlowerColor::Blue:   return NSLOCTEXT("Nen", "FlowerBlue", "Blue");
	case ENenFlowerColor::White:  return NSLOCTEXT("Nen", "FlowerWhite", "White");
	case ENenFlowerColor::Gold:   return NSLOCTEXT("Nen", "FlowerGold", "Golden");
	default:                      return NSLOCTEXT("Nen", "FlowerRed", "Red");
	}
}

FText UNenFlowerSubsystem::GetFlowerDisplayName(FName FlowerId, ENenFlowerColor Color)
{
	FNenFlowerDefinition Definition;
	const FText Name = FindFlowerDefinition(FlowerId, Definition) && !Definition.DisplayName.IsEmpty()
		? Definition.DisplayName : FText::FromName(FlowerId);
	return FText::Format(NSLOCTEXT("Nen", "ColoredFlower", "{0} {1}"), GetFlowerColorName(Color), Name);
}

int32 UNenFlowerSubsystem::GetGoldenFlowerCount() const
{
	int32 Count = 0;
	for (const TArray<FNenFlowerItem>* List : { &Picked, &Received })
	{
		for (const FNenFlowerItem& Item : *List)
		{
			Count += NenFlowerColor::IsGolden(Item.Color) ? 1 : 0;
		}
	}
	return Count;
}

bool UNenFlowerSubsystem::IsPickupCollected(const FString& PickupKey) const
{
	return CollectedPickups.Contains(PickupKey);
}

void UNenFlowerSubsystem::MarkPickupCollected(const FString& PickupKey)
{
	if (!PickupKey.IsEmpty() && !CollectedPickups.Contains(PickupKey))
	{
		CollectedPickups.Add(PickupKey);
		Save();
	}
}

FText UNenFlowerSubsystem::GetFlowerDescription(FName FlowerId, ENenFlowerColor Color)
{
	FNenFlowerDefinition Definition;
	if (!FindFlowerDefinition(FlowerId, Definition))
	{
		return FText::GetEmpty();
	}
	const FText* ColorDescription = Definition.ColorDescriptions.Find(Color);
	if (!ColorDescription || ColorDescription->IsEmpty())
	{
		return Definition.Description;
	}
	if (Definition.Description.IsEmpty())
	{
		return *ColorDescription;
	}
	return FText::Format(NSLOCTEXT("Nen", "FlowerDescriptionWithColor", "{0}\n\n{1}"), Definition.Description, *ColorDescription);
}

TSoftObjectPtr<UTexture2D> UNenFlowerSubsystem::GetFlowerIcon(FName FlowerId, ENenFlowerColor Color)
{
	FNenFlowerDefinition Definition;
	if (!FindFlowerDefinition(FlowerId, Definition))
	{
		return nullptr;
	}
	const TSoftObjectPtr<UTexture2D>* ColorIcon = Definition.ColorIcons.Find(Color);
	return ColorIcon && !ColorIcon->IsNull() ? *ColorIcon : Definition.Icon;
}

void UNenFlowerSubsystem::SetFlowerIcon(UImage* Image, FName FlowerId, ENenFlowerColor Color)
{
	if (!Image)
	{
		return;
	}
	// Icons are small; loading on demand keeps the table from pulling every icon into memory at once
	if (UTexture2D* Icon = GetFlowerIcon(FlowerId, Color).LoadSynchronous())
	{
		Image->SetBrushFromTexture(Icon);
	}
	Image->SetColorAndOpacity(FLinearColor::White);   // icons are drawn in their own colours
}

FLinearColor UNenFlowerSubsystem::GetFlowerTint(FName FlowerId, ENenFlowerColor Color)
{
	FNenFlowerDefinition Definition;
	if (!FindFlowerDefinition(FlowerId, Definition))
	{
		Definition = FNenFlowerDefinition();   // use the default tints
	}
	const FLinearColor* Tint = Definition.PetalTints.Find(Color);
	return Tint ? *Tint : FLinearColor::White;
}

void UNenFlowerSubsystem::HandleInboxChanged()
{
	RebuildReceived();
	ScheduleUpload();   // the sent list comes from the mail too
}

void UNenFlowerSubsystem::RebuildReceived()
{
	const UNenBackendSubsystem* Backend = GetGameInstance()->GetSubsystem<UNenBackendSubsystem>();
	TArray<FNenFlowerItem> NewReceived;
	if (Backend)
	{
		for (const TArray<FNenLetter>* List : { &Backend->Inbox, &Backend->Trash })
		{
			for (const FNenLetter& Letter : *List)
			{
				if (Letter.bSentByMe)
				{
					continue;
				}
				for (int32 Index = 0; Index < Letter.Attachments.Num(); ++Index)
				{
					const FNenAttachment& Attachment = Letter.Attachments[Index];
					// The same id every time for this flower of this letter, so it can be chosen and planted
					FMD5 Md5;
					const FTCHARToUTF8 Source(*FString::Printf(TEXT("%s#%d"), *Letter.Id, Index));
					Md5.Update(reinterpret_cast<const uint8*>(Source.Get()), Source.Length());
					uint32 Digest[4];
					Md5.Final(reinterpret_cast<uint8*>(Digest));
					const FGuid Uid(Digest[0], Digest[1], Digest[2], Digest[3]);
					if (UsedReceived.Contains(Uid))
					{
						continue;   // planted
					}
					FNenFlowerItem& Item = NewReceived.AddDefaulted_GetRef();
					Item.Uid = Uid;
					Item.FlowerId = Attachment.FlowerId;
					Item.Color = Attachment.Color;
					Item.bReceived = true;
					Item.From = Letter.From;
					// The letter is the note (older letters may still carry a per-flower one)
					Item.Note = Attachment.Note.IsEmpty() ? Letter.Body : Attachment.Note;
					Item.LetterId = Letter.Id;
					Item.ObtainedAt = Letter.SentAt;
				}
			}
		}
	}
	NewReceived.StableSort([](const FNenFlowerItem& A, const FNenFlowerItem& B) { return A.ObtainedAt > B.ObtainedAt; });

	// Inbox changes for many reasons (read flags, trash); only tell listeners if the flowers changed
	const bool bChanged = NewReceived.Num() != Received.Num()
		|| !Algo::Compare(NewReceived, Received, [](const FNenFlowerItem& A, const FNenFlowerItem& B)
		   {
			   return A.LetterId == B.LetterId && A.FlowerId == B.FlowerId && A.Color == B.Color && A.Note == B.Note;
		   });
	if (bChanged)
	{
		Received = MoveTemp(NewReceived);
		OnInventoryChanged.Broadcast();
	}
}

void UNenFlowerSubsystem::Save()
{
	UNenInventorySave* SaveObj = Cast<UNenInventorySave>(UGameplayStatics::CreateSaveGameObject(UNenInventorySave::StaticClass()));
	SaveObj->Picked = Picked;
	SaveObj->CollectedPickups = CollectedPickups;
	SaveObj->Planted = Planted;
	SaveObj->UsedReceived = UsedReceived;
	SaveObj->StoryValues = StoryValues;
	UGameplayStatics::SaveGameToSlot(SaveObj, SaveSlot, 0);
	ScheduleUpload();
}

// ---------------------------------------------------------------- planting

bool UNenFlowerSubsystem::PlantFlower(const FGuid& Uid, const FString& PlanterKey, FNenFlowerItem& OutFlower)
{
	if (!Uid.IsValid())
	{
		return false;
	}
	const int32 PickedIndex = Picked.IndexOfByPredicate([&Uid](const FNenFlowerItem& It) { return It.Uid == Uid; });
	const int32 ReceivedIndex = Received.IndexOfByPredicate([&Uid](const FNenFlowerItem& It) { return It.Uid == Uid; });
	if (PickedIndex != INDEX_NONE)
	{
		OutFlower = Picked[PickedIndex];
		Picked.RemoveAt(PickedIndex);
	}
	else if (ReceivedIndex != INDEX_NONE)
	{
		OutFlower = Received[ReceivedIndex];
		Received.RemoveAt(ReceivedIndex);
		UsedReceived.AddUnique(Uid);
	}
	else
	{
		UE_LOG(LogNenFlowers, Warning, TEXT("PlantFlower: flower %s isn't in the inventory"), *Uid.ToString());
		return false;
	}

	FNenFlowerRecord& Record = Planted.AddDefaulted_GetRef();
	Record.FlowerId = OutFlower.FlowerId;
	Record.Color = OutFlower.Color;
	Record.Key = PlanterKey;
	Save();
	OnInventoryChanged.Broadcast();
	return true;
}

bool UNenFlowerSubsystem::FindPlantedFlower(const FString& PlanterKey, FNenFlowerRecord& OutFlower) const
{
	const FNenFlowerRecord* Found = Planted.FindByPredicate([&PlanterKey](const FNenFlowerRecord& R) { return R.Key == PlanterKey; });
	if (Found)
	{
		OutFlower = *Found;
	}
	return Found != nullptr;
}

void UNenFlowerSubsystem::ResetPlantersAndStory()
{
	// Planted received flowers come back from their letters; planted picked ones go back as picked
	TArray<FNenFlowerRecord> PickedBack = Planted;
	for (int32 Used = 0; Used < UsedReceived.Num() && PickedBack.Num() > 0; ++Used)
	{
		PickedBack.RemoveAt(PickedBack.Num() - 1);   // can't tell which were received: drop as many as were
	}
	for (const FNenFlowerRecord& Record : PickedBack)
	{
		FNenFlowerItem Item;
		Item.Uid = FGuid::NewGuid();
		Item.FlowerId = Record.FlowerId;
		Item.Color = Record.Color;
		Item.ObtainedAt = FDateTime::UtcNow();
		Picked.Add(Item);
	}
	Planted.Reset();
	UsedReceived.Reset();
	StoryValues.Reset();
	RebuildReceived();
	Save();
	OnInventoryChanged.Broadcast();
}

// ---------------------------------------------------------------- story

void UNenFlowerSubsystem::SetStoryValue(const FString& Key, const FString& Value)
{
	const FString* Existing = StoryValues.Find(Key);
	if (Key.IsEmpty() || (Existing && *Existing == Value))
	{
		return;
	}
	StoryValues.Add(Key, Value);
	Save();
}

bool UNenFlowerSubsystem::GetStoryValue(const FString& Key, FString& OutValue) const
{
	if (const FString* Found = StoryValues.Find(Key))
	{
		OutValue = *Found;
		return true;
	}
	return false;
}

// ---------------------------------------------------------------- server lists

void UNenFlowerSubsystem::RegisterUnpickedFlower(const FString& PickupKey, FName FlowerId, ENenFlowerColor Color)
{
	if (PickupKey.IsEmpty() || FlowerId.IsNone())
	{
		return;
	}
	const FNenFlowerRecord* Existing = Unpicked.Find(PickupKey);
	if (Existing && Existing->FlowerId == FlowerId && Existing->Color == Color)
	{
		return;
	}
	FNenFlowerRecord Record;
	Record.FlowerId = FlowerId;
	Record.Color = Color;
	Record.Key = PickupKey;
	Unpicked.Add(PickupKey, Record);
	ScheduleUpload();
}

void UNenFlowerSubsystem::UnregisterUnpickedFlower(const FString& PickupKey)
{
	if (Unpicked.Remove(PickupKey) > 0)
	{
		ScheduleUpload();
	}
}

TArray<FNenFlowerRecord> UNenFlowerSubsystem::GetUnpickedFlowers() const
{
	TArray<FNenFlowerRecord> Out;
	Unpicked.GenerateValueArray(Out);
	return Out;
}

TArray<FNenFlowerRecord> UNenFlowerSubsystem::GetSentFlowers() const
{
	TArray<FNenFlowerRecord> Out;
	if (const UNenBackendSubsystem* Backend = GetGameInstance()->GetSubsystem<UNenBackendSubsystem>())
	{
		for (const TArray<FNenLetter>* List : { &Backend->Inbox, &Backend->Trash })
		{
			for (const FNenLetter& Letter : *List)
			{
				if (!Letter.bSentByMe)
				{
					continue;
				}
				for (const FNenAttachment& Attachment : Letter.Attachments)
				{
					FNenFlowerRecord& Record = Out.AddDefaulted_GetRef();
					Record.FlowerId = Attachment.FlowerId;
					Record.Color = Attachment.Color;
				}
			}
		}
	}
	return Out;
}

namespace NenFlowerJson
{
	static TArray<TSharedPtr<FJsonValue>> ToJson(const TArray<FNenFlowerRecord>& Records)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FNenFlowerRecord& Record : Records)
		{
			if (Record.FlowerId.IsNone())
			{
				continue;
			}
			TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
			Obj->SetStringField(TEXT("id"), Record.FlowerId.ToString());
			Obj->SetStringField(TEXT("color"), NenFlowerColor::ToString(Record.Color));
			if (!Record.Key.IsEmpty())
			{
				Obj->SetStringField(TEXT("key"), Record.Key);
			}
			Out.Add(MakeShared<FJsonValueObject>(Obj));
		}
		return Out;
	}

	static TArray<FNenFlowerRecord> ToRecords(const TArray<FNenFlowerItem>& Items)
	{
		TArray<FNenFlowerRecord> Out;
		for (const FNenFlowerItem& Item : Items)
		{
			FNenFlowerRecord& Record = Out.AddDefaulted_GetRef();
			Record.FlowerId = Item.FlowerId;
			Record.Color = Item.Color;
		}
		return Out;
	}

	static TArray<FNenFlowerRecord> FromJson(const TSharedPtr<FJsonObject>& Data, const TCHAR* Field)
	{
		TArray<FNenFlowerRecord> Out;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Data.IsValid() || !Data->TryGetArrayField(Field, Values))
		{
			return Out;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Obj = Value.IsValid() ? Value->AsObject() : nullptr;
			FString Id, Color;
			if (!Obj.IsValid() || !Obj->TryGetStringField(TEXT("id"), Id) || Id.IsEmpty())
			{
				continue;
			}
			Obj->TryGetStringField(TEXT("color"), Color);
			FNenFlowerRecord& Record = Out.AddDefaulted_GetRef();
			Record.FlowerId = FName(*Id);
			Record.Color = NenFlowerColor::FromString(Color);
			Obj->TryGetStringField(TEXT("key"), Record.Key);
		}
		return Out;
	}
}

void UNenFlowerSubsystem::ScheduleUpload()
{
	UGameInstance* GameInstance = GetGameInstance();
	if (!GameInstance || GameInstance->GetTimerManager().IsTimerActive(UploadTimer))
	{
		return;
	}
	// Changes come in bursts (a level loading registers every flower): send them together
	GameInstance->GetTimerManager().SetTimer(UploadTimer, this, &UNenFlowerSubsystem::UploadFlowerState, 2.f, false);
}

void UNenFlowerSubsystem::UploadFlowerState()
{
	UNenBackendSubsystem* Backend = GetGameInstance()->GetSubsystem<UNenBackendSubsystem>();
	if (!Backend)
	{
		return;
	}
	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetNumberField(TEXT("v"), 1);
	Data->SetArrayField(TEXT("inventory"), NenFlowerJson::ToJson(NenFlowerJson::ToRecords(Picked)));
	Data->SetArrayField(TEXT("received"), NenFlowerJson::ToJson(NenFlowerJson::ToRecords(Received)));
	Data->SetArrayField(TEXT("unpicked"), NenFlowerJson::ToJson(GetUnpickedFlowers()));
	Data->SetArrayField(TEXT("sent"), NenFlowerJson::ToJson(GetSentFlowers()));
	Data->SetArrayField(TEXT("planted"), NenFlowerJson::ToJson(Planted));

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetObjectField(TEXT("p_data"), Data);
	FString BodyString;
	FJsonSerializer::Serialize(Body, TJsonWriterFactory<>::Create(&BodyString));

	TWeakObjectPtr<UNenBackendSubsystem> WeakBackend(Backend);
	Backend->EnsureLoggedIn([WeakBackend, BodyString](bool bLoggedIn)
	{
		if (!bLoggedIn || !WeakBackend.IsValid())
		{
			return;
		}
		WeakBackend->CallRpc(TEXT("save_flower_state"), BodyString, [](bool bOk, const FString& Json)
		{
			if (!bOk)
			{
				UE_LOG(LogNenFlowers, Warning, TEXT("Couldn't save flowers on the server (has Tools/sql/flower_state.sql been run?): %s"), *Json);
			}
		});
	});
}

void UNenFlowerSubsystem::FetchPartnerFlowers(TFunction<void(bool bOk, const FNenPartnerFlowers& Flowers)> Done)
{
	UNenBackendSubsystem* Backend = GetGameInstance()->GetSubsystem<UNenBackendSubsystem>();
	if (!Backend)
	{
		Done(false, FNenPartnerFlowers());
		return;
	}
	TWeakObjectPtr<UNenBackendSubsystem> WeakBackend(Backend);
	Backend->EnsureLoggedIn([WeakBackend, Done](bool bLoggedIn)
	{
		if (!bLoggedIn || !WeakBackend.IsValid())
		{
			Done(false, FNenPartnerFlowers());
			return;
		}
		WeakBackend->CallRpc(TEXT("get_partner_flower_state"), TEXT("{}"), [Done](bool bOk, const FString& Json)
		{
			TSharedPtr<FJsonObject> Data;
			if (!bOk || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Data) || !Data.IsValid())
			{
				// null: not paired, or the partner hasn't saved any flowers yet
				Done(false, FNenPartnerFlowers());
				return;
			}
			FNenPartnerFlowers Flowers;
			Flowers.Inventory = NenFlowerJson::FromJson(Data, TEXT("inventory"));
			Flowers.Received = NenFlowerJson::FromJson(Data, TEXT("received"));
			Flowers.Unpicked = NenFlowerJson::FromJson(Data, TEXT("unpicked"));
			Flowers.Sent = NenFlowerJson::FromJson(Data, TEXT("sent"));
			Flowers.Planted = NenFlowerJson::FromJson(Data, TEXT("planted"));
			Done(true, Flowers);
		});
	});
}

void UNenFlowerSubsystem::FetchPartnerFlowersBP(FOnNenPartnerFlowersFetched OnDone)
{
	FetchPartnerFlowers([OnDone](bool bOk, const FNenPartnerFlowers& Flowers) { OnDone.ExecuteIfBound(bOk, Flowers); });
}

// ---------------------------------------------------------------- test console commands

#if !UE_BUILD_SHIPPING
namespace NenFlowerConsole
{
	static void Print(const FString& Message, bool bError = false)
	{
		UE_LOG(LogNenFlowers, Log, TEXT("%s"), *Message);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 10.f, bError ? FColor::Red : FColor::Green, Message);
		}
	}

	static UNenFlowerSubsystem* GetFlowers(UWorld* World)
	{
		UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		UNenFlowerSubsystem* Flowers = GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
		if (!Flowers)
		{
			Print(TEXT("Flowers not available (run this while playing)"), true);
		}
		return Flowers;
	}

	static FString Describe(const FNenFlowerItem& Item)
	{
		FNenFlowerDefinition Definition;
		FString Name = UNenFlowerSubsystem::GetFlowerDisplayName(Item.FlowerId, Item.Color).ToString();
		if (!UNenFlowerSubsystem::FindFlowerDefinition(Item.FlowerId, Definition))
		{
			Name += TEXT(" (not in flower table)");
		}
		return Item.bReceived
			? FString::Printf(TEXT("  %s  from %s: \"%s\""), *Name, Item.From.IsEmpty() ? TEXT("partner") : *Item.From, *Item.Note)
			: FString::Printf(TEXT("  %s  (picked)"), *Name);
	}

	static FAutoConsoleCommandWithWorldAndArgs PickFlowerCmd(
		TEXT("nen.PickFlower"),
		TEXT("Add a picked flower to the inventory. Usage: nen.PickFlower Lily [red|blue|white|gold] (random colour if left out)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 1)
			{
				Print(TEXT("Usage: nen.PickFlower <FlowerId> [red|blue|white|gold]   (IDs are the row names of the flower table)"), true);
				return;
			}
			if (UNenFlowerSubsystem* Flowers = GetFlowers(World))
			{
				const FName FlowerId(*Args[0]);
				const ENenFlowerColor Color = Args.Num() > 1 ? NenFlowerColor::FromString(Args[1]) : NenFlowerColor::Random();
				Print(TEXT("Picked:") + Describe(Flowers->AddPickedFlower(FlowerId, Color)));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs FlowersCmd(
		TEXT("nen.Flowers"),
		TEXT("List picked and received flowers. Usage: nen.Flowers (run nen.Sync first to load received ones)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UNenFlowerSubsystem* Flowers = GetFlowers(World))
			{
				const TArray<FNenFlowerItem> All = Flowers->GetAllFlowers();
				Print(FString::Printf(TEXT("Flowers: %d picked, %d received, %d golden (= flaps)"),
					Flowers->Picked.Num(), Flowers->Received.Num(), Flowers->GetGoldenFlowerCount()));
				for (const FNenFlowerItem& Item : All)
				{
					Print(Describe(Item));
				}
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs ClearFlowersCmd(
		TEXT("nen.ClearFlowers"),
		TEXT("Delete every picked flower from this window's local inventory and let golden flowers respawn. Received flowers come from mail and stay."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UNenFlowerSubsystem* Flowers = GetFlowers(World))
			{
				const int32 Removed = Flowers->ClearPickedFlowers();
				Print(FString::Printf(TEXT("Cleared %d picked flower(s); golden flowers respawn on the next level load. %d received flower(s) remain (they come from mail)."),
					Removed, Flowers->Received.Num()));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs ResetStoryCmd(
		TEXT("nen.ResetStory"),
		TEXT("Take every planted flower back into the inventory and forget story progress (sobbing stones...). Restart the level to see it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UNenFlowerSubsystem* Flowers = GetFlowers(World))
			{
				Flowers->ResetPlantersAndStory();
				Print(TEXT("Planters and story reset. Restart the level to see it."));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs PartnerFlowersCmd(
		TEXT("nen.PartnerFlowers"),
		TEXT("Print the partner's flower lists as saved on the server."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			UNenFlowerSubsystem* Flowers = GetFlowers(World);
			if (!Flowers)
			{
				return;
			}
			Flowers->UploadFlowerState();
			Flowers->FetchPartnerFlowers([](bool bOk, const FNenPartnerFlowers& Partner)
			{
				if (!bOk)
				{
					Print(TEXT("No partner flowers: not paired, the partner hasn't played since flower_state.sql, or it hasn't been run."), true);
					return;
				}
				auto Line = [](const TCHAR* Label, const TArray<FNenFlowerRecord>& List)
				{
					TArray<FString> Names;
					for (const FNenFlowerRecord& R : List)
					{
						Names.Add(UNenFlowerSubsystem::GetFlowerDisplayName(R.FlowerId, R.Color).ToString());
					}
					Print(FString::Printf(TEXT("%s (%d): %s"), Label, List.Num(), *FString::Join(Names, TEXT(", "))));
				};
				Line(TEXT("Not picked"), Partner.Unpicked);
				Line(TEXT("Inventory"), Partner.Inventory);
				Line(TEXT("Received"), Partner.Received);
				Line(TEXT("Sent"), Partner.Sent);
				Line(TEXT("Planted"), Partner.Planted);
			});
		}));

	static FAutoConsoleCommandWithWorldAndArgs ResetLevelCmd(
		TEXT("nen.ResetLevel"),
		TEXT("Put every picked flower in this level back, and take the picked golden flowers out of the inventory so they can be picked again. Other flowers you picked stay in the inventory."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			UNenFlowerSubsystem* Flowers = GetFlowers(World);
			if (!Flowers || !World)
			{
				return;
			}
			const int32 Removed = Flowers->ResetGoldenFlowers();
			int32 Restored = 0;
			for (TActorIterator<ANenFlowerPickup> It(World); It; ++It)
			{
				if (It->IsPicked())
				{
					It->ResetPickup();
					Restored += It->IsPicked() ? 0 : 1;   // a golden flower mid-cutscene stays picked
				}
			}
			Print(FString::Printf(TEXT("Reset level: %d flower(s) back in the level, %d golden flower(s) removed from the inventory (%d flaps now)."),
				Restored, Removed, Flowers->GetGoldenFlowerCount()));
		}));

	static FAutoConsoleCommandWithWorldAndArgs SendFlowerCmd(
		TEXT("nen.SendFlower"),
		TEXT("Send your partner a picked flower in a letter. Usage: nen.SendFlower Tulip for your desk (the rest is the letter)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 1)
			{
				Print(TEXT("Usage: nen.SendFlower <FlowerId> [letter text]"), true);
				return;
			}
			UNenFlowerSubsystem* Flowers = GetFlowers(World);
			if (!Flowers)
			{
				return;
			}
			const FName FlowerId(*Args[0]);
			const FNenFlowerItem* Item = Flowers->Picked.FindByPredicate(
				[FlowerId](const FNenFlowerItem& It) { return It.FlowerId == FlowerId; });
			if (!Item)
			{
				Print(FString::Printf(TEXT("No picked %s. Run nen.PickFlower %s first."), *Args[0], *Args[0]), true);
				return;
			}

			FString Body;
			for (int32 i = 1; i < Args.Num(); ++i)
			{
				Body += (i > 1 ? TEXT(" ") : TEXT("")) + Args[i];
			}
			Flowers->SendLetter(TEXT(""), Body.IsEmpty() ? TEXT("(a flower)") : Body, TEXT("nen.SendFlower"), { Item->Uid },
				[FlowerName = Args[0]](bool bOk, const FString& Json)
				{
					Print(bOk ? TEXT("Flower sent: ") + FlowerName : TEXT("SendFlower failed: ") + Json, !bOk);
				});
		}));
}
#endif // !UE_BUILD_SHIPPING

// Nen - project-wide game settings (Project Settings -> Game -> Nen)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NenSettings.generated.h"

class UDataTable;
class UNenDialogueWidget;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Nen"))
class NEN_API UNenSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	UNenSettings();

	/** DataTable of FNenFlowerDefinition rows; each row name is a flower ID */
	UPROPERTY(Config, EditAnywhere, Category="Flowers", meta=(RequiredAssetDataTags="RowStructure=/Script/Nen.NenFlowerDefinition"))
	TSoftObjectPtr<UDataTable> FlowerTable;

	/** Widget Blueprint (parent class: Nen Dialogue Widget) the dialogue manager shows */
	UPROPERTY(Config, EditAnywhere, Category="Dialogue")
	TSoftClassPtr<UNenDialogueWidget> DialogueWidgetClass;
};

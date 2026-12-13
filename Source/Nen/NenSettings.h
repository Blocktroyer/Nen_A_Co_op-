// Nen - project-wide game settings (Project Settings -> Game -> Nen)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NenSettings.generated.h"

class UDataTable;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Nen"))
class NEN_API UNenSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	UNenSettings();

	/** DataTable of FNenFlowerDefinition rows; each row name is a flower ID */
	UPROPERTY(Config, EditAnywhere, Category="Flowers", meta=(RequiredAssetDataTags="RowStructure=/Script/Nen.NenFlowerDefinition"))
	TSoftObjectPtr<UDataTable> FlowerTable;
};

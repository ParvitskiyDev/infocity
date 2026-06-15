#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DataProcessorSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Data Processor Plugin"))
class DATAPROCESSORPLUGIN_API UDataProcessorSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UDataProcessorSettings();

    virtual FName GetCategoryName() const override { return FName("Plugins"); }

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Broker Connection")
    FString m_BrokerHost;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Broker Connection")
    int32 m_BrokerPort;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Broker Connection")
    FString m_BrokerUsername;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Broker Connection")
    FString m_BrokerPassword;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Broker Connection")
    FString m_QueueDestination;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Database")
    FString m_DatabaseFileName;
};

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FileParserSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "File Parser Plugin"))
class FILEPARSERPLUGIN_API UFileParserSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UFileParserSettings();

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
};

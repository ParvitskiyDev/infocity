#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DataProcessorSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnModuleStateUpdated,
    const FString&, ModuleCategoryID,
    const FString&, ModuleState);

class FStompConsumerWorker;

UCLASS(BlueprintType)
class DATAPROCESSORPLUGIN_API UDataProcessorSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UPROPERTY(BlueprintAssignable, Category = "DataProcessor")
    FOnModuleStateUpdated OnModuleStateUpdated;

    void HandleReceivedMessage(const FString& CategoryId, const FString& State);

private:
    void InitDatabase();
    void UpsertModuleState(const FString& CategoryId, const FString& State);

    TUniquePtr<FStompConsumerWorker> m_ConsumerWorker;
    FRunnableThread*                 m_ConsumerThread;

    FString m_DatabasePath;
};

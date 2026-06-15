#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ModuleStatusWidget.generated.h"

UCLASS(Abstract)
class INFOCITY_API UModuleStatusWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintImplementableEvent, Category = "ModuleStatus")
    void OnModuleUpdated(const FString& ModuleCategoryID, const FString& ModuleState);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    UFUNCTION()
    void HandleModuleStateUpdated(const FString& ModuleCategoryID, const FString& ModuleState);
};

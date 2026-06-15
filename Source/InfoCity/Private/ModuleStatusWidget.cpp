#include "ModuleStatusWidget.h"
#include "DataProcessorSubsystem.h"
#include "Engine/GameInstance.h"

void UModuleStatusWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UDataProcessorSubsystem* Sub = GI->GetSubsystem<UDataProcessorSubsystem>())
        {
            Sub->OnModuleStateUpdated.AddDynamic(
                this, &UModuleStatusWidget::HandleModuleStateUpdated);
        }
    }
}

void UModuleStatusWidget::NativeDestruct()
{
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UDataProcessorSubsystem* Sub = GI->GetSubsystem<UDataProcessorSubsystem>())
        {
            Sub->OnModuleStateUpdated.RemoveDynamic(
                this, &UModuleStatusWidget::HandleModuleStateUpdated);
        }
    }

    Super::NativeDestruct();
}

void UModuleStatusWidget::HandleModuleStateUpdated(const FString& ModuleCategoryID,
                                                    const FString& ModuleState)
{
    OnModuleUpdated(ModuleCategoryID, ModuleState);
}

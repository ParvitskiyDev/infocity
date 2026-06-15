#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "InfoCityGameMode.generated.h"

class UModuleStatusWidget;

UCLASS()
class INFOCITY_API AInfoCityGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AInfoCityGameMode();

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
    TSubclassOf<UModuleStatusWidget> m_ModuleStatusWidgetClass;

private:
    UModuleStatusWidget* m_StatusWidget;
};

#include "InfoCityGameMode.h"
#include "ModuleStatusWidget.h"
#include "Blueprint/UserWidget.h"

AInfoCityGameMode::AInfoCityGameMode()
    : m_StatusWidget(nullptr)
{
}

void AInfoCityGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (!m_ModuleStatusWidgetClass) return;

    m_StatusWidget = CreateWidget<UModuleStatusWidget>(GetWorld(), m_ModuleStatusWidgetClass);
    if (m_StatusWidget)
        m_StatusWidget->AddToViewport();
}

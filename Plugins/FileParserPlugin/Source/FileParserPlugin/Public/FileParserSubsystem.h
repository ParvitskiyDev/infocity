#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FileParserSubsystem.generated.h"

UCLASS()
class FILEPARSERPLUGIN_API UFileParserSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    bool Tick(float DeltaTime);
    void ScanAndDispatch();

    FDelegateHandle m_TickHandle;
};

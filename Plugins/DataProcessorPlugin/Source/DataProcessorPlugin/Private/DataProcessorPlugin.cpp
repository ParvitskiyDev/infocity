#include "DataProcessorPlugin.h"

DEFINE_LOG_CATEGORY(LogDataProcessor);

void FDataProcessorPluginModule::StartupModule()
{
    UE_LOG(LogDataProcessor, Log, TEXT("DataProcessorPlugin started"));
}

void FDataProcessorPluginModule::ShutdownModule()
{
    UE_LOG(LogDataProcessor, Log, TEXT("DataProcessorPlugin stopped"));
}

IMPLEMENT_MODULE(FDataProcessorPluginModule, DataProcessorPlugin)

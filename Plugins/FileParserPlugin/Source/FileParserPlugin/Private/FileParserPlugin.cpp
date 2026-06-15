#include "FileParserPlugin.h"

DEFINE_LOG_CATEGORY(LogFileParser);

void FFileParserPluginModule::StartupModule()
{
    UE_LOG(LogFileParser, Log, TEXT("FileParserPlugin started"));
}

void FFileParserPluginModule::ShutdownModule()
{
    UE_LOG(LogFileParser, Log, TEXT("FileParserPlugin stopped"));
}

IMPLEMENT_MODULE(FFileParserPluginModule, FileParserPlugin)

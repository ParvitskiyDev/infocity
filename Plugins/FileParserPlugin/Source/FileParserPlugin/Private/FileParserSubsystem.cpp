#include "FileParserSubsystem.h"
#include "FileParserPlugin.h"
#include "FileParserSettings.h"
#include "StompClient.h"

#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Async/Async.h"
#include "Ticker.h"

#include "XmlParser/Public/XmlFile.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

static const TArray<FString> GModuleStates = {TEXT("Online"), TEXT("Run"), TEXT("NotReady"), TEXT("Offline")};

static void ProcessXmlFile(const FString& FilePath, const UFileParserSettings* Settings)
{
    FXmlFile XmlFile(FilePath, EConstructMethod::ConstructFromFile);
    if (!XmlFile.IsValid())
    {
        UE_LOG(LogFileParser, Warning, TEXT("Invalid XML: %s"), *FilePath);
        return;
    }

    const FXmlNode* Root = XmlFile.GetRootNode();
    if (!Root)
    {
        UE_LOG(LogFileParser, Warning, TEXT("No root node: %s"), *FilePath);
        return;
    }

    FString PackageId;
    if (const FXmlNode* PkgNode = Root->FindChildNode(TEXT("PackageID")))
        PackageId = PkgNode->GetContent();

    TArray<TSharedPtr<FJsonValue>> ModulesArray;

    for (const FXmlNode* DeviceNode : Root->GetChildrenNodes())
    {
        if (DeviceNode->GetTag() != TEXT("DeviceStatus")) continue;

        const FXmlNode* CatNode   = DeviceNode->FindChildNode(TEXT("ModuleCategoryID"));
        const FXmlNode* IdxNode   = DeviceNode->FindChildNode(TEXT("IndexWithinRole"));
        const FXmlNode* CtrlNode  = DeviceNode->FindChildNode(TEXT("ControlStatus"));

        if (!CatNode || !CtrlNode) continue;

        const FString CategoryId = CatNode->GetContent();
        const int32   Index      = IdxNode ? FCString::Atoi(*IdxNode->GetContent()) : 0;

        FString OriginalState;
        const FString InnerXml = CtrlNode->GetContent();
        FXmlFile InnerFile(InnerXml, EConstructMethod::ConstructFromBuffer);
        if (InnerFile.IsValid())
        {
            if (const FXmlNode* InnerRoot = InnerFile.GetRootNode())
            {
                if (const FXmlNode* StateNode = InnerRoot->FindChildNode(TEXT("ModuleState")))
                    OriginalState = StateNode->GetContent();
            }
        }

        const FString NewState = GModuleStates[FMath::RandRange(0, GModuleStates.Num() - 1)];

        UE_LOG(LogFileParser, Verbose, TEXT("%s[%d]: %s -> %s"),
               *CategoryId, Index, *OriginalState, *NewState);

        TSharedPtr<FJsonObject> Module = MakeShared<FJsonObject>();
        Module->SetStringField(TEXT("ModuleCategoryID"), CategoryId);
        Module->SetNumberField(TEXT("IndexWithinRole"),  static_cast<double>(Index));
        Module->SetStringField(TEXT("ModuleState"),      NewState);
        ModulesArray.Add(MakeShared<FJsonValueObject>(Module));
    }

    if (ModulesArray.IsEmpty())
    {
        UE_LOG(LogFileParser, Warning, TEXT("No DeviceStatus entries in %s"), *FilePath);
        return;
    }

    TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("PackageID"), PackageId);
    Payload->SetArrayField(TEXT("Modules"),    ModulesArray);

    FString JsonStr;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonStr);
    FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);

    FStompClient Client(Settings->m_BrokerHost, Settings->m_BrokerPort,
                        Settings->m_BrokerUsername, Settings->m_BrokerPassword);

    if (!Client.Connect())
    {
        UE_LOG(LogFileParser, Error, TEXT("Cannot connect to broker at %s:%d"),
               *Settings->m_BrokerHost, Settings->m_BrokerPort);
        return;
    }

    if (Client.Publish(Settings->m_QueueDestination, JsonStr))
        UE_LOG(LogFileParser, Log, TEXT("Published %d modules from %s"),
               ModulesArray.Num(), *FPaths::GetCleanFilename(FilePath));
    else
        UE_LOG(LogFileParser, Error, TEXT("Publish failed for %s"), *FilePath);
}

void UFileParserSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    FTickerDelegate Delegate = FTickerDelegate::CreateUObject(this, &UFileParserSubsystem::Tick);
    m_TickHandle = FTicker::GetCoreTicker().AddTicker(Delegate, 1.0f);

    UE_LOG(LogFileParser, Log, TEXT("FileParserSubsystem initialised — scanning every 1 s"));
}

void UFileParserSubsystem::Deinitialize()
{
    FTicker::GetCoreTicker().RemoveTicker(m_TickHandle);
    Super::Deinitialize();
}

bool UFileParserSubsystem::Tick(float /*DeltaTime*/)
{
    ScanAndDispatch();
    return true;
}

void UFileParserSubsystem::ScanAndDispatch()
{
    const FString InputDir = FPaths::ProjectSavedDir() / TEXT("Input");

    if (!FPaths::DirectoryExists(InputDir))
    {
        IFileManager::Get().MakeDirectory(*InputDir, true);
        return;
    }

    TArray<FString> XmlFiles;
    IFileManager::Get().FindFiles(XmlFiles, *InputDir, TEXT("*.xml"));

    for (const FString& FileName : XmlFiles)
    {
        const FString FullPath = InputDir / FileName;

        const UFileParserSettings* Settings = GetDefault<UFileParserSettings>();
        const FString              BrokerHost  = Settings->m_BrokerHost;
        const int32                BrokerPort  = Settings->m_BrokerPort;
        const FString              BrokerUser  = Settings->m_BrokerUsername;
        const FString              BrokerPass  = Settings->m_BrokerPassword;
        const FString              QueueDest   = Settings->m_QueueDestination;

        Async(EAsyncExecution::Thread, [FullPath, BrokerHost, BrokerPort, BrokerUser, BrokerPass, QueueDest]()
        {
            struct FLocalSettings
            {
                FString m_BrokerHost;
                int32   m_BrokerPort;
                FString m_BrokerUsername;
                FString m_BrokerPassword;
                FString m_QueueDestination;
            } Local { BrokerHost, BrokerPort, BrokerUser, BrokerPass, QueueDest };

            FXmlFile XmlFile(FullPath, EConstructMethod::ConstructFromFile);
            if (!XmlFile.IsValid())
            {
                UE_LOG(LogFileParser, Warning, TEXT("Invalid XML: %s"), *FullPath);
                return;
            }

            const FXmlNode* Root = XmlFile.GetRootNode();
            if (!Root) return;

            FString PackageId;
            if (const FXmlNode* PkgNode = Root->FindChildNode(TEXT("PackageID")))
                PackageId = PkgNode->GetContent();

            TArray<TSharedPtr<FJsonValue>> ModulesArray;

            for (const FXmlNode* DevNode : Root->GetChildrenNodes())
            {
                if (DevNode->GetTag() != TEXT("DeviceStatus")) continue;

                const FXmlNode* CatNode  = DevNode->FindChildNode(TEXT("ModuleCategoryID"));
                const FXmlNode* IdxNode  = DevNode->FindChildNode(TEXT("IndexWithinRole"));
                const FXmlNode* CtrlNode = DevNode->FindChildNode(TEXT("ControlStatus"));
                if (!CatNode || !CtrlNode) continue;

                const FString CategoryId = CatNode->GetContent();
                const int32   Idx        = IdxNode ? FCString::Atoi(*IdxNode->GetContent()) : 0;

                FString OrigState;
                FXmlFile Inner(CtrlNode->GetContent(), EConstructMethod::ConstructFromBuffer);
                if (Inner.IsValid())
                {
                    if (const FXmlNode* IR = Inner.GetRootNode())
                    {
                        if (const FXmlNode* SN = IR->FindChildNode(TEXT("ModuleState")))
                            OrigState = SN->GetContent();
                    }
                }

                const FString NewState = GModuleStates[FMath::RandRange(0, GModuleStates.Num() - 1)];
                UE_LOG(LogFileParser, Verbose, TEXT("%s[%d] %s -> %s"),
                       *CategoryId, Idx, *OrigState, *NewState);

                TSharedPtr<FJsonObject> M = MakeShared<FJsonObject>();
                M->SetStringField(TEXT("ModuleCategoryID"), CategoryId);
                M->SetNumberField(TEXT("IndexWithinRole"),  static_cast<double>(Idx));
                M->SetStringField(TEXT("ModuleState"),      NewState);
                ModulesArray.Add(MakeShared<FJsonValueObject>(M));
            }

            if (ModulesArray.IsEmpty()) return;

            TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
            Payload->SetStringField(TEXT("PackageID"), PackageId);
            Payload->SetArrayField(TEXT("Modules"),    ModulesArray);

            FString JsonStr;
            TSharedRef<TJsonWriter<>> W = TJsonWriterFactory<>::Create(&JsonStr);
            FJsonSerializer::Serialize(Payload.ToSharedRef(), W);

            FStompClient Client(Local.m_BrokerHost, Local.m_BrokerPort,
                                Local.m_BrokerUsername, Local.m_BrokerPassword);

            if (!Client.Connect())
            {
                UE_LOG(LogFileParser, Error, TEXT("Broker unavailable for %s"), *FullPath);
                return;
            }

            if (Client.Publish(Local.m_QueueDestination, JsonStr))
                UE_LOG(LogFileParser, Log, TEXT("Published %d modules from %s"),
                       ModulesArray.Num(), *FPaths::GetCleanFilename(FullPath));
            else
                UE_LOG(LogFileParser, Error, TEXT("Publish failed: %s"), *FullPath);
        });
    }
}

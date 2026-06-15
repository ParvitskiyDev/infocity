#include "DataProcessorSubsystem.h"
#include "DataProcessorPlugin.h"
#include "DataProcessorSettings.h"
#include "StompClient.h"

#include "Async/Async.h"
#include "Misc/Paths.h"
#include "HAL/RunnableThread.h"
#include "HAL/Runnable.h"
#include "HAL/PlatformProcess.h"
#include "HAL/ThreadSafeBool.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"

#include "SQLiteDatabase.h"

class FStompConsumerWorker : public FRunnable
{
public:
    FStompConsumerWorker(const FString& Host, int32 Port,
                         const FString& User, const FString& Pass,
                         const FString& Queue,
                         TFunction<void(const FString&, const FString&)> Callback)
        : m_Host(Host), m_Port(Port), m_User(User), m_Pass(Pass)
        , m_Queue(Queue), m_Callback(MoveTemp(Callback))
        , m_bStop(false)
    {}

    virtual bool Init() override { return true; }

    virtual uint32 Run() override
    {
        while (!m_bStop)
        {
            FStompClient Client(m_Host, m_Port, m_User, m_Pass);

            if (!Client.Connect())
            {
                UE_LOG(LogDataProcessor, Warning,
                       TEXT("Consumer: cannot reach broker at %s:%d — retrying in 5 s"),
                       *m_Host, m_Port);
                FPlatformProcess::Sleep(5.0f);
                continue;
            }

            if (!Client.Subscribe(m_Queue))
            {
                UE_LOG(LogDataProcessor, Error, TEXT("Consumer: subscribe failed"));
                FPlatformProcess::Sleep(5.0f);
                continue;
            }

            UE_LOG(LogDataProcessor, Log, TEXT("Consumer: subscribed to %s"), *m_Queue);

            while (!m_bStop)
            {
                FString Cmd, Body;
                TMap<FString, FString> Headers;

                if (!Client.ReadNextFrame(Cmd, Headers, Body, 1.0f))
                    continue;

                if (Cmd != TEXT("MESSAGE")) continue;

                TSharedPtr<FJsonObject> Json;
                TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
                if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
                {
                    UE_LOG(LogDataProcessor, Warning, TEXT("Consumer: invalid JSON: %s"), *Body);
                    continue;
                }

                const TArray<TSharedPtr<FJsonValue>>* ModulesArr = nullptr;
                if (!Json->TryGetArrayField(TEXT("Modules"), ModulesArr)) continue;

                for (const TSharedPtr<FJsonValue>& Entry : *ModulesArr)
                {
                    const TSharedPtr<FJsonObject>* Obj = nullptr;
                    if (!Entry->TryGetObject(Obj)) continue;

                    FString CategoryId, State;
                    (*Obj)->TryGetStringField(TEXT("ModuleCategoryID"), CategoryId);
                    (*Obj)->TryGetStringField(TEXT("ModuleState"),       State);

                    if (!CategoryId.IsEmpty() && !State.IsEmpty())
                        m_Callback(CategoryId, State);
                }
            }
        }
        return 0;
    }

    virtual void Stop() override { m_bStop = true; }

private:
    FString m_Host, m_User, m_Pass, m_Queue;
    int32   m_Port;
    TFunction<void(const FString&, const FString&)> m_Callback;
    FThreadSafeBool m_bStop;
};

void UDataProcessorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    const UDataProcessorSettings* Settings = GetDefault<UDataProcessorSettings>();
    m_DatabasePath = FPaths::ProjectSavedDir() / Settings->m_DatabaseFileName;

    InitDatabase();

    const FString Host  = Settings->m_BrokerHost;
    const int32   Port  = Settings->m_BrokerPort;
    const FString User  = Settings->m_BrokerUsername;
    const FString Pass  = Settings->m_BrokerPassword;
    const FString Queue = Settings->m_QueueDestination;

    TWeakObjectPtr<UDataProcessorSubsystem> WeakThis(this);

    m_ConsumerWorker = MakeUnique<FStompConsumerWorker>(Host, Port, User, Pass, Queue,
        [WeakThis](const FString& CategoryId, const FString& State)
        {
            AsyncTask(ENamedThreads::GameThread,
                [WeakThis, CategoryId, State]()
                {
                    if (WeakThis.IsValid())
                        WeakThis->HandleReceivedMessage(CategoryId, State);
                });
        });

    m_ConsumerThread = FRunnableThread::Create(
        m_ConsumerWorker.Get(), TEXT("DataProcessorConsumer"), 0, TPri_Normal);

    UE_LOG(LogDataProcessor, Log, TEXT("DataProcessorSubsystem initialised, DB: %s"), *m_DatabasePath);
}

void UDataProcessorSubsystem::Deinitialize()
{
    if (m_ConsumerWorker)
        m_ConsumerWorker->Stop();

    if (m_ConsumerThread)
    {
        m_ConsumerThread->WaitForCompletion();
        delete m_ConsumerThread;
        m_ConsumerThread = nullptr;
    }

    Super::Deinitialize();
}

void UDataProcessorSubsystem::HandleReceivedMessage(const FString& CategoryId, const FString& State)
{
    UpsertModuleState(CategoryId, State);
    OnModuleStateUpdated.Broadcast(CategoryId, State);
}

void UDataProcessorSubsystem::InitDatabase()
{
    FSQLiteDatabase DB;
    if (!DB.Open(*m_DatabasePath, ESQLiteDatabaseOpenMode::ReadWriteCreate))
    {
        UE_LOG(LogDataProcessor, Error, TEXT("Cannot open SQLite DB at %s"), *m_DatabasePath);
        return;
    }

    const TCHAR* CreateSQL =
        TEXT("CREATE TABLE IF NOT EXISTS ModuleStates (")
        TEXT("  ModuleCategoryID TEXT PRIMARY KEY NOT NULL,")
        TEXT("  ModuleState      TEXT NOT NULL")
        TEXT(");");

    if (!DB.Execute(CreateSQL))
        UE_LOG(LogDataProcessor, Error, TEXT("Failed to create ModuleStates table"));
    else
        UE_LOG(LogDataProcessor, Log, TEXT("SQLite DB ready: %s"), *m_DatabasePath);
}

void UDataProcessorSubsystem::UpsertModuleState(const FString& CategoryId, const FString& State)
{
    FSQLiteDatabase DB;
    if (!DB.Open(*m_DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite))
    {
        UE_LOG(LogDataProcessor, Error, TEXT("Cannot open DB for upsert"));
        return;
    }

    FSQLitePreparedStatement Stmt;
    const bool bCreated = Stmt.Create(DB,
        TEXT("INSERT INTO ModuleStates (ModuleCategoryID, ModuleState) VALUES (?1, ?2)")
        TEXT(" ON CONFLICT(ModuleCategoryID) DO UPDATE SET ModuleState = excluded.ModuleState;"),
        ESQLitePreparedStatementFlags::Persistent);

    if (!bCreated)
    {
        UE_LOG(LogDataProcessor, Error, TEXT("Failed to prepare upsert statement"));
        return;
    }

    Stmt.SetBindingValueByIndex(1, CategoryId);
    Stmt.SetBindingValueByIndex(2, State);

    if (!Stmt.Execute())
        UE_LOG(LogDataProcessor, Error, TEXT("Upsert failed for %s"), *CategoryId);
    else
        UE_LOG(LogDataProcessor, Verbose, TEXT("DB: %s = %s"), *CategoryId, *State);
}

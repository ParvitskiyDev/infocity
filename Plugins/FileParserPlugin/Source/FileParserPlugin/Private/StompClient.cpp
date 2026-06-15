#include "StompClient.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformProcess.h"

FStompClient::FStompClient(const FString& Host, int32 Port,
                           const FString& Username, const FString& Password)
    : m_Socket(nullptr)
    , m_Host(Host)
    , m_Port(Port)
    , m_Username(Username)
    , m_Password(Password)
    , m_bConnected(false)
{
}

FStompClient::~FStompClient()
{
    Disconnect();
}

bool FStompClient::Connect()
{
    ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!SS) return false;

    m_Socket = SS->CreateSocket(NAME_Stream, TEXT("StompTCP"), false);
    if (!m_Socket) return false;

    TSharedRef<FInternetAddr> Addr = SS->CreateInternetAddr();
    bool bValid = false;
    Addr->SetIp(*m_Host, bValid);
    if (!bValid)
    {
        FAddressInfoResult Resolved = SS->GetAddressInfo(*m_Host, nullptr,
            EAddressInfoFlags::Default, NAME_None);
        if (Resolved.Results.Num() == 0)
        {
            SS->DestroySocket(m_Socket);
            m_Socket = nullptr;
            return false;
        }
        Addr = Resolved.Results[0].Address->Clone();
    }
    Addr->SetPort(m_Port);

    if (!m_Socket->Connect(*Addr))
    {
        SS->DestroySocket(m_Socket);
        m_Socket = nullptr;
        return false;
    }

    TMap<FString, FString> Headers;
    Headers.Add(TEXT("accept-version"), TEXT("1.2"));
    Headers.Add(TEXT("host"),           m_Host);
    Headers.Add(TEXT("login"),          m_Username);
    Headers.Add(TEXT("passcode"),       m_Password);
    Headers.Add(TEXT("heart-beat"),     TEXT("0,0"));

    if (!SendFrame(TEXT("CONNECT"), Headers)) { Disconnect(); return false; }

    FString Cmd, Body;
    TMap<FString, FString> RespHeaders;
    if (!ReadNextFrame(Cmd, RespHeaders, Body, 10.0f) || Cmd != TEXT("CONNECTED"))
    {
        Disconnect();
        return false;
    }

    m_bConnected = true;
    return true;
}

void FStompClient::Disconnect()
{
    if (m_Socket)
    {
        if (m_bConnected)
        {
            TMap<FString, FString> H;
            H.Add(TEXT("receipt"), TEXT("bye"));
            SendFrame(TEXT("DISCONNECT"), H);
        }
        m_Socket->Close();
        ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(m_Socket);
        m_Socket = nullptr;
    }
    m_bConnected = false;
    m_ReadBuffer.Empty();
}

bool FStompClient::Publish(const FString& Destination, const FString& JsonBody)
{
    if (!m_bConnected) return false;

    FTCHARToUTF8 Utf8Body(*JsonBody);
    TMap<FString, FString> H;
    H.Add(TEXT("destination"),     Destination);
    H.Add(TEXT("content-type"),    TEXT("application/json;charset=utf-8"));
    H.Add(TEXT("content-length"),  FString::FromInt(Utf8Body.Length()));

    return SendFrame(TEXT("SEND"), H, JsonBody);
}

bool FStompClient::Subscribe(const FString& Destination, const FString& SubscriptionId)
{
    if (!m_bConnected) return false;

    TMap<FString, FString> H;
    H.Add(TEXT("id"),          SubscriptionId);
    H.Add(TEXT("destination"), Destination);
    H.Add(TEXT("ack"),         TEXT("auto"));

    return SendFrame(TEXT("SUBSCRIBE"), H);
}

bool FStompClient::SendFrame(const FString& Command,
                              const TMap<FString, FString>& Headers,
                              const FString& Body)
{
    FString Frame = Command + TEXT("\n");
    for (const auto& Pair : Headers)
        Frame += Pair.Key + TEXT(":") + Pair.Value + TEXT("\n");
    Frame += TEXT("\n");
    Frame += Body;

    FTCHARToUTF8 Utf8(*Frame);
    TArray<uint8> Bytes;
    Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
    Bytes.Add(0);

    return SendBytes(Bytes);
}

bool FStompClient::SendBytes(const TArray<uint8>& Data)
{
    if (!m_Socket) return false;
    int32 Sent = 0;
    return m_Socket->Send(Data.GetData(), Data.Num(), Sent) && Sent == Data.Num();
}

bool FStompClient::ReadNextFrame(FString& OutCommand,
                                  TMap<FString, FString>& OutHeaders,
                                  FString& OutBody,
                                  float TimeoutSeconds)
{
    if (!m_Socket) return false;

    m_Socket->SetNonBlocking(true);
    const double Deadline = FPlatformTime::Seconds() + TimeoutSeconds;

    while (FPlatformTime::Seconds() < Deadline)
    {
        uint8 Chunk[4096];
        int32 Read = 0;
        while (m_Socket->Recv(Chunk, sizeof(Chunk), Read) && Read > 0)
            m_ReadBuffer.Append(Chunk, Read);

        int32 NullIdx = INDEX_NONE;
        for (int32 i = 0; i < m_ReadBuffer.Num(); ++i)
        {
            if (m_ReadBuffer[i] == 0) { NullIdx = i; break; }
        }

        if (NullIdx != INDEX_NONE)
        {
            TArray<uint8> FrameBytes(m_ReadBuffer.GetData(), NullIdx);
            FrameBytes.Add(0);
            m_ReadBuffer.RemoveAt(0, NullIdx + 1);
            return ParseFrame(FrameBytes, OutCommand, OutHeaders, OutBody);
        }

        FPlatformProcess::Sleep(0.005f);
    }

    return false;
}

bool FStompClient::ParseFrame(const TArray<uint8>& RawFrame,
                               FString& OutCommand,
                               TMap<FString, FString>& OutHeaders,
                               FString& OutBody)
{
    FString Text = UTF8_TO_TCHAR(reinterpret_cast<const char*>(RawFrame.GetData()));

    TArray<FString> Lines;
    Text.ParseIntoArrayLines(Lines, false);

    if (Lines.Num() == 0) return false;

    OutCommand = Lines[0].TrimStartAndEnd();
    OutHeaders.Empty();
    OutBody.Empty();

    int32 i = 1;
    while (i < Lines.Num() && !Lines[i].TrimStartAndEnd().IsEmpty())
    {
        FString Key, Value;
        if (Lines[i].Split(TEXT(":"), &Key, &Value, ESearchCase::IgnoreCase, ESearchDir::FromStart))
            OutHeaders.Add(Key.TrimStartAndEnd(), Value.TrimStartAndEnd());
        ++i;
    }
    ++i;

    for (; i < Lines.Num(); ++i)
    {
        if (i > Lines.Num() - 1) break;
        OutBody += Lines[i];
        if (i < Lines.Num() - 1) OutBody += TEXT("\n");
    }

    return true;
}

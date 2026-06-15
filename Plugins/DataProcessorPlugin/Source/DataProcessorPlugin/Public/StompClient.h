#pragma once

#include "CoreMinimal.h"

class DATAPROCESSORPLUGIN_API FStompClient
{
public:
    FStompClient(const FString& Host, int32 Port, const FString& Username, const FString& Password);
    ~FStompClient();

    bool Connect();
    void Disconnect();

    bool Publish(const FString& Destination, const FString& JsonBody);
    bool Subscribe(const FString& Destination, const FString& SubscriptionId = TEXT("sub-0"));

    bool ReadNextFrame(FString& OutCommand, TMap<FString, FString>& OutHeaders, FString& OutBody,
                       float TimeoutSeconds = 5.0f);

    bool IsConnected() const { return m_bConnected; }

private:
    bool SendFrame(const FString& Command, const TMap<FString, FString>& Headers,
                   const FString& Body = TEXT(""));
    bool SendBytes(const TArray<uint8>& Data);
    bool ParseFrame(const TArray<uint8>& RawFrame, FString& OutCommand,
                    TMap<FString, FString>& OutHeaders, FString& OutBody);

    class FSocket* m_Socket;
    FString        m_Host;
    int32          m_Port;
    FString        m_Username;
    FString        m_Password;
    bool           m_bConnected;

    TArray<uint8>  m_ReadBuffer;
};

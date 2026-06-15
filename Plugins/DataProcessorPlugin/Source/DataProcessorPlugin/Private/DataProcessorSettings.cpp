#include "DataProcessorSettings.h"

UDataProcessorSettings::UDataProcessorSettings()
{
    m_BrokerHost        = TEXT("127.0.0.1");
    m_BrokerPort        = 61613;
    m_BrokerUsername    = TEXT("guest");
    m_BrokerPassword    = TEXT("guest");
    m_QueueDestination  = TEXT("/queue/sensor_data");
    m_DatabaseFileName  = TEXT("sensor_data.db");
}

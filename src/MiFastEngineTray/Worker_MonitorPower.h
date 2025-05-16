#pragma once
namespace Worker_MonitorPower
{
    void start();
    void stop();
};

namespace PowerEventCallback
{
    ULONG OnPowerEvent(
        IN DWORD dwEventType,
        IN LPVOID lpEventData
    );
};

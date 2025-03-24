#include "Worker_ETW.h"
#include "Log.h"
#include "Common.h"
#include "Worker_IPC.h"
#include "../PluginEtw/PluginEtw.h"

void NotifyEtwFunc(int dataType, const char* buf, size_t buf_len)
{
    LOG_INFO("ETW(%d): %s", dataType, buf);

    IPC_DATA ipcData = { 0 };
    ipcData.header.dataType = IPC_DATA_TYPE::UI_DELAY;
    ipcData.header.dataLen = buf_len;
    memcpy(ipcData.Data, buf, buf_len);

    Worker_IPC::BroadcastMsg(&ipcData, sizeof(IPC_DATA));
}

void Worker_ETW::start()
{
    //start ETW monitor
    Etw_Start(NotifyEtwFunc);
}

void Worker_ETW::stop()
{
    //stop ETW monitor
    Etw_Stop();
}

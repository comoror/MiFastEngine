#include <Windows.h>
#include <strsafe.h>
#include <string>
#include <xsdk.h>
#include <Log.h>
#include "worker.h"
#include "Worker_ETW.h"
#include "Worker_IPC.h"
#include "Worker_IPF.h"
#include "Worker_Update.h"

using namespace xsdk;

extern SERVICE_STATUS_HANDLE   gSvcStatusHandle;

HANDLE hThreadCapture = 0;
HPOWERNOTIFY hPowerNotify = 0;

void worker_start()
{
    //if log path not exist, create it
    CreateDirectory(TEXT("C:\\ProgramData\\MiFastEngine"), NULL);

    log_init("MiFastEngineSvc", "C:\\ProgramData\\MiFastEngine\\Log\\service.log", LEVEL_TRACE);
    LOG_INFO("-------------------worker_start-------------------");
    
    //lid switch state change notification
    hPowerNotify = RegisterPowerSettingNotification(gSvcStatusHandle, &GUID_LIDSWITCH_STATE_CHANGE, DEVICE_NOTIFY_SERVICE_HANDLE);
    if (hPowerNotify == NULL)
    {
        LOG_ERROR("RegisterPowerSettingNotification failed with %d\n", GetLastError());
    }

    //start work threads
    Worker_ETW::start();
    Worker_IPC::StartServer();
    Worker_IPF::start();
    Worker_Update::start();
}

void worker_stop()
{
    //stop work threads
    Worker_ETW::stop();
    Worker_IPC::StopServer();
    Worker_IPF::stop();
    Worker_Update::stop();

    //stop_audio_capture();
    if (hPowerNotify)
    {
        UnregisterPowerSettingNotification(hPowerNotify);
    }

    LOG_INFO("===============worker_stop=============\n\n");
}
#include "Worker_IPF.h"
#include <thread>
#include <string>
#include <Windows.h>
#include "Log.h"
#include "Common.h"
#include "Worker_IPC.h"
#include "../PluginIPF/PluginIPF.h"

HANDLE g_hExitEvent = NULL;
std::thread ipf_thread;

static int thread_func()
{
    //Initialize IPF
    if (!Ipf_Connect("MiFastEngine", "Xiaomi Fast Engine Service"))
    {
        return -1;
    }

    //Wait for exit event
    while (WaitForSingleObject(g_hExitEvent, 1000) == WAIT_TIMEOUT)
    {
        //get IPF data
        unsigned int cpu_power = 0;
        unsigned int cpu_tdp = 0;
        unsigned int cpu_pl1 = 0;
        unsigned int cpu_pl2 = 0;
        unsigned int cpu_temp = 0;

        if (Ipf_GetCpuPower(&cpu_power))
        {
            printf("cpu_power: %d\n", cpu_power);
        }

        if (Ipf_GetCpuTDP(&cpu_tdp))
        {
            printf("cpu_tdp: %d\n", cpu_tdp);
        }

        if (Ipf_GetCpuPowerLimit1(&cpu_pl1))
        {
            printf("cpu_pl1: %d\n", cpu_pl1);
        }

        if (Ipf_GetCpuPowerLimit2(&cpu_pl2))
        {
            printf("cpu_pl2: %d\n", cpu_pl2);
        }

        if (Ipf_GetCpuTemperature(&cpu_temp))
        {
            printf("cpu_temp: %d\n", cpu_temp);
        }

        LOG_INFO("IPF data: cpu_power=%d, cpu_tdp=%d, cpu_pl1=%d, cpu_pl2=%d, cpu_temp=%d", cpu_power, cpu_tdp, cpu_pl1, cpu_pl2, cpu_temp);
    
        char buf[256] = { 0 };
        sprintf_s(buf, "IPF data: cpu_power=%d, cpu_tdp=%d, cpu_pl1=%d, cpu_pl2=%d, cpu_temp=%d", cpu_power, cpu_tdp, cpu_pl1, cpu_pl2, cpu_temp);

        IPC_DATA ipcData = { 0 };
        ipcData.header.dataType = IPC_DATA_TYPE::IPF_DATA;
        ipcData.header.dataLen = sizeof(buf);
        memcpy(ipcData.Data, buf, sizeof(buf));

        Worker_IPC::BroadcastMsg(&ipcData, sizeof(IPC_DATA));
    }

    //Cleanup IPF
    Ipf_DisConnect();
    return 0;
}


void Worker_IPF::start()
{
    //Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

    //start a thread
    ipf_thread = std::thread(thread_func);
}

void Worker_IPF::stop()
{
    //Set exit event to stop thread
    if (g_hExitEvent != NULL)
    {
        SetEvent(g_hExitEvent);
        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }

    //Wait for thread to exit
    if(ipf_thread.joinable())
    {
        ipf_thread.join();
    }
}


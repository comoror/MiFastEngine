#include "Worker_IPF.h"
#include "Worker_Toast.h"
#include <thread>
#include <string>
#include <Windows.h>
#include <Log.h>
#include <Common.h>
#include <nlohmann/json.hpp>
#include "Worker_IPC.h"
#include "../PluginIPF/PluginIPF.h"

static HANDLE g_hExitEvent = NULL;
static std::thread ipf_thread;

static int thread_func()
{
    static int count_temp = 0;
    static int count_pl1 = 0;
    static int iHasError = 0;

    //Initialize IPF
    if (!Ipf_Connect("MiFastEngine", "Xiaomi Fast Engine Service"))
    {
        LOG_ERROR("Ipf_Connect failed");
        //return -1;
        iHasError = 1;
    }

    //Wait for exit event
    while (WaitForSingleObject(g_hExitEvent, 1000 + iHasError * 4000) == WAIT_TIMEOUT)
    {
        //get IPF data
        unsigned int cpu_power = 0;
        unsigned int cpu_tdp = 0;
        unsigned int cpu_pl1_0 = 0;
        unsigned int cpu_pl2_0 = 0;
        unsigned int cpu_pl1 = 0;
        unsigned int cpu_pl2 = 0;
        unsigned int cpu_temp = 0;

        if (iHasError)
        {
            Ipf_DisConnect();

            if (!Ipf_Connect("MiFastEngine", "Xiaomi Fast Engine Service"))
            {
                LOG_ERROR("Ipf_Connect failed again");
                continue;
            }
            else
            {
                iHasError = 0;
            }
        }

        do
        {
            if (!(Ipf_GetCpuPower(&cpu_power)
                && Ipf_GetCpuTDP(&cpu_tdp)
                && Ipf_GetCpuPL1_Platform(&cpu_pl1_0)
                && Ipf_GetCpuPL1_Dynamic(&cpu_pl1)
                && Ipf_GetCpuPL2_Platform(&cpu_pl2_0)
                && Ipf_GetCpuPL2_Dynamic(&cpu_pl2)
                && Ipf_GetCpuTemperature(&cpu_temp)))
            {
                LOG_ERROR("Ipf error happens!");
                iHasError = 1;
                break;
            }

            LOG_TRACE("IPF data: cpu_power=%d, cpu_tdp=%d, cpu_pl1=%d, cpu_pl2=%d, cpu_temp=%d", cpu_power, cpu_tdp, cpu_pl1, cpu_pl2, cpu_temp);
    
            // Convert temperature from deciKelvin to Celsius (divide by 10 to get Kelvin, then subtract 273.15)
            float cpu_temp_celsius = (cpu_temp / 10.0f) - 273.15f;

            nlohmann::json root;

            root["cpu_power"] = cpu_power;
            root["cpu_tdp"] = cpu_tdp;
            root["cpu_pl1_0"] = cpu_pl1_0;
            root["cpu_pl1"] = cpu_pl1;
            root["cpu_pl2_0"] = cpu_pl2_0;
            root["cpu_pl2"] = cpu_pl2;
            root["cpu_temp"] = cpu_temp_celsius;

            std::string strJson = root.dump();

            IPC_DATA ipcData = { 0 };
            ipcData.header.dataType = IPC_DATA_TYPE::IPF_DATA;
            ipcData.header.dataLen = strJson.length();
            memcpy(ipcData.Data, strJson.c_str(), strJson.length());

            Worker_IPC::BroadcastMsg(&ipcData, sizeof(IPC_DATA));

            if (cpu_temp_celsius > 100.0)
            {
                count_temp++;
            }
            else
            {
                count_temp = 0;
            }
            if (count_temp > 5)
            {
                std::wstring strTitle = L"cpu_high_temprature";
                std::wstring strContent = L"检测到CPU温度过高( > 100℃ )，请检查散热。";
                Worker_Toast::ShowToastEx((int)MFE_warning::cpu_high_temprature, strTitle, strContent);
                count_temp = 0;
            }

            if (cpu_pl1 < 15000)
            {
                count_pl1++;
            }
            else
            {
                count_pl1 = 0;
            }
            if(count_pl1 > 5)
            {
                std::wstring strTitle = L"cpu_low_pl1";
                std::wstring strContent = L"检测到CPU动态PL1设置过低( < 15W )，是否重置设置？";
                Worker_Toast::ShowToastEx((int)MFE_warning::cpu_low_pl1, strTitle, strContent);
                count_pl1 = 0;
            }

        } while (false);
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


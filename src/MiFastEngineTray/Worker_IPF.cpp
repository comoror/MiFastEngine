#include "framework.h"
#include "Worker_IPF.h"
#include "../PluginIPF/PluginIPF.h"

void Worker_IPF::start()
{
    std::thread([]() {
        DWORD dwCurrentSessionID = WTSGetActiveConsoleSessionId();
        char szIpfSessionName[MAX_PATH] = { 0 };
        char szIpfSessionDesc[MAX_PATH] = { 0 };
    
#ifdef _DEBUG
        sprintf_s(szIpfSessionName, "MiFastEngnieTrayDebug_%d", dwCurrentSessionID);
        sprintf_s(szIpfSessionDesc, "Xiaomi Fast Engine Tray Debug %d", dwCurrentSessionID);
#else
        sprintf_s(szIpfSessionName, "MiFastEngnieTray_%d", dwCurrentSessionID);
        sprintf_s(szIpfSessionDesc, "Xiaomi Fast Engine Tray %d", dwCurrentSessionID);
#endif
        if (!Ipf_Connect(szIpfSessionName, szIpfSessionDesc))
        {
            LOG_ERROR("Ipf_Connect() failed");
            ListLogW(L"IPF", L"IPF connect fail", REC_TYPE_ERROR);
        }
        else
        {
            LOG_INFO("Ipf_Connect() success");
            ListLogW(L"IPF", L"IPF connect success", REC_TYPE_INFO);
        }
        }).detach();
}

void Worker_IPF::stop()
{
    Ipf_DisConnect();
}

DWORD Worker_IPF::ResetCpuPL1()
{
    //ListLogA("Common", "正在重置PL1...", "信息");

    int ret = 0;
    unsigned int enable = 1;
    unsigned int tdp = 0;
    unsigned int pl1 = 0;

    if (Ipf_GetCpuPL1_Enable(&enable))
    {
        LOG_INFO("Ipf_GetCpuPL1_Enable() ok: %u", enable);
        if (enable == 0)
        {
            enable = 1;
            if (Ipf_SetCpuPL1_Enable(&enable))
            {
                LOG_INFO("Ipf_SetCpuPL1_Enable() ok: %u", enable);
            }
            else
            {
                LOG_INFO("Ipf_SetCpuPL1_Enable() fail");
            }
        }
    }
    else
    {
        LOG_INFO("Ipf_GetCpuPL1_Enable() fail");
    }
    if (Ipf_GetCpuTDP(&tdp))
    {
        LOG_INFO("Ipf_GetCpuTDP() ok: %u", tdp);

        if (Ipf_SetCpuPL1_Dynamic(&tdp))
        {
            LOG_INFO("Ipf_SetCpuPL1_Dynamic() ok");

            if (Ipf_GetCpuPL1_Dynamic(&pl1))
            {
                LOG_INFO("Ipf_GetCpuPL1_Dynamic() ok: %d", pl1);
                if ((pl1 == tdp))
                {
                    ret = 0;
                }
                else
                {
                    ret = 2;
                }
            }
        }
        else
        {
            LOG_ERROR("Ipf_SetCpuPL1_Dynamic() failed");
            ret = 3;
        }
    }
    else
    {
        LOG_ERROR("Ipf_GetCpuPL1_Platform() failed");
        ret = 4;
    }

    return ret;
}
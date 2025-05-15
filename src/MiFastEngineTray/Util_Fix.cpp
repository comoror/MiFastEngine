#include "framework.h"
#include <phnt_windows.h>
#include <phnt.h>
#include "Util_Fix.h"
#include "Common.h"
#include "MiFastEngineTray.h"
#include <Psapi.h>
#include "../PluginIPF/PluginIPF.h"
#include <stdio.h>
#include <thread>

DWORD Fix_LowCpuPL1()
{
    //ListLogA("Common", "正在重置PL1...", "信息");

    if (!Ipf_Connect("MiFastEngnieTray", "Xiaomi Fast Engine Tray"))
    {
        LOG_ERROR("Ipf_Connect() failed");
        return 1;
    }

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
    Ipf_DisConnect();

    return ret;
}

DWORD Fix_FreeMemory()
{
    LOG_INFO("start empty working set...");

    // empty working set
    NTSTATUS status;
    MEMORY_COMBINE_INFORMATION_EX combineInfo = { 0 };
    SYSTEM_MEMORY_LIST_COMMAND command = MemoryEmptyWorkingSets;

    status = NtSetSystemInformation(
        SystemMemoryListInformation,
        &command,
        sizeof(SYSTEM_MEMORY_LIST_COMMAND)
    );

    if (NT_SUCCESS(status))
    {
        LOG_INFO("empty working set done!");
        //ListLogA("Common", "释放内存完毕。", "信息");
        return 0;
    }
    else if (status == STATUS_PRIVILEGE_NOT_HELD)
    {
        LOG_ERROR("NtSetSystemInformation failed: STATUS_PRIVILEGE_NOT_HELD");
        //ListLogA("Common", "释放内存失败：STATUS_PRIVILEGE_NOT_HELD！", "错误");
        return 1;
    }
    else
    {
        LOG_ERROR("NtSetSystemInformation failed: 0x%08X", status);
        //ListLogA("Common", "释放内存失败！", "错误");
        return 2;
    }
}

DWORD Fix_ExplorerHang()
{
    //ListLogA("Common", "正在重启资源管理器...", "信息");
    // Restart explorer.exe
    system("taskkill /f /im explorer.exe");
    system("start explorer.exe");
    return 0;
}

DWORD Util_Fix::Fix(int dwEventID)
{
    switch (dwEventID)
    {
    case 0: //MFE_warning::common_warning:
        LOG_INFO("Common fix...");
        break;
    case 1: //MFE_warning::cpu_high_temprature:
        //fix cpu high temperature
        LOG_INFO("Fixing cpu high temperature...");
        break;
    case 2: //MFE_warning::cpu_low_pl1:
        //fix cpu low pl1
        LOG_INFO("Fixing cpu low pl1...");
        return Fix_LowCpuPL1();
        break;
    case 3: //MFE_warning::cpu_low_freqence:
        //fix cpu low frequency
        LOG_INFO("Fixing cpu low frequency...");
        break;
    case 4: //MFE_warning::zombie_handle:
        //fix zombie handle
        LOG_INFO("Fixing zombie handle...");
        break;
    case 5: //MFE_warning::memory_high_usage:
        //fix memory high usage
        LOG_INFO("Fixing memory high usage...");
        return Fix_FreeMemory();
        break;
    case 6: //MFE_warning::explorer_hang:
        //fix explorer hang
        LOG_INFO("Fixing explorer hang...");
        return Fix_ExplorerHang();
    default:
        LOG_ERROR("Error: Unknown event ID.");
        break;
    }

    return 100;
}

DWORD Util_Fix::FixEx(int dwEventID)
{
    std::thread([dwEventID]() {
        CHAR szExePath[MAX_PATH] = { 0 };
        GetModuleFileNameA(NULL, szExePath, MAX_PATH);

        CHAR szCmdLine[MAX_PATH];
        sprintf_s(szCmdLine, " fix %d", dwEventID);
        strcat_s(szExePath, szCmdLine);

        STARTUPINFOA si = { sizeof(si) };
        PROCESS_INFORMATION pi;

        LOG_INFO("Launched fix process with ID: %d", dwEventID);
        if (CreateProcessA(NULL, szExePath, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);

            WaitForSingleObject(pi.hProcess, INFINITE);

            DWORD dwExitCode = 0;
            GetExitCodeProcess(pi.hProcess, &dwExitCode);
            CloseHandle(pi.hProcess);
            if(dwExitCode)
            {
                ListLogA("Common", "修复失败！", REC_TYPE_ERROR);
            }
            else
            {
                ListLogA("Common", "修复成功！", REC_TYPE_INFO);
            }
        }
        else {
            LOG_ERROR("Failed to launch fix process: %d", GetLastError());
            ListLogA("Common", "启动修复程序失败！", REC_TYPE_ERROR);
        }

        }).detach();
    return 0;
}

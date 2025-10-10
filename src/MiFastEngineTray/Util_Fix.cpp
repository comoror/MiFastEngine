#include <phnt_windows.h>
#include <phnt.h>
#include "framework.h"
#include "Util_Fix.h"
#include "Common.h"
#include "MiFastEngineTray.h"
#include <Psapi.h>
#include "../PluginIPF/PluginIPF.h"
#include <stdio.h>
#include <thread>
#include "Worker_IPF.h"

DWORD Fix_LowCpuPL1()
{
    return Worker_IPF::ResetCpuPL1();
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

DWORD Fix_ExplorerCrash()
{
    //ListLogA("Common", "正在重启资源管理器...", "信息");
    // Restart explorer.exe
    system("taskkill /f /im explorer.exe");
    system("start explorer.exe");
    return 0;
}

DWORD Util_Fix::Fix(int dwEventID)
{
    MFE_warning warning = (MFE_warning)dwEventID;

    if (warning == MFE_warning::cpu_low_pl1)
    {
        LOG_INFO("Fixing cpu low pl1...");
        return Fix_LowCpuPL1();
    }
    else if (warning == MFE_warning::memory_high_usage)
    {
        LOG_INFO("Fixing memory high usage...");
        return Fix_FreeMemory();
    }
    else if (warning == MFE_warning::explorer_hang)
    {
        LOG_INFO("Fixing explorer hang...");
        return Fix_ExplorerHang();
    }
    else if (warning == MFE_warning::explorer_crash)
    {
        LOG_INFO("Fixing explorer crash...");
        return Fix_ExplorerCrash();
    }
    else
    {
        LOG_INFO("can't found fixing event ID: %d", dwEventID);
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

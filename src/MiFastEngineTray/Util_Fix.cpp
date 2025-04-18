#include "framework.h"
#include <phnt_windows.h>
#include <phnt.h>
#include "Util_Fix.h"
#include "Common.h"
#include <Psapi.h>
#include "../PluginIPF/PluginIPF.h"

VOID Fix_LowCpuPL1()
{
    if (!Ipf_Connect("MiFastEngnieTray", "Xiaomi Fast Engine Tray"))
    {
        LOG_ERROR("Ipf_Connect() failed");
        return;
    }

    unsigned int tdp = 0;
    if (Ipf_GetCpuTDP(&tdp))
    {
        LOG_INFO("Ipf_GetCpuTDP() ok: %u", tdp);

        if (Ipf_SetCpuPL1_Dynamic(&tdp))
        {
            LOG_INFO("Ipf_SetCpuPL1_Dynamic() ok");
        }
        else
        {
            LOG_ERROR("Ipf_SetCpuPL1_Dynamic() failed");
        }
    }
    else
    {
        LOG_ERROR("Ipf_GetCpuPL1_Platform() failed");
    }
    Ipf_DisConnect();
}

VOID Fix_FreeMemory()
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
    }
    else if (status == STATUS_PRIVILEGE_NOT_HELD)
    {
        LOG_ERROR("NtSetSystemInformation failed: STATUS_PRIVILEGE_NOT_HELD");
    }
    else
    {
        LOG_ERROR("NtSetSystemInformation failed: 0x%08X", status);
    }
}

VOID Util_Fix::Fix(int dwEventID)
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
        Fix_LowCpuPL1();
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
        Fix_FreeMemory();
        break;
    default:
        LOG_ERROR("Error: Unknown event ID.");
        break;
    }
}

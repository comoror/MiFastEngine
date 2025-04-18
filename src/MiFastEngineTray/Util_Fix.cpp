#include "framework.h"
#include "Util_Fix.h"
#include "Common.h"
#include <Psapi.h>

VOID Fix_FreeMemory()
{
    //call RAMMAP func
    // empty working set
    //EmptyWorkingSet()
    // empty system working set
    // empty modified page list
    // empty standby list
    // empty priroty 0 standby list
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

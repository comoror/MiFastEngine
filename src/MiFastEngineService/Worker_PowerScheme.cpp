#include "Worker_PowerScheme.h"
#include "Log.h"
#include <windows.h>
#include <tchar.h>
#include <stdio.h>
#include <thread>
#include <powersetting.h>
#include "Common.h"
#include "Worker_Toast.h"

#include <powrprof.h>
#pragma comment( lib, "PowrProf.lib" )

static HANDLE g_hExitEvent = NULL;
static std::thread worker_thread;

void CheckPowerScheme()
{
    // 获取当前电源状态，是否AC电源
    SYSTEM_POWER_STATUS powerStatus;

    if (GetSystemPowerStatus(&powerStatus))
    {
        if (powerStatus.ACLineStatus == 1)
        {
            LOG_INFO("当前电源状态: AC电源");
        }
        else
        {
            LOG_INFO("当前电源状态: 电池供电");
            return;
        }
    }
    else
    {
        LOG_ERROR("获取电源状态失败");
        return;
    }

    // 获取当前电源方案 GUID
    GUID* activeSchemeGuid;
    PowerGetActiveScheme(NULL, &activeSchemeGuid);
    if (activeSchemeGuid == NULL)
    {
        LOG_ERROR("获取当前电源方案失败");
        return;
    }
    DWORD ac_value;
    DWORD dc_value;

    PowerReadACValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_ENERGY_PERFORMANCE_PREFERENCE, &ac_value);
    PowerReadDCValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_ENERGY_PERFORMANCE_PREFERENCE, &dc_value);
    LOG_INFO("处理器能源性能首选项策略 ac_value: %d, dc_value: %d", ac_value, dc_value);
    if (ac_value > dc_value) //  指定以自主模式操作时，处理器在多大程度上更应节省能源而非提高性能。
    {
        std::wstring strTitle = L"power_scheme";
        std::wstring strContent = L"处理器能源性能首选项策略设置错误，AC：" + std::to_wstring(ac_value) + L"，DC："
            + std::to_wstring(dc_value) + L"。";
        Worker_Toast::ShowToastEx((int)MFE_warning::power_scheme, strTitle, strContent);
    }

    PowerReadACValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_BOOST_POLICY, &ac_value);
    PowerReadDCValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_BOOST_POLICY, &dc_value);
    LOG_INFO("处理器性能增强策略 ac_value: %d, dc_value: %d", ac_value, dc_value);
    if (ac_value < dc_value)  //指定处理器有可能将频率提高到超过当前操作条件允许的最大值的程度。
    {
        std::wstring strTitle = L"power_scheme";
        std::wstring strContent = L"处理器性能增强策略设置错误，AC：" + std::to_wstring(ac_value) + L"，DC："
            + std::to_wstring(dc_value) + L"。";
        Worker_Toast::ShowToastEx((int)MFE_warning::power_scheme, strTitle, strContent);
    }

    PowerReadACValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_INCREASE_POLICY, &ac_value);
    PowerReadDCValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_INCREASE_POLICY, &dc_value);
    LOG_INFO("处理器性能提升策略 ac_value: %d, dc_value: %d", ac_value, dc_value);
    if (ac_value < dc_value) //当理想的性能状态高于当前性能状态时，指定用于选择新性能状态的算法。
    {
        //  0 - 00000000 - 理想的 - 选择理想的处理器性能状态。
        //  1 - 00000001 - 单一 - 选择比当前处理器性能状态更接近理想状态的处理器性能状态。
        //  2 - 00000002 - Rocket - 选择速度最快 / 功率最大的处理器性能状态。
        //  3 - 00000003 - IdealAggressive - 选择针对响应性优化的理想处理器性能状态
    }

    PowerReadACValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_BOOST_MODE, &ac_value);
    PowerReadDCValueIndex(NULL, activeSchemeGuid, &GUID_PROCESSOR_SETTINGS_SUBGROUP, &GUID_PROCESSOR_PERF_BOOST_MODE, &dc_value);
    LOG_INFO("处理器性能提升模式 ac_value: %d, dc_value: %d", ac_value, dc_value);
    if (ac_value < dc_value) //指定在当前操作情况允许选择高于最大频率的频率时，处理器如何选择目标频率。
    {
        //  0 - 00000000 - 已禁用 - 不选择高于最大频率的目标频率。
        //  1 - 00000001 - 已启用 - 选择高于最大频率的目标频率。
        //  2 - 00000002 - 高性能 - 总是选择超过标称频率的最高目标频率。
        //  3 - 00000003 - 高效率 - 选择高于最大频率的目标频率(如果硬件能够如此有效地支持)。
        //  4 - 00000004 - 高性能高效率 - 总是选择超过标称频率的最高目标频率(如果硬件能够提供有效的支持)。
        //  5 - 00000005 - 积极且有保障 - 总是选择超过保证频率的最高目标频率。
        //  6 - 00000006 - 高效、积极且有保障 - 总是选择超过保证频率的最高目标频率(如果硬件能够提供有效的支持)。
    }
}

void thread_func()
{
    DWORD  dwFilter = REG_NOTIFY_CHANGE_LAST_SET;

    HANDLE hEvent;
    HKEY   hMainKey = HKEY_LOCAL_MACHINE;
    TCHAR  szKeyPath[MAX_PATH] = L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerSettings";

    HKEY   hKey;
    LONG   lErrorCode;

    // Open a key.
    lErrorCode = RegOpenKeyEx(hMainKey, szKeyPath, 0, KEY_NOTIFY, &hKey);
    if (lErrorCode != ERROR_SUCCESS)
    {
        LOG_ERROR("Error in RegOpenKeyEx (%d).\n", lErrorCode);
        return;
    }

    // Create an event.
    hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (hEvent == NULL)
    {
        LOG_ERROR("Error in CreateEvent (%d).\n", GetLastError());
        RegCloseKey(hKey); 
        return;
    }

    HANDLE hEvents[2] = { g_hExitEvent, hEvent };
    while (true)
    {
        // Watch the registry key for a change of value.
        lErrorCode = RegNotifyChangeKeyValue(hKey,
            TRUE,
            dwFilter,
            hEvent,
            TRUE);
        if (lErrorCode != ERROR_SUCCESS)
        {
            LOG_ERROR("Error in RegNotifyChangeKeyValue (%d).\n", lErrorCode);
            break;
        }

        // Wait for an event to occur.
        DWORD dwRet = WaitForMultipleObjects(2, hEvents, FALSE, INFINITE);
        if (dwRet == WAIT_OBJECT_0)
        {
            break; // Exit event signaled
        }
        else if (dwRet == WAIT_OBJECT_0 + 1)
        {
            std::thread([]() {
                CheckPowerScheme();
                }).detach();
        }
        else
        {
            LOG_ERROR("Error in WaitForSingleObject (%d).\n", GetLastError());
            break;
        }
    }

    // Close the key.
    RegCloseKey(hKey);

    // Close the handle.
    CloseHandle(hEvent);
}

void Worker_PowerScheme::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    worker_thread = std::thread(thread_func);
}

void Worker_PowerScheme::stop()
{
    // Set exit event to stop thread
    if (g_hExitEvent != NULL)
    {
        SetEvent(g_hExitEvent);
        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }
    // Wait for thread to exit
    if (worker_thread.joinable())
        worker_thread.join();
}

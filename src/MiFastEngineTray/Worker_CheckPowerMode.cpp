#include "Worker_CheckPowerMode.h"
#include "Log.h"
#include "Common.h"
#include <Windows.h>
#include <thread>
#include <string>
#include "Util_Popup.h"
#include <tchar.h>

static bool isRunning = false;

static bool IsOnAC()
{
    SYSTEM_POWER_STATUS sps;
    if (GetSystemPowerStatus(&sps))
    {
        return (sps.ACLineStatus == 1); // 1 means on AC power
    }
    return false; // Default to false if unable to get status
}

static bool IsOnPowerSaver()
{
    SYSTEM_POWER_STATUS sps;
    if (GetSystemPowerStatus(&sps))
    {
        return (sps.SystemStatusFlag == 1);
    }
    return false; // Default to false if unable to get status
}

static int thread_func()
{
    if (isRunning)
    {
        LOG_INFO("Worker_CheckPowerMode thread is already running.");
        return 0; // Already running, exit
    }
    isRunning = true;
    LOG_INFO("Worker_CheckPowerMode thread started.");
    do
    {
        // Check power mode: if on AC, power scheme should not be "最佳能效".
        if (IsOnAC())
        {
            LOG_INFO("System is on AC power.");

            // Check if the system is on power saver mode
            if (IsOnPowerSaver())
            {
                LOG_INFO("System is on power saver mode.");
                std::thread([]() {
                    bool bPop = Util_Popup::PopupWindow((DWORD)MFE_warning::ac_powermode_error,
                        _T("ac_powermode_error"),
                        _T("检测到“节电模式”已打开，建议您关闭以提高性能。"));
                    if (bPop) {
                        LOG_INFO("PopupWindow Close");
                    }
                    }).detach();

                break;
            }


            //HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\Power\User\PowerSchemes, ActiveOverlayAcPowerScheme
            //ded574b5-45a0-4f42-8737-46345c09c238, 最佳性能
            //961cc777-2547-4f9d-8174-7d86181b8a7a, 最佳能效
            //00000000-0000-0000-0000-000000000000, 平衡

            HKEY hKey = NULL;
            LONG lRet = RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power\\User\\PowerSchemes", 0, KEY_READ, &hKey);
            if (lRet != ERROR_SUCCESS)
            {
                LOG_ERROR("RegOpenKeyEx failed, error code: %d", lRet);
                break;
            }

            // 2. Get current power scheme
            DWORD dwType = REG_SZ;
            DWORD dwSize = 0;
            lRet = RegQueryValueEx(hKey, L"ActiveOverlayAcPowerScheme", NULL, &dwType, NULL, &dwSize);
            if (lRet != ERROR_SUCCESS)
            {
                LOG_ERROR("RegQueryValueEx failed, error code: %d", lRet);
                RegCloseKey(hKey);
                break;
            }

            std::wstring wstrCurrentScheme;
            wstrCurrentScheme.resize(dwSize);
            lRet = RegQueryValueEx(hKey, L"ActiveOverlayAcPowerScheme", NULL, &dwType, (BYTE*)wstrCurrentScheme.data(), &dwSize);
            if (lRet != ERROR_SUCCESS)
            {
                LOG_ERROR("RegQueryValueEx failed, error code: %d", lRet);
                RegCloseKey(hKey);
                break;
            }
            RegCloseKey(hKey);

            // 3. Check if the current scheme is "最佳能效"
            if (_wcsicmp(wstrCurrentScheme.c_str(), L"961cc777-2547-4f9d-8174-7d86181b8a7a") == 0)
            {
                // 4. If it is, notify user
                std::thread([]() {
                    bool bPop = Util_Popup::PopupWindow((DWORD)MFE_warning::ac_powermode_error,
                        _T("ac_powermode_error"),
                        _T("检测到电源模式为“最佳能效”，建议您切换为“平衡”或“最佳性能”以提高性能。"));

                    if (bPop) {
                        LOG_INFO("PopupWindow Close");
                    }
                    }).detach();
            }
            else if (_wcsicmp(wstrCurrentScheme.c_str(), L"ded574b5-45a0-4f42-8737-46345c09c238") == 0)
            {
                LOG_INFO("Current power scheme is '最佳性能': %ls", wstrCurrentScheme.c_str());
            }
            else if (_wcsicmp(wstrCurrentScheme.c_str(), L"00000000-0000-0000-0000-000000000000") == 0)
            {
                LOG_INFO("Current power scheme is '平衡': %ls", wstrCurrentScheme.c_str());
            }
            else
            {
                LOG_INFO("Current power scheme is unknown: %ls", wstrCurrentScheme.c_str());
            }
        }
        else
        {
            LOG_INFO("System is on battery power.");
        }

        break;
    } while (false);

    LOG_INFO("Worker_CheckPowerMode thread stopped.");
    isRunning = false;
    return 0;
}

void Worker_CheckPowerMode::start()
{
    // Start a thread
    std::thread(thread_func).detach();
}
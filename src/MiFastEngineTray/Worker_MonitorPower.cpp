#include "framework.h"
#include "resource.h"
#include "Worker_MonitorPower.h"
#include "Worker_IPC.h"
#include <powrprof.h>
#include <Common.h>
#pragma comment(lib, "Powrprof.lib")

extern HWND g_hDlg;

int g_is_suspend = 0;
HPOWERNOTIFY g_power_notify_handle = NULL;

ULONG CALLBACK DeviceCallback(PVOID Context, ULONG Type, PVOID Setting)
{
    if (Type == PBT_APMSUSPEND)
    {
        LOG_INFO("PBT_APMSUSPEND");
        g_is_suspend = 1;
        ListLogW(L"PowerEvent", L"进入待机。", REC_TYPE_INFO);
    }
    else if (Type == PBT_APMRESUMESUSPEND)
    {
        LOG_INFO("PBT_APMRESUMESUSPEND");
        g_is_suspend = 0;
        ListLogW(L"PowerEvent", L"退出待机。", REC_TYPE_INFO);
    }
    else if (Type == PBT_APMRESUMEAUTOMATIC)
    {
        LOG_INFO("PBT_APMRESUMEAUTOMATIC");
    }
    else
    {
        LOG_INFO("Unknown Type: 0x%08X", Type);
    }

    nlohmann::json root;
    root["is_sleep"] = g_is_suspend;
    std::string strJson = root.dump();

    IPC_DATA ipcData = { 0 };
    ipcData.header.dataType = IPC_DATA_TYPE::POWER_EVENT;
    ipcData.header.dataLen = strJson.length();
    memcpy(ipcData.Data, strJson.c_str(), strJson.length());

    Worker_IPC::SendMsg(&ipcData, sizeof(IPC_DATA));

    return ERROR_SUCCESS;
}

void Worker_MonitorPower::start()
{
    DEVICE_NOTIFY_SUBSCRIBE_PARAMETERS params;
    params.Callback = DeviceCallback;
    params.Context = 0;
    if (ERROR_SUCCESS == PowerRegisterSuspendResumeNotification(DEVICE_NOTIFY_CALLBACK, &params, &g_power_notify_handle))
    {
        LOG_INFO("PowerRegisterSuspendResumeNotification success.");
        return;
    }
    else
    {
        LOG_ERROR("PowerRegisterSuspendResumeNotification failed: %d", GetLastError());
        return;
    }
}

void Worker_MonitorPower::stop()
{
    if (g_power_notify_handle != NULL)
    {
        PowerUnregisterSuspendResumeNotification(g_power_notify_handle);
    }
}

ULONG PowerEventCallback::OnPowerEvent(
    IN DWORD dwEventType,
    IN LPVOID lpEventData
)
{
    switch (dwEventType) {
    case PBT_APMPOWERSTATUSCHANGE:
    {
        //An application should process this event by calling the GetSystemPowerStatus
        // function to retrieve the current power status of the computer. In particular,
        // the application should check the ACLineStatus, BatteryFlag, BatteryLifeTime,
        // and BatteryLifePercent members of the SYSTEM_POWER_STATUS structure for any changes.

        //call GetSystemPowerStatus to get the power status
        SYSTEM_POWER_STATUS powerStatus;
        if (GetSystemPowerStatus(&powerStatus))
        {
            LOG_INFO("[PBT_APMPOWERSTATUSCHANGE]ACLineStatus: %d, BatteryFlag: %d, BatteryLifeTime: %d, BatteryLifePercent: %d",
                powerStatus.ACLineStatus, powerStatus.BatteryFlag, powerStatus.BatteryLifeTime, powerStatus.BatteryLifePercent);
        }
        else
        {
            LOG_INFO("GetSystemPowerStatus failed with %d", GetLastError());
        }

        break;
    }
    case PBT_POWERSETTINGCHANGE:
    {
        POWERBROADCAST_SETTING* pPowerSetting = (POWERBROADCAST_SETTING*)lpEventData;
        if (pPowerSetting)
        {
            std::string strPowerSetting = "[PBT_POWERSETTINGCHANGE]";
            if (IsEqualGUID(GUID_ACDC_POWER_SOURCE, pPowerSetting->PowerSetting))
            {
                DWORD powerCondition = *(DWORD*)pPowerSetting->Data;
                switch (powerCondition)
                {
                case PoAc:
                {
                    strPowerSetting += "GUID_ACDC_POWER_SOURCE: PoAc";
                    break;
                }
                case PoDc:
                {
                    strPowerSetting += "GUID_ACDC_POWER_SOURCE: PoDc";
                    break;
                }
                case PoHot:
                {
                    strPowerSetting += "GUID_ACDC_POWER_SOURCE: PoHot";
                    break;
                }
                default:
                {
                    strPowerSetting += "GUID_ACDC_POWER_SOURCE: " + std::to_string(powerCondition);
                    break;
                }
                }
            }
            else if (IsEqualGUID(GUID_BATTERY_PERCENTAGE_REMAINING, pPowerSetting->PowerSetting))
            {
                //the current battery capacity remaining as a percentage from 0 through 100
                DWORD batteryPercentage = *(DWORD*)pPowerSetting->Data;
                strPowerSetting += "GUID_BATTERY_PERCENTAGE_REMAINING: " + std::to_string(batteryPercentage);
            }
            else if (IsEqualGUID(GUID_CONSOLE_DISPLAY_STATE, pPowerSetting->PowerSetting))
            {
                //a value from the MONITOR_DISPLAY_STATE enumeration
                DWORD displayState = *(DWORD*)pPowerSetting->Data;
                if (displayState == MONITOR_DISPLAY_STATE::PowerMonitorOff)
                {
                    strPowerSetting += "GUID_CONSOLE_DISPLAY_STATE: The display is off";
                }
                else if (displayState == MONITOR_DISPLAY_STATE::PowerMonitorOn)
                {
                    strPowerSetting += "GUID_CONSOLE_DISPLAY_STATE: The display is on";
                }
                else if (displayState == MONITOR_DISPLAY_STATE::PowerMonitorDim)
                {
                    strPowerSetting += "GUID_CONSOLE_DISPLAY_STATE: The display is dimmed";
                }
            }
            else if (IsEqualGUID(GUID_GLOBAL_USER_PRESENCE, pPowerSetting->PowerSetting))
            {
                //a value from the USER_ACTIVITY_PRESENCE enumeration
                DWORD userPresence = *(DWORD*)pPowerSetting->Data;
                if (userPresence == USER_ACTIVITY_PRESENCE::PowerUserPresent)
                {
                    strPowerSetting += "GUID_GLOBAL_USER_PRESENCE: The user is present";
                }
                else if (userPresence == USER_ACTIVITY_PRESENCE::PowerUserNotPresent)
                {
                    strPowerSetting += "GUID_GLOBAL_USER_PRESENCE: The user is not present";
                }
                else if (userPresence == USER_ACTIVITY_PRESENCE::PowerUserInactive)
                {
                    strPowerSetting += "GUID_GLOBAL_USER_PRESENCE: The user is not active";
                }
            }
            else if (IsEqualGUID(GUID_IDLE_BACKGROUND_TASK, pPowerSetting->PowerSetting))
            {
                strPowerSetting += "GUID_IDLE_BACKGROUND_TASK";
            }
            else if (IsEqualGUID(GUID_LIDSWITCH_STATE_CHANGE, pPowerSetting->PowerSetting))
            {
                //a DWORD that indicates the current lid state
                DWORD lidState = *(DWORD*)pPowerSetting->Data;
                if (lidState == 0)
                {
                    strPowerSetting += "GUID_LIDSWITCH_STATE_CHANGE: The lid is closed";
                    ListLogW(L"PowerEvent", L"笔记本合盖。", REC_TYPE_INFO);
                }
                else
                {
                    strPowerSetting += "GUID_LIDSWITCH_STATE_CHANGE: The lid is opened";
                    ListLogW(L"PowerEvent", L"笔记本开盖。", REC_TYPE_INFO);
                }
                nlohmann::json root;
                root["lid_state"] = lidState;
                std::string strJson = root.dump();

                IPC_DATA ipcData = { 0 };
                ipcData.header.dataType = IPC_DATA_TYPE::POWER_EVENT;
                ipcData.header.dataLen = strJson.length();
                memcpy(ipcData.Data, strJson.c_str(), strJson.length());

                Worker_IPC::SendMsg(&ipcData, sizeof(IPC_DATA));
            }
            else if (IsEqualGUID(GUID_MONITOR_POWER_ON, pPowerSetting->PowerSetting))
            {
                //a DWORD that indicates the current monitor state
                DWORD monitorState = *(DWORD*)pPowerSetting->Data;
                if (monitorState == 0)
                {
                    strPowerSetting += "GUID_MONITOR_POWER_ON: The monitor is off";
                    ListLogW(L"PowerEvent", L"显示器关。", REC_TYPE_INFO);
                }
                else
                {
                    strPowerSetting += "GUID_MONITOR_POWER_ON: The monitor is on";
                    ListLogW(L"PowerEvent", L"显示器开。", REC_TYPE_INFO);
                }
                nlohmann::json root;
                root["monitor_state"] = monitorState;
                std::string strJson = root.dump();

                IPC_DATA ipcData = { 0 };
                ipcData.header.dataType = IPC_DATA_TYPE::POWER_EVENT;
                ipcData.header.dataLen = strJson.length();
                memcpy(ipcData.Data, strJson.c_str(), strJson.length());

                Worker_IPC::SendMsg(&ipcData, sizeof(IPC_DATA));
            }
            else if (IsEqualGUID(GUID_POWER_SAVING_STATUS, pPowerSetting->PowerSetting))
            {
                //a DWORD that indicates battery saver state
                DWORD powerSavingState = *(DWORD*)pPowerSetting->Data;
                if (powerSavingState == 0)
                {
                    strPowerSetting += "GUID_POWER_SAVING_STATUS: Battery saver is off";
                }
                else
                {
                    strPowerSetting += "GUID_POWER_SAVING_STATUS: Battery saver is on";
                }
            }
            //else if (IsEqualGUID(GUID_ENERGY_SAVER_STATUS, pPowerSetting->PowerSetting))
            //{
            //  //a DWORD with values from the ENERGY_SAVER_STATUS enumeration
            //  // that indicate the current energy saver status
            //  DWORD energySaverStatus = *(DWORD*)pPowerSetting->Data;
            //  if (energySaverStatus == ENERGY_SAVER_STATUS::ENERGY_SAVER_OFF)
            //  {
            //      strPowerSetting += "GUID_ENERGY_SAVER_STATUS: Energy saver is off";
            //  }
            //  else if (energySaverStatus == ENERGY_SAVER_STATUS::ENERGY_SAVER_STANDARD)
            //  {
            //      strPowerSetting += "GUID_ENERGY_SAVER_STATUS: Energy saver is in standard mode";
            //  }
            //  else if (energySaverStatus == ENERGY_SAVER_STATUS::ENERGY_SAVER_HIGH_SAVINGS)
            //  {
            //      strPowerSetting += "GUID_ENERGY_SAVER_STATUS: Energy saver is in high savings mode";
            //  }
            //}
            else if (IsEqualGUID(GUID_POWERSCHEME_PERSONALITY, pPowerSetting->PowerSetting))
            {
                //a GUID that indicates the new active power scheme personality
                GUID powerSchemePersonality = *(GUID*)pPowerSetting->Data;
                if (IsEqualGUID(GUID_MIN_POWER_SAVINGS, powerSchemePersonality))
                {
                    strPowerSetting += "GUID_POWERSCHEME_PERSONALITY: 高性能(GUID_MIN_POWER_SAVINGS)";
                    ListLogW(L"PowerEvent", L"系统电源计划：高性能(GUID_MIN_POWER_SAVINGS)。", REC_TYPE_INFO);
                    //IDC_STATIC_POWER_PERF
                    SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_POWER_PERF), WM_SETTEXT, 0, (LPARAM)L"高性能(MIN_POWER_SAVINGS)");
                }
                else if (IsEqualGUID(GUID_MAX_POWER_SAVINGS, powerSchemePersonality))
                {
                    strPowerSetting += "GUID_POWERSCHEME_PERSONALITY: 节能(GUID_MAX_POWER_SAVINGS)";
                    ListLogW(L"PowerEvent", L"系统电源计划：节能(GUID_MAX_POWER_SAVINGS)。", REC_TYPE_INFO);
                    //IDC_STATIC_POWER_PERF
                    SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_POWER_PERF), WM_SETTEXT, 0, (LPARAM)L"节能(MAX_POWER_SAVINGS)");
                }
                else if (IsEqualGUID(GUID_TYPICAL_POWER_SAVINGS, powerSchemePersonality))
                {
                    strPowerSetting += "GUID_POWERSCHEME_PERSONALITY: 平衡(GUID_TYPICAL_POWER_SAVINGS)";
                    ListLogW(L"PowerEvent", L"系统电源计划：平衡(GUID_TYPICAL_POWER_SAVINGS)。", REC_TYPE_INFO);
                    //IDC_STATIC_POWER_PERF
                    SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_POWER_PERF), WM_SETTEXT, 0, (LPARAM)L"平衡(TYPICAL_POWER_SAVINGS)");
                }
                else
                {
                    strPowerSetting += "GUID_POWERSCHEME_PERSONALITY: " + xsdk::util_string::guid_to_string(powerSchemePersonality);
                    ListLogW(L"PowerEvent", L"系统电源计划：自定义。", REC_TYPE_INFO);
                    //IDC_STATIC_POWER_PERF
                    SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_POWER_PERF), WM_SETTEXT, 0, (LPARAM)L"自定义");
                }
            }
            else if (IsEqualGUID(GUID_SESSION_DISPLAY_STATUS, pPowerSetting->PowerSetting))
            {
                //a DWORD with a value from the MONITOR_DISPLAY_STATE enumeration
                DWORD displayState = *(DWORD*)pPowerSetting->Data;
                if (displayState == MONITOR_DISPLAY_STATE::PowerMonitorOff)
                {
                    strPowerSetting += "GUID_SESSION_DISPLAY_STATUS: The display is off";
                    ListLogW(L"PowerEvent", L"会话显示器：off。", REC_TYPE_INFO);
                }
                else if (displayState == MONITOR_DISPLAY_STATE::PowerMonitorOn)
                {
                    strPowerSetting += "GUID_SESSION_DISPLAY_STATUS: The display is on";
                    ListLogW(L"PowerEvent", L"会话显示器：on。", REC_TYPE_INFO);
                }
                else if (displayState == MONITOR_DISPLAY_STATE::PowerMonitorDim)
                {
                    strPowerSetting += "GUID_SESSION_DISPLAY_STATUS: The display is dimmed";
                    ListLogW(L"PowerEvent", L"会话显示器：dim。", REC_TYPE_INFO);
                }
            }
            else if (IsEqualGUID(GUID_SESSION_USER_PRESENCE, pPowerSetting->PowerSetting)) {
                //a DWORD with a value from the USER_ACTIVITY_PRESENCE enumeration
                DWORD userPresence = *(DWORD*)pPowerSetting->Data;
                if (userPresence == USER_ACTIVITY_PRESENCE::PowerUserPresent) {
                    strPowerSetting += "GUID_SESSION_USER_PRESENCE: The user is present";
                }
                else if (userPresence == USER_ACTIVITY_PRESENCE::PowerUserNotPresent) {
                    strPowerSetting += "GUID_SESSION_USER_PRESENCE: The user is not present";
                }
                else if (userPresence == USER_ACTIVITY_PRESENCE::PowerUserInactive) {
                    strPowerSetting += "GUID_SESSION_USER_PRESENCE: The user is not active";
                }
            }
            else if (IsEqualGUID(GUID_SYSTEM_AWAYMODE, pPowerSetting->PowerSetting)) {
                //a DWORD that indicates the current away-mode state
                DWORD awayModeState = *(DWORD*)pPowerSetting->Data;
                if (awayModeState == 0) {
                    strPowerSetting += "GUID_SYSTEM_AWAYMODE: Away mode is off";
                    ListLogW(L"PowerEvent", L"离开模式（away mode）关闭。", REC_TYPE_INFO);
                }
                else {
                    strPowerSetting += "GUID_SYSTEM_AWAYMODE: Away mode is on";
                    ListLogW(L"PowerEvent", L"进入离开模式（away mode）。", REC_TYPE_INFO);
                }
            }

            LOG_INFO("%hs", strPowerSetting.c_str());
        }
        break;
    }
    case PBT_APMSUSPEND: {
        LOG_INFO("[PBT_APMSUSPEND]The system is suspending");
        break;
    }
    case PBT_APMRESUMEAUTOMATIC: {
        LOG_INFO("[PBT_APMRESUMEAUTOMATIC]The system is resuming automatically");
        break;
    }
    case PBT_APMRESUMESUSPEND:
    {
        LOG_INFO("[PBT_APMRESUMESUSPEND]The system is resuming from a low-power state by user input");
        break;
    }
    case PBT_APMBATTERYLOW:
    {
        LOG_INFO("[PBT_APMBATTERYLOW]The battery power is low");
        break;
    }
    case PBT_APMOEMEVENT:
    {
        LOG_INFO("[PBT_APMOEMEVENT]An OEM-defined event has occurred");
        break;
    }
    default:
    {
        LOG_INFO("Unknown power event: %d", (DWORD)dwEventType);
        break;
    }
    }

    return ERROR_SUCCESS;
}

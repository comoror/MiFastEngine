#include "pch.h"
#include "PluginEtw.h"
#include "MonitorEtw.h"
#include <Psapi.h>

CallbackFunc gNotifyEtwFunc = nullptr;

//////////////////////////////////////////////////////////////////////////
// UIDelay Etw log
//////////////////////////////////////////////////////////////////////////


void LogEtw(nlohmann::json jsonEvent) {

    std::string strName = jsonEvent["TaskName"].get<std::string>();
    std::string strTime = jsonEvent["Time"].get<std::string>();
    std::string strProcess = " - ";
    std::string strPid = " - ";
    std::string strDelayMs = " - ";
    std::string strDelayMs1 = " - ";
    std::string strDelayMs2 = " - ";
    std::string strCursorType = " - ";

    unsigned long ulPid = 0;

    if (strName == "WaitCursor") {
        strPid = jsonEvent["Data"]["CursorProcessId"].get<std::string>();
        strDelayMs = jsonEvent["Data"]["DisplayTimeMs"].get<std::string>();
        strCursorType = jsonEvent["Data"]["CursorType"].get<std::string>();

        ulPid = std::stoul(strPid);

        //pid to process full path
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, ulPid);
        if (hProcess != NULL) {
            char szProcess[MAX_PATH] = { 0 };
            GetModuleFileNameExA(hProcess, NULL, szProcess, MAX_PATH);
            strProcess = szProcess;
            //strProcess += "(" + strPid + ")";
            CloseHandle(hProcess);
        }
        else {
            strProcess = "(" + strPid + ")";
        }
    }
    else if (strName == "InputProcessDelay" || strName == "MessageCheckDelay") {
        strProcess = jsonEvent["Data"]["ImagePath"].get<std::string>();
    }
    else if (strName == "ImmersiveInputProcessDelay" || strName == "ImmersiveMessageCheckDelay") {
        strProcess = jsonEvent["Data"]["PackageMoniker"].get<std::string>();
    }
    else
    {
        std::string strJson = jsonEvent.dump();
        //Util_Log::Log("PerfEvent", "UIDelay", strJson.c_str(), strJson.size());
        return;
    }

    if (strName == "InputProcessDelay" || strName == "ImmersiveInputProcessDelay") {
        strDelayMs1 = jsonEvent["Data"]["TimeSinceInputRemoveMs"].get<std::string>();
        strDelayMs2 = jsonEvent["Data"]["TimeSinceOldestInputMs"].get<std::string>();
    }
    else if (strName == "MessageCheckDelay" || strName == "ImmersiveMessageCheckDelay") {
        strDelayMs = jsonEvent["Data"]["DelayTimeMs"].get<std::string>();
        strDelayMs1 = jsonEvent["Data"]["TimeSinceInputRemoveMs"].get<std::string>();
        strDelayMs2 = jsonEvent["Data"]["TimeSinceOldestInputMs"].get<std::string>();
    }

    SYSTEMTIME ct;
    GetLocalTime(&ct);
    char szTime[128] = { 0 };
    sprintf_s(szTime, _countof(szTime), "%4d-%02d-%02d %02d:%02d:%02d.%03d",
        ct.wYear, ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

    std::string strCsvLog;
    strCsvLog = szTime;
    strCsvLog += "," + strTime + "," + strPid + "," + strName + "," + strDelayMs + "," + strCursorType + ","
        + strDelayMs1 + "," + strDelayMs2 + "," + strProcess + "\n";

    std::string strUtf8 = util_string::wstring2utf8string(util_string::string2wstring(strCsvLog));

    //CCsvLogger::getInstance().Log(CSV_NAME_UIDELAY, strUtf8.c_str(), strUtf8.size());

    if (gNotifyEtwFunc) {

        //remove path to keep only process name
        size_t pos = strProcess.find_last_of("\\");
        if (pos != std::string::npos) {
            strProcess = strProcess.substr(pos + 1);
        }

        std::string strInfo = "[" + strName + "]" + strProcess;

        std::string strJson = jsonEvent.dump();

        int dataType = 0;
        if (strName == "WaitCursor") {
            dataType = 1;
        }
        else if (strName == "InputProcessDelay") {
            dataType = 2;
        }
        else if (strName == "MessageCheckDelay") {
            dataType = 3;
        }
        else if (strName == "ImmersiveInputProcessDelay") {
            dataType = 4;
        }
        else if (strName == "ImmersiveMessageCheckDelay") {
            dataType = 5;
        }

        //gNotifyEtwFunc(dataType, strJson.c_str(), strJson.size());
        gNotifyEtwFunc(0, strCsvLog.c_str(), strCsvLog.size());
    }

    std::string strData = jsonEvent["Data"].dump();
    std::string strLog = strTime + " [" + strName + "] " + strProcess + " " + strData;

    //Util_Log::Log("PerfEvent", "UIDelay", strLog.c_str(), strLog.size());
}

static bool bLogInitialized = false;

MI_DLL_API int Etw_Start(CallbackFunc callbackFunc)
{
    if (!bLogInitialized)
    {
        log_init("MiFastEndineETW", "C:\\ProgramData\\MiFastEngine\\Log\\etw.log", LEVEL_TRACE);
        bLogInitialized = true;
    }
    gNotifyEtwFunc = callbackFunc;
    return StartMonitorEtw();
}

MI_DLL_API int Etw_Stop()
{
    return StopMonitorEtw();
}

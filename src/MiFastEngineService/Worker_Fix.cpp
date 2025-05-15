#include "Worker_Fix.h"
#include <Windows.h>
#include <tchar.h>
#include <Log.h>
#include <Common.h>
#include "RunAsHelper.h"
#include <Shlwapi.h>
#include <nlohmann/json.hpp>
#include "Worker_IPC.h"

void Worker_Fix::Fix(int eventType)
{
    //launch TrayApp with cmdline

    TCHAR cmdLine[1024] = { 0 };
    HANDLE hProcess = NULL;
    TCHAR szPath[MAX_PATH] = { 0 };
    GetModuleFileName(NULL, szPath, MAX_PATH);
    PathRemoveFileSpec(szPath);
    PathCombine(cmdLine, szPath, _T("MiFastEngineTray.exe"));
    _tcscat_s(cmdLine, _T(" fix "));

    TCHAR szType[16] = { 0 };
    _itot_s(eventType, szType, 10);
    _tcscat_s(cmdLine, szType);

    HANDLE hToken = NULL;
    if ((hToken = RunAsHelper::GetElevatedTokenFromSystem()) != NULL)
    {
        hProcess = RunAsHelper::RunExeAsToken(hToken, NULL, cmdLine);
        int iExitCode = 0;
        WaitForSingleObject(hProcess, INFINITE);
        GetExitCodeProcess(hProcess, (LPDWORD)&iExitCode);
        LOG_INFO("Fix Exit: %d", iExitCode);
        CloseHandle(hToken);
    }
    else
    {
        LOG_ERROR("GetElevatedTokenFromSystem failed");
    }
}

void Worker_Fix::Fix2(int eventType)
{
    nlohmann::json root;

    SYSTEMTIME ct;
    GetLocalTime(&ct);
    CHAR timeStr[64];
    sprintf_s(timeStr, "%04d-%02d-%02d %02d:%02d:%02d",
        ct.wYear, ct.wMonth, ct.wDay,
        ct.wHour, ct.wMinute, ct.wSecond);

    root["fix_id"] = eventType;

    std::string strJson = root.dump();

    IPC_DATA ipcData = { 0 };
    ipcData.header.dataType = IPC_DATA_TYPE::Fix;
    ipcData.header.dataLen = strJson.length();
    memcpy(ipcData.Data, strJson.c_str(), strJson.length());

    Worker_IPC::BroadcastMsg(&ipcData, sizeof(IPC_DATA));

}
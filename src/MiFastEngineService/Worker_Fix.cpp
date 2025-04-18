#include "Worker_Fix.h"
#include <Windows.h>
#include <tchar.h>
#include <Log.h>
#include <Common.h>
#include "RunAsHelper.h"
#include <Shlwapi.h>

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

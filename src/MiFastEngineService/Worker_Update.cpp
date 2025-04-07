#include "Worker_Update.h"
#include "Log.h"
#include "Common.h"
#include <Windows.h>
#include <thread>
#include <Shlwapi.h>
#include <tchar.h>
#include "RunAsHelper.h"

static HANDLE g_hExitEvent = NULL;
static std::thread update_thread;

static VOID SaveLastCheckTime()
{
    // Get current time in Beijing timezone
    SYSTEMTIME st;
    GetLocalTime(&st);
    TCHAR timeStr[64];
    _stprintf_s(timeStr, _T("%04d-%02d-%02d %02d:%02d:%02d"),
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond);
    // Write to registry
    HKEY hKey;
    if (RegCreateKeyEx(HKEY_LOCAL_MACHINE,
        _T("SOFTWARE\\MI\\MiFastEngine\\Update"),
        0, NULL, 0, KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS) {
        RegSetValueEx(hKey, _T("LastCheckTime"), 0, REG_SZ,
            (const BYTE*)timeStr, (_tcslen(timeStr) + 1) * sizeof(TCHAR));
        RegCloseKey(hKey);
    }
}

static BOOL CheckLastCheckTime()
{
    // Check if update was checked recently (within 10 seconds)
    HKEY hKey;
    SYSTEMTIME currentTime;
    GetLocalTime(&currentTime);
    // Open registry key
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE,
        _T("SOFTWARE\\MI\\MiFastEngine\\Update"),
        0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        TCHAR lastCheckTimeStr[64] = { 0 };
        DWORD size = sizeof(lastCheckTimeStr);
        if (RegQueryValueEx(hKey, _T("LastCheckTime"), NULL, NULL,
            (LPBYTE)lastCheckTimeStr, &size) == ERROR_SUCCESS) {
            RegCloseKey(hKey);
            // Parse last check time
            SYSTEMTIME lastCheckTime = { 0 };
            _stscanf_s(lastCheckTimeStr, _T("%04d-%02d-%02d %02d:%02d:%02d"),
                &lastCheckTime.wYear, &lastCheckTime.wMonth, &lastCheckTime.wDay,
                &lastCheckTime.wHour, &lastCheckTime.wMinute, &lastCheckTime.wSecond);
            // Convert to FILETIME for comparison
            FILETIME lastFt, currentFt;
            SystemTimeToFileTime(&lastCheckTime, &lastFt);
            SystemTimeToFileTime(&currentTime, &currentFt);
            // Calculate time difference in seconds
            ULARGE_INTEGER lastUl, currentUl;
            lastUl.LowPart = lastFt.dwLowDateTime;
            lastUl.HighPart = lastFt.dwHighDateTime;
            currentUl.LowPart = currentFt.dwLowDateTime;
            currentUl.HighPart = currentFt.dwHighDateTime;
            
            //check if last check time is past day
            ULONGLONG diff = (currentUl.QuadPart - lastUl.QuadPart) / 10000000; // Convert to seconds
            if (diff < 60 * 60) {
                return FALSE; //check update every 1 hour 
            }
            else
            {
                return TRUE;
            }
        }
        RegCloseKey(hKey);
    }
    return TRUE;
}

static BOOL CheckMorningTime10()
{
    SYSTEMTIME ct;
    GetLocalTime(&ct);

    if (ct.wHour > 10)
        return TRUE;
    else
        return FALSE;
}

static DWORD GetCurrentVersion(TCHAR* pszVersion)
{
    //HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{7224D1A6-0FB9-42B0-8646-44AC22C2A48A}_is1, DisplayVersion

    HKEY hKey = NULL;
    DWORD dwType = REG_SZ;
    DWORD dwSize = 0;
    DWORD dwRet = RegOpenKeyEx(HKEY_LOCAL_MACHINE,
        _T("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{7224D1A6-0FB9-42B0-8646-44AC22C2A48A}_is1"),
        0, KEY_READ, &hKey);
    if (dwRet != ERROR_SUCCESS)
    {
        LOG_ERROR("RegOpenKeyEx failed: %d", dwRet);
        return -1;
    }

    dwRet = RegQueryValueEx(hKey, _T("DisplayVersion"), NULL, &dwType, NULL, &dwSize);
    if (dwRet != ERROR_SUCCESS)
    {
        LOG_ERROR("RegQueryValueEx failed: %d", dwRet);
        RegCloseKey(hKey);
        return -1;
    }

    return 0;
}

//convert 0.0.2 to 0.02
static double StrVersion2Float(TCHAR* pStr)
{
    //split pStr to three part by .
    TCHAR* pRevison = _tcsrchr(pStr, _T('.'));
    *pRevison++ = 0;
    TCHAR* pMinor = _tcsrchr(pStr, _T('.'));
    *pMinor++ = 0;
    TCHAR* pMajor = pStr;

    double fRet = _ttoi(pMajor) * 1.0 + _ttoi(pMinor) * 0.1 + _ttoi(pRevison) * 0.01;

    _stprintf_s(pStr, 16, _T("%.2f"), fRet);

    return fRet;
}

static int thread_func()
{
    while (true)
    {
        // Wait for exit event
        if (WaitForSingleObject(g_hExitEvent, 1000) == WAIT_OBJECT_0)
            break;
        // Perform update tasks here

        if (CheckLastCheckTime() && CheckMorningTime10())
        {
            // Example: Check for updates or perform other tasks
            LOG_INFO("Performing update tasks...");

            TCHAR szVersion[16] = { 0 };
            if (GetCurrentVersion(szVersion))
            {
                LOG_ERROR("GetCurrentVersion failed");
                continue;
            }

            SaveLastCheckTime();

            double fVersion = StrVersion2Float(szVersion);
            LOG_INFO("Current Version: %ws, %lf", szVersion, fVersion);

            // Simulate update task
            HANDLE hProcess = NULL;
            HANDLE hToken = NULL;
            TCHAR cmdLine[1024] = { 0 };

            TCHAR szPath[MAX_PATH] = { 0 };
            GetModuleFileName(NULL, szPath, MAX_PATH);
            PathRemoveFileSpec(szPath);
            PathCombine(cmdLine, szPath, _T("updater\\GUP.exe"));

            _tcscat_s(cmdLine, _T(" -v"));
            _tcscat_s(cmdLine, szVersion);

            if ((hToken = RunAsHelper::GetElevatedTokenFromSystem()) != NULL)
            {
                hProcess = RunAsHelper::RunExeAsToken(hToken, NULL, cmdLine);

                int iExitCode = 0;
                WaitForSingleObject(hProcess, INFINITE);
                GetExitCodeProcess(hProcess, (LPDWORD)&iExitCode);

                LOG_INFO("Updater Exit: %d", iExitCode);

                CloseHandle(hToken);
            }
        }
    }

    return 0;
}

void Worker_Update::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    update_thread = std::thread(thread_func);
}

void Worker_Update::stop()
{
    // Set exit event to stop thread
    if (g_hExitEvent != NULL)
    {
        SetEvent(g_hExitEvent);
        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }
    // Wait for thread to exit
    if (update_thread.joinable())
        update_thread.join();
}

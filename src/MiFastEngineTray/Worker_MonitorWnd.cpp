#include "framework.h"
#include "Worker_MonitorWnd.h"
#include "Log.h"
#include "Common.h"
#include <thread>
#include <nlohmann/json.hpp>
#include "Worker_IPC.h"

struct WndInfo {
    HWND hWnd;
    DWORD dwProcessId;
    CHAR szWindowTitle[MAX_PATH];
    CHAR szClassName[MAX_PATH];
    CHAR szProcessName[MAX_PATH];
};

static HWINEVENTHOOK g_hHook = NULL;

extern VOID ListLog(const char* event, const char* desc, int type);

//callback function for WinEvent
void CALLBACK WinEventHandler(HWINEVENTHOOK hWinEventHook, DWORD dwEvent, HWND hWnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
    if (dwEvent == EVENT_SYSTEM_FOREGROUND) {
        //get the process id of the foreground window
        DWORD dwProcessId = 0;
        GetWindowThreadProcessId(hWnd, &dwProcessId);

        //get the process name
        CHAR szFullName[MAX_PATH] = { 0 };
        CHAR szImageName[MAX_PATH] = { 0 };
        DWORD dwSize = MAX_PATH;
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, dwProcessId);
        if (hProcess) {
            QueryFullProcessImageNameA(hProcess, 0, szFullName, &dwSize);

            //log the information
            CloseHandle(hProcess);
        }

        //get the window title
        CHAR szWindowTitle[MAX_PATH] = { 0 };
        GetWindowTextA(hWnd, szWindowTitle, MAX_PATH);

        //get the window class name
        CHAR szClassName[MAX_PATH] = { 0 };
        GetClassNameA(hWnd, szClassName, MAX_PATH);

        //C:\Windows\explorer.exe and Title is empty
        if (strlen(szWindowTitle) == 0 && _stricmp(szFullName, R"(C:\Windows\explorer.exe)") == 0) {
            return;
        }

        WndInfo wndInfo = { 0 };
        wndInfo.hWnd = hWnd;
        wndInfo.dwProcessId = dwProcessId;
        strcpy_s(wndInfo.szWindowTitle, szWindowTitle);
        strcpy_s(wndInfo.szClassName, szClassName);
        strcpy_s(wndInfo.szProcessName, szFullName);

        PathRemoveFileSpecA(szFullName);
        strcpy_s(szImageName, wndInfo.szProcessName + strlen(szFullName) + 1);

        char szLog[1024] = { 0 };
        sprintf_s(szLog, _countof(szLog), "´°¿ÚÇÐ»»£ºProcessId=%6d, ImageName=%s, WindowTitle=%s¡£",
            dwProcessId, szImageName, szWindowTitle);

        LOG_INFO("WndEvent: %s", szLog);
        ListLog("WindowEvent", szLog, REC_TYPE_INFO);

        nlohmann::json root;
        root["process_id"] = wndInfo.dwProcessId;
        root["process_name"] = wndInfo.szProcessName;
        root["window_title"] = wndInfo.szWindowTitle;
        root["window_title"] = wndInfo.szClassName;

        std::string strJson = root.dump();

        IPC_DATA ipcData = { 0 };
        ipcData.header.dataType = IPC_DATA_TYPE::Foreground_Wnd;
        ipcData.header.dataLen = strJson.length();
        memcpy(ipcData.Data, strJson.c_str(), strJson.length());

        Worker_IPC::SendMsg(&ipcData, sizeof(IPC_DATA));

    }
}

void Worker_MonitorWnd::start()
{
    g_hHook = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND/*EVENT_SYSTEM_MINIMIZESTART*/, // Range of events (4 to 4).
        NULL,                                          // Handle to DLL.
        WinEventHandler,                                // The callback.
        0, 0,              // Process and thread IDs of interest (0 = all)
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS); // Flags.

    if (g_hHook == NULL) {
        LOG_ERROR("SetWinEventHook failed\n");
    }
}

void Worker_MonitorWnd::stop()
{
    //unhook
    if (g_hHook)
    {
        UnhookWinEvent(g_hHook);
        g_hHook = NULL;
    }
}
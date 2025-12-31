#include "framework.h"
#include "Worker_MonitorWnd.h"
#include "Log.h"
#include "Common.h"
#include <thread>
#include <xsdk.h>
#include <nlohmann/json.hpp>
#include "Worker_IPC.h"
#include "Worker_Wallpaper.h"
#include "Util_UWP.h"

static HWINEVENTHOOK g_hHook = NULL;

//callback function for WinEvent
void CALLBACK WinEventHandler(HWINEVENTHOOK hWinEventHook, DWORD dwEvent, HWND hWnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
    if (dwEvent == EVENT_SYSTEM_FOREGROUND) {
        //get the process id of the foreground window
        DWORD dwProcessId = 0;
        GetWindowThreadProcessId(hWnd, &dwProcessId);

        //get the process name
        WCHAR szFullName[MAX_PATH] = { 0 };
        WCHAR szImageName[MAX_PATH] = { 0 };
        DWORD dwSize = MAX_PATH;
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, dwProcessId);
        if (hProcess) {
            QueryFullProcessImageName(hProcess, 0, szFullName, &dwSize);

            CloseHandle(hProcess);
        }

        //get the window title
        WCHAR szWindowTitle[MAX_PATH] = { 0 };
        GetWindowText(hWnd, szWindowTitle, MAX_PATH);

        //get the window class name
        WCHAR szClassName[MAX_PATH] = { 0 };
        GetClassName(hWnd, szClassName, MAX_PATH);

        //C:\Windows\explorer.exe and Title is empty
        if (wcslen(szWindowTitle) == 0 && _wcsicmp(szFullName, LR"(C:\Windows\explorer.exe)") == 0) {
            return;
        }

        //桌面
        if (_wcsicmp(szFullName, LR"(C:\Windows\explorer.exe)") == 0 && _wcsicmp(szWindowTitle, L"Program Manager") == 0)
        {
            Worker_Wallpaper::check();
        }

        WCHAR* pImageName = wcsrchr(szFullName, L'\\');
        if (pImageName != NULL)
        {
            wcscpy_s(szImageName, pImageName + 1);
        }

        WCHAR wszLog[1024] = { 0 };
        if (_wcsicmp(szImageName, L"ApplicationFrameHost.exe") == 0)
        {
            //对于 UWP 应用，获取实际的应用程序名称
            UwpAppInfo targetUwpApp = Util_UWP::GetCurrentUwpAppInAppFrameHost(hWnd, dwProcessId);
            if (targetUwpApp.Package != nullptr) // 检查是否找到有效包
            {
                swprintf_s(wszLog, _countof(wszLog), L"窗口切换(UWP)：HWND=%p, ProcessId=%6d, ImageName=%s, PackageFamilyName=%s。",
                    hWnd, targetUwpApp.ProcessId, targetUwpApp.ExeName,
                    targetUwpApp.Package.Id().FamilyName().c_str());
            }
            else
            {
                swprintf_s(wszLog, _countof(wszLog), L"窗口切换(未知UWP应用)：HWND=%p, ProcessId=%6d, ImageName=%s, WindowTitle=%s。",
                    hWnd, dwProcessId, szImageName, szWindowTitle);
            }
        }
        else
        {
            swprintf_s(wszLog, _countof(wszLog), L"窗口切换：HWND=%p, ProcessId=%6d, ImageName=%s, WindowTitle=%s。",
                hWnd, dwProcessId, szImageName, szWindowTitle);
        }

        LOG_INFO("WndEvent: %ws", wszLog);
        ListLogW(L"WindowEvent", wszLog, REC_TYPE_INFO);

        nlohmann::json root;
        root["process_id"] = dwProcessId;
        root["process_name"] = xsdk::util_string::wstring2utf8string(szFullName);
        root["window_title"] = xsdk::util_string::wstring2utf8string(szWindowTitle);
        root["window_class"] = xsdk::util_string::wstring2utf8string(szClassName);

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
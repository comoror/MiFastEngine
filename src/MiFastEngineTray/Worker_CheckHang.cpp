#include "framework.h"
#include "Worker_CheckHang.h"
#include <thread>
#include "Util_Popup.h"
#include "Common.h"

struct WNDINFO {
    DWORD pid;
    bool bNotResponding;
};

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    WNDINFO* info = (WNDINFO*)lParam;
    DWORD pid;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != info->pid)
        return TRUE;

    info->bNotResponding = false;
    HWND hOwner = GetWindow(hwnd, GW_OWNER);
    LONG l = GetWindowLong(hwnd, GWL_EXSTYLE);
    if ((!hOwner || !IsWindowVisible(hOwner) || (l & WS_EX_APPWINDOW))
            && (l & WS_EX_TOOLWINDOW) == 0 && IsHungAppWindow(hwnd)) {

        char szClassName[256] = { 0 };

        if (GetClassNameA(hwnd, szClassName, 256)) {
            if (strcmp(szClassName, "IME") == 0) {  //去除输入法窗口
                return TRUE;
            }

            LOG_INFO("hang window class: %s", szClassName);
        } else {
            LOG_INFO("GetClassNameA failed");
        }

        info->bNotResponding = true;
        return FALSE;
    }
    return TRUE;
}

BOOL IsProcessNotResponding(DWORD pid) {
    WNDINFO info = {};
    info.pid = pid;
    EnumWindows(EnumWindowsProc, LPARAM(&info));
    return info.bNotResponding;
}

////////////////////////////////////////////////////////////////////////////

HANDLE hExitEvent = NULL;

bool bRunning = false;
std::thread t;
int threadIsExplorerHung(void* param);

void Worker_CheckHang::start() {
    if (hExitEvent == NULL) {
        hExitEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    }

    if (bRunning) {
        LOG_INFO("worker is already running!");
        return;
    }

    if (t.joinable()) {
        t.join();
    }

    t = std::thread(threadIsExplorerHung, nullptr);
}

void Worker_CheckHang::stop() {
    SetEvent(hExitEvent);

    if (t.joinable()) {
        t.join();
    }

    if (hExitEvent != NULL) {
        CloseHandle(hExitEvent);
        hExitEvent = NULL;
    }
}

int threadIsExplorerHung(void* param) {
    LOG_INFO("threadIsExplorerHung start");

    static int nTrigerCount = 0;
    static DWORD nLastPopTime = 0;

    bRunning = true;
    while (bRunning) {

        //查找任务栏窗口
        HWND taskbarHandle = FindWindow(TEXT("Shell_TrayWnd"), NULL);
        if (taskbarHandle != NULL) {

            //查找explorer进程
            DWORD pid = 0;
            GetWindowThreadProcessId(taskbarHandle, &pid);

            //判断进程是否无响应
            if (IsProcessNotResponding(pid)) {
                LOG_INFO("explorer not responding!");
                nTrigerCount++;

                //连续5次才弹窗
                if (nTrigerCount >= 5) {

                    std::thread([]() {
                        bool bPop = Util_Popup::PopupWindow((DWORD)MFE_warning::explorer_hang, 
                            _T("Explorer_Hang"),
                            _T("检测到Windows文件资源管理器发生卡顿，是否重启？"));

                        if (bPop) {
                            LOG_INFO("PopupWindow Close");
                        }
                    }).detach();
                }
            } else {
                nTrigerCount = 0;
                Util_Popup::CloseWindow(_T("Explorer_Hang"));
            }
        } else {
            LOG_INFO("Taskbar not found!");
            nTrigerCount = 0;
        }

        DWORD dwRet = WaitForSingleObject(hExitEvent, 1000);
        if (dwRet == WAIT_OBJECT_0) {
            break;
        }
    }

    bRunning = false;
    LOG_INFO("threadIsExplorerHung end");
    return 0;
}


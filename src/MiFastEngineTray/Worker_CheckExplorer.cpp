#include "framework.h"
#include "Worker_CheckExplorer.h"
#include "Util_Popup.h"
#include "Common.h"

static HANDLE g_hExitEvent = NULL;
static std::thread work_thread;

static bool IsExplorerRunning() {
    HWND taskbarHandle = FindWindow(TEXT("Shell_TrayWnd"), NULL);
    return (taskbarHandle != NULL);
}

static int thread_func()
{
    static int nTrigerCount = 0;
    while (true)
    {
        // Wait for exit event
        if (WaitForSingleObject(g_hExitEvent, 1000) == WAIT_OBJECT_0)
            break;

        // Check if explorer is running
        if (!IsExplorerRunning())
        {
            LOG_INFO("Explorer is not running...%d", nTrigerCount);
            nTrigerCount++;
        }
        else
        {
            nTrigerCount = 0; // Reset trigger count if explorer is running
            Util_Popup::CloseWindow(_T("Explorer_Crash"));
        }

        // If triggered 5 times, pop up a tray notification for once
        if (nTrigerCount == 5)
        {
            LOG_INFO("Explorer not running for 5 seconds, start it.");

            std::thread([]() {
                bool bPop = Util_Popup::PopupWindow((DWORD)MFE_warning::explorer_crash,
                    _T("Explorer_Crash"),
                    _T("检测到Windows文件资源管理器explorer.exe未运行，是否重启？"));

                if (bPop) {
                    LOG_INFO("PopupWindow Close");
                }
                }).detach();

        }
    }

    return 0;
}

void Worker_CheckExplorer::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    work_thread = std::thread(thread_func);
}

void Worker_CheckExplorer::stop()
{
    // Set exit event to stop thread
    if (g_hExitEvent != NULL)
    {
        SetEvent(g_hExitEvent);
        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }
    // Wait for thread to exit
    if (work_thread.joinable())
        work_thread.join();
}

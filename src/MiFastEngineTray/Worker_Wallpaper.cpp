#include "Worker_Wallpaper.h"
#include "Log.h"
#include "Common.h"
#include <Windows.h>
#include <thread>
#include <Shlwapi.h>
#include <tchar.h>
#include "Util_Popup.h"

static HANDLE g_hExitEvent = NULL;
static HANDLE g_hWallpaperEvent = NULL; // Event to signal wallpaper check

static std::thread work_thread;

static void CheckWallpaper()
{
    //check whether wallpaper file was deleted or not
    //open registry key
    HKEY hKey = NULL;
    LONG lResult = RegOpenKeyEx(HKEY_CURRENT_USER, L"Control Panel\\Desktop", 0, KEY_READ, &hKey);
    if (lResult != ERROR_SUCCESS)
    {
        LOG_ERROR("Failed to open registry key, error: %d", lResult);
        return;
    }
    //read wallpaper path
 
    WCHAR szWallpaperPath[MAX_PATH] = { 0 };
    DWORD dwSize = MAX_PATH;
    lResult = RegQueryValueEx(hKey, L"Wallpaper", NULL, NULL, (LPBYTE)szWallpaperPath, &dwSize);
    RegCloseKey(hKey);
    if (lResult != ERROR_SUCCESS)
    {
        LOG_ERROR("Failed to read wallpaper path from registry, error: %d", lResult);
        return;
    }

    //check if the file exists
    if (_tcslen(szWallpaperPath) > 0 && !PathFileExists(szWallpaperPath))
    {
        LOG_INFO("Wallpaper file was deleted, show toast.");
        
        std::thread([]() {
            bool bPop = Util_Popup::PopupWindow((DWORD)MFE_warning::wallpaper_missing,
                _T("Wallpaper_Missing"),
                _T("检测到壁纸文件丢失，请重新设置桌面壁纸。"));

            if (bPop) {
                LOG_INFO("PopupWindow Close");
            }
            }).detach();
    }
}

static int thread_func()
{
    g_hWallpaperEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (g_hWallpaperEvent == NULL)
    {
        LOG_ERROR("Failed to create wallpaper event, error: %d", GetLastError());
        return -1;
    }

    HANDLE handles[2] = { g_hExitEvent, g_hWallpaperEvent };
    while (true)
    {
        DWORD dwWait = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
        if (dwWait == WAIT_OBJECT_0) // g_hExitEvent
        {
            LOG_INFO("Worker_Wallpaper thread exiting.");
            break;
        }
        else if (dwWait == WAIT_OBJECT_0 + 1) // g_hWallpaperEvent
        {
            LOG_INFO("Wallpaper check triggered.");
            CheckWallpaper();
        }
        else
        {
            LOG_ERROR("WaitForMultipleObjects failed, error: %d", GetLastError());
            break;
        }
    }

    return 0;
}

void Worker_Wallpaper::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    work_thread = std::thread(thread_func);
}

void Worker_Wallpaper::stop()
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

void Worker_Wallpaper::check()
{
    if (g_hWallpaperEvent != NULL)
    {
        SetEvent(g_hWallpaperEvent);
    }
    else
    {
        LOG_ERROR("g_hWallpaperEvent is NULL, cannot trigger wallpaper check.");
    }
}

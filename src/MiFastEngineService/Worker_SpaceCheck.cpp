#include "Worker_SpaceCheck.h"
#include "Log.h"
#include "Common.h"
#include <Windows.h>
#include <thread>
#include "Worker_Toast.h"

static HANDLE g_hExitEvent = NULL;
static std::thread work_thread;
static bool isRunning = false;

static int thread_func()
{
    if (isRunning)
    {
        LOG_WARN("Worker_SpaceCheck is already running!");
        return 0;
    }
    LOG_INFO("Worker_SpaceCheck thread started.");
    isRunning = true;
    while (true)
    {
        // Wait for exit event
        if (WaitForSingleObject(g_hExitEvent, 30000) == WAIT_OBJECT_0)
            break;

        // Perform C disk space check tasks
        ULARGE_INTEGER freeBytesAvailable, totalNumberOfBytes, totalNumberOfFreeBytes;
        if (GetDiskFreeSpaceEx(TEXT("C:\\"), &freeBytesAvailable, &totalNumberOfBytes, &totalNumberOfFreeBytes))
        {
            double freeSpaceGB = static_cast<double>(freeBytesAvailable.QuadPart) / (1024 * 1024 * 1024);
            double totalSpaceGB = static_cast<double>(totalNumberOfBytes.QuadPart) / (1024 * 1024 * 1024);
            LOG_INFO("C: Drive - Free Space: %.2f GB, Total Space: %.2f GB", freeSpaceGB, totalSpaceGB);
            // Check if free space is below threshold
            if (freeSpaceGB < 10.0) // Example threshold of 10 GB
            {
                LOG_WARN("C: Drive space is low! Free space: %.2f GB", freeSpaceGB);

                // notify the user or take action
                std::wstring strTitle = L"c_diskspace_low";
                std::wstring strContent = L"检测到C盘剩余空间不足10G，请及时清理。";
                Worker_Toast::ShowToastEx((int)MFE_warning::c_diskspace_low, strTitle, strContent);
            }
        }
        else
        {
            LOG_ERROR("Failed to get disk space info for C: drive. Error: %d", GetLastError());
        }
        break;
    }
    LOG_INFO("Worker_SpaceCheck thread exiting.");
    isRunning = false;
    return 0;
}

void Worker_SpaceCheck::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    work_thread = std::thread(thread_func);
}

void Worker_SpaceCheck::stop()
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
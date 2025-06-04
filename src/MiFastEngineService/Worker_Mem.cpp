#include "Worker_Mem.h"
#include "Log.h"
#include "Common.h"
#include "Worker_Toast.h"
#include <Windows.h>
#include <thread>

static HANDLE g_hExitEvent = NULL;
static std::thread mem_thread;

static int thread_func()
{
    int iInterval = 60;
    // Perform memory check tasks here
    LOG_INFO("Performing memory check tasks...");

    while (WaitForSingleObject(g_hExitEvent, 1000) == WAIT_TIMEOUT)
    {
        iInterval++;
        if (iInterval >= 60)
        {
            iInterval = 0;
            // Example: Check memory usage or perform other tasks
            MEMORYSTATUSEX memInfo;
            memInfo.dwLength = sizeof(MEMORYSTATUSEX);
            GlobalMemoryStatusEx(&memInfo);
            DWORDLONG totalVirtualMem = memInfo.ullTotalPageFile;
            DWORDLONG virtualMemUsed = memInfo.ullTotalPageFile - memInfo.ullAvailPageFile;
            LOG_INFO("Memory Usage: %llu / %llu", virtualMemUsed, totalVirtualMem);

            //physical memory
            DWORDLONG totalPhysMem = memInfo.ullTotalPhys;
            DWORDLONG physMemUsed = memInfo.ullTotalPhys - memInfo.ullAvailPhys;
            LOG_INFO("Physical Memory Usage: %llu / %llu", physMemUsed, totalPhysMem);

            // Check if memory usage exceeds a certain threshold
            if (physMemUsed > totalPhysMem * 0.95)
            {
                LOG_ERROR("Memory usage exceeds threshold!");
                // Notify the user or take action
                std::wstring strTitle = L"memory_high_usage";
                std::wstring strContent = L"当前物理内存使用超过95%，可能影响系统流畅运行。";
                Worker_Toast::ShowToastEx((int)MFE_warning::memory_high_usage, strTitle, strContent);
            }
        }
    }
    return 0;
}

void Worker_Mem::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    mem_thread = std::thread(thread_func);
}

void Worker_Mem::stop()
{
    // Set the exit event
    if (g_hExitEvent)
    {
        SetEvent(g_hExitEvent);
        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }

    // Wait for the thread to finish
    if (mem_thread.joinable())
    {
        mem_thread.join();
    }
}

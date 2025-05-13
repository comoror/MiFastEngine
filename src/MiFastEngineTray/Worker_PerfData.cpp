#include "Worker_PerfData.h"
#include "Log.h"
#include "Common.h"
#include <Windows.h>
#include <thread>
#include <map>

static HANDLE g_hExitEvent = NULL;
static std::thread work_thread;

struct PerfRecord
{
    DWORD dwUtilityCount;   //记录CPU Utility 大于阈值的次数
    DWORD dwUsageCount;     //记录CPU Usage 大于阈值的次数
};

std::map<DWORD, PerfRecord> g_mapPerfRecords; //存储每个进程的CPU Utility和Usage信息

static int thread_func()
{
    int count = 0;
    //open global event and share memory
    HANDLE hEvent = OpenEvent(SYNCHRONIZE, FALSE, TEXT("Global\\MiFastEngine_PerfDataEvent"));
    while (hEvent == NULL)
    {
        LOG_INFO("Open Event Error");
        Sleep(1000);
        hEvent = OpenEvent(SYNCHRONIZE, FALSE, TEXT("Global\\MiFastEngine_PerfDataEvent"));
        count++;
        if (count > 10)
        {
            LOG_INFO("Open Event Error, exit");
            return 1;
        }
    }

    HANDLE hMapFile = OpenFileMapping(FILE_MAP_READ, FALSE, TEXT("Global\\MiFastEngine_PerfDataSharedMemory"));
    if (hMapFile == NULL)
    {
        LOG_INFO("Open File Mapping Error");
        CloseHandle(hEvent);
        return 2;
    }

    PerfInfo* pPerfInfo = (PerfInfo*)MapViewOfFile(hMapFile, FILE_MAP_READ, 0, 0,
        10 * sizeof(PerfInfo));

    HANDLE hEvents[2] = { hEvent, g_hExitEvent };
    while (true)
    {
        // Wait for exit event or data event
        DWORD dwWaitResult = WaitForMultipleObjects(2, hEvents, FALSE, 1000);
        if (dwWaitResult == WAIT_OBJECT_0 + 1)
            break;

        if (dwWaitResult == WAIT_OBJECT_0)
        {
            // Get the data from shared memory
            if (pPerfInfo != NULL)
            {
                for (int i = 0; i < 10; i++)
                {
                    if (pPerfInfo[i].dwPid != 0)
                    {
                        if (pPerfInfo[i].fUtility > 10.0 || pPerfInfo[i].fUsage > 10.0)
                        {
                            PerfRecord& record = g_mapPerfRecords[pPerfInfo[i].dwPid];
                            if (pPerfInfo[i].fUtility > 10.0)
                                record.dwUtilityCount++;
                            else
                                record.dwUtilityCount = 0; // Reset if not greater than threshold
                            if (pPerfInfo[i].fUsage > 10.0)
                                record.dwUsageCount++;
                            else
                                record.dwUsageCount = 0; // Reset if not greater than threshold

                            // Log the data
                            LOG_INFO("PID: %d, Name: %ws, Utility: %.1f%%, Usage: %.1f%%",
                                pPerfInfo[i].dwPid, pPerfInfo[i].szName,
                                pPerfInfo[i].fUtility, pPerfInfo[i].fUsage);
                        }
                    }
                    else
                        break;
                }

                for (auto perfRecord : g_mapPerfRecords)
                {
                    if (perfRecord.second.dwUtilityCount > 60 || perfRecord.second.dwUsageCount > 60)
                    {
                        // Log the warning
                        LOG_INFO("PID: %d, Utility Count: %d, Usage Count: %d",
                            perfRecord.first, perfRecord.second.dwUtilityCount, perfRecord.second.dwUsageCount);

                        // show toast
                    }
                }
            }
        }
    }

    // Clean up
    if (pPerfInfo != NULL)
    {
        UnmapViewOfFile(pPerfInfo);
        pPerfInfo = NULL;
    }

    if (hMapFile != NULL)
    {
        CloseHandle(hMapFile);
        hMapFile = NULL;
    }

    if (hEvent != NULL)
    {
        CloseHandle(hEvent);
        hEvent = NULL;
    }

    return 0;
}

void Worker_PerfData::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    work_thread = std::thread(thread_func);
}

void Worker_PerfData::stop()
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
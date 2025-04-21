#include "framework.h"
#include "Worker_PerfCounter.h"
#include "MiFastEngineTray.h"
#include <thread>
#include <Pdh.h>
#pragma comment(lib, "Pdh.lib")

static HANDLE g_hExitEvent = NULL;
static std::thread counter_thread;

static int thread_func()
{
    PDH_HQUERY cpuQuery;
    PDH_HCOUNTER cpuTotalUtility;
    PDH_HCOUNTER cpuTotalUsage;
    PDH_STATUS status;

    // Initialize PDH query
    status = PdhOpenQuery(NULL, NULL, &cpuQuery);
    if (status != ERROR_SUCCESS) {
        return 1;
    }

    // Add counter for CPU usage
    status = PdhAddCounter(cpuQuery, L"\\Processor Information(_Total)\\% Processor Utility", NULL, &cpuTotalUtility);
    status = PdhAddCounter(cpuQuery, L"\\Processor Information(_Total)\\% Processor Time", NULL, &cpuTotalUsage);
    if (status != ERROR_SUCCESS) {
        PdhCloseQuery(cpuQuery);
        return 1;
    }

    while (WaitForSingleObject(g_hExitEvent, 1000) != WAIT_OBJECT_0) {
        PDH_FMT_COUNTERVALUE counterVal;
        double cpuUtility = -1;
        double cpuUsage = -1;

        // Collect query data
        status = PdhCollectQueryData(cpuQuery);
        if (status != ERROR_SUCCESS) {
            continue;
        }

        // Get formatted counter value
        status = PdhGetFormattedCounterValue(cpuTotalUtility, PDH_FMT_DOUBLE, NULL, &counterVal);
        if (status == ERROR_SUCCESS) {
            cpuUtility = counterVal.doubleValue;
        }

        status = PdhGetFormattedCounterValue(cpuTotalUsage, PDH_FMT_DOUBLE, NULL, &counterVal);
        if (status == ERROR_SUCCESS) {
            cpuUsage = counterVal.doubleValue;
        }

        if (cpuUtility >= 0 && cpuUsage >= 0)
        {
            ShowCpuData(cpuUtility, cpuUsage);
        }
    }

    // Clean up
    PdhRemoveCounter(cpuTotalUtility);
    PdhRemoveCounter(cpuTotalUsage);
    PdhCloseQuery(cpuQuery);
    return 0;

}
void Worker_PerfCounter::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    counter_thread = std::thread(thread_func);
}

void Worker_PerfCounter::stop()
{
    // Set exit event to stop thread
    if (g_hExitEvent != NULL)
    {
        SetEvent(g_hExitEvent);
        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }
    // Wait for thread to exit
    if (counter_thread.joinable())
        counter_thread.join();
}

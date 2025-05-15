#include "Worker_PerfCounter.h"
#include "Log.h"
#include "Common.h"
#include "Worker_Toast.h"
#include <Windows.h>
#include <thread>
#include <map>
#include <Pdh.h>
#include <PdhMsg.h>

#pragma comment(lib, "Pdh.lib")

extern DWORD g_dwCurrentPid;

static HANDLE g_hExitEvent = NULL;
static std::thread work_thread;

struct PerfInfo
{
    WCHAR szName[MAX_PATH];
    DWORD dwPid;
    double fUtility;
    double fUsage;
};

struct PerfRecord
{
    DWORD dwUtilitySum;
    DWORD dwUsageSum;
    DWORD dwUtilityCount;   //记录CPU Utility 大于阈值的次数
    DWORD dwUsageCount;     //记录CPU Usage 大于阈值的次数
};

static DWORD g_dwLowFreqCount = 0;

std::map<DWORD, PerfRecord> g_mapPerfRecords; //存储每个进程的CPU Utility和Usage信息

static int thread_func()
{
    SYSTEM_INFO sysInfo = { 0 };
    GetSystemInfo(&sysInfo);
    LOG_INFO("sysInfo.dwNumberOfProcessors: %d\n", sysInfo.dwNumberOfProcessors);

    HANDLE hEvent = NULL;
    HANDLE hMapFile = NULL;
    PerfInfo* pPerfInfo = NULL;

    //create global event and share memory
    hEvent = CreateEvent(NULL, FALSE, FALSE, TEXT("Global\\MiFastEngine_PerfDataEvent"));
    if (hEvent == NULL)
    {
        LOG_ERROR("Create Event Error");
        return 1;
    }

    //create shared memory
    hMapFile = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
        10 * sizeof(PerfInfo), TEXT("Global\\MiFastEngine_PerfDataSharedMemory"));
    if (hMapFile == NULL)
    {
        LOG_ERROR("Create File Mapping Error");
        CloseHandle(hEvent);
        return 1;
    }

    pPerfInfo = (PerfInfo*)MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0,
        10 * sizeof(PerfInfo));

    HQUERY hQuery = NULL;
    HCOUNTER counterCPU_Utility_Total;
    HCOUNTER counterCPU_Usage_Total;
    HCOUNTER counterCPU_Freq_Total;
    HCOUNTER counterCPU_Perf_Total;
    //HCOUNTER counterCPU_Usage_All;
    //HCOUNTER counterCPU_Usage_Idle;
    HCOUNTER counterCPU_Usage_Processes;

    DWORD dwValueType;
    DWORD dwBufferSize = 0;         // Size of the pItems buffer
    DWORD dwItemCount = 0;          // Number of items in the pItems buffer
    PDH_FMT_COUNTERVALUE_ITEM* pItems = NULL;  // Array of PDH_FMT_COUNTERVALUE_ITEM structures

    PDH_STATUS status = PdhOpenQuery(NULL, NULL, &hQuery);
    if (status != ERROR_SUCCESS)
    {
        LOG_ERROR("Open Query Error");
        goto End;
    }

    status = PdhAddCounter(hQuery, TEXT("\\Processor Information(_Total)\\% Processor Utility"), NULL, &counterCPU_Utility_Total);
    status = PdhAddCounter(hQuery, TEXT("\\Processor Information(_Total)\\% Processor Time"), NULL, &counterCPU_Usage_Total);
    status = PdhAddCounter(hQuery, TEXT("\\Processor Information(_Total)\\Actual Frequency"), NULL, &counterCPU_Freq_Total);
    status = PdhAddCounter(hQuery, TEXT("\\Processor Information(_Total)\\% Processor Performance"), NULL, &counterCPU_Perf_Total);
    
    //如果是windows 10, 8.1, 7, 2008, 2003, 2000
    //status = PdhAddCounter(hQuery, TEXT("\\Process(_Total)\\% Processor Time"), NULL, &counterCPU_Usage_All);
    //status = PdhAddCounter(hQuery, TEXT("\\Process(Idle)\\% Processor Time"), NULL, &counterCPU_Usage_Idle);
    //status = PdhAddCounter(hQuery, TEXT("\\Process(*)\\% Processor Time"), NULL, &counterCPU_Usage_Processes);

    //windows 11 才有 Process V2
    //status = PdhAddCounter(hQuery, TEXT("\\Process V2(_Total)\\% Processor Time"), NULL, &counterCPU_Usage_All);
    //status = PdhAddCounter(hQuery, TEXT("\\Process V2(Idle:0)\\% Processor Time"), NULL, &counterCPU_Usage_Idle);
    status = PdhAddCounter(hQuery, TEXT("\\Process V2(*)\\% Processor Time"), NULL, &counterCPU_Usage_Processes);

    PdhCollectQueryData(hQuery);

    while (true)
    {
        // Wait for exit event
        if (WaitForSingleObject(g_hExitEvent, 1000) == WAIT_OBJECT_0)
            break;

        PdhCollectQueryData(hQuery);

        PDH_FMT_COUNTERVALUE pdhValueCPU_Utility;
        status = PdhGetFormattedCounterValue(counterCPU_Utility_Total, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwValueType, &pdhValueCPU_Utility);
        if (status != ERROR_SUCCESS)
        {
            LOG_ERROR("Get CPU Utility Value Error");
            continue;
        }

        PDH_FMT_COUNTERVALUE pdhValueProcess_Total;
        status = PdhGetFormattedCounterValue(counterCPU_Usage_Total, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwValueType, &pdhValueProcess_Total);
        if (status != ERROR_SUCCESS)
        {
            LOG_ERROR("Get Proc Time Total Value Error");
            continue;
        }

        PDH_FMT_COUNTERVALUE pdhValueCPU_Freq;
        status = PdhGetFormattedCounterValue(counterCPU_Freq_Total, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwValueType, &pdhValueCPU_Freq);
        if (status != ERROR_SUCCESS)
        {
            LOG_ERROR("Get CPU Freq Total Value Error");
            continue;
        }

        PDH_FMT_COUNTERVALUE pdhValueCPU_Perf;
        status = PdhGetFormattedCounterValue(counterCPU_Perf_Total, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwValueType, &pdhValueCPU_Perf);
        if (status != ERROR_SUCCESS)
        {
            LOG_ERROR("Get CPU Freq Total Value Error");
            continue;
        }

        //PDH_FMT_COUNTERVALUE pdhValueProcess_All;
        //status = PdhGetFormattedCounterValue(counterCPU_Usage_All, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwValueType, &pdhValueProcess_All);
        //if (status != ERROR_SUCCESS)
        //{
        //    printf("Get Proc Time Total All Value Error");
        //    continue;
        //}

        //PDH_FMT_COUNTERVALUE pdhValueProcess_Idle;
        //status = PdhGetFormattedCounterValue(counterCPU_Usage_Idle, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwValueType, &pdhValueProcess_Idle);
        //if (status != ERROR_SUCCESS)
        //{
        //    printf("Get Proc Time Total Idle Value Error");
        //    continue;
        //}

        // Print the values
        printf("CPU Utility: %.1f%%\n", pdhValueCPU_Utility.doubleValue);
        printf("CPU Process Time Total: %.1f%%\n", pdhValueProcess_Total.doubleValue);
        printf("CPU Freq Total: %.1f%%\n", pdhValueCPU_Freq.doubleValue);
        printf("CPU Perf Total: %.1f%%\n", pdhValueCPU_Perf.doubleValue);

        if (pdhValueCPU_Freq.doubleValue < 1000)
        {
            g_dwLowFreqCount++;
            if (g_dwLowFreqCount > 5)
            {
                // show toast
                std::wstring strTitle = L"CPU频率报警";
                std::wstring strContent = L"CPU主频过低（<1GHz）超过5秒钟，请检查电源策略设置。";
                Worker_Toast::ShowToastEx((int)MFE_warning::cpu_low_freqence, strTitle, strContent);
                g_dwLowFreqCount = 0;
            }
        }

        double fUsageTotal = pdhValueProcess_Total.doubleValue;
        double fUtilityTotal = pdhValueCPU_Utility.doubleValue;
        if (fUtilityTotal > 100.0)
            fUtilityTotal = 100.0;

        //printf("CPU Process Time All: %.1f%%\n", pdhValueProcess_All.doubleValue / 100);
        //printf("CPU Process Time Idle: %.1f%%\n", pdhValueProcess_Idle.doubleValue / sysInfo.dwNumberOfProcessors);
        //double fUsageTotal2 = (pdhValueProcess_All.doubleValue - pdhValueProcess_Idle.doubleValue) / sysInfo.dwNumberOfProcessors;
        //printf("CPU Process Time Total2: %.1f%%\n", fUsageTotal2);

        LONGLONG llNetTotalBytes = 0;
        // Get the required size of the pItems buffer.
        status = PdhGetFormattedCounterArray(counterCPU_Usage_Processes, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwBufferSize, &dwItemCount, pItems);
        if (PDH_MORE_DATA == status)
        {
            pItems = (PDH_FMT_COUNTERVALUE_ITEM*)malloc(dwBufferSize);
            if (pItems)
            {
                status = PdhGetFormattedCounterArray(counterCPU_Usage_Processes, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &dwBufferSize, &dwItemCount, pItems);
                if (ERROR_SUCCESS == status)
                {
                    DWORD dwCount = 0;
                    memset(pPerfInfo, 0, 10 * sizeof(PerfInfo));

                    // Loop through the array and print the instance name and counter value.
                    for (DWORD i = 0; i < dwItemCount; i++)
                    {
                        if (dwCount >= 10)
                            break;

                        double fUsage = pItems[i].FmtValue.doubleValue / sysInfo.dwNumberOfProcessors;
                        double fUtility = fUtilityTotal * fUsage / fUsageTotal;
                        if (fUsage < 5 || fUtility < 5)
                            continue;

                        if (wcscmp(pItems[i].szName, L"Idle") == 0 ||
                            wcscmp(pItems[i].szName, L"_Total") == 0 ||
                            wcscmp(pItems[i].szName, L"Idle:0") == 0)
                            continue;

                        //get pid from szName
                        DWORD dwPid = 0;
                        WCHAR szName[MAX_PATH] = { 0 };

                        wcscpy_s(szName, MAX_PATH, pItems[i].szName);
                        WCHAR* p = wcsstr(szName, L":");
                        if (p)
                        {
                            *p = 0;
                            dwPid = _wtoi(p + 1);
                        }

                        //if (wcsstr(pItems[i].szName, L"CPU") != NULL)
                        {
                            wprintf(L"name: %s, pid: %d utility: %.1f%% usage: %.1f%%\n", szName, dwPid,
                                fUtility, fUsage);
                        }

                        pPerfInfo[dwCount].dwPid = dwPid;
                        wcscpy_s(pPerfInfo[dwCount].szName, MAX_PATH, szName);
                        pPerfInfo[dwCount].fUtility = fUtility;
                        pPerfInfo[dwCount].fUsage = fUsage;

                        if (pPerfInfo[dwCount].fUtility > 10.0 || pPerfInfo[dwCount].fUsage > 10.0)
                        {
                            PerfRecord& record = g_mapPerfRecords[pPerfInfo[dwCount].dwPid];
                            if (pPerfInfo[dwCount].fUtility > 10.0)
                            {
                                record.dwUtilityCount++;
                                record.dwUtilitySum += pPerfInfo[dwCount].fUtility;
                            }
                            else
                            {
                                record.dwUtilityCount = 0; // Reset if not greater than threshold
                                record.dwUtilitySum = 0;{}
                            }
                            if (pPerfInfo[dwCount].fUsage > 10.0)
                            {
                                record.dwUsageCount++;
                                record.dwUsageSum += pPerfInfo[dwCount].fUsage;
                            }
                            else
                            {
                                record.dwUsageCount = 0; // Reset if not greater than threshold
                                record.dwUsageSum = 0;
                            }

                            // Log the data
                            LOG_INFO("PID: %d, Name: %ws, Utility: %.1f%%, Usage: %.1f%%",
                                pPerfInfo[dwCount].dwPid, pPerfInfo[dwCount].szName,
                                pPerfInfo[dwCount].fUtility, pPerfInfo[dwCount].fUsage);

                            if (record.dwUtilityCount > 60 || record.dwUsageCount > 60)
                            {
                                // Log the warning
                                LOG_INFO("PID: %d, Name: %ws need toast, Utility Count: %d, Usage Count: %d",
                                    pPerfInfo[dwCount].dwPid, pPerfInfo[dwCount].szName,
                                    record.dwUtilityCount, record.dwUsageCount);

                                // show toast
                                std::wstring strTitle = L"CPU占用率报警";
                                std::wstring strContent = L"检测到进程（" + std::wstring(szName)
                                    + L".exe）在过去一分钟内CPU占用率过高（平均值>";


                                if (record.dwUtilityCount > 60)
                                {
                                    DWORD dwAverageUtility = record.dwUtilitySum / record.dwUtilityCount;
                                    strContent += std::to_wstring(dwAverageUtility) + L"%），请检查。";
                                }
                                else
                                {
                                    DWORD dwAverageUsage = record.dwUsageSum / record.dwUsageCount;
                                    strContent += std::to_wstring(dwAverageUsage) + L"%），请检查。";
                                }


                                // Reset the count
                                record.dwUtilityCount = 0;
                                record.dwUtilitySum = 0;
                                record.dwUsageCount = 0;
                                record.dwUsageSum = 0;

                                if (g_dwCurrentPid != pPerfInfo[dwCount].dwPid)
                                {
                                    Worker_Toast::ShowToastEx((int)MFE_warning::cpu_high_usage, strTitle, strContent);
                                }
                            }
                        }
                        dwCount++;
                    }
                }

                free(pItems);
                pItems = NULL;
                dwBufferSize = dwItemCount = 0;
            }
            else
            {
                continue;
            }
        }
        else
        {
            continue;
        }

        // Set the event to notify the other process
        SetEvent(hEvent);
    }

End:
    // Close the query handle
    if (hQuery != NULL)
    {
        PdhCloseQuery(hQuery);
        hQuery = NULL;
    }

    // Unmap the view of the file
    if (pPerfInfo != NULL)
    {
        UnmapViewOfFile(pPerfInfo);
        pPerfInfo = NULL;
    }

    // Close the file mapping handle
    if (hMapFile != NULL)
    {
        CloseHandle(hMapFile);
        hMapFile = NULL;
    }

    // Close the event handle
    if (hEvent != NULL)
    {
        CloseHandle(hEvent);
        hEvent = NULL;
    }

    return 0;
}

void Worker_PerfCounter::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    work_thread = std::thread(thread_func);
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
    if (work_thread.joinable())
        work_thread.join();
}
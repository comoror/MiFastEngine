#include "PresentMon.h"
#include <windows.h>
#include <thread>
#include <string>
#include <map>
#include <mutex>
#include <sstream>
#include "Util_String.h"
#include "CCsvLogger.h"

int StartMonitor();
int StopMonitor();

LogPerfFunc gLogPerfFunc = nullptr;

typedef struct {
	uint32_t processId;
    uint32_t runtime;
	uint64_t address;
	uint32_t syncInterval;
	uint32_t presentFlags;
	double cpu;
	double gpu;
	double dsp;
	double lat;
    uint32_t presentMode;
} PresentInfo;

std::map<uint32_t, PresentInfo> gPresentInfo;
std::mutex gPresentInfoMutex;

MI_DLL_API int StartPresentMon(LogPerfFunc logFunc) {
    const char* csvheader = "Time,ProcessId,ModuleName,Address,Runtime,SyncInterval,PresentFlags,CPU,GPU,Display,Latency,PresentMode\n";

    CCsvLogger::getInstance().LogConfig("C:\\ProgramData\\MI\\MiPerf\\Log\\");
    CCsvLogger::getInstance().CsvConfig("PerfPresentMon", csvheader, 1024*1024*10/*10M*/);

    //gLogPerfFunc = logFunc;
    return StartMonitor();
}

MI_DLL_API void GetFpsByProcessID(unsigned int pid, double& fpsCPU, double& fpsGPU, double& fpsDisp, double& latency, int& iRunTime, int& iPresentMode)
{
    std::lock_guard<std::mutex> lock(gPresentInfoMutex);

    auto it = gPresentInfo.find(pid);
    if (it != gPresentInfo.end()) {
		fpsCPU = it->second.cpu;
		fpsGPU = it->second.gpu;
		fpsDisp = it->second.dsp;
        latency = it->second.lat;
		iRunTime = it->second.runtime;
		iPresentMode = it->second.presentMode;
	}
}

MI_DLL_API int StopPresentMon() {
    CCsvLogger::getInstance().LogClose();

    return StopMonitor();
}

void Log(const wchar_t* buf) {
    SYSTEMTIME ct;
    GetLocalTime(&ct);

    wchar_t wszTime[128];
    swprintf_s(wszTime, _countof(wszTime), L"%4d-%02d-%02d %02d:%02d:%02d.%03d",
               ct.wYear, ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

    std::wstring wstrLog = std::wstring(wszTime) + L"," + std::wstring(buf);

    std::string strUtf8 = util_string::wstring2utf8string(wstrLog);

    CCsvLogger::getInstance().Log("PerfPresentMon", strUtf8.c_str(), strUtf8.size());

    if (gLogPerfFunc) {
        gLogPerfFunc(4, strUtf8.c_str(), strUtf8.size());
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

std::thread gMainThread;
wchar_t g_wszCsvPath[MAX_PATH] = { L"C:\\ProgramData\\MI\\MiPerf\\Log\\" };
//wchar_t* g_argv[] = { L"MiPerf.exe", L"-output_file", g_wszCsvPath };
wchar_t* g_argv[] = { L"MiPerf.exe", L"-no_csv", L"-track_gpu", L"-no_top", L"-stop_existing_session", L"-session_name", L"MiPerf-PresentMon"};

extern int wmain(int argc, wchar_t** argv);
extern void ExitMainThread();

int StartMonitor() {
    if (gMainThread.joinable()) {
        return -1;
    }

    //generate csv file name
    SYSTEMTIME st = { 0 };
    GetLocalTime(&st);
    wchar_t wszFileName[MAX_PATH] = { 0 };
    swprintf_s(wszFileName, _countof(wszFileName), L"PresentMon-%04d-%02d-%02d-%02d-%02d-%02d.csv", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    //combine csv file path
    wcscat_s(g_wszCsvPath, MAX_PATH, wszFileName);

    //start wmain with module full path at a new thread
    gMainThread = std::thread(wmain, 7, g_argv);

    return 0;
}

int StopMonitor() {
    //send WM_QUIT message to exit the message loop
    ExitMainThread();
    if (gMainThread.joinable())
        gMainThread.join();

    return 0;
}

void LogTo(uint32_t processId, const wchar_t* moduleName, uint64_t address, const char* runtime, uint32_t syncInterval, uint32_t presentFlags,
           double cpu, double gpu, double dsp, double lat, const wchar_t* presentMode) {
    //to woss
    std::wostringstream woss;
    //woss << L"ProcessId=" << processId << L", ModuleName=" << moduleName << L", Address=" << std::hex << address << std::dec
    //    << L", Runtime=" << runtime << L", SyncInterval=" << syncInterval << L", PresentFlags=" << presentFlags << L", CPU=" << cpu
    //    << L", GPU=" << gpu << L", Display=" << dsp << L", Latency=" << lat << L", PresentMode=" << presentMode << std::endl;
    woss << processId << L"," << moduleName << L"," << std::hex << address << std::dec
         << L"," << runtime << L"," << syncInterval << L"," << presentFlags << L"," << cpu
         << L"," << gpu << L"," << dsp << L"," << lat << L"," << presentMode << std::endl;

    Log(woss.str().c_str());
}

#include "PresentMon.hpp"
#include <iomanip>
#include <iostream>

static const wchar_t* PresentModeToWString(PresentMode mode) {
    switch (mode) {
    case PresentMode::Hardware_Legacy_Flip:
        return L"Hardware: Legacy Flip";
    case PresentMode::Hardware_Legacy_Copy_To_Front_Buffer:
        return L"Hardware: Legacy Copy to front buffer";
    case PresentMode::Hardware_Independent_Flip:
        return L"Hardware: Independent Flip";
    case PresentMode::Composed_Flip:
        return L"Composed: Flip";
    case PresentMode::Composed_Copy_GPU_GDI:
        return L"Composed: Copy with GPU GDI";
    case PresentMode::Composed_Copy_CPU_GDI:
        return L"Composed: Copy with CPU GDI";
    case PresentMode::Hardware_Composed_Independent_Flip:
        return L"Hardware Composed: Independent Flip";
    default:
        return L"Other";
    }
}

void WriteToLogPeriodcally(uint32_t processId, ProcessInfo const& processInfo) {
    auto const& args = GetCommandLineArgs();

    // Don't display non-target or empty processes
    if (!processInfo.mIsTargetProcess ||
            processInfo.mModuleName.empty() ||
            processInfo.mSwapChain.empty()) {
        return;
    }

    auto empty = true;

    for (auto const& pair : processInfo.mSwapChain) {
        auto address = pair.first;
        auto const& chain = pair.second;

        // Only show swapchain data if there at least two presents in the
        // history.
        if (chain.mPresentHistoryCount < 2) {
            continue;
        }

        auto const& present0 = *chain.mPresentHistory[(chain.mNextPresentIndex - chain.mPresentHistoryCount) % SwapChainData::PRESENT_HISTORY_MAX_COUNT];
        auto const& presentN = *chain.mPresentHistory[(chain.mNextPresentIndex - 1) % SwapChainData::PRESENT_HISTORY_MAX_COUNT];
        auto cpuAvg = TimestampDeltaToSeconds(presentN.PresentStartTime - present0.PresentStartTime) / (chain.mPresentHistoryCount - 1);
        auto gpuAvg = 0.0;
        auto dspAvg = 0.0;
        auto latAvg = 0.0;

        PresentEvent* displayN = nullptr;
        if (args.mTrackDisplay) {
            uint64_t display0ScreenTime = 0;
            uint64_t gpuSum = 0;
            uint64_t latSum = 0;
            uint32_t displayCount = 0;
            for (uint32_t i = 0; i < chain.mPresentHistoryCount; ++i) {
                auto const& p = chain.mPresentHistory[(chain.mNextPresentIndex - chain.mPresentHistoryCount + i) % SwapChainData::PRESENT_HISTORY_MAX_COUNT];

                gpuSum += p->GPUDuration;

                if (p->FinalState == PresentResult::Presented) {
                    if (displayCount == 0) {
                        display0ScreenTime = p->ScreenTime;
                    }
                    displayN = p.get();
                    latSum += p->ScreenTime - p->PresentStartTime;
                    displayCount += 1;
                }
            }

            gpuAvg = TimestampDeltaToSeconds(gpuSum) / (chain.mPresentHistoryCount - 1);

            if (displayCount >= 2) {
                dspAvg = TimestampDeltaToSeconds(displayN->ScreenTime - display0ScreenTime) / (displayCount - 1);
            }

            if (displayCount >= 1) {
                latAvg = TimestampDeltaToSeconds(latSum) / displayCount;
            }
        }

        LogTo(processId, processInfo.mModuleName.c_str(), address, RuntimeToString(presentN.Runtime), presentN.SyncInterval, presentN.PresentFlags,
              1000.0 * cpuAvg, (gpuAvg > 0.0) ? 1000.0 * gpuAvg : 0, (dspAvg > 0.0) ? 1000.0 * dspAvg : 0, (latAvg > 0.0) ? 1000.0 * latAvg : 0,
              (displayN != nullptr) ? PresentModeToWString(displayN->PresentMode) : L" ");

        PresentInfo info = { 0 };
        info.processId = processId;
        info.runtime = static_cast<uint32_t>(presentN.Runtime);
        info.address = address;
        info.syncInterval = presentN.SyncInterval;
        info.presentFlags = presentN.PresentFlags;
        info.cpu = 1000 * cpuAvg;  //ms
        info.gpu = (gpuAvg > 0.0) ? 1000 * gpuAvg : 0;   //ms
        info.dsp = (dspAvg > 0.0) ? 1000 * dspAvg : 0;   //ms
        info.lat = (latAvg > 0.0) ? 1000 * latAvg : 0;     //ms
        info.presentMode = (displayN != nullptr) ? static_cast<uint32_t>(displayN->PresentMode) : 0;

        {
            std::lock_guard<std::mutex> lock(gPresentInfoMutex);
            gPresentInfo[processId] = info;
        }
    }
}

void WriteToLog(ProcessInfo* processInfo, SwapChainData const& chain, PresentEvent const& p) {
    return;

    auto const& args = GetCommandLineArgs();

    // Don't output dropped frames (if requested).
    auto presented = p.FinalState == PresentResult::Presented;
    if (args.mExcludeDropped && !presented) {
        return;
    }

    //// Early return if not outputing to CSV.
    //auto fp = GetOutputCsv(processInfo, p.ProcessId).mFile;
    //if (fp == nullptr) {
    //    return;
    //}

    // Look up the last present event in the swapchain's history.  We need at
    // least two presents to compute frame statistics.
    if (chain.mPresentHistoryCount == 0) {
        return;
    }

    auto lastPresented = chain.mPresentHistory[(chain.mNextPresentIndex - 1) % SwapChainData::PRESENT_HISTORY_MAX_COUNT].get();

    // Compute frame statistics.
    double msBetweenPresents = 1000.0 * PositiveTimestampDeltaToSeconds(lastPresented->PresentStartTime, p.PresentStartTime);
    double msInPresentApi = 1000.0 * PositiveTimestampDeltaToSeconds(p.PresentStartTime, p.PresentStopTime);
    double msUntilRenderComplete = 0.0;
    double msUntilDisplayed = 0.0;
    double msBetweenDisplayChange = 0.0;

    if (args.mTrackDisplay) {
        msUntilRenderComplete = 1000.0 * TimestampDeltaToSeconds(p.PresentStartTime, p.ReadyTime);

        if (presented) {
            msUntilDisplayed = 1000.0 * PositiveTimestampDeltaToSeconds(p.PresentStartTime, p.ScreenTime);

            if (chain.mLastDisplayedPresentIndex != UINT32_MAX) {
                auto lastDisplayed = chain.mPresentHistory[chain.mLastDisplayedPresentIndex % SwapChainData::PRESENT_HISTORY_MAX_COUNT].get();
                msBetweenDisplayChange = 1000.0 * PositiveTimestampDeltaToSeconds(lastDisplayed->ScreenTime, p.ScreenTime);
            }
        }
    }

    double msUntilRenderStart = 0.0;
    if (args.mTrackGPU) {
        msUntilRenderStart = 1000.0 * TimestampDeltaToSeconds(p.PresentStartTime, p.GPUStartTime);
    }

    double msSinceInput = 0.0;
    if (args.mTrackInput) {
        if (p.InputTime != 0) {
            msSinceInput = 1000.0 * TimestampDeltaToSeconds(p.PresentStartTime - p.InputTime);
        }
    }

    std::wostringstream woss;
    // Output in CSV format
    //fwprintf(fp, L"%s,%d,0x%016llX,%hs,%d,%d,%hs,",
    //         processInfo->mModuleName.c_str(),
    //         p.ProcessId,
    //         p.SwapChainAddress,
    //         RuntimeToString(p.Runtime),
    //         p.SyncInterval,
    //         p.PresentFlags,
    //         FinalStateToDroppedString(p.FinalState));

    woss << processInfo->mModuleName << L"," << p.ProcessId << L"," << std::hex << p.SwapChainAddress << std::dec << L","
         << util_string::string2wstring(RuntimeToString(p.Runtime)) << L"," << p.SyncInterval << L"," << p.PresentFlags << L","
         << util_string::string2wstring(FinalStateToDroppedString(p.FinalState)) << L",";
    if (args.mOutputDateTime) {
        SYSTEMTIME st = {};
        uint64_t ns = 0;
        TimestampToLocalSystemTime(p.PresentStartTime, &st, &ns);
        //fwprintf(fp, L"%u-%u-%u %u:%02u:%02u.%09llu",
        //         st.wYear,
        //         st.wMonth,
        //         st.wDay,
        //         st.wHour,
        //         st.wMinute,
        //         st.wSecond,
        //         ns);

        woss << st.wYear << L"-" << st.wMonth << L"-" << st.wDay << L" " << st.wHour
             << L":" << st.wMinute << L":" << st.wSecond << L"." << ns << L",";
    } else {
        //fwprintf(fp, L"%.*lf", DBL_DIG - 1, TimestampToSeconds(p.PresentStartTime));

        woss << std::fixed << std::setprecision(DBL_DIG - 1) << TimestampToSeconds(p.PresentStartTime) << L",";
    }
    //fwprintf(fp, L",%.*lf,%.*lf",
    //         DBL_DIG - 1, msInPresentApi,
    //         DBL_DIG - 1, msBetweenPresents);
    woss << std::fixed << std::setprecision(DBL_DIG - 1) << msInPresentApi << L"," << msBetweenPresents << L",";
    if (args.mTrackDisplay) {
        //fwprintf(fp, L",%d,%hs,%.*lf,%.*lf,%.*lf",
        //         p.SupportsTearing,
        //         PresentModeToString(p.PresentMode),
        //         DBL_DIG - 1, msUntilRenderComplete,
        //         DBL_DIG - 1, msUntilDisplayed,
        //         DBL_DIG - 1, msBetweenDisplayChange);
        woss << p.SupportsTearing << L"," << util_string::string2wstring(PresentModeToString(p.PresentMode)) << L",";
        woss << std::fixed << std::setprecision(DBL_DIG - 1) << msUntilRenderComplete << L"," << msUntilDisplayed << L"," << msBetweenDisplayChange << L",";
    }
    if (args.mTrackDebug) {
        //fwprintf(fp, L",%d,%d",
        //         p.DriverThreadId != 0,
        //         p.DwmNotified);
        woss << p.DriverThreadId << L"," << p.DwmNotified << L",";
    }
    if (args.mTrackGPU) {
        //fwprintf(fp, L",%.*lf,%.*lf",
        //         DBL_DIG - 1, msUntilRenderStart,
        //         DBL_DIG - 1, 1000.0 * TimestampDeltaToSeconds(p.GPUDuration));
        woss << std::fixed << std::setprecision(DBL_DIG - 1) << msUntilRenderStart << L",";
        woss << std::fixed << std::setprecision(DBL_DIG - 1) << 1000.0 * TimestampDeltaToSeconds(p.GPUDuration) << L",";
    }
    if (args.mTrackGPUVideo) {
        //fwprintf(fp, L",%.*lf",
        //         DBL_DIG - 1, 1000.0 * TimestampDeltaToSeconds(p.GPUVideoDuration));
        woss << std::fixed << std::setprecision(DBL_DIG - 1) << 1000.0 * TimestampDeltaToSeconds(p.GPUVideoDuration) << L",";
    }
    if (args.mTrackInput) {
        //fwprintf(fp, L",%.*lf", DBL_DIG - 1, msSinceInput);
        woss << std::fixed << std::setprecision(DBL_DIG - 1) << msSinceInput << L",";
    }
    if (args.mOutputQpcTime) {
        if (args.mOutputQpcTimeInSeconds) {
            //fwprintf(fp, L",%.*lf", DBL_DIG - 1, TimestampDeltaToSeconds(p.PresentStartTime));
            woss << std::fixed << std::setprecision(DBL_DIG - 1) << TimestampDeltaToSeconds(p.PresentStartTime) << L",";
        } else {
            //fwprintf(fp, L",%llu", p.PresentStartTime);
            woss << p.PresentStartTime << L",";
        }
    }
    //fwprintf(fp, L"\n");
    woss << std::endl;

    //if (args.mOutputCsvToStdout) {
    //    fflush(fp);
    //}

    //output to console
    std::wcout << woss.str();

    //Log(woss.str().c_str());
}


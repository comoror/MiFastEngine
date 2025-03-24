#pragma once

#ifdef MI_DLL_EXPORT
#define MI_DLL_API __declspec(dllexport)
#else
#define MI_DLL_API __declspec(dllimport)
#endif

typedef void (*LogPerfFunc)(int dataType, const char* buf, size_t buf_len);

extern "C" MI_DLL_API int StartPresentMon(LogPerfFunc logFunc);

extern "C" MI_DLL_API void GetFpsByProcessID(unsigned int pid, double& fpsCPU, double& fpsGPU, double& fpsDisp, double& latency, int& iRunTime, int& iPresentMode);

extern "C" MI_DLL_API int StopPresentMon();
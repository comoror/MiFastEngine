#pragma once

#ifdef MI_DLL_EXPORT
#define MI_DLL_API __declspec(dllexport)
#else
#define MI_DLL_API __declspec(dllimport)
#endif

typedef void (*CallbackFunc)(int dataType, const char* buf, size_t buf_len);

extern "C" MI_DLL_API int Etw_Start(CallbackFunc logFunc);
extern "C" MI_DLL_API int Etw_Stop();
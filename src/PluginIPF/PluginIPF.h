#pragma once

#ifdef MI_DLL_EXPORT
#define MI_DLL_API __declspec(dllexport)
#else
#define MI_DLL_API __declspec(dllimport)
#endif

extern "C" MI_DLL_API bool Ipf_Connect(const char* app_name, const char* app_desp);
extern "C" MI_DLL_API void Ipf_DisConnect();

extern "C" MI_DLL_API bool Ipf_IsConnected();
extern "C" MI_DLL_API bool Ipf_GetData(const char* cmd, int dataType, unsigned int* data);

extern "C" MI_DLL_API bool Ipf_GetCpuPower(unsigned int* cpu_power);
extern "C" MI_DLL_API bool Ipf_GetCpuTDP(unsigned int* cpu_tdp);
extern "C" MI_DLL_API bool Ipf_GetCpuPL1_Platform(unsigned int* cpu_pl1_0);
extern "C" MI_DLL_API bool Ipf_GetCpuPL2_Platform(unsigned int* cpu_pl2_0);
extern "C" MI_DLL_API bool Ipf_GetCpuPL1_Dynamic(unsigned int* cpu_pl1);
extern "C" MI_DLL_API bool Ipf_GetCpuPL2_Dynamic(unsigned int* cpu_pl2);
extern "C" MI_DLL_API bool Ipf_GetCpuTemperature(unsigned int* cpu_temp);

extern "C" MI_DLL_API bool Ipf_GetCpuPL1_Enable(unsigned int* enable_pl1);
extern "C" MI_DLL_API bool Ipf_SetCpuPL1_Enable(unsigned int* enable_pl1);
extern "C" MI_DLL_API bool Ipf_SetCpuPL1_Dynamic(unsigned int* cpu_pl1);



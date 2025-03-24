#include "pch.h"
#include "PluginIPF.h"
#include "Util_IPF.h"

static bool bLogInitialized = false;

MI_DLL_API bool Ipf_Connect(const char* app_name, const char* app_desp)
{
    if (!bLogInitialized)
    {
        log_init("C:\\ProgramData\\MiFastEngine\\ipf.log");
        bLogInitialized = true;
    }
	return Util_IPF::Connect(app_name, app_desp);
}

MI_DLL_API void Ipf_DisConnect()
{
	Util_IPF::Disconnect();
}

MI_DLL_API bool Ipf_IsConnected()
{
	return Util_IPF::IsConnected();
}

MI_DLL_API bool Ipf_GetCpuPower(unsigned int* cpu_power)
{
	return Util_IPF::GetCpuPower(cpu_power);
}

MI_DLL_API bool Ipf_GetCpuTDP(unsigned int* cpu_tdp)
{
	return Util_IPF::GetCpuTDP(cpu_tdp);
}

MI_DLL_API bool Ipf_GetCpuPowerLimit1(unsigned int* cpu_pl1)
{
	return Util_IPF::GetCpuPowerLimit1(cpu_pl1);
}

MI_DLL_API bool Ipf_GetCpuPowerLimit2(unsigned int* cpu_pl2)
{
	return Util_IPF::GetCpuPowerLimit2(cpu_pl2);
}

MI_DLL_API bool Ipf_GetCpuTemperature(unsigned int* cpu_temp)
{
	return Util_IPF::GetCpuTemperature(cpu_temp);
}

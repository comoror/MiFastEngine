#include "pch.h"
#include "PluginIPF.h"
#include "IpfHelper.h"

static bool bLogInitialized = false;

bool Ipf_Connect(const char* app_name, const char* app_desp)
{
    if (!bLogInitialized)
    {
        log_init(app_name, "C:\\ProgramData\\MiFastEngine\\Log\\ipf1.log", LEVEL_TRACE);
        bLogInitialized = true;
    }
	return IpfHelper::getInstance().Connect(app_name, app_desp);
}

void Ipf_DisConnect()
{
	IpfHelper::getInstance().Disconnect();
}

bool Ipf_IsConnected()
{
	return IpfHelper::getInstance().IsConnected();
}

bool Ipf_GetData(const char* cmd, int dataType, unsigned int* data)
{
	return IpfHelper::getInstance().GetData(cmd, (esif_data_type_t)dataType, data);
}

bool Ipf_GetCpuPower(unsigned int* cpu_power)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_RAPL_POWER", ESIF_DATA_POWER, cpu_power);
}

bool Ipf_GetCpuTDP(unsigned int* cpu_tdp)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_PROC_THERMAL_DESIGN_POWER", ESIF_DATA_POWER, cpu_tdp);
}

bool Ipf_GetCpuPL1_Platform(unsigned int* cpu_pl1_0)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_PLATFORM_POWER_LIMIT_1", ESIF_DATA_POWER, cpu_pl1_0);
}

bool Ipf_GetCpuPL2_Platform(unsigned int* cpu_pl2_0)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_PLATFORM_POWER_LIMIT_2", ESIF_DATA_POWER, cpu_pl2_0);
}

bool Ipf_GetCpuPL1_Dynamic(unsigned int* cpu_pl1)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_RAPL_POWER_LIMIT_1", ESIF_DATA_POWER, cpu_pl1);
}

bool Ipf_GetCpuPL2_Dynamic(unsigned int* cpu_pl2)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_RAPL_POWER_LIMIT_2", ESIF_DATA_POWER, cpu_pl2);
}

bool Ipf_GetCpuTemperature(unsigned int* cpu_temp)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_TEMPERATURE", ESIF_DATA_TEMPERATURE, cpu_temp);
}

MI_DLL_API bool Ipf_GetCpuPL1_Enable(unsigned int* enable_pl1)
{
	return IpfHelper::getInstance().GetData("execute-primitive TCPU GET_PLATFORM_POWER_LIMIT_ENABLE_1", ESIF_DATA_UINT32, enable_pl1);
}

MI_DLL_API bool Ipf_SetCpuPL1_Enable(unsigned int* enable_pl1)
{
	return IpfHelper::getInstance().SetData("execute-primitive TCPU SET_PLATFORM_POWER_LIMIT_ENABLE_1", ESIF_DATA_UINT32, enable_pl1);
}

MI_DLL_API bool Ipf_SetCpuPL1_Dynamic(unsigned int* cpu_pl1)
{
	return IpfHelper::getInstance().SetData("execute-primitive TCPU SET_RAPL_POWER_LIMIT_1", ESIF_DATA_POWER, cpu_pl1);
}


#include "pch.h"
#include "PluginIPF.h"
#include "Util_IPF.h"

static bool bLogInitialized = false;

bool Ipf_Connect(const char* app_name, const char* app_desp)
{
    if (!bLogInitialized)
    {
        log_init(app_name, "C:\\ProgramData\\MiFastEngine\\Log\\ipf.log", LEVEL_TRACE);
        bLogInitialized = true;
    }
	return Util_IPF::Connect(app_name, app_desp);
}

void Ipf_DisConnect()
{
	Util_IPF::Disconnect();
}

bool Ipf_IsConnected()
{
	return Util_IPF::IsConnected();
}

bool Ipf_GetData(const char* cmd, int dataType, unsigned int* data)
{
	return Util_IPF::GetData(cmd, (esif_data_type_t)dataType, data);
}

bool Ipf_GetCpuPower(unsigned int* cpu_power)
{
	return Util_IPF::GetData("execute-primitive TCPU GET_RAPL_POWER", ESIF_DATA_POWER, cpu_power);
}

bool Ipf_GetCpuTDP(unsigned int* cpu_tdp)
{
	return Util_IPF::GetData("execute-primitive TCPU GET_PROC_THERMAL_DESIGN_POWER", ESIF_DATA_POWER, cpu_tdp);
}

bool Ipf_GetCpuPL1_Platform(unsigned int* cpu_pl1_0)
{
	return Util_IPF::GetData("execute-primitive TCPU GET_PLATFORM_POWER_LIMIT_1", ESIF_DATA_POWER, cpu_pl1_0);
}

bool Ipf_GetCpuPL2_Platform(unsigned int* cpu_pl2_0)
{
	return Util_IPF::GetData("execute-primitive TCPU GET_PLATFORM_POWER_LIMIT_2", ESIF_DATA_POWER, cpu_pl2_0);
}

bool Ipf_GetCpuPL1_Dynamic(unsigned int* cpu_pl1)
{
	return Util_IPF::GetData("execute-primitive TCPU GET_RAPL_POWER_LIMIT_1", ESIF_DATA_POWER, cpu_pl1);
}

bool Ipf_GetCpuPL2_Dynamic(unsigned int* cpu_pl2)
{
	return Util_IPF::GetData("execute-primitive TCPU GET_RAPL_POWER_LIMIT_2", ESIF_DATA_POWER, cpu_pl2);
}

bool Ipf_GetCpuTemperature(unsigned int* cpu_temp)
{
	return Util_IPF::GetData("execute-primitive TCPU GET_TEMPERATURE", ESIF_DATA_TEMPERATURE, cpu_temp);
}


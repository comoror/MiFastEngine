#pragma once
namespace Util_IPF
{
	bool Connect(const char* app_name, const char* app_desp);
	void Disconnect();

	bool IsConnected();

	bool GetCpuPower(unsigned int* cpu_power);
	bool GetCpuTDP(unsigned int* cpu_tdp);
	bool GetCpuPowerLimit1(unsigned int* cpu_pl1);
	bool GetCpuPowerLimit2(unsigned int* cpu_pl2);
	bool GetCpuTemperature(unsigned int* cpu_temp);
};


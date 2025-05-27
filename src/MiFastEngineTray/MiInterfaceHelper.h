#pragma once

#include <vector>

typedef void (*HIDEventCallBack)(std::vector<BYTE> vecData);

class MiInterfaceHelper
{
public:
	static HRESULT Init();
	static VOID UnInit();

	static HRESULT ExecCmd(std::vector<USHORT>& InData, std::vector<USHORT>& OutData);

	static HANDLE RegisterEVENT20(HIDEventCallBack callback);
	static VOID	  UnRegisterEVENT20(HANDLE hEventNotify);

	static int GetPerformanceMode();
	static int SetPerformanceMode(int mode);
};


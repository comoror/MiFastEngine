#pragma once

#include <Windows.h>

namespace RunAsHelper
{
    HANDLE GetAdminTokenFromSystem(DWORD dwSessionId);

    HANDLE RunExeAsToken(HANDLE hToken, LPTSTR lpCmd, LPTSTR lpPara);
};


#pragma once

#include <Windows.h>

namespace RunAsHelper
{
    HANDLE GetNormalTokenFromSystem(BOOL bUIAccess = FALSE);
    HANDLE GetElevatedTokenFromSystem(BOOL bUIAccess = FALSE);
    HANDLE GetTokenFromCurrentProcess(BOOL bUIAccess = FALSE);

    HANDLE RunExeAsToken(HANDLE hToken, LPTSTR lpCmd, LPTSTR lpPara, BOOL bShow = TRUE);
};


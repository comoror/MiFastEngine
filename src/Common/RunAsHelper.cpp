#include "RunAsHelper.h"
#include "Log.h"

#include <WtsApi32.h>
#pragma comment(lib, "Wtsapi32.lib")

#include <Userenv.h>
#pragma comment(lib, "Userenv.lib")

HANDLE RunAsHelper::GetNormalTokenFromSystem(BOOL bUIAccess)
{
	HANDLE hToken = NULL;
	HANDLE hTokenDup = NULL;

	DWORD dwSessionId = WTSGetActiveConsoleSessionId();
	LOG_INFO("WTSGetActiveConsoleSessionId(): %x", dwSessionId);

	if (!WTSQueryUserToken(dwSessionId, &hToken))
	{
		LOG_ERROR("WTSQueryUserToken fail: %d", GetLastError());
		return NULL;
	}

	if (!DuplicateTokenEx(hToken, TOKEN_ALL_ACCESS, NULL, SecurityAnonymous, TokenPrimary, &hTokenDup))
	{
		LOG_ERROR("DuplicateTokenEx fail: %d", GetLastError());
		CloseHandle(hToken);
		return NULL;
	}
	else
	{
		CloseHandle(hToken);
		hToken = hTokenDup;

		if (bUIAccess)
		{
			//ONLY if requiring UIAccess!
			DWORD dwUIAccess = 1;
			::SetTokenInformation(hToken, TokenUIAccess, &dwUIAccess, sizeof(dwUIAccess));
		}
	}

	return hToken;
}

HANDLE RunAsHelper::GetElevatedTokenFromSystem(BOOL bUIAccess)
{
	HANDLE hToken = NULL;
	HANDLE hTokenDup = NULL;

	DWORD dwSessionId = WTSGetActiveConsoleSessionId();
	LOG_INFO("WTSGetActiveConsoleSessionId(): %x", dwSessionId);

	if (!WTSQueryUserToken(dwSessionId, &hToken))
	{
		LOG_ERROR("WTSQueryUserToken fail: %d", GetLastError());
		return NULL;
	}

	if (!DuplicateTokenEx(hToken, TOKEN_ALL_ACCESS, NULL, SecurityAnonymous, TokenPrimary, &hTokenDup))
	{
		LOG_ERROR("DuplicateTokenEx fail: %d", GetLastError());
		CloseHandle(hToken);
		return NULL;
	}
	else
	{
		CloseHandle(hToken);
		hToken = hTokenDup;

		if (bUIAccess)
		{
			//ONLY if requiring UIAccess!
			DWORD dwUIAccess = 1;
			::SetTokenInformation(hToken, TokenUIAccess, &dwUIAccess, sizeof(dwUIAccess));
		}
	}


	TOKEN_ELEVATION_TYPE ElevationType = TokenElevationTypeDefault;
	DWORD dwSize = 0;
	if (!GetTokenInformation(hToken, TokenElevationType, &ElevationType,
		sizeof(TOKEN_ELEVATION_TYPE), &dwSize))
	{
		LOG_INFO("GetTokenInformation() fail: %d", GetLastError());
		return NULL;
	}

	//TokenElevationTypeDefault:1  
	//TokenElevationTypeFull:	2  管理员
	//TokenElevationTypeLimited:3  普通用户
	LOG_INFO("GetTokenInformation() ElevationType: %d", ElevationType); 

	if (ElevationType == TokenElevationTypeLimited)
	{
		TOKEN_LINKED_TOKEN tlt = { 0 };
		if (GetTokenInformation(hToken, TokenLinkedToken, &tlt, sizeof(tlt), &dwSize))
		{
			CloseHandle(hToken);
			hToken = tlt.LinkedToken;

			if (GetTokenInformation(hToken, TokenElevationType, &ElevationType,
				sizeof(TOKEN_ELEVATION_TYPE), &dwSize))
			{
				LOG_INFO("GetTokenInformation() ElevationType: %d", ElevationType);
			}
		}
		else
		{
			LOG_INFO("GetTokenInformation() fail: %d", GetLastError());
			return  NULL;
		}
	}

	return hToken;
}

HANDLE RunAsHelper::GetTokenFromCurrentProcess(BOOL bUIAccess)
{
	//TODO: Get the token of the current process and duplicate it
	HANDLE hToken = NULL;
	HANDLE hTokenDup = NULL;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &hToken))
	{
		LOG_ERROR("OpenProcessToken fail: %d", GetLastError());
		return NULL;
	}
	if (!DuplicateTokenEx(hToken, TOKEN_ALL_ACCESS, NULL, SecurityAnonymous, TokenPrimary, &hTokenDup))
	{
		LOG_ERROR("DuplicateTokenEx fail: %d", GetLastError());
		CloseHandle(hToken);
		return NULL;
	}
	else
	{
		CloseHandle(hToken);
		hToken = hTokenDup;
		if (bUIAccess)
		{
			//ONLY if requiring UIAccess!
			DWORD dwUIAccess = 1;
			::SetTokenInformation(hToken, TokenUIAccess, &dwUIAccess, sizeof(dwUIAccess));
		}

		TOKEN_ELEVATION_TYPE ElevationType = TokenElevationTypeDefault;
		DWORD dwSize = 0;
		if (GetTokenInformation(hToken, TokenElevationType, &ElevationType,
			sizeof(TOKEN_ELEVATION_TYPE), &dwSize))
		{
			//TokenElevationTypeDefault:	1  UAC 已禁用，或者进程由标准用户（不是 Administrators 组的成员）启动。
			//TokenElevationTypeFull:		2  管理员
			//TokenElevationTypeLimited:	3  普通用户
			// 仅当 UAC 都已启用且用户是管理员组的成员（即用户具有“拆分”令牌）时，才能返回最后两个值。
			LOG_INFO("GetTokenInformation() ElevationType: %d", ElevationType);
		}

		return hToken;
	}
}

HANDLE RunAsHelper::RunExeAsToken(HANDLE hToken, LPTSTR lpCmd, LPTSTR lpPara, BOOL bShow)
{
	if (!hToken || (!lpCmd && !lpPara))
	{
		return NULL;
	}

	STARTUPINFO si;
	PROCESS_INFORMATION pi;

	ZeroMemory(&si, sizeof(STARTUPINFO));
	ZeroMemory(&pi, sizeof(PROCESS_INFORMATION));

	si.cb = sizeof(STARTUPINFO);
	si.lpDesktop = (LPTSTR)TEXT("winsta0\\default");
	si.dwFlags |= STARTF_USESHOWWINDOW;
	si.wShowWindow = bShow? SW_SHOW : SW_HIDE;

	//srvlog("isTokenAdminsGroup：%d", isTokenAdminsGroup(hToken));
	//srvlog("IsUserAnAdmin：%d", IsUserAnAdmin());

	LPVOID pEnv = NULL;
	if (!CreateEnvironmentBlock(&pEnv, hToken, FALSE))
	{
		LOG_ERROR("CreateEnvironmentBlock fail：%d", GetLastError());
		return NULL;
	}

	DWORD dwCreationFlag = NORMAL_PRIORITY_CLASS | CREATE_NEW_CONSOLE | CREATE_UNICODE_ENVIRONMENT;
	BOOL bResult = CreateProcessAsUserW(hToken, lpCmd, lpPara, NULL, NULL,
		FALSE, dwCreationFlag, pEnv, NULL, &si, &pi);

	if (!bResult)
	{
		LOG_ERROR("CreateProcessAsUser fail:%d", GetLastError());
		return NULL;
	}

	LOG_INFO("CreateProcessAsUser ok");

	//if (pi.hProcess != INVALID_HANDLE_VALUE)
	//{
	//	WaitForSingleObject(pi.hProcess, INFINITE);
	//
	//	CloseHandle(pi.hProcess);
	//}

	if (pi.hThread != INVALID_HANDLE_VALUE)
		CloseHandle(pi.hThread);

	if (pEnv)
		DestroyEnvironmentBlock(pEnv);

	return pi.hProcess;
}


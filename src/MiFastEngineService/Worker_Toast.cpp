#include "Worker_Toast.h"
#include <Windows.h>
#include <tchar.h>
#include <Log.h>
#include <Common.h>
#include "RunAsHelper.h"
#include <Shlwapi.h>

#pragma comment(lib, "Shlwapi.lib")

static VOID SaveToastTimestamp()
{
	// Get current time in Beijing timezone
	SYSTEMTIME st;
	GetLocalTime(&st);

	TCHAR timeStr[64];
	_stprintf_s(timeStr, _T("%04d-%02d-%02d %02d:%02d:%02d"),
		st.wYear, st.wMonth, st.wDay,
		st.wHour, st.wMinute, st.wSecond);

	// Write to registry
	HKEY hKey;
	if (RegCreateKeyEx(HKEY_LOCAL_MACHINE,
		_T("SOFTWARE\\Xiaomi\\MiFastEngine\\Toast"),
		0, NULL, 0, KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS) {

		RegSetValueEx(hKey, _T("LastToastTime"), 0, REG_SZ,
			(const BYTE*)timeStr, (_tcslen(timeStr) + 1) * sizeof(TCHAR));

		RegCloseKey(hKey);
	}
}

static BOOL CheckToastTime()
{
	// Check if toast was shown recently (within 10 seconds)
	HKEY hKey;
	SYSTEMTIME currentTime;
	GetLocalTime(&currentTime);

	// Open registry key
	if (RegOpenKeyEx(HKEY_LOCAL_MACHINE,
		_T("SOFTWARE\\Xiaomi\\MiFastEngine\\Toast"),
		0, KEY_READ, &hKey) == ERROR_SUCCESS) {

		TCHAR lastToastTimeStr[64] = { 0 };
		DWORD size = sizeof(lastToastTimeStr);

		if (RegQueryValueEx(hKey, _T("LastToastTime"), NULL, NULL,
			(LPBYTE)lastToastTimeStr, &size) == ERROR_SUCCESS) {

			RegCloseKey(hKey);

			// Parse last toast time
			SYSTEMTIME lastToastTime = { 0 };
			_stscanf_s(lastToastTimeStr, _T("%04d-%02d-%02d %02d:%02d:%02d"),
				&lastToastTime.wYear, &lastToastTime.wMonth, &lastToastTime.wDay,
				&lastToastTime.wHour, &lastToastTime.wMinute, &lastToastTime.wSecond);

			// Convert to FILETIME for comparison
			FILETIME lastFt, currentFt;
			SystemTimeToFileTime(&lastToastTime, &lastFt);
			SystemTimeToFileTime(&currentTime, &currentFt);

			// Calculate time difference in seconds
			ULARGE_INTEGER lastUl, currentUl;
			lastUl.LowPart = lastFt.dwLowDateTime;
			lastUl.HighPart = lastFt.dwHighDateTime;
			currentUl.LowPart = currentFt.dwLowDateTime;
			currentUl.HighPart = currentFt.dwHighDateTime;

			ULONGLONG diff = (currentUl.QuadPart - lastUl.QuadPart) / 10000000; // Convert to seconds

			if (diff < 10) {

				return FALSE; // Skip showing toast if less than 10 seconds since last one
			}
			else
			{
				return TRUE;
			}
		}
		RegCloseKey(hKey);
	}

	return FALSE;
}

void Worker_Toast::ShowToast(int eventType)
{
	if (!CheckToastTime())
	{
		return;
	}

	HANDLE hProcess = NULL;
	HANDLE hToken = NULL;
	DWORD dwCurrentSessionId = 0;

	TCHAR cmdLine[1024] = { 0 };

	TCHAR szPath[MAX_PATH] = {0};
	GetModuleFileName(NULL, szPath, MAX_PATH);
	PathRemoveFileSpec(szPath);
	PathCombine(cmdLine, szPath, _T("MiFastEngineToast.exe"));

	TCHAR szType[16] = { 0 };
	_itot_s(eventType, szType, 10);

	_tcscat_s(cmdLine, _T(" "));
	_tcscat_s(cmdLine, szType);

	dwCurrentSessionId = WTSGetActiveConsoleSessionId();
	if ((hToken = RunAsHelper::GetAdminTokenFromSystem(dwCurrentSessionId)) == NULL)
	{
		LOG_ERROR("helper_GetAdminTokenFromSystem fail: session(%d)", dwCurrentSessionId);
	}
	else
	{
		hProcess = RunAsHelper::RunExeAsToken(hToken, NULL, cmdLine);
		CloseHandle(hToken);

		SaveToastTimestamp();
	}
}

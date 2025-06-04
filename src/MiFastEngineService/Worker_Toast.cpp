#include "Worker_Toast.h"
#include <Windows.h>
#include <tchar.h>
#include <Log.h>
#include <Common.h>
#include "RunAsHelper.h"
#include <Shlwapi.h>
#include <thread>
#include <mutex>
#include "Worker_Fix.h"
#include "Worker_IPC.h"
#include <nlohmann/json.hpp>
#include <Util_String.h>

#pragma comment(lib, "Shlwapi.lib")

extern bool g_bIsFullScreen;

static std::mutex threadMtx;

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
		_T("SOFTWARE\\MI\\MiFastEngine\\Toast"),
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
		_T("SOFTWARE\\MI\\MiFastEngine\\Toast"),
		0, KEY_READ, &hKey) == ERROR_SUCCESS) {

		TCHAR lastToastTimeStr[64] = { 0 };
		DWORD size = sizeof(lastToastTimeStr);

		if (RegQueryValueEx(hKey, _T("LastToastTime"), NULL, NULL,
			(LPBYTE)lastToastTimeStr, &size) == ERROR_SUCCESS) {

			RegCloseKey(hKey);

			// Parse last toast time
			SYSTEMTIME lastToastTime = { 0 };
			_stscanf_s(lastToastTimeStr, _T("%04hd-%02hd-%02hd %02hd:%02hd:%02hd"),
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

	return TRUE;
}

int threadShow(int eventType, std::wstring strTitle = L"", std::wstring strContent = L"")
{
	std::lock_guard<std::mutex> lock(threadMtx);

	int do_toast = 1;
	if (!CheckToastTime())
	{
		do_toast = 0;
		LOG_INFO("Last Toast is too close");
	}

	if (g_bIsFullScreen)
	{
		do_toast = 0;
		LOG_INFO("Full Screen: do not toast");
	}

	nlohmann::json root;

	SYSTEMTIME ct;
	GetLocalTime(&ct);
	CHAR timeStr[64];
	sprintf_s(timeStr, "%04d-%02d-%02d %02d:%02d:%02d",
		ct.wYear, ct.wMonth, ct.wDay,
		ct.wHour, ct.wMinute, ct.wSecond);

	root["toast_time"] = timeStr;
	root["toast_type"] = eventType;
	root["toast_title"] = xsdk::util_string::wstring2utf8string(strTitle);
	root["toast_content"] = xsdk::util_string::wstring2utf8string(strContent);
	root["toast_done"] = do_toast;

	std::string strJson = root.dump();

	IPC_DATA ipcData = { 0 };
	ipcData.header.dataType = IPC_DATA_TYPE::Toast;
	ipcData.header.dataLen = strJson.length();
	memcpy(ipcData.Data, strJson.c_str(), strJson.length());

	Worker_IPC::BroadcastMsg(&ipcData, sizeof(IPC_DATA));

	if (do_toast == 0)
	{
		return -1;
	}

	HANDLE hProcess = NULL;
	HANDLE hToken = NULL;

	TCHAR cmdLine[1024] = { 0 };

	TCHAR szPath[MAX_PATH] = {0};
	GetModuleFileName(NULL, szPath, MAX_PATH);
	PathRemoveFileSpec(szPath);
	PathCombine(cmdLine, szPath, _T("MiFastEngineToast.exe"));

	DWORD msgID = 0;
	if ((eventType == (DWORD)MFE_warning::memory_high_usage)
		|| (eventType == (DWORD)MFE_warning::cpu_low_pl1))
	{	
		msgID = eventType;
	}

	TCHAR szType[16] = { 0 };
	_itot_s(msgID, szType, 10);

	_tcscat_s(cmdLine, _T(" "));
	_tcscat_s(cmdLine, szType);
	_tcscat_s(cmdLine, _T(" \""));
	_tcscat_s(cmdLine, strTitle.c_str());
	_tcscat_s(cmdLine, _T("\" \""));
	_tcscat_s(cmdLine, strContent.c_str());
	_tcscat_s(cmdLine, _T("\""));

	if ((hToken = RunAsHelper::GetNormalTokenFromSystem()) != NULL)
	{
		hProcess = RunAsHelper::RunExeAsToken(hToken, NULL, cmdLine);

		int iExitCode = 0;
		WaitForSingleObject(hProcess, INFINITE);
		GetExitCodeProcess(hProcess, (LPDWORD)&iExitCode);

		LOG_INFO("Toast Exit: %d", iExitCode);

        if (iExitCode == 1)
        {
            Worker_Fix::Fix2(eventType);
        }

		CloseHandle(hToken);

		SaveToastTimestamp();
	}
	else
	{
		LOG_ERROR("Toast fail: Get User Toker fail");
	}
	return 0;
}

void Worker_Toast::ShowToast(int eventType)
{
	std::thread t(threadShow, eventType, L"", L"");
	t.detach();
}

void Worker_Toast::ShowToastEx(int eventType, const std::wstring& title, const std::wstring& content)
{
    std::thread t(threadShow, eventType, title, content);
	t.detach();
}



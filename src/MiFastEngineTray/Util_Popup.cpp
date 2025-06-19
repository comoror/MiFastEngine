#include "framework.h"
#include <Common.h>
#include <RunAsHelper.h>
#include "Util_Popup.h"
#include <UserEnv.h>
#include <Shlwapi.h>
#include "Util_Fix.h"
#include "MiFastEngineTray.h"

static bool bRunning = false;
static DWORD dwPopProcessId = 0;

bool Util_Popup::PopupWindow(DWORD msgID, LPTSTR lpszTitle, LPTSTR lpszMsg)
{
    if (bRunning)
    {
        return false;
    }

	ListLogW(L"Toast", lpszMsg, REC_TYPE_WARNING);

    bRunning = true;
	HANDLE hProcess = NULL;
	HANDLE hToken = NULL;

	TCHAR cmdLine[1024] = { 0 };

	TCHAR szPath[MAX_PATH] = { 0 };
	GetModuleFileName(NULL, szPath, MAX_PATH);
	PathRemoveFileSpec(szPath);
	PathCombine(cmdLine, szPath, _T("MiFastEngineToast.exe"));

	if ((MFE_warning)msgID != MFE_warning::explorer_crash && (MFE_warning)msgID != MFE_warning::explorer_hang)
	{
        msgID = (DWORD)MFE_warning::common_warning; // Default to common warning if not specified
	}

	TCHAR szType[16] = { 0 };
	_itot_s(msgID, szType, 10);

	_tcscat_s(cmdLine, _T(" "));
	_tcscat_s(cmdLine, szType);
	_tcscat_s(cmdLine, _T(" \""));
	_tcscat_s(cmdLine, lpszTitle);
	_tcscat_s(cmdLine, _T("\" \""));
	_tcscat_s(cmdLine, lpszMsg);
	_tcscat_s(cmdLine, _T("\""));

	if ((hToken = RunAsHelper::GetTokenFromCurrentProcess()) != NULL)
	{
		hProcess = RunAsHelper::RunExeAsToken(hToken, NULL, cmdLine);

		if (hProcess == NULL)
		{
			LOG_ERROR("RunAsHelper::RunExeAsToken failed, error code: %d", GetLastError());
			CloseHandle(hToken);
			bRunning = false;
			return false;
        }

		dwPopProcessId = GetProcessId(hProcess);
		int iExitCode = 0;
		WaitForSingleObject(hProcess, INFINITE);
		GetExitCodeProcess(hProcess, (LPDWORD)&iExitCode);

		LOG_INFO("Toast Exit: %d", iExitCode);
		dwPopProcessId = 0;
		if (iExitCode == 1)
		{
			if (Util_Fix::Fix(msgID))
			{
				ListLogA("Fix", "重启文件资源管理器失败！", REC_TYPE_ERROR);
			}
			else
			{
				ListLogA("Fix", "重启文件资源管理器成功！", REC_TYPE_INFO);
			}
		}

		CloseHandle(hToken);
		bRunning = false;
		return true;
	}
	else
	{
        LOG_ERROR("GetElevatedTokenFromSystem failed");
		bRunning = false;
		return false;
	}
}

void Util_Popup::CloseWindow(LPTSTR lpszTitle) {
	if (!bRunning) {
		return;
	}

	HWND hwnd = FindWindow(NULL, lpszTitle);
	if (hwnd != NULL) {
		DWORD dwProcessId = 0;
		GetWindowThreadProcessId(hwnd, &dwProcessId);
		if (dwProcessId != 0 && dwProcessId == dwPopProcessId) {
			LOG_INFO("Close Toast Window!");
			PostMessage(hwnd, WM_CLOSE, 0, 0);
        }
	}
}

#include "framework.h"
#include <Common.h>
#include <RunAsHelper.h>
#include "Util_Popup.h"
#include <UserEnv.h>
#include <Shlwapi.h>
#include "Util_Fix.h"
#include "MiFastEngineTray.h"

static bool bRunning = false;

bool Util_Popup::PopupWindow()
{
    if (bRunning)
    {
        return false;
    }

    bRunning = true;
	HANDLE hProcess = NULL;
	HANDLE hToken = NULL;

	TCHAR cmdLine[1024] = { 0 };

	TCHAR szPath[MAX_PATH] = { 0 };
	GetModuleFileName(NULL, szPath, MAX_PATH);
	PathRemoveFileSpec(szPath);
	PathCombine(cmdLine, szPath, _T("MiFastEngineToast.exe"));

	DWORD msgID = (DWORD)MFE_warning::explorer_hang;

	TCHAR szType[16] = { 0 };
	_itot_s(msgID, szType, 10);

	_tcscat_s(cmdLine, _T(" "));
	_tcscat_s(cmdLine, szType);
	_tcscat_s(cmdLine, _T(" \""));
	//_tcscat_s(cmdLine, strTile.c_str());
	//_tcscat_s(cmdLine, _T(" "));
	_tcscat_s(cmdLine, _T("检测到文件资源管理器发生卡顿，是否重启？"));
	_tcscat_s(cmdLine, _T("\""));

	ListLogA("Toast", "检测到文件资源管理器发生卡顿，是否重启？", REC_TYPE_WARNING);

	if ((hToken = RunAsHelper::GetTokenFromCurrentProcess()) != NULL)
	{
		hProcess = RunAsHelper::RunExeAsToken(hToken, NULL, cmdLine);

		int iExitCode = 0;
		WaitForSingleObject(hProcess, INFINITE);
		GetExitCodeProcess(hProcess, (LPDWORD)&iExitCode);

		LOG_INFO("Toast Exit: %d", iExitCode);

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

void Util_Popup::CloseWindow() {
	if (!bRunning) {
		return;
	}

	HWND hwnd = FindWindow(NULL, L"MiFastEngineToast");
	if (hwnd != NULL) {
		DWORD dwProcessId = 0;
		GetWindowThreadProcessId(hwnd, &dwProcessId);
		LOG_INFO("Close HangCheck Window!");
		PostMessage(hwnd, WM_CLOSE, 0, 0);
	}
}

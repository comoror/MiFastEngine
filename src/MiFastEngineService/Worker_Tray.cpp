#include <Windows.h>
#include <tchar.h>
#include <Shlwapi.h>
#include <map>
#include <thread>
#include "Worker_Tray.h"
#include "Log.h"
#include "RunAsHelper.h"
#include "ProcessHelper.h"

#define EXE_NAME	_T("MiFastEngineTray.exe")

typedef struct _APPPROC_INFO {
	HANDLE	hProcess;
	BOOL	bDaemon;
}APPPROC_INFO, * PAPPPROC_INFO;

static std::map<DWORD, APPPROC_INFO> g_mapApps;
static std::map<DWORD, std::thread> g_mapThreads;

static TCHAR g_tszPathApp[MAX_PATH] = { 0 };

int threadDaemon(DWORD dwSessionID)
{
	//启动Daemon标志
	g_mapApps[dwSessionID].bDaemon = TRUE;

	while (g_mapApps[dwSessionID].bDaemon)
	{
		HANDLE hProcess = NULL;

		TCHAR tszMutexName[MAX_PATH] = { 0 };
		_tprintf_s(tszMutexName, _T("Global\\MiFastEngineTray_%d"), dwSessionID);
		HANDLE hMutex = OpenMutex(MUTEX_ALL_ACCESS, FALSE, tszMutexName);
		if (hMutex)
		{
			LOG_INFO("app already run: session(%d)", dwSessionID);

			//get pid of the hMutex
			DWORD dwPid = ProcessHelper::FindProcessByMutex(hMutex);
			if (dwPid)
			{
				LOG_INFO("find app pid: %d", dwPid);

				//open this app and wait for exit
				hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, dwPid);
			}
			else
			{
				LOG_ERROR("not found app pid");
			}

			CloseHandle(hMutex);
		}
		
		if(hProcess == NULL)
		{
			TCHAR tszModPath[MAX_PATH] = { 0 };
			GetModuleFileName(NULL, tszModPath, MAX_PATH);
			PathRemoveFileSpec(tszModPath);
			PathCombine(g_tszPathApp, tszModPath, EXE_NAME);

			if (!PathFileExists(g_tszPathApp))
			{
				LOG_ERROR("App not found: %s", g_tszPathApp);
				break;
			}

			TCHAR cmdLine[1024] = { 0 };
			_tcscpy_s(cmdLine, g_tszPathApp);
			_tcscat_s(cmdLine, _T(" hidetray"));

			HANDLE hToken = NULL;
			if ((hToken = RunAsHelper::GetElevatedTokenFromSystem(dwSessionID)) == NULL)
			{
				LOG_ERROR("GetElevatedTokenFromSystem fail: session(%d)", dwSessionID);
				break;
			}

			hProcess = RunAsHelper::RunExeAsToken(hToken, NULL, cmdLine, FALSE);
			CloseHandle(hToken);
		}

		if(hProcess)
		{
			LOG_INFO("app start ok: session(%d)", dwSessionID);
			g_mapApps[dwSessionID].hProcess = hProcess;

			DWORD dwExitCode = 0;
			WaitForSingleObject(hProcess, INFINITE);
			GetExitCodeProcess(hProcess, &dwExitCode);
			LOG_INFO("app process exit: 0x%08X", dwExitCode);
			CloseHandle(hProcess);
			hProcess = NULL;

			//Windows is shutting down
			if (dwExitCode == 0x40010004 ||
				dwExitCode == 0xC000026B)  //STATUS_DLL_INIT_FAILED_LOGOFF
			{
				Sleep(5000);
			}
		}
		else
		{
			LOG_ERROR("app start fail: session(%d)", dwSessionID);
			break;
		}

		Sleep(300);
	}
    std::map<DWORD, APPPROC_INFO>::iterator it = g_mapApps.find(dwSessionID);
	g_mapApps.erase(it);

	return 0;
}

void Worker_Tray::start(DWORD dwCurrentSessionId)
{
	if (g_mapApps.count(dwCurrentSessionId) > 0)
	{
		LOG_INFO("session(%d) app already run", dwCurrentSessionId);
		return;
	}

	LOG_INFO("CurrentSessionId: %d", dwCurrentSessionId);

	if (RunAsHelper::GetElevatedTokenFromSystem(dwCurrentSessionId) != NULL)
	{
		g_mapThreads.emplace(dwCurrentSessionId, std::thread(threadDaemon, dwCurrentSessionId));
	}
	else
	{
		LOG_ERROR("GetElevatedTokenFromSystem fail: session(%d)", dwCurrentSessionId);
	}
}

void Worker_Tray::stop(DWORD dwSessionId)
{
	if (dwSessionId)
	{
		if (g_mapApps.count(dwSessionId) > 0)
		{
			//停止Daemon标志
			g_mapApps[dwSessionId].bDaemon = FALSE;
			TerminateProcess(g_mapApps[dwSessionId].hProcess, 1);

			if (g_mapThreads[dwSessionId].joinable())
			{
				g_mapThreads[dwSessionId].join();
			}

			std::map<DWORD, APPPROC_INFO>::iterator it = g_mapApps.find(dwSessionId);
			std::map<DWORD, std::thread>::iterator itThread = g_mapThreads.find(dwSessionId);

			g_mapApps.erase(it);
			g_mapThreads.erase(itThread);
		}
	}
	else
	{
		for (auto& it : g_mapApps)
		{
			//停止Daemon标志
			it.second.bDaemon = FALSE;
			TerminateProcess(it.second.hProcess, 1);

			if (g_mapThreads[it.first].joinable())
			{
				g_mapThreads[it.first].join();
			}
		}

		g_mapApps.clear();
		g_mapThreads.clear();
	}
}

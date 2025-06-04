#include "Worker_Zombie.h"
#include "Log.h"
#include "Worker_Toast.h"
#include "Common.h"
#include <Windows.h>
#include <phnt_windows.h>
#include <phnt.h>
#include <string>
#include <thread>
#include <vector>
#include <map>
#include <tuple>
#include <algorithm>
#include <Psapi.h>

#pragma comment(lib, "ntdll.lib")

static ULONG g_dwZombieThreshold = 500;
static HANDLE g_hExitEvent = NULL;
static std::thread zombie_thread;

static std::wstring xGetProcessName(DWORD dwProcessID)
{
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, dwProcessID);
    if (hProcess == NULL)
    {
        return L"";
    }
    WCHAR szImageName[MAX_PATH] = { 0 };
    GetProcessImageFileNameW(hProcess, szImageName, MAX_PATH);
    CloseHandle(hProcess);
    std::wstring processName(szImageName);
    size_t pos = processName.find_last_of(L"\\");
    if (pos != std::wstring::npos)
    {
        processName = processName.substr(pos + 1);
    }
    return processName;
}

static ULONG LoadZombieThreshold()
{
	//read registry value
	HKEY hKey;
	ULONG ulZombieThreshold = 500;
	if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"SOFTWARE\\MiFastEngine\\Zombie", 0, KEY_READ, &hKey) == ERROR_SUCCESS)
	{
		DWORD dwType = REG_DWORD;
		DWORD dwSize = sizeof(ulZombieThreshold);
		if (RegQueryValueEx(hKey, L"ZombieThreshold", NULL, &dwType, (LPBYTE)&ulZombieThreshold, &dwSize) != ERROR_SUCCESS)
		{
			LOG_ERROR("Failed to read ZombieHandleThreshold from registry");
		}
		else
		{
			LOG_INFO("ZombieHandleThreshold: %u", ulZombieThreshold);
		}
		RegCloseKey(hKey);
	}
	return ulZombieThreshold;
}

static BOOL CheckLastToastTime()
{
    //read registry value
    HKEY hKey;
    ULONG ulLastToastTime = 0;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"SOFTWARE\\MiFastEngine\\Zombie", 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        DWORD dwType = REG_DWORD;
        DWORD dwSize = sizeof(ulLastToastTime);
        if (RegQueryValueEx(hKey, L"LastToastTime", NULL, &dwType, (LPBYTE)&ulLastToastTime, &dwSize) != ERROR_SUCCESS)
        {
            LOG_ERROR("Failed to read LastToastTime from registry");
            return FALSE;
        }
        else
        {
            LOG_INFO("LastToastTime: %u", ulLastToastTime);
        }
        RegCloseKey(hKey);
    }
    SYSTEMTIME st;
    GetLocalTime(&st);
    DWORD dwCurrentTime = st.wHour * 3600 + st.wMinute * 60 + st.wSecond;
    if (dwCurrentTime - ulLastToastTime < 60)
    {
        return FALSE;
    }
    return TRUE;
}

static VOID SaveLastToastTime()
{
    //save registry value
    HKEY hKey;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"SOFTWARE\\MiFastEngine\\Zombie", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS)
    {
        SYSTEMTIME st;
        GetLocalTime(&st);
        DWORD dwCurrentTime = st.wHour * 3600 + st.wMinute * 60 + st.wSecond;
        RegSetValueEx(hKey, L"LastToastTime", 0, REG_DWORD, (LPBYTE)&dwCurrentTime, sizeof(dwCurrentTime));
        RegCloseKey(hKey);
    }
}

////////////////////////////////////////////////////////////////
// HandleCheck
////////////////////////////////////////////////////////////////

static DWORD xEnumProcess(
	std::map<HANDLE, std::tuple<HANDLE, std::wstring>>& mapDeletingProcess,
	std::map<HANDLE, std::tuple<HANDLE, std::wstring>>& mapNormalProcess)
{
	NTSTATUS status = 0;
	HANDLE processHandle = NULL;
	DWORD dwCount = 0;
	ULONG returnLength = 0;

	//enum process using NtGetNextProcess
	do
	{
		//enum process using NtGetNextProcess
		status = NtGetNextProcess(processHandle, PROCESS_QUERY_LIMITED_INFORMATION, 0, 0, &processHandle);
		if (!NT_SUCCESS(status))
		{
			if (status != STATUS_NO_MORE_ENTRIES)
			{
				printf("NtGetNextProcess failed: %08X\n", status);
			}
			break;
		}

		DWORD dwPid = GetProcessId(processHandle);
		WCHAR szImageName[MAX_PATH] = { 0 };
		GetProcessImageFileNameW(processHandle, szImageName, MAX_PATH);

		//query basic information
		PROCESS_EXTENDED_BASIC_INFORMATION extendedBasicInfo;
		status = NtQueryInformationProcess(processHandle, ProcessBasicInformation, &extendedBasicInfo,
			sizeof(extendedBasicInfo), &returnLength);
		if (NT_SUCCESS(status))
		{
			//save deleting process
			if (extendedBasicInfo.IsProcessDeleting)
			{
				dwCount++;
				mapDeletingProcess[processHandle] =
					std::make_tuple(extendedBasicInfo.BasicInfo.UniqueProcessId, std::wstring(szImageName));

				//printf("Index:%d, HandleValue:0x%p, UniqueProcessId: %zu\n", dwCount, processHandle, 
				//	reinterpret_cast<size_t>(extendedBasicInfo.BasicInfo.UniqueProcessId));
			}
			else
			{
				mapNormalProcess[extendedBasicInfo.BasicInfo.UniqueProcessId] =
					std::make_tuple(processHandle, std::wstring(szImageName));

				//printf("Index:%d, HandleValue:0x%04X\n", dwCount++, processHandle);
			}
		}
		else
		{
			printf("NtQueryInformationProcess failed: %08X\n", status);
		}

	} while (1);


	for (auto it : mapNormalProcess)
	{
		NtClose(std::get<0>(it.second));
	}

	return dwCount;
}


#define PTR_ADD_OFFSET(Pointer, Offset) ((PVOID)((ULONG_PTR)(Pointer) + (ULONG_PTR)(Offset)))
#define ALIGN_UP_BY(Address, Align) (((ULONG_PTR)(Address) + (Align) - 1) & ~((Align) - 1))
#define ALIGN_UP(Address, Type) ALIGN_UP_BY(Address, sizeof(Type))

#define PH_FIRST_OBJECT_TYPE(pObjectTypes) \
    PTR_ADD_OFFSET((pObjectTypes), ALIGN_UP(sizeof(OBJECT_TYPES_INFORMATION), ULONG_PTR))

#define PH_NEXT_OBJECT_TYPE(ObjectType) \
    PTR_ADD_OFFSET((ObjectType), sizeof(OBJECT_TYPE_INFORMATION) + \
    ALIGN_UP((ObjectType)->TypeName.MaximumLength, ULONG_PTR))

UCHAR xGetHandleTypeIndex(const wchar_t* pTypeName)
{
	std::map<UCHAR, std::wstring> mapObjectType;

	NTSTATUS status = 0;
	ULONG returnLength = 0;
	UCHAR retTypeIndex = -1;

	//query object type information
	POBJECT_TYPES_INFORMATION pObjectTypes = NULL;

	while ((status = NtQueryObject(
		NULL,
		ObjectTypesInformation,
		pObjectTypes,
		returnLength,
		&returnLength
	)) == STATUS_INFO_LENGTH_MISMATCH)
	{
		if (pObjectTypes)
			free(pObjectTypes);

		pObjectTypes = (POBJECT_TYPES_INFORMATION)malloc(returnLength);
	}

	if (NT_SUCCESS(status) && pObjectTypes)
	{
		//printf("NumberOfTypes: %d\n", pObjectTypes->NumberOfTypes);
		if (pObjectTypes)
		{
			POBJECT_TYPE_INFORMATION pObjectType = (POBJECT_TYPE_INFORMATION)PH_FIRST_OBJECT_TYPE(pObjectTypes);

			for (ULONG i = 0; i < pObjectTypes->NumberOfTypes; i++)
			{
				printf("%d: TypeIndex: 0x%02X, TypeName: %ws\n", i, pObjectType->TypeIndex, pObjectType->TypeName.Buffer);

				if (_wcsicmp(pObjectType->TypeName.Buffer, pTypeName) == 0)
				{
					retTypeIndex = pObjectType->TypeIndex;
					//break;
				}

				mapObjectType[pObjectType->TypeIndex] = std::wstring(pObjectType->TypeName.Buffer);

				pObjectType = (POBJECT_TYPE_INFORMATION)PH_NEXT_OBJECT_TYPE(pObjectType);

				////is os greater than windows 8.1
				//if (IsWindows8Point1OrGreater())
				//{
				//	//if (TypeIndex == pObjectType->TypeIndex)
				//	{
				//		printf("TypeIndex: 0x%02X, TypeName: %ws\n", pObjectType->TypeIndex, pObjectType->TypeName.Buffer);
				//	}
				//}
				//else
				//{
				//	//if (TypeIndex == (i + 2))
				//	{
				//		printf("TypeIndex: 0x%02X, TypeName: %ws\n", pObjectType->TypeIndex, pObjectType->TypeName.Buffer);
				//	}
				//}

			}
		}
	}
	else
	{
		printf("xEnumpObjectTypes failed, status: 0x%08X\n", status);
	}

	if (pObjectTypes)
		free(pObjectTypes);

	return retTypeIndex;
}

static ULONG xEnumZombieHandles(DWORD& dwProcessID, std::wstring& strProcessName)
{
	std::map<HANDLE, std::tuple<HANDLE, std::wstring>> mapDeletingProcess;
	std::map<HANDLE, std::tuple<HANDLE, std::wstring>> mapNormalProcess;

	DWORD dwZombieCount = xEnumProcess(mapDeletingProcess, mapNormalProcess);
	LOG_INFO("Zombie Process Count: %u", dwZombieCount);

	UCHAR processHandleIndex = xGetHandleTypeIndex(L"Process");
	ULONG ulZombieProcessCount = 0;
	ULONG ulZombieHandleCount = 0;

	NTSTATUS status = 0;
	PSYSTEM_HANDLE_INFORMATION_EX pSystemHandleInformationEx = NULL;
	ULONG ulReturnLength = 0;

	while ((status = NtQuerySystemInformation(SystemExtendedHandleInformation,
		pSystemHandleInformationEx,
		ulReturnLength,
		&ulReturnLength)) == STATUS_INFO_LENGTH_MISMATCH)
	{
		if (pSystemHandleInformationEx)
			free(pSystemHandleInformationEx);
		pSystemHandleInformationEx = (PSYSTEM_HANDLE_INFORMATION_EX)malloc(ulReturnLength);
	}

	if (NT_SUCCESS(status) && pSystemHandleInformationEx)
	{
		std::vector<std::tuple<ULONG_PTR, ULONG_PTR, PVOID>> vecHandleList;

		LOG_INFO("NumberOfHandles: %zu", pSystemHandleInformationEx->NumberOfHandles);  //size_t

		for (ULONG i = 0; i < pSystemHandleInformationEx->NumberOfHandles; i++)
		{
			//filte other handle
			if (pSystemHandleInformationEx->Handles[i].ObjectTypeIndex != processHandleIndex)
				continue;

			vecHandleList.push_back(std::make_tuple(pSystemHandleInformationEx->Handles[i].UniqueProcessId,
				pSystemHandleInformationEx->Handles[i].HandleValue,
				pSystemHandleInformationEx->Handles[i].Object));
		}

		if (vecHandleList.size() > 0)
		{
			//sort by process id
			std::sort(vecHandleList.begin(), vecHandleList.end(),
				[](const std::tuple<ULONG_PTR, ULONG_PTR, PVOID>& a, const std::tuple<ULONG_PTR, ULONG_PTR, PVOID>& b)
				{
					return std::get<0>(a) < std::get<0>(b);
				});

			DWORD dwCurrentProcessId = GetCurrentProcessId();
			std::map<PVOID, std::tuple<HANDLE, std::wstring>> mapObjectProcess;

			for (const auto& it : vecHandleList)
			{
				if (std::get<0>(it) == dwCurrentProcessId)
				{
					ULONG_PTR ulHandleValue = std::get<1>(it);
					PVOID pObject = std::get<2>(it);

					if (mapDeletingProcess.find((HANDLE)ulHandleValue) != mapDeletingProcess.end())
					{
						ulZombieProcessCount++;

						mapObjectProcess[pObject] = mapDeletingProcess[(HANDLE)ulHandleValue];
					}
				}
			}

			LOG_INFO("Total Zombie ProcessHandle Count: %u", ulZombieProcessCount);

			ULONG_PTR ulLastProcessId = -1;
			std::map<ULONG_PTR, DWORD> mapProcessId;
			for (const auto& it : vecHandleList)
			{
				ULONG_PTR ulProcessId = std::get<0>(it);
				if (ulProcessId == dwCurrentProcessId)
					continue;

				if (ulLastProcessId != ulProcessId)
				{
					ulLastProcessId = ulProcessId;
					mapProcessId[ulProcessId] = 0;
				}

				ULONG_PTR ulHandleValue = std::get<1>(it);
				PVOID pObject = std::get<2>(it);

				if (mapObjectProcess.find(pObject) != mapObjectProcess.end())
				{
					mapProcessId[ulProcessId]++;
				}
			}

			//sort mapProcessId
			std::vector<std::pair<ULONG_PTR, DWORD>> vecProcessId(mapProcessId.begin(), mapProcessId.end());
			std::sort(vecProcessId.begin(), vecProcessId.end(),
				[](const std::pair<ULONG_PTR, DWORD>& a, const std::pair<ULONG_PTR, DWORD>& b)
				{
					return a.second > b.second;
				});

			for (const auto& it : vecProcessId)
			{
				if (it.second > 0)
				{
					//if (mapDeletingProcess.find((HANDLE)it.first) != mapDeletingProcess.end())
					//{
					//	LOG_INFO("\tProcessId: %6zu, ZombieHandleCount: %6zd, ImageName: %ws\n", it.first, it.second,
					//		std::get<1>(mapDeletingProcess[(HANDLE)it.first]).c_str());
					//}
					//else
					//{
                    std::wstring strProcName = L"";
					if (mapDeletingProcess.find((HANDLE)it.first) != mapDeletingProcess.end())
						strProcName = std::get<1>(mapDeletingProcess[(HANDLE)it.first]);

					LOG_INFO("\tProcessId: %6zu, ZombieHandleCount: %6u, ProcessName: %ws", 
						it.first, it.second, strProcName.c_str());

					if (dwProcessID == 0)
					{
						dwProcessID = (DWORD)(HANDLE)it.first;
						strProcessName = strProcName;

						ulZombieHandleCount = it.second;
					}
					//}
				}
			}
		}
	}
	else
	{
		printf("NtQuerySystemInformation failed, status: 0x%08X", status);
	}

	if (pSystemHandleInformationEx != NULL)
		free(pSystemHandleInformationEx);

	for (const auto& it : mapDeletingProcess)
	{
		NtClose(it.first);
	}

	return ulZombieHandleCount;
}

static int thread_func()
{
    int iInterval = 60;
	while (true)
	{
        //wait for exit event
        if (WaitForSingleObject(g_hExitEvent, 1000) == WAIT_OBJECT_0)
            break;
		
		iInterval++;

		if (iInterval >= 600)
		{
            iInterval = 0;

            DWORD dwProcessID = 0;
			std::wstring strProcessName = L"";
			//check zombie process
            ULONG ulZombieHandleCount = xEnumZombieHandles(dwProcessID, strProcessName);
            if (ulZombieHandleCount > g_dwZombieThreshold)
            {
                if (strProcessName.empty())
                {
                    strProcessName = xGetProcessName(dwProcessID);
                }

                LOG_INFO("ProcessID: %u, Zombie Count: %u, ProcessName: %ws", 
					dwProcessID, ulZombieHandleCount, strProcessName.c_str());

                std::wstring strTitle = L"zombie_handle";
                std::wstring strContent = L"发现进程\"" + strProcessName + L"\"(PID="
					+ std::to_wstring(dwProcessID) + L")存在过多僵尸句柄(" 
					+ std::to_wstring(ulZombieHandleCount) + L")，可能影响系统流畅运行。";

				if (CheckLastToastTime())
				{
					Worker_Toast::ShowToastEx((int)MFE_warning::zombie_handle, strTitle, strContent);
					SaveLastToastTime();
				}
            }
		}
	}
	return 0;
}

void Worker_Zombie::start()
{
	g_dwZombieThreshold = LoadZombieThreshold();

	//Create a exit event
	g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

	//start a thread
	zombie_thread = std::thread(thread_func);
}

void Worker_Zombie::stop()
{
	//Set exit event to stop thread
	if (g_hExitEvent != NULL)
	{
		SetEvent(g_hExitEvent);
		CloseHandle(g_hExitEvent);
		g_hExitEvent = NULL;
	}

	//Wait for thread to exit
	if (zombie_thread.joinable())
	{
		zombie_thread.join();
	}
}

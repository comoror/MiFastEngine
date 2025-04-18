#include <phnt_windows.h>
#include <phnt.h>
#include "ProcessHelper.h"
#include "Log.h"

DWORD ProcessHelper::FindProcessByMutex(HANDLE hMutex)
{
		DWORD dwPid = 0;
		UCHAR mutantHandleIndex = 0x14;  //(L"Mutant");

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
			//printf("NumberOfHandles: %zu\n", pSystemHandleInformationEx->NumberOfHandles);  //size_t

			PVOID pObject = NULL;

			for (ULONG i = 0; i < pSystemHandleInformationEx->NumberOfHandles; i++)
			{
				//filte other handle
				if (pSystemHandleInformationEx->Handles[i].ObjectTypeIndex != mutantHandleIndex)
					continue;

				if (pSystemHandleInformationEx->Handles[i].UniqueProcessId != GetCurrentProcessId())
					continue;

				if (pSystemHandleInformationEx->Handles[i].HandleValue == (ULONG_PTR)hMutex)
				{
					pObject = pSystemHandleInformationEx->Handles[i].Object;

					LOG_INFO("Handle: 0x%p, ProcessId: %zu, HandleValue: 0x%p\n",
						pSystemHandleInformationEx->Handles[i].HandleValue,
						pSystemHandleInformationEx->Handles[i].UniqueProcessId,
						pSystemHandleInformationEx->Handles[i].Object);
					break;
				}
			}

			for (ULONG i = 0; i < pSystemHandleInformationEx->NumberOfHandles; i++)
			{
				//filte other handle
				if (pSystemHandleInformationEx->Handles[i].ObjectTypeIndex != mutantHandleIndex)
					continue;

				if (pSystemHandleInformationEx->Handles[i].Object == pObject)
				{
					dwPid = (DWORD)pSystemHandleInformationEx->Handles[i].UniqueProcessId;

					LOG_INFO("Handle: 0x%p, ProcessId: %zu, HandleValue: 0x%p\n",
						pSystemHandleInformationEx->Handles[i].HandleValue,
						pSystemHandleInformationEx->Handles[i].UniqueProcessId,
						pSystemHandleInformationEx->Handles[i].Object);
					break;
				}
			}
		}
		else
		{
			LOG_ERROR("NtQuerySystemInformation failed, status: 0x%08X\n", status);
		}

		if (pSystemHandleInformationEx != NULL)
			free(pSystemHandleInformationEx);

		return dwPid;
}

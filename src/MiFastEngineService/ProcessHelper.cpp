#include <phnt_windows.h>
#include <phnt.h>
#include "ProcessHelper.h"
#include "Log.h"

#define PTR_ADD_OFFSET(Pointer, Offset) ((PVOID)((ULONG_PTR)(Pointer) + (ULONG_PTR)(Offset)))
#define ALIGN_UP_BY(Address, Align) (((ULONG_PTR)(Address) + (Align) - 1) & ~((Align) - 1))
#define ALIGN_UP(Address, Type) ALIGN_UP_BY(Address, sizeof(Type))

#define PH_FIRST_OBJECT_TYPE(pObjectTypes) \
    PTR_ADD_OFFSET((pObjectTypes), ALIGN_UP(sizeof(OBJECT_TYPES_INFORMATION), ULONG_PTR))

#define PH_NEXT_OBJECT_TYPE(ObjectType) \
    PTR_ADD_OFFSET((ObjectType), sizeof(OBJECT_TYPE_INFORMATION) + \
    ALIGN_UP((ObjectType)->TypeName.MaximumLength, ULONG_PTR))

static UCHAR xGetHandleTypeIndex(const wchar_t* pTypeName)
{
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
				LOG_DEBUG("%d: TypeIndex: 0x%02X, TypeName: %ws\n", i, pObjectType->TypeIndex, pObjectType->TypeName.Buffer);

				if (_wcsicmp(pObjectType->TypeName.Buffer, pTypeName) == 0)
				{
					retTypeIndex = pObjectType->TypeIndex;
					//break;
				}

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
		LOG_DEBUG("xEnumpObjectTypes failed, status: 0x%08X\n", status);
	}

	if (pObjectTypes)
		free(pObjectTypes);

	return retTypeIndex;
}

DWORD ProcessHelper::FindProcessByMutex(HANDLE hMutex)
{
	DWORD dwPid = 0;
	UCHAR mutantHandleIndex = xGetHandleTypeIndex(L"Mutant");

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

			if (pSystemHandleInformationEx->Handles[i].UniqueProcessId == GetCurrentProcessId())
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

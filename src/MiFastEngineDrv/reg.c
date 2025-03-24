#include <ntifs.h>
#include "reg.h"

#define MAX_REG_PATH 256

NTSTATUS xQueryKey(PWCHAR pRegPath)
{
	//参数效验    
	if (pRegPath == NULL || wcslen(pRegPath) == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}

	NTSTATUS ntStatus;
	HANDLE hRegister = NULL;
	OBJECT_ATTRIBUTES objectAttributes;

	UNICODE_STRING ustrPath = { 0 };
	RtlInitUnicodeString(&ustrPath, pRegPath);

	InitializeObjectAttributes(&objectAttributes, &ustrPath, OBJ_CASE_INSENSITIVE, NULL, NULL);
	ntStatus = ZwOpenKey(&hRegister, KEY_ALL_ACCESS, &objectAttributes);
	if (!NT_SUCCESS(ntStatus))
	{
		return ntStatus;
	}

	ZwClose(hRegister);
	hRegister = NULL;

	return ntStatus;
}

NTSTATUS xQuerySubKey(PWCHAR pRegPath, PWCHAR pSubKey)
{
	//参数效验    
	if (pRegPath == NULL || pSubKey == NULL)
	{
		return STATUS_UNSUCCESSFUL;
	}
	if (wcslen(pRegPath) == 0 || wcslen(pSubKey) == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}

	WCHAR bufPath[MAX_REG_PATH] = { 0 };

	errno_t err1 = wcsncpy_s(bufPath, MAX_REG_PATH, pRegPath, _TRUNCATE);
	if (pSubKey[0] != L'\\')
	{
		err1 = wcsncat_s(bufPath, MAX_REG_PATH, L"\\", _TRUNCATE);
	}
	errno_t err2 = wcsncat_s(bufPath, MAX_REG_PATH, pSubKey, _TRUNCATE);
	if (err1 || err2)
	{
		return STATUS_UNSUCCESSFUL;
	}

	return xQueryKey(bufPath);
}

NTSTATUS xCreateSubKey(PWCHAR pRegPath, PWCHAR pSubKey)
{
	//参数效验    
	if (pRegPath == NULL || pSubKey == NULL)
	{
		return STATUS_UNSUCCESSFUL;
	}
	if (wcslen(pRegPath) == 0 || wcslen(pSubKey) == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}

	WCHAR bufPath[MAX_REG_PATH] = { 0 };

	errno_t err1 = wcsncpy_s(bufPath, MAX_REG_PATH, pRegPath, _TRUNCATE);
	if (pSubKey[0] != L'\\')
	{
		err1 = wcsncat_s(bufPath, MAX_REG_PATH, L"\\", _TRUNCATE);
	}
	errno_t err2 = wcsncat_s(bufPath, MAX_REG_PATH, pSubKey, _TRUNCATE);
	if (err1 || err2)
	{
		return STATUS_UNSUCCESSFUL;
	}

	UNICODE_STRING ustrPath = { 0 };
	RtlInitUnicodeString(&ustrPath, bufPath);

	NTSTATUS ntStatus;
	HANDLE hRegister = NULL;
	ULONG ulResult;
	OBJECT_ATTRIBUTES objectAttributes;
	InitializeObjectAttributes(&objectAttributes, &ustrPath, OBJ_CASE_INSENSITIVE, NULL, NULL);
	ntStatus = ZwCreateKey(&hRegister, KEY_ALL_ACCESS, &objectAttributes, 0, NULL, REG_OPTION_NON_VOLATILE, &ulResult);
	if (!NT_SUCCESS(ntStatus))
	{
		return ntStatus;
	}
	ZwClose(hRegister);
	hRegister = NULL;
	return ntStatus;
}

NTSTATUS xDelSubKey(PWCHAR pRegPath, PWCHAR pSubKey)
{
	//参数效验    
	if (pRegPath == NULL || pSubKey == NULL)
	{
		return STATUS_UNSUCCESSFUL;
	}
	if (wcslen(pRegPath) == 0 || wcslen(pSubKey) == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}

	WCHAR bufPath[MAX_REG_PATH] = { 0 };

	errno_t err1 = wcsncpy_s(bufPath, MAX_REG_PATH, pRegPath, _TRUNCATE);
	if (pSubKey[0] != L'\\')
	{
		err1 = wcsncat_s(bufPath, MAX_REG_PATH, L"\\", _TRUNCATE);
	}
	errno_t err2 = wcsncat_s(bufPath, MAX_REG_PATH, pSubKey, _TRUNCATE);
	if (err1 || err2)
	{
		return STATUS_UNSUCCESSFUL;
	}

	UNICODE_STRING ustrPath = { 0 };
	RtlInitUnicodeString(&ustrPath, bufPath);

	NTSTATUS ntStatus;
	HANDLE hRegister = NULL;

	OBJECT_ATTRIBUTES objectAttributes;
	InitializeObjectAttributes(&objectAttributes, &ustrPath, OBJ_CASE_INSENSITIVE, NULL, NULL);
	ntStatus = ZwOpenKey(&hRegister, KEY_ALL_ACCESS, &objectAttributes);
	if (!NT_SUCCESS(ntStatus))
	{
		return ntStatus;
	}

	ntStatus = ZwDeleteKey(hRegister);

	ZwClose(hRegister);
	hRegister = NULL;

	return ntStatus;
}

NTSTATUS xGetValueKey(PWCHAR pRegPath, PWCHAR valueKey, ULONG regType, PVOID pData, ULONG dataLen, PULONG pDataLen)
{
	NTSTATUS ntStatus = STATUS_SUCCESS;
	HANDLE hRegister = NULL;
	OBJECT_ATTRIBUTES objectAttribues;
	ULONG ulSize;
	PKEY_VALUE_PARTIAL_INFORMATION pvpi = NULL;

	//参数效验    
	if (pRegPath == NULL || valueKey == NULL || pData == NULL || dataLen == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}
	if (wcslen(pRegPath) == 0 || wcslen(valueKey) == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}

	UNICODE_STRING ustrPath = { 0 };
	RtlInitUnicodeString(&ustrPath, pRegPath);

	InitializeObjectAttributes(&objectAttribues, &ustrPath, OBJ_CASE_INSENSITIVE, NULL, NULL);

	ntStatus = ZwOpenKey(&hRegister, KEY_ALL_ACCESS, &objectAttribues);
	if (!NT_SUCCESS(ntStatus) || hRegister == NULL)
	{
		ntStatus = STATUS_UNSUCCESSFUL;
		goto Exit;
	}

	UNICODE_STRING ustrValueName = { 0 };
	RtlInitUnicodeString(&ustrValueName, valueKey);


	ntStatus = ZwQueryValueKey(hRegister,
		&ustrValueName,
		KeyValuePartialInformation,
		NULL,
		0,
		&ulSize);

	if (ntStatus != STATUS_BUFFER_OVERFLOW &&
		ntStatus != STATUS_BUFFER_TOO_SMALL)
	{
		goto Exit;
	}

	pvpi = (PKEY_VALUE_PARTIAL_INFORMATION)ExAllocatePool2(POOL_FLAG_NON_PAGED, ulSize, 'SGER');
	if (pvpi == NULL)
	{
		ntStatus = STATUS_INSUFFICIENT_RESOURCES;
		goto Exit;
	}
	RtlZeroMemory(pvpi, ulSize);

	ntStatus = ZwQueryValueKey(hRegister,
		&ustrValueName,
		KeyValuePartialInformation,
		pvpi,
		ulSize,
		&ulSize);
	if (!NT_SUCCESS(ntStatus))
	{
		goto Exit;
	}

	if (regType != pvpi->Type)
	{
		ntStatus = STATUS_INVALID_PARAMETER;
		goto Exit;
	}

	if (pData && dataLen >= pvpi->DataLength)
	{
		memcpy(pData, pvpi->Data, pvpi->DataLength);
	}
	else
	{
		if (dataLen < pvpi->DataLength)
		{
			ntStatus = STATUS_BUFFER_TOO_SMALL;
		}
	}

	if (pDataLen)
	{
		*pDataLen = pvpi->DataLength;
	}

Exit:
	if (pvpi)
	{
		ExFreePool(pvpi);
	}
	if (hRegister)
	{
		ZwClose(hRegister);
	}
	return ntStatus;
}

NTSTATUS xSetValueKey(PWCHAR pRegPath, PWCHAR valueKey, ULONG regType, PVOID pData, ULONG dataLen)
{
	//参数效验    
	if (pRegPath == NULL || valueKey == NULL || pData == NULL || dataLen == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}
	if (wcslen(pRegPath) == 0 || wcslen(valueKey) == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}

	NTSTATUS ntStatus;
	HANDLE hRegister = NULL;

	UNICODE_STRING ustrPath = { 0 };
	RtlInitUnicodeString(&ustrPath, pRegPath);

	OBJECT_ATTRIBUTES objectAttribues;
	InitializeObjectAttributes(&objectAttribues, &ustrPath, OBJ_CASE_INSENSITIVE, NULL, NULL);

	ntStatus = ZwOpenKey(&hRegister, KEY_ALL_ACCESS, &objectAttribues);
	if (!NT_SUCCESS(ntStatus))
		return ntStatus;

	UNICODE_STRING ustrPath2 = { 0 };
	RtlInitUnicodeString(&ustrPath2, valueKey);

	ntStatus = ZwSetValueKey(hRegister, &ustrPath2, 0, regType, pData, dataLen);

	ZwClose(hRegister);
	hRegister = NULL;

	return ntStatus;
}

NTSTATUS xDelValueKey(PWCHAR pRegPath, PWCHAR valueKey)
{
	//参数效验    
	if (pRegPath == NULL || valueKey == NULL)
	{
		return STATUS_UNSUCCESSFUL;
	}
	if (wcslen(pRegPath) == 0 || wcslen(valueKey) == 0)
	{
		return STATUS_UNSUCCESSFUL;
	}

	NTSTATUS ntStatus;
	HANDLE hRegister = NULL;

	UNICODE_STRING ustrPath = { 0 };
	RtlInitUnicodeString(&ustrPath, pRegPath);

	OBJECT_ATTRIBUTES objectAttribues;
	InitializeObjectAttributes(&objectAttribues, &ustrPath, OBJ_CASE_INSENSITIVE, NULL, NULL);

	ntStatus = ZwOpenKey(&hRegister, KEY_ALL_ACCESS, &objectAttribues);
	if (!NT_SUCCESS(ntStatus))
		return ntStatus;

	UNICODE_STRING ustrPath2 = { 0 };
	RtlInitUnicodeString(&ustrPath2, valueKey);

	ntStatus = ZwDeleteValueKey(hRegister, &ustrPath2);

	ZwClose(hRegister);
	hRegister = NULL;

	return ntStatus;
}

#pragma once

NTSTATUS xQueryKey(PWCHAR pRegPath);

NTSTATUS xQuerySubKey(PWCHAR pRegPath, PWCHAR pSubKey);

NTSTATUS xCreateSubKey(PWCHAR pRegPath, PWCHAR pSubKey);

NTSTATUS xDelSubKey(PWCHAR pRegPath, PWCHAR pSubKey);

NTSTATUS xGetValueKey(PWCHAR pRegPath, PWCHAR valueKey, ULONG regType, PVOID pData, ULONG dataLen, PULONG pDataLen);

NTSTATUS xSetValueKey(PWCHAR pRegPath, PWCHAR valueKey, ULONG regType, PVOID pData, ULONG dataLen);

NTSTATUS xDelValueKey(PWCHAR pRegPath, PWCHAR valueKey);

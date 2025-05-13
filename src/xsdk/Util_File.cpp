#include "pch.h"
#include <tchar.h>
#include "Util_File.h"

#pragma comment(lib, "version.lib")

using namespace xsdk;

time_t Util_File::GetFileCreateTimeA(std::string strFile)
{
	struct _stat fileStat;
	if (_stat(strFile.c_str(), &fileStat) == 0)
	{
		return fileStat.st_ctime;
	}

    return time_t();
}

//  pName可取值：
//	_T("CompanyName"),_T("FileDescription"),_T("FileVersion"),
//  _T("InternalName"),_T("LegalCopyright"),_T("OriginalFilename"),
//  _T("ProductName"),_T("ProductVersion"),
BOOL Util_File::GetFileVersionString(LPCTSTR pFileName, LPCTSTR pName /* = NULL */, LPTSTR ptBuf, UINT lenBuf)
{
	DWORD   dwDummyHandle = 0; // will always be set to zero
	DWORD   dwLen = 0;
	BYTE* pVersionInfo = NULL;
	BOOL    bRetVal;

	VS_FIXEDFILEINFO    FileVersion;

//	HMODULE        hVerDll;
//	hVerDll = LoadLibrary(_T("VERSION.dll"));
//	if (hVerDll == NULL)
//		return FALSE;
//
//#ifdef _UNICODE
//	typedef DWORD(WINAPI* Fun_GetFileVersionInfoSize)(LPCTSTR, DWORD*);
//	typedef BOOL(WINAPI* Fun_GetFileVersionInfo)(LPCTSTR, DWORD, DWORD, LPVOID);
//	typedef BOOL(WINAPI* Fun_VerQueryValue)(LPCVOID, LPCTSTR, LPVOID, PUINT);
//#else
//	typedef DWORD(WINAPI* Fun_GetFileVersionInfoSize)(LPCSTR, DWORD*);
//	typedef BOOL(WINAPI* Fun_GetFileVersionInfo)(LPCSTR, DWORD, DWORD, LPVOID);
//	typedef BOOL(WINAPI* Fun_VerQueryValue)(LPCVOID, LPCSTR, LPVOID, PUINT);
//#endif
//
//	Fun_GetFileVersionInfoSize        pGetFileVersionInfoSize;
//	Fun_GetFileVersionInfo            pGetFileVersionInfo;
//	Fun_VerQueryValue                pVerQueryValue;
//
//#ifdef _UNICODE
//	pGetFileVersionInfoSize = (Fun_GetFileVersionInfoSize)::GetProcAddress(hVerDll, "GetFileVersionInfoSizeW");
//	pGetFileVersionInfo = (Fun_GetFileVersionInfo)::GetProcAddress(hVerDll, "GetFileVersionInfoW");
//	pVerQueryValue = (Fun_VerQueryValue)::GetProcAddress(hVerDll, "VerQueryValueW");
//#else
//	pGetFileVersionInfoSize = (Fun_GetFileVersionInfoSize)::GetProcAddress(hVerDll, "GetFileVersionInfoSizeA");
//	pGetFileVersionInfo = (Fun_GetFileVersionInfo)::GetProcAddress(hVerDll, "GetFileVersionInfoA");
//	pVerQueryValue = (Fun_VerQueryValue)::GetProcAddress(hVerDll, "VerQueryValueA");
//#endif

	struct TRANSLATION {
		WORD langID;            // language ID
		WORD charset;            // character set (code page)
	} Translation;

	Translation.langID = 0x0409;    //
	Translation.charset = 1252;        // default = ANSI code page

	dwLen = GetFileVersionInfoSize(pFileName, &dwDummyHandle);
	if (dwLen == 0)
	{
		bRetVal = FALSE;
		goto End;
	}

	pVersionInfo = new BYTE[dwLen]; // allocate version info
	bRetVal = GetFileVersionInfo(pFileName, 0, dwLen, pVersionInfo);
	if (bRetVal == FALSE)
	{
		goto End;
	}

	VOID* pVI;
	UINT    uLen;

	bRetVal = VerQueryValue(pVersionInfo, _T("\\"), &pVI, &uLen);
	if (bRetVal == FALSE)
	{
		goto End;
	}

	memcpy(&FileVersion, pVI, sizeof(VS_FIXEDFILEINFO));

	bRetVal = VerQueryValue(pVersionInfo, _T("\\VarFileInfo\\Translation"),
		&pVI, &uLen);
	if (bRetVal && uLen >= 4)
	{
		memcpy(&Translation, pVI, sizeof(TRANSLATION));
	}
	else
	{
		bRetVal = FALSE;
		goto End;
	}

	//  BREAKIF(FileVersion.dwSignature != VS_FFI_SIGNATURE);
	if (FileVersion.dwSignature != VS_FFI_SIGNATURE)
	{
		bRetVal = FALSE;
		goto End;
	}

	VOID* pVal;
	UINT        iLenVal;

	if (pName == NULL)
	{
		_stprintf_s(ptBuf, lenBuf, _T("%d.%d.%d.%d"),
			HIWORD(FileVersion.dwFileVersionMS), LOWORD(FileVersion.dwFileVersionMS),
			HIWORD(FileVersion.dwFileVersionLS), LOWORD(FileVersion.dwFileVersionLS));
	}
	else
	{
		TCHAR    szQuery[1024];
		_stprintf_s(szQuery, 1024, _T("\\StringFileInfo\\%04X%04X\\%s"),
			Translation.langID, Translation.charset, pName);

		bRetVal = VerQueryValue(pVersionInfo, szQuery, &pVal, &iLenVal);
		if (bRetVal)
		{
			_stprintf_s(ptBuf, lenBuf, _T("%s"), (TCHAR*)pVal);
		}
		else
		{
			_stprintf_s(ptBuf, lenBuf, _T("%s"), _T(""));
		}
	}

End:
	//FreeLibrary(hVerDll);
	//hVerDll = NULL;
	delete[] pVersionInfo;
	pVersionInfo = NULL;

	return bRetVal;
}

INT64 Util_File::GetFileSize(LPCTSTR pFileName)
{
	LARGE_INTEGER fileSize;

	//get file size
	HANDLE hFile = CreateFile(
		pFileName,
		GENERIC_READ,               // 以只读模式打开文件  
		FILE_SHARE_READ,          // 允许其他进程读取  
		NULL,                      // 默认安全性  
		OPEN_EXISTING,            // 文件必须存在  
		FILE_ATTRIBUTE_NORMAL,     // 普通文件  
		NULL                       // 不挂接其他文件  
	);

	if (hFile == INVALID_HANDLE_VALUE) {
		return -1;
	}

	BOOL bRet = GetFileSizeEx(hFile, &fileSize);
	CloseHandle(hFile);

	return bRet ? fileSize.QuadPart : -1;
}

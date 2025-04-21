#pragma once

#include <vector>
#include <map>
#include <string>
#include <thread>
#include <atlbase.h> // Contains the declaration of CComPtr.

#include <windows.h>
#include <comdef.h>
#include <Wbemidl.h>
#pragma comment(lib, "wbemuuid.lib")

namespace xsdk
{
	typedef void (WmiEventCallBack)(IWbemClassObject* pClsObj);

	namespace Util_WMI
	{
		HRESULT InitCom();
		VOID UnInitCom();

		HRESULT ExecWmiQuery(LPCWSTR wstrNamespace,
			LPCWSTR wstrQuery,
			std::vector<std::wstring> vecProps,
			std::vector<std::map<std::wstring, VARIANT>>& vecOutData);

		HRESULT ExecWmiMethod(LPCWSTR wstrNamespace,
			LPCWSTR wstrClass,
			LPCWSTR wstrMethod,
			LPCWSTR wstrObjPath,
			std::map<std::wstring, VARIANT> mapInParams,
			std::map<std::wstring, VARIANT>& mapOutParams);

		HANDLE RegisterWmiEventNotify(LPCWSTR wstrNamespace,
			LPCWSTR wstrQuery,
			WmiEventCallBack* WmiCallbackFunc);

		VOID UnregisterWmiEventNotify(HANDLE hNotify);
	}
}
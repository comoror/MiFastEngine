#include "framework.h"
#include "MiInterfaceHelper.h"
#include "Util_WMI.h"

static SAFEARRAY* MakeArrayParam(std::vector<USHORT>& data_in)
{
	HRESULT hr = S_OK;
	SAFEARRAY* psa = NULL;

	do
	{
		// Create the input parameter.
		SAFEARRAYBOUND rgsabound[1];
		rgsabound[0].lLbound = 0;
		rgsabound[0].cElements = 32;
		psa = SafeArrayCreate(VT_UI1, 1, rgsabound);
		if (psa == NULL) {
			break;
		}

		BYTE* pArray;
		hr = SafeArrayAccessData(psa, (void**)&pArray);
		if (FAILED(hr)) {
			break;
		}
		for (ULONG i = 0; i < 32; i++)
		{
			pArray[i] = 0;
		}

		//set data
		for (int i = 0; i < data_in.size(); i++) {
			pArray[i * 2] = data_in[i] & 0xFF;
			pArray[i * 2 + 1] = (data_in[i] >> 8) & 0xFF;
		}

		hr = SafeArrayUnaccessData(psa);
		if (FAILED(hr)) {
			break;
		}
	} while (FALSE);

	if (FAILED(hr))
	{
		if (psa != NULL)
		{
			SafeArrayDestroy(psa);
			psa = NULL;
		}
	}

	return psa;
}

HRESULT MiInterfaceHelper::Init()
{
	return xsdk::Util_WMI::InitCom();
}

VOID MiInterfaceHelper::UnInit()
{
	xsdk::Util_WMI::UnInitCom();
}

HRESULT MiInterfaceHelper::ExecCmd(std::vector<USHORT>& InData, std::vector<USHORT>& OutData)
{
	HRESULT hr = S_OK;
	SAFEARRAY* psa = MakeArrayParam(InData);

	if (psa == NULL)
	{
		return E_FAIL;
	}
	VARIANT v;
	VariantInit(&v);

	v.vt = VT_ARRAY | VT_UI1;
	v.parray = psa;

	std::map<std::wstring, VARIANT> mapMiInParams;
	std::map<std::wstring, VARIANT> mapMiOutParams;

	mapMiInParams[L"InData"] = v;

	//execute a WMI method
	hr = xsdk::Util_WMI::ExecWmiMethod(L"ROOT\\WMI",
		L"MICommonInterface",
		L"MiInterface",
		L"MICommonInterface.InstanceName='ACPI\\PNP0C14\\MIFS_0'",
		mapMiInParams,
		mapMiOutParams);

	SafeArrayDestroy(psa);
	psa = NULL;

	if (FAILED(hr)) {
		LOG_ERROR("Failed to execute method, hr = %08X", hr);
		return hr;
	}
	//get output parameters
	for (auto& it : mapMiOutParams)
	{
		if (it.first == L"OutData")
		{
			VARIANT var = it.second;

			//show result as array
			if (var.vt == (VT_UI1 | VT_ARRAY))
			{
				SAFEARRAY* psaResult = var.parray;
				BYTE* pArrayResult;
				hr = SafeArrayAccessData(psaResult, (void**)&pArrayResult);
				if (FAILED(hr))
				{
					LOG_ERROR("Failed to access SafeArray");
					return hr;
				}

				for (ULONG i = 0; i < psaResult->rgsabound[0].cElements; i+=2)
				{
					USHORT usData = pArrayResult[i] | (pArrayResult[i + 1] << 8);
					OutData.push_back(usData);
				}

				hr = SafeArrayUnaccessData(psaResult);
				if (FAILED(hr)) 
				{
					LOG_ERROR("Failed to unaccess SafeArray");
					return hr;
				}

				return S_OK;
			}
			else
			{
				return E_FAIL;
			}
		}
	}

	return E_FAIL;
}

HIDEventCallBack g_Callback_Event20 = NULL;

HANDLE MiInterfaceHelper::RegisterEVENT20(HIDEventCallBack callback)
{
	HANDLE hEventNotify = NULL;
	g_Callback_Event20 = callback;
	
	hEventNotify = xsdk::Util_WMI::RegisterWmiEventNotify(L"root\\WMI",
		L"SELECT * FROM HID_EVENT20",
		[](IWbemClassObject* pObj) {
			HRESULT hr = S_OK;

			//VARIANT vtInstanceObject = { 0 };
			//if (FAILED(pObj->Get(_bstr_t("TargetInstance"), 0, &vtInstanceObject, NULL, NULL)))
			//{
			//	return;
			//}

			CComPtr<IWbemClassObject> pTargetInstance = (IWbemClassObject*)pObj;
			if (pTargetInstance == NULL)
			{
				return;
			}

			VARIANT name;
			//init name
			VariantInit(&name);
			if (FAILED(pTargetInstance->Get(_bstr_t(L"InstanceName"), 0, &name, 0, 0)))
			{
				return;
			}

			VARIANT data;
			//init processid
			VariantInit(&data);
			if (FAILED(pTargetInstance->Get(_bstr_t(L"EventDetail"), 0, &data, 0, 0)))
			{
				return;
			}

			std::wstring instanceName(name.bstrVal);

			if (data.vt == (VT_UI1 | VT_ARRAY)) {
				SAFEARRAY* psaResult = data.parray;
				BYTE* pArrayResult;
				hr = SafeArrayAccessData(psaResult, (void**)&pArrayResult);
				if (FAILED(hr)) {
					wprintf(L"Failed to access SafeArray");
					return;
				}

				std::vector<BYTE> vecData;
				for (ULONG i = 0; i < psaResult->rgsabound[0].cElements; i++) {
					wprintf(L"%02X ", pArrayResult[i]);
					vecData.push_back(pArrayResult[i]);
				}

				if (g_Callback_Event20)
				{
					g_Callback_Event20(vecData);
				}

				hr = SafeArrayUnaccessData(psaResult);
				if (FAILED(hr)) {
					wprintf(L"Failed to unaccess SafeArray");
					return;
				}
			}

		});

	return hEventNotify;
}

VOID MiInterfaceHelper::UnRegisterEVENT20(HANDLE hEventNotify)
{
	if (hEventNotify)
	{
		xsdk::Util_WMI::UnregisterWmiEventNotify(hEventNotify);
	}
}


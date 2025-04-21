#include "pch.h"
#include "Util_WMI.h"

#define CHECKHR(x) \
    if ( FAILED((x))) break; \

#define CHECKWMIHR(x) \
    if ( (x) != WBEM_S_NO_ERROR ) break; \

using namespace xsdk;

HRESULT Util_WMI::InitCom()
{
	HRESULT hr = S_OK;

	hr = CoInitializeEx(0, COINIT_MULTITHREADED);
	if (FAILED(hr))
		return hr;

	hr = CoInitializeSecurity(
		NULL,
		-1,                          // COM authentication
		NULL,                        // Authentication services
		NULL,                        // Reserved
		RPC_C_AUTHN_LEVEL_DEFAULT,   // Default authentication 
		RPC_C_IMP_LEVEL_IMPERSONATE, // Default Impersonation  
		NULL,                        // Authentication info
		EOAC_NONE,                   // Additional capabilities 
		NULL                         // Reserved
	);
	if (RPC_E_TOO_LATE == hr)
	{
		//CoInitializeSecurity has already been called
		//同一线程调用了两个Wrapper，会造成重复调用CoInitializeSecurity，返回RPC_E_TOO_LATE
	}
	else
	{
		if (FAILED(hr))
		{
			CoUninitialize();
			return hr;
		}
	}

	return hr;
}

VOID xsdk::Util_WMI::UnInitCom()
{
	CoUninitialize();
}

static HRESULT InitWmiService(LPCWSTR wstrNamespace, CComPtr<IWbemLocator>& pLoc, CComPtr<IWbemServices>& pSvc)
{
	HRESULT hres = S_OK;

	do
	{
		hres = CoCreateInstance(
			CLSID_WbemLocator,
			0,
			CLSCTX_INPROC_SERVER,
			IID_IWbemLocator, (LPVOID*)&pLoc);
		CHECKHR(hres);

		hres = pLoc->ConnectServer(
			_bstr_t(wstrNamespace),
			NULL,
			NULL,
			NULL,
			WBEM_FLAG_CONNECT_USE_MAX_WAIT,  //The ConnectServer call returns in 2 minutes or less. 
			NULL,
			NULL,
			&pSvc);
		CHECKWMIHR(hres);

		hres = CoSetProxyBlanket(
			pSvc,
			RPC_C_AUTHN_WINNT,
			RPC_C_AUTHZ_NONE,
			NULL,
			RPC_C_AUTHN_LEVEL_CALL,
			RPC_C_IMP_LEVEL_IMPERSONATE,
			NULL,
			EOAC_NONE
		);
		CHECKHR(hres);
	} while (FALSE);

	return hres;
}

HRESULT Util_WMI::ExecWmiQuery(LPCWSTR wstrNamespace, 
	LPCWSTR wstrQuery,
	std::vector<std::wstring> vecProps,
	std::vector<std::map<std::wstring, VARIANT>>& vecOutData)
{
	HRESULT hres;

	do
	{
		CComPtr<IWbemLocator> pLoc;
		CComPtr<IWbemServices> pSvc;

		hres = InitWmiService(wstrNamespace, pLoc, pSvc);
		CHECKWMIHR(hres);

		CComPtr<IEnumWbemClassObject> pEnumerator;
		hres = pSvc->ExecQuery(
			bstr_t(L"WQL"),
			bstr_t(wstrQuery),
			WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
			NULL,
			&pEnumerator);
		CHECKWMIHR(hres);

		while (pEnumerator)
		{
			ULONG uReturn = 0;
			CComPtr<IWbemClassObject> pclsObj;
			hres = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
			if (0 == uReturn)
			{
				break;
			}

			std::map<std::wstring, VARIANT> mapData;
			for (const auto& it : vecProps)
			{
				VARIANT vtProp;
				VariantInit(&vtProp);

				hres = pclsObj->Get(bstr_t(it.c_str()), 0, &vtProp, 0, 0);
				if (FAILED(hres))
				{
					VariantClear(&vtProp);
					continue;
				}

				mapData[it] = vtProp;
			}

			vecOutData.push_back(mapData);
		}
	} while (FALSE);

	return hres;
}

HRESULT Util_WMI::ExecWmiMethod(LPCWSTR wstrNamespace, 
	LPCWSTR wstrClass,
	LPCWSTR wstrMethod,
	LPCWSTR wstrObjPath,
	std::map<std::wstring, VARIANT> mapInParams,
	std::map<std::wstring, VARIANT>& mapOutParams)
{
	HRESULT hres;

	do
	{
		CComPtr<IWbemLocator> pLoc;
		CComPtr<IWbemServices> pSvc;

		hres = InitWmiService(wstrNamespace, pLoc, pSvc);
		CHECKWMIHR(hres);

		CComPtr<IWbemClassObject> pClass;
		hres = pSvc->GetObject(
			_bstr_t(wstrClass),
			0,
			NULL,
			&pClass,
			NULL);
		CHECKWMIHR(hres);

		CComPtr<IWbemClassObject> pInParamsDefinition;
		hres = pClass->GetMethod(
			_bstr_t(wstrMethod),
			0,
			&pInParamsDefinition,
			NULL);
		CHECKWMIHR(hres);

		CComPtr<IWbemClassObject> pClassInstance;
		hres = pInParamsDefinition->SpawnInstance(0, &pClassInstance);
		CHECKWMIHR(hres);

		for (auto it = mapInParams.begin(); it != mapInParams.end(); it++)
		{
			hres = pClassInstance->Put(
				bstr_t(it->first.c_str()),
				0,
				&it->second,
				0);
			CHECKWMIHR(hres);
		}

		CComPtr<IWbemClassObject> pOutParams;
		if (wcslen(wstrObjPath) == 0)
		{
			hres = pSvc->ExecMethod(
				_bstr_t(wstrClass),
				_bstr_t(wstrMethod),
				0,
				NULL,
				pClassInstance,
				&pOutParams,
				NULL);
		}
		else
		{
			hres = pSvc->ExecMethod(
				_bstr_t(wstrObjPath),
				_bstr_t(wstrMethod),
				0,
				NULL,
				pClassInstance,
				&pOutParams,
				NULL);
		}
		CHECKWMIHR(hres);

		pOutParams->BeginEnumeration(WBEM_FLAG_NONSYSTEM_ONLY);
		while (1)
		{
			BSTR strName = NULL;
			VARIANT vtValue;
			VariantInit(&vtValue);

			hres = pOutParams->Next(0, &strName, &vtValue, NULL, NULL);
			if (hres == WBEM_S_NO_MORE_DATA)
			{
				break;
			}

			mapOutParams[strName] = vtValue;
		}
		pOutParams->EndEnumeration();
	} while (FALSE);

	return hres;
}

class CWmiEventSink : public IWbemObjectSink
{
public:
	CWmiEventSink(WmiEventCallBack* FuncEventCallback) : m_lRef(0), m_WmiCallbackFunc(FuncEventCallback)
	{
		m_hCompleteEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	}
	~CWmiEventSink() = default;

	virtual ULONG STDMETHODCALLTYPE AddRef()
	{
		return InterlockedIncrement(&m_lRef);
	}

	virtual ULONG STDMETHODCALLTYPE Release()
	{
		LONG lRef = InterlockedDecrement(&m_lRef);
		if (lRef == 0)
			delete this;
		return lRef;
	}

	virtual HRESULT	STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv)
	{
		if (riid == IID_IUnknown || riid == IID_IWbemObjectSink)
		{
			*ppv = (IWbemObjectSink*)this;
			AddRef();
			return WBEM_S_NO_ERROR;
		}
		else return E_NOINTERFACE;
	}

	virtual HRESULT STDMETHODCALLTYPE Indicate(
		LONG lObjectCount,
		IWbemClassObject __RPC_FAR* __RPC_FAR* apObjArray
	)
	{
		for (int i = 0; i < lObjectCount; i++)
		{
			if (m_WmiCallbackFunc)
			{
				m_WmiCallbackFunc(apObjArray[i]);
			}
		}

		return WBEM_S_NO_ERROR;
	}

	virtual HRESULT STDMETHODCALLTYPE SetStatus(
		/* [in] */ LONG lFlags,
		/* [in] */ HRESULT hResult,
		/* [in] */ BSTR strParam,
		/* [in] */ IWbemClassObject __RPC_FAR* pObjParam
	)
	{
		if (lFlags == WBEM_STATUS_COMPLETE)
		{
			printf("Call complete. hResult = 0x%X\n", hResult);
			SetEvent(m_hCompleteEvent);
		}
		else if (lFlags == WBEM_STATUS_PROGRESS)
		{
			printf("Call in progress, hResult = 0x%X\n", hResult);
		}

		return WBEM_S_NO_ERROR;
	}

	HANDLE m_hCompleteEvent;

private:
	LONG m_lRef;
	WmiEventCallBack* m_WmiCallbackFunc;
};

struct WmiEventCallBackData
{
	WmiEventCallBackData()
	{
		m_bRegisterOk = FALSE;
		m_hThreadExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	}

	~WmiEventCallBackData()
	{
		CloseHandle(m_hThreadExitEvent);
	}

	HANDLE				m_hThreadExitEvent;
	BOOL				m_bRegisterOk;
	std::thread			m_threadEventMonitor;
};
static std::map<HANDLE, WmiEventCallBackData*> g_mapWmiEventNotify;

HANDLE Util_WMI::RegisterWmiEventNotify(LPCWSTR wstrNamespace,
	LPCWSTR wstrQuery,
	WmiEventCallBack* WmiCallbackFunc)
{
	HANDLE	hEventNotify = NULL;

	hEventNotify = CreateEvent(NULL, TRUE, FALSE, NULL);
	if (hEventNotify == NULL)
	{
		return NULL;
	}

	WmiEventCallBackData* pCallBackData = new WmiEventCallBackData();
	if (pCallBackData == NULL)
	{
		CloseHandle(hEventNotify);
		return NULL;
	}

	pCallBackData->m_threadEventMonitor = std::thread([=] {
		HRESULT hres = S_OK;
		BOOL bStop = FALSE;

		CComPtr<IWbemLocator> pLoc;
		CComPtr<IWbemServices> pSvc;

		hres = InitWmiService(wstrNamespace, pLoc, pSvc);
		if (FAILED(hres))
		{
			SetEvent(pCallBackData->m_hThreadExitEvent);
			return;
		}

		do
		{
			CWmiEventSink* pSink = NULL;
			
			do
			{

				if (hres != S_OK)
				{
					pLoc = NULL;
					pSvc = NULL;
					Sleep(1000);
					printf("Retry StartExecNotificationQuery, hresult = 0x%08x\n", hres);

					hres = InitWmiService(wstrNamespace, pLoc, pSvc);
					CHECKWMIHR(hres);
				}

				CComPtr<IUnsecuredApartment> pUnsecApp;
				hres = CoCreateInstance(CLSID_UnsecuredApartment, NULL,
					CLSCTX_LOCAL_SERVER, IID_IUnsecuredApartment,
					(void**)&pUnsecApp);
				CHECKHR(hres);

				pSink = new CWmiEventSink(WmiCallbackFunc);
				pSink->AddRef();

				CComPtr<IUnknown> pStubUnk;
				hres = pUnsecApp->CreateObjectStub(pSink, &pStubUnk);
				CHECKHR(hres);

				CComPtr<IWbemObjectSink> pStubSink;
				hres = pStubUnk->QueryInterface(IID_IWbemObjectSink,
					(void**)&pStubSink);
				CHECKWMIHR(hres);

				hres = pSvc->ExecNotificationQueryAsync(
					_bstr_t("WQL"),
					_bstr_t(wstrQuery),
					WBEM_FLAG_SEND_STATUS,
					NULL,
					pStubSink);
				CHECKWMIHR(hres);

				pCallBackData->m_bRegisterOk = TRUE;
				SetEvent(pCallBackData->m_hThreadExitEvent);

				HANDLE arrHandles[2] = { hEventNotify, pSink->m_hCompleteEvent };
				DWORD dwResult = WaitForMultipleObjects(2, arrHandles, FALSE, INFINITE);
				if (dwResult == WAIT_OBJECT_0)
				{
					bStop = TRUE;
				}

				hres = pSvc->CancelAsyncCall(pStubSink);
				CHECKWMIHR(hres);
			} while (FALSE);

			if (pSink)
			{
				pSink->Release();
				pSink = NULL;
			}

		} while (!bStop && pCallBackData->m_bRegisterOk);

		SetEvent(pCallBackData->m_hThreadExitEvent);
		});

	g_mapWmiEventNotify[hEventNotify] = pCallBackData;

	WaitForSingleObject(pCallBackData->m_hThreadExitEvent, INFINITE);  //wait for query ok
	if (!pCallBackData->m_bRegisterOk)
	{
		UnregisterWmiEventNotify(hEventNotify);
		hEventNotify = NULL;
	}

	return hEventNotify;
}

VOID Util_WMI::UnregisterWmiEventNotify(HANDLE hEventNotify)
{
	if (hEventNotify)
	{
		SetEvent(hEventNotify);
		CloseHandle(hEventNotify);

		auto it = g_mapWmiEventNotify.find(hEventNotify);
		if (it != g_mapWmiEventNotify.end())
		{
			if(it->second->m_threadEventMonitor.joinable())
				it->second->m_threadEventMonitor.join();

			delete it->second;
			g_mapWmiEventNotify.erase(it);
		}
	}
}

#include "framework.h"
#include "Worker_IPC.h"
#include <Log.h>
#include <Common.h>
#include <xsdk.h>
#include "CDlgIPF.h"
#include "CDlgUIDelay.h"
#include "Util_Fix.h"

static bool g_bConnected = false;
static HANDLE g_hExitEvent = NULL;
static CNamedPipeClient* pPipeClient = NULL;

static std::thread t;

//extern VOID LogOut(const TCHAR* fmt, ...);

VOID OnConnect()
{
    g_bConnected = true;
	LOG_INFO("Connected to the pipe server");

    //LogOut(_T("Connected to the pipe server"));
    ListLogA("COMMON", "Connect to service success.", REC_TYPE_INFO);
}

VOID OnDisconnect()
{
    g_bConnected = false;
	LOG_INFO("Disconnected from the pipe server");
}

VOID OnMessage(MemBuffer* InBuf)
{
    g_bConnected = true;

    void* msg = InBuf->AccessMem();
    size_t msg_len = InBuf->GetCurrentSize();

    IPC_DATA* ipcData = (IPC_DATA*)malloc(msg_len);
    if (!ipcData)
    {
        return;
    }
    memcpy(ipcData, msg, msg_len);

    LOG_DEBUG("ipcData Type: %d", ipcData->header.dataType);

    std::thread([ipcData]() {
        std::string strData = xsdk::util_string::wstring2string(xsdk::util_string::utf8string2wstring(ipcData->Data));

        if (ipcData->header.dataType == IPC_DATA_TYPE::Common)
        {
            LOG_DEBUG("Common: %s", ipcData->Data);
            //LogOut(_T("Common: %hs"), ipcData->Data);
            ListLogA("Common", (char*)strData.c_str(), REC_TYPE_INFO);
        }
        else if (ipcData->header.dataType == IPC_DATA_TYPE::Toast)
        {
            LOG_DEBUG("Toast: %s", ipcData->Data);
            //LogOut(_T("Toast: %hs"), ipcData->Data);
            ListLogA("Toast", (char*)strData.c_str(), REC_TYPE_WARNING);
        }
        else if (ipcData->header.dataType == IPC_DATA_TYPE::UI_DELAY)
        {
            LOG_DEBUG("UI_DELAY: %s", ipcData->Data);
            //LogOut(_T("UI_DELAY: %hs"), ipcData->Data);
            //ListLogA("UI_DELAY", strData.c_str(), REC_TYPE_INFO);
            CDlgUIDelay::AddData(ipcData->Data);
        }
        else if (ipcData->header.dataType == IPC_DATA_TYPE::IPF_DATA)
        {
            //LOG_DEBUG("IPF_DATA: %s", ipcData->Data);

            CDlgIPF::AddData(ipcData->Data);
        }
        else if (ipcData->header.dataType == IPC_DATA_TYPE::Fix)
        {
            LOG_INFO("IPF_DATA: %s", ipcData->Data);

            auto jsonData = nlohmann::json::parse(ipcData->Data);
            int fix_id = jsonData["fix_id"];

            ListLogA("Fix", "ÐÞ¸´¿ªÊ¼...", REC_TYPE_INFO);
            if (Util_Fix::Fix(fix_id))
            {
                ListLogA("Fix", "ÐÞ¸´Ê§°Ü£¡", REC_TYPE_ERROR);
            }
            else
            {
                ListLogA("Fix", "ÐÞ¸´³É¹¦£¡", REC_TYPE_INFO);
            }

        }
        else  if (ipcData->header.dataType == IPC_DATA_TYPE::Reply)
        {
            LOG_INFO("Reply: %s", ipcData->Data);
        }

        free(ipcData);
        }).detach();
}

//restart pipe client
static int threadConnect()
{
    DWORD dwRet = 0;
    pPipeClient = new CNamedPipeClient();
    DWORD dwErr = pPipeClient->Connect(IPC_PIPE_NAME, OnMessage, OnConnect, OnDisconnect);
    if (dwErr != 0)
    {
        LOG_ERROR("Failed to connect to the pipe server, error code: %d", dwErr);
        //LogOut(_T("Failed to connect to the pipe server, error code: %d", dwErr));

        ListLogA("COMMON", "Connect to service failed.", REC_TYPE_ERROR);
    }
    else
    {
        g_bConnected = true;
        LOG_INFO("Connected to the pipe server");
    }

    while (true)
    {
        dwRet = WaitForSingleObject(g_hExitEvent, 1000);
        if (dwRet == WAIT_TIMEOUT)  
        {
            if (!g_bConnected)
            {
                if (pPipeClient)
                {
                    //disconnect from the pipe server
                    pPipeClient->Disconnect();

                    delete pPipeClient;
                    pPipeClient = NULL;
                }

                pPipeClient = new CNamedPipeClient();

                //reconnect to the pipe server
                dwErr = pPipeClient->Connect(IPC_PIPE_NAME, OnMessage, OnConnect, OnDisconnect);
                if (dwErr != 0)
                {
                    LOG_ERROR("Failed to connect to the pipe server, error code: %d", dwErr);
                    ListLogA("COMMON", "Connect to service failed.", REC_TYPE_ERROR);
                }
                else
                {
                    g_bConnected = true;
                    LOG_INFO("Connected to the pipe server");
                }
            }
        }
        else
        {
            break;
        }
    }

    if (pPipeClient)
    {
        //disconnect from the pipe server
        pPipeClient->Disconnect();

        delete pPipeClient;
        pPipeClient = NULL;
    }

    return 0;
}

int Worker_IPC::StartClient()
{
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    t = std::thread(threadConnect);

    return 0;
}

void Worker_IPC::StopClient()
{
    if (g_hExitEvent)
    {
        SetEvent(g_hExitEvent);
        if (t.joinable())
        {
            t.join();
        }
    }
}

void Worker_IPC::SendMsg(void* msg, size_t msg_size)
{
    void* msg_send = malloc(msg_size);
    if (!msg_send)
    {
        return;
    }
    memcpy(msg_send, msg, msg_size);

    std::thread([msg_send, msg_size]() {
        if (pPipeClient)
        {
            pPipeClient->SendData(msg_send, msg_size);
        }
        free(msg_send);
        }).detach();
}

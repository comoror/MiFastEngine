#include "Worker_IPC.h"
#include "Log.h"
#include "../MiFastEngineService/Common.h"
#include <xsdk.h>

static 	CNamedPipeClient* pPipeClient = NULL;

extern VOID ListInfoAdd(const char* event, const char* desc, const char* type);

VOID OnConnect()
{
	LOG_INFO("Connected to the pipe server");
    ListInfoAdd("COMMON", "Connect to service success.", "信息");
}

VOID OnDisconnect()
{
	LOG_INFO("Disconnected from the pipe server");
}

VOID OnMessage(MemBuffer* InBuf)
{
    char* msg = (char*)InBuf->AccessMem();

    IPC_DATA* ipcData = (IPC_DATA*)msg;

    if (ipcData->header.dataType == IPC_DATA_TYPE::COMMON)
    {
        LOG_INFO("COMMON: %s", ipcData->Data);
        ListInfoAdd("COMMON", ipcData->Data, "信息");
    }
    else if (ipcData->header.dataType == IPC_DATA_TYPE::UI_DELAY)
    {
        LOG_INFO("UI_DELAY: %s", ipcData->Data);
        ListInfoAdd("UI_DELAY", ipcData->Data, "警告");
    }
    else if (ipcData->header.dataType == IPC_DATA_TYPE::IPF_DATA)
    {
        LOG_INFO("IPF_DATA: %s", ipcData->Data);
        ListInfoAdd("IPF_DATA", ipcData->Data, "信息");
    }
}


int Worker_IPC::StartClient()
{
	pPipeClient = new CNamedPipeClient();

	//connect to the pipe server
	DWORD dwErr = pPipeClient->Connect(IPC_PIPE_NAME, OnMessage, OnConnect, OnDisconnect);
	if (dwErr != 0)
	{
		LOG_ERROR("Failed to connect to the pipe server, error code: %d", dwErr);
        ListInfoAdd("COMMON", "Connect to service failed.", "错误");
		return -1;
	}
    else
    {
        LOG_INFO("Connected to the pipe server");
    }

    return 0;
}

void Worker_IPC::StopClient()
{
	//disconnect from the pipe server
	pPipeClient->Disconnect();

	delete pPipeClient;
}

void Worker_IPC::SendMsg(void* msg, size_t msg_size)
{
    if (pPipeClient)
    {
        pPipeClient->SendData(msg, msg_size);
    }
}

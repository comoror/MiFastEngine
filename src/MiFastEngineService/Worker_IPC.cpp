#include "Worker_IPC.h"
#include "Log.h"
#include "Common.h"
#include <thread>
#include <xsdk.h>
#include <nlohmann/json.hpp>

bool g_bIsFullScreen = false;
DWORD g_dwCurrentPid = 0;

std::thread ipc_server_thread;

CNamedPipeServer* g_pPipeServer = NULL;
std::vector<DWORD> g_vecPipeInstances;

static VOID OnConnected(DWORD pipeIndex)
{
	printf("Client connected: %d\n", pipeIndex);

	//add the pipe index to the vector
	g_vecPipeInstances.push_back(pipeIndex);
}

static VOID OnDisconnected(DWORD pipeIndex)
{
	printf("Client disconnected: %d\n", pipeIndex);

	//remove the pipe index from the vector
	g_vecPipeInstances.erase(std::remove(g_vecPipeInstances.begin(), g_vecPipeInstances.end(), pipeIndex), g_vecPipeInstances.end());
}

//callback function to process the message from the client
static VOID OnPipeMessage(DWORD pipeIndex, MemBuffer* rqstBuf, MemBuffer* rspBuf)
{
	char* msg = (char*)rqstBuf->AccessMem();

	IPC_DATA* ipcData = (IPC_DATA*)msg;
	std::string strJsonUtf8 = ipcData->Data;
	std::string strJsonAnsi = xsdk::util_string::wstring2string(xsdk::util_string::utf8string2wstring(strJsonUtf8));

	//print the message from the client
	LOG_INFO("Client %d msg: %s\n", pipeIndex, (char*)strJsonAnsi.c_str());
	if (ipcData->header.dataType == IPC_DATA_TYPE::Foreground_Wnd)
	{
		auto jsonData = nlohmann::json::parse(strJsonUtf8);
		g_dwCurrentPid = jsonData["process_id"];

		IPC_DATA* ipcDataBroadcast = (IPC_DATA*)malloc(sizeof(IPC_DATA));
		memcpy(ipcDataBroadcast, ipcData, sizeof(IPC_DATA));
		std::thread([ipcDataBroadcast]() {
			Worker_IPC::BroadcastMsg(ipcDataBroadcast, sizeof(IPC_DATA));
			}).detach();
	}
	else if (ipcData->header.dataType == IPC_DATA_TYPE::Full_Screen)
	{
		auto jsonData = nlohmann::json::parse(strJsonUtf8);
		g_bIsFullScreen = jsonData["is_fullscreen"];
	
		IPC_DATA* ipcDataBroadcast = (IPC_DATA*)malloc(sizeof(IPC_DATA));
		memcpy(ipcDataBroadcast, ipcData, sizeof(IPC_DATA));
		std::thread([ipcDataBroadcast]() {
			Worker_IPC::BroadcastMsg(ipcDataBroadcast, sizeof(IPC_DATA));
			}).detach();
	}

	nlohmann::json root;
	root["pipe_index"] = pipeIndex;
	std::string strJson = root.dump();

	IPC_DATA ipcReplay = { 0 };
	ipcReplay.header.dataType = IPC_DATA_TYPE::Reply;
	ipcReplay.header.dataLen = strJson.length();
	memcpy(ipcReplay.Data, strJson.c_str(), strJson.length());

	rspBuf->AddItem((LPVOID)&ipcReplay, sizeof(IPC_DATA));
}

void Worker_IPC::StartServer()
{
	g_pPipeServer = new CNamedPipeServer(IPC_PIPE_NAME,
		OnPipeMessage,
		OnConnected,
		OnDisconnected);

	//start a thread to run the pipe server
	ipc_server_thread = std::thread([=]() {
		g_pPipeServer->Run();
		});
}

void Worker_IPC::StopServer()
{
	//stop the pipe server
	g_pPipeServer->Stop();

	//wait for the thread to finish
	if (ipc_server_thread.joinable())
		ipc_server_thread.join();

	delete g_pPipeServer;

}

void Worker_IPC::BroadcastMsg(void* msg, size_t msg_size)
{   
	//broadcast the message to all connected clients
    g_pPipeServer->BroadcastData(msg, msg_size);
}

#include "Worker_IPC.h"
#include "Common.h"
#include <thread>
#include <xsdk.h>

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
	//print the message from the client
	printf("Received message from client %d: %s\n", pipeIndex, (char*)rqstBuf->AccessMem());

	//just echo the message back to the client
	char msg[256] = { 0 };
	sprintf_s(msg, "Replay from server, %s", (char*)rqstBuf->AccessMem());
	rspBuf->AddItem((LPVOID)msg, strlen(msg) + 1);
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

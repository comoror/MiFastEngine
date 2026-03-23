#include "pch.h"
#include "IPCWrapper.h"
#include "..\IPC\IPC.h"

using namespace IPCWrapper;

static char* String2CharPtr(String^ str)
{
    pin_ptr<const wchar_t> wch = PtrToStringChars(str);

    // Conversion to char* :
    // Can just convert wchar_t* to char* using one of the
    // conversion functions such as:
    // WideCharToMultiByte()
    // wcstombs_s()
    // ... etc
    size_t convertedChars = 0;
    size_t  sizeInBytes = ((wcslen(wch) + 1) * 2);
    errno_t err = 0;
    char* ch = (char*)malloc(sizeInBytes);

    err = wcstombs_s(&convertedChars,
        ch, sizeInBytes,
        wch, sizeInBytes);
    if (err != 0)
        return nullptr;

    return ch;
}

void ConnectCallback() {
    if (IPCClient::onConnect != nullptr) {
        IPCClient::onConnect();
    }
}

void DisconnectCallback() {
    if (IPCClient::onDisconnect != nullptr) {
        IPCClient::onDisconnect();
    }
}

void MessageCallback(void* msg, size_t msg_size) {
    if (IPCClient::onMessage != nullptr) {
        System::IntPtr ptr(msg);
        IPCClient::onMessage(ptr, msg_size);
    }
}

int IPCClient::Start(String^ pipe_name, unsigned short client_id) {
    void* pClient = nullptr;

    // Call the unmanaged function here
    char* szPipeName = String2CharPtr(pipe_name);
    if (szPipeName != nullptr)
    {
        pClient = ipc_client_start(szPipeName, client_id, MessageCallback, ConnectCallback, DisconnectCallback);
        free(szPipeName);
    }
    if (pClient != nullptr)
    {
        mClient = pClient;
        mClientId = client_id;
        return 0;
    }

    return -1;
}

void IPCClient::Stop() {
    // Call the unmanaged function here
    ipc_client_stop(mClient);
}

int IPCClient::Send(unsigned short dstID, unsigned short msgType, System::IntPtr data, unsigned short data_len) {
    // Call the unmanaged function here
    return ipc_client_send(mClient, mClientId, dstID, msgType, data.ToPointer(), data_len);
}

int IPCClient::Broadcast(unsigned short msgType, System::IntPtr data, unsigned short data_len) {
    // Call the unmanaged function here
    return ipc_client_broadcast(mClient, mClientId, msgType, data.ToPointer(), data_len);
}

int IPCClient::RegisterMsg(unsigned short msgType) {
    // Call the unmanaged function here
    return ipc_client_register_msg(mClient, msgType);
}

int IPCBroker::Start(String^ pipe_name)
{
    void* pServerBroker = nullptr;

    char* szPipeName = String2CharPtr(pipe_name);
    if (szPipeName != nullptr)
    {
        pServerBroker = ipc_broker_start(szPipeName);
        free(szPipeName);
    }
    if (pServerBroker != nullptr)
    {
        mServerBroker = pServerBroker;
        return 0;
    }
    return -1;
}

int IPCWrapper::IPCBroker::StartAsync(String^ pipe_name)
{
    void* pServerBroker = nullptr;
    char* szPipeName = String2CharPtr(pipe_name);
    if (szPipeName != nullptr)
    {
        pServerBroker = ipc_broker_start_async(szPipeName);
        free(szPipeName);
    }
    if (pServerBroker != nullptr)
    {
        mServerBroker = pServerBroker;
        return 0;
    }
    return -1;
}

void IPCBroker::Stop()
{
    if (mServerBroker != nullptr)
        ipc_broker_stop(mServerBroker);
}
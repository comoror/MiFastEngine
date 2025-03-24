#pragma once
namespace Worker_IPC
{
    void StartServer();
    void StopServer();
    void BroadcastMsg(void* msg, size_t msg_size);
};


#pragma once
namespace Worker_IPC
{
    int  StartClient();
    void StopClient();
    void SendMsg(void* msg, size_t msg_size);
};


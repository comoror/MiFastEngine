#pragma once
// compile with: /clr /LD
#include <windows.h>
#include <vcclr.h>
#using <System.dll>

using namespace System;

namespace IPCWrapper {
    public delegate void ConnectHandler();
    public delegate void DisconnectHandler();
    public delegate void MessageHandler(System::IntPtr data, size_t data_size);

    public ref class IPCClient {

    public:
        static ConnectHandler^ onConnect;
        static DisconnectHandler^ onDisconnect;
        static MessageHandler^ onMessage;

    public:
        int Start(String^ pipe_name, unsigned short client_id);
        void Stop();
        int Send(unsigned short dstID, unsigned short msgType, System::IntPtr data, unsigned short data_len);
        int Broadcast(unsigned short msgType, System::IntPtr data, unsigned short data_len);
        int RegisterMsg(unsigned short msgType);

    private:
        void* mClient = nullptr;
        unsigned short mClientId = 0;
    };

    public ref class IPCBroker {

    public:
        int Start(String^ pipe_name);
        int StartAsync(String^ pipe_name);
        void Stop();

    private:
        void* mServerBroker = nullptr;
    };
}


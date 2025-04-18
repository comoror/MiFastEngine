#pragma once

#include <windows.h>

//进程间通信数据定义
#define IPC_PIPE_NAME TEXT("\\\\.\\pipe\\MiFastEngine")

#define MAX_PIPE_BUFFER_SIZE 4096

typedef struct _IPC_DATA {
    struct  {
        int     dataType;
        int     dataLen;
    } header;
    char        Data[MAX_PIPE_BUFFER_SIZE - 8];
} IPC_DATA, * PIPC_DATA;

enum IPC_DATA_TYPE {
    UNKNOWN = 0,
    COMMON = 1,
    UI_DELAY = 2,
    IPF_DATA = 3,
};

enum class MFE_warning : int
{
    common_warning = 0,
    cpu_high_temprature,
    cpu_low_pl1,
    cpu_low_freqence,
    zombie_handle,
    memory_high_usage,
};
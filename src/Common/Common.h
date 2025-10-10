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
    Common = 0,
    Toast = 1,
    UI_DELAY = 2,
    IPF_DATA = 3,
    Fix = 4,
    Full_Screen = 100,
    Foreground_Wnd,
    POWER_EVENT,
    Reply = 200,
};

enum class MFE_warning : int
{
    common_warning = 0,
    cpu_high_temprature,
    cpu_low_pl1,
    cpu_low_freqence,
    zombie_handle,
    memory_high_usage,
    explorer_hang,
    explorer_crash,
    power_scheme,
    cpu_high_usage,
    wallpaper_missing,
    c_diskspace_low,
    ac_powermode_error,
};
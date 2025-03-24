#pragma once

#define MAX_FLTPATH			    512	//NT路径最大字符数
#define MINI_PORT_NAME          L"\\MiFastEngine1095"

typedef enum _MINI_CMDTYPE {
    CMD_START_CAPTURE = 0,	//开始捕获
    CMD_STOP_CAPTURE,		//停止捕获
    CMD_QUERY_CAPTURE,		//查询捕获状态
    CMD_SET_FILTER,			//设置过滤
} MINI_CMDTYPE;

typedef enum _MINI_SUBCMD {
	CAPTURE_ADD = 0,	//添加
	CAPTURE_DEL,		//删除
	CAPTURE_CLEAR,
	CAPTURE_LIST
} MINI_SUBCMD;

typedef struct _MINI_RECV_MSG {
	MINI_CMDTYPE	Cmd;				//命令类型
	MINI_SUBCMD 	SubCmd;				//命令操作
	WCHAR			Info[MAX_FLTPATH];	//命令参数
}MINI_RECV_MSG, * PMINI_RECV_MSG;

typedef enum _MI_EVENT_TYPE {
	EVENT_BIG_FILE = 0,		//大文件
	EVENT_EXE_START,		//进程启动
	EVENT_EXE_EXIT,			//进程退出
} MI_EVENT_TYPE;

typedef struct _MINI_SEND_MSG {
	MI_EVENT_TYPE	nType;		//0：创建    1：复制   2：剪切  3：重命名  4：删除到回收站  5：直接删除
	LONGLONG		evntTime;
	LONGLONG		fileSize;
	WCHAR			fileName[MAX_FLTPATH];
}MINI_SEND_MSG, * PMINI_SEND_MSG;

typedef struct _MINI_REPLY_MSG {
	BOOLEAN		bRet;
}MINI_REPLY_MSG, * PMINI_REPLY_MSG;
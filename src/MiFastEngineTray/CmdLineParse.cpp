#include "framework.h"
#include "CmdLineParse.h"
#include "Util_Fix.h"

DWORD CmdLine::Parse(LPTSTR lpCmdLine)
{
    // 解析命令行参数，分割参数
    TCHAR* next_token = NULL;
    TCHAR* token = NULL;

    token = _tcstok_s(lpCmdLine, L" ", &next_token);
    if (_tcsicmp(token, _T("fix")) == 0)
    {
        TCHAR* eventID = _tcstok_s(NULL, L" ", &next_token);
        // 处理 eventID
        if (eventID != NULL)
        {
            // 转换成整数
            int iEventID = _tcstol(eventID, NULL, 10);
            LOG_INFO("Fixing event ID: %d", iEventID);

            return Util_Fix::Fix(iEventID);
        }
        else
        {
            LOG_ERROR("Error: No event ID provided.");
            return -2; // 错误：没有提供 eventID
        }
    }
    else
    {
        LOG_ERROR("Error: Unknown command.");
        return -1; // 错误：未知命令
    }

    return 0;
}

#include "framework.h"
#include <mutex>

extern bool g_bExiting;
extern HWND listview1;

static int g_listIndex = 0;
static std::mutex g_lstMtx;

static VOID ListLog(std::wstring wstrTime, std::wstring wstrEvent, std::wstring wstrContent, int type)
{
    std::thread([move_wstrTime = std::move(wstrTime), 
                 move_wstrEvent = std::move(wstrEvent), 
                 move_wstrContent = std::move(wstrContent),
                 type]() {
        std::lock_guard<std::mutex> lock(g_lstMtx);
        if (g_listIndex >= 1000)
        {
            SendMessage(listview1, LVM_DELETEALLITEMS, 0, 0);
            g_listIndex = 0;
        }
        WCHAR szIndex[64] = { 0 };
        swprintf_s(szIndex, L"%d", g_listIndex);

        WCHAR szType[10] = { 0 };
        _itow_s(type, szType, 10);

        LVITEMW item;
        item.mask = LVIF_TEXT;
        item.iItem = g_listIndex++;
        item.iSubItem = 0;
        item.pszText = szType;
        SendMessage(listview1, LVM_INSERTITEM, 0, (LPARAM)&item);

        item.iSubItem = 1;
        item.pszText = szIndex;
        SendMessage(listview1, LVM_SETITEM, 0, (LPARAM)&item);

        item.iSubItem = 2;
        item.pszText = (LPWSTR)move_wstrTime.c_str();
        SendMessage(listview1, LVM_SETITEM, 0, (LPARAM)&item);

        item.iSubItem = 3;
        item.pszText = (LPWSTR)move_wstrEvent.c_str();
        SendMessage(listview1, LVM_SETITEM, 0, (LPARAM)&item);

        item.iSubItem = 4;
        item.pszText = (LPWSTR)move_wstrContent.c_str();
        SendMessage(listview1, LVM_SETITEM, 0, (LPARAM)&item);

        item.iSubItem = 5;
        switch (type)
        {
        case REC_TYPE_INFO:
            item.pszText = L"信息";
            break;
        case REC_TYPE_WARNING:
            item.pszText = L"警告";
            break;
        case REC_TYPE_ERROR:
            item.pszText = L"错误";
            break;
        default:
            item.pszText = L"未知";
            break;
        }
        SendMessage(listview1, LVM_SETITEM, 0, (LPARAM)&item);

        // Auto-scroll to the last item
        SendMessage(listview1, LVM_ENSUREVISIBLE, g_listIndex - 1, FALSE);

        }).detach();
}

VOID ListLogW(wchar_t* event, wchar_t* desc, int type)
{
    if (g_bExiting)
    {
        return;
    }

    WCHAR szTime[64] = { 0 };
    SYSTEMTIME st;
    GetLocalTime(&st);
    swprintf_s(szTime, L"%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

    std::wstring wstrTime = std::wstring(szTime);
    std::wstring wstrEvent = std::wstring(event);
    std::wstring wstrContent = std::wstring(desc);

    ListLog(wstrTime, wstrEvent, wstrContent, type);
}

VOID ListLogA(char* event, char* desc, int type)
{
    if (g_bExiting)
    {
        return;
    }

    WCHAR szTime[64] = { 0 };
    SYSTEMTIME st;
    GetLocalTime(&st);
    swprintf_s(szTime, L"%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

    std::wstring wstrTime = std::wstring(szTime);
    std::wstring wstrEvent = xsdk::util_string::string2wstring(event);
    std::wstring wstrContent = xsdk::util_string::string2wstring(desc);

    ListLog(wstrTime, wstrEvent, wstrContent, type);
}
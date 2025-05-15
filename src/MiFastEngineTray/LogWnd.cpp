#include "framework.h"
#include <mutex>

extern bool g_bExiting;
extern HWND listview1;

static int g_listIndex = 0;
static std::mutex g_lstMtx;

static VOID ListLog(wchar_t* event, wchar_t* desc, int type)
{
    std::thread([]() {

        }).detach();
}

VOID ListLogA(char* event, char* desc, int type)
{
    if (g_bExiting)
    {
        return;
    }
    std::lock_guard<std::mutex> lock(g_lstMtx);
    if (g_listIndex >= 1000)
    {
        SendMessage(listview1, LVM_DELETEALLITEMS, 0, 0);
        g_listIndex = 0;
    }
    CHAR szIndex[64] = { 0 };
    sprintf_s(szIndex, "%d", g_listIndex);

    CHAR szTime[64] = { 0 };
    SYSTEMTIME st;
    GetLocalTime(&st);
    sprintf_s(szTime, "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

    CHAR szType[10] = { 0 };
    _itoa_s(type, szType, 10);

    LVITEMA item;
    item.mask = LVIF_TEXT;
    item.iItem = g_listIndex++;
    item.iSubItem = 0;
    item.pszText = szType;
    SendMessage(listview1, LVM_INSERTITEMA, 0, (LPARAM)&item);

    item.iSubItem = 1;
    item.pszText = szIndex;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    item.iSubItem = 2;
    item.pszText = szTime;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    item.iSubItem = 3;
    item.pszText = event;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    item.iSubItem = 4;
    item.pszText = desc;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    item.iSubItem = 5;
    switch (type)
    {
    case REC_TYPE_INFO:
        item.pszText = "信息";
        break;
    case REC_TYPE_WARNING:
        item.pszText = "警告";
        break;
    case REC_TYPE_ERROR:
        item.pszText = "错误";
        break;
    default:
        item.pszText = "未知";
        break;
    }
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    // Auto-scroll to the last item
    SendMessage(listview1, LVM_ENSUREVISIBLE, g_listIndex - 1, FALSE);
}

VOID ListLogW(wchar_t* event, wchar_t* desc, int type)
{
    if (g_bExiting)
    {
        return;
    }
    std::lock_guard<std::mutex> lock(g_lstMtx);
    if (g_listIndex >= 1000)
    {
        SendMessage(listview1, LVM_DELETEALLITEMS, 0, 0);
        g_listIndex = 0;
    }
    WCHAR szIndex[64] = { 0 };
    swprintf_s(szIndex, L"%d", g_listIndex);

    WCHAR szTime[64] = { 0 };
    SYSTEMTIME st;
    GetLocalTime(&st);
    swprintf_s(szTime, L"%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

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
    item.pszText = szTime;
    SendMessage(listview1, LVM_SETITEM, 0, (LPARAM)&item);

    item.iSubItem = 3;
    item.pszText = event;
    SendMessage(listview1, LVM_SETITEM, 0, (LPARAM)&item);

    item.iSubItem = 4;
    item.pszText = desc;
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
}

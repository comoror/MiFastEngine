#include "framework.h"
#include "CDlgUIDelay.h"
#include "resource.h"
#include <CommCtrl.h>
#include <stdio.h>
#include <nlohmann/json.hpp>
#include <sstream>
#include <xsdk.h>

static HWND hDlgUIDelay = NULL;
static HWND listUIDelay = NULL;
static int g_listIndex = 0;

extern VOID ShowUIDelayData(std::string process, std::string type, std::string strData);

static VOID ListInfoInit()
{
    LVCOLUMN list1;
    int col = 0;

    //创建列
    list1.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT;//掩码
    list1.fmt = LVCFMT_LEFT;//左对齐
    list1.cx = 100;//列宽
    list1.pszText = TEXT("序号");
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);//创建列
    list1.pszText = TEXT("时间");
    list1.cx = 300;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("Time");
    list1.cx = 300;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("PID");
    list1.cx = 100;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("Type");
    list1.cx = 200;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("DelayTimeMs/DisplayTimeMs");
    list1.cx = 300;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("CursorType");
    list1.cx = 150;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("TimeSinceInputRemoveMs");
    list1.cx = 300;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("TimeSinceOldestInputMs");
    list1.cx = 300;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("Process");
    list1.cx = 500;
    SendMessage(listUIDelay, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
}

static VOID ListInfoAdd(const char* strCsvData)
{
    if (g_listIndex >= 1000)
    {
        SendMessage(listUIDelay, LVM_DELETEALLITEMS, 0, 0);
        g_listIndex = 0;
    }
    CHAR szIndex[64] = { 0 };
    sprintf_s(szIndex, "%d", g_listIndex);

    //strCsvLog += szTime + "," + strTime + "," + strPid + "," + strName + "," + strDelayMs + "," + strCursorType + ","
    //    + strDelayMs1 + "," + strDelayMs2 + "," + strProcess + "\n";
    // Parse CSV data
    std::vector<std::string> columns;
    std::stringstream ss(strCsvData);
    std::string item;
    
    while (std::getline(ss, item, ',')) {
        columns.push_back(item);
    }

    if (columns.size() < 9) return;

    int delayTimeMs = 0;
    int TimeSinceInputRemoveMs = 0;
    int TimeSinceOldestInputMs = 0;
    std::string strData;

    if (columns[3] == "WaitCursor") {
        delayTimeMs = std::stoi(columns[4]);
        strData += "DisplayTimeMs: " + columns[4];

        if (delayTimeMs > 5000) {
            ShowUIDelayData(columns[8], columns[3], strData);
        }
    }
    else if (columns[3] == "InputProcessDelay" || columns[3] == "ImmersiveInputProcessDelay") {
        TimeSinceInputRemoveMs = std::stoi(columns[6]);
        TimeSinceOldestInputMs = std::stoi(columns[7]);
        strData += "TimeSinceInputRemoveMs: " + columns[6] + ", TimeSinceOldestInputMs: " + columns[7];

        if (TimeSinceInputRemoveMs > 5000 ||
            TimeSinceOldestInputMs > 5000) {
            // Show warning message

            ShowUIDelayData(columns[8], columns[3], strData);
        }
    }
    else if (columns[3] == "MessageCheckDelay" || columns[3] == "ImmersiveMessageCheckDelay") {
        delayTimeMs = std::stoi(columns[4]);
        TimeSinceInputRemoveMs = std::stoi(columns[6]);
        TimeSinceOldestInputMs = std::stoi(columns[7]);
        strData += "DelayTimeMs: " + columns[4] + ", TimeSinceInputRemoveMs: " + 
            columns[6] + ", TimeSinceOldestInputMs: " + columns[7];

        if (delayTimeMs > 5000) {
            ShowUIDelayData(columns[8], columns[3], strData);
        }
    }

    // Insert into list view
    LVITEMA lvItem = {0};
    lvItem.mask = LVIF_TEXT;
    lvItem.iItem = g_listIndex;
    lvItem.iSubItem = 0;
    lvItem.pszText = szIndex;
    SendMessage(listUIDelay, LVM_INSERTITEMA, 0, (LPARAM)&lvItem);

    for (int i = 0; i < columns.size(); i++) {
        lvItem.iSubItem = i + 1;
        lvItem.pszText = const_cast<char*>(columns[i].c_str());
        SendMessage(listUIDelay, LVM_SETITEMTEXTA, g_listIndex, (LPARAM)&lvItem);
    }

    g_listIndex++;


    // Auto-scroll to the last item
    SendMessage(listUIDelay, LVM_ENSUREVISIBLE, g_listIndex - 1, FALSE);
}


static INT_PTR CALLBACK IpfDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        listUIDelay = GetDlgItem(hDlg, IDC_LIST1);
        if (listUIDelay)
        {
            ListView_SetExtendedListViewStyle(listUIDelay, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        }
        ListInfoInit();

        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    case WM_SIZE:
    {
        RECT rc;
        GetClientRect(hDlg, &rc);

        MoveWindow(listUIDelay, 10, 10, rc.right - 20, rc.bottom - 20, TRUE);
        return (INT_PTR)TRUE;
    }
    case WM_CLOSE:
        ShowWindow(hDlg, SW_HIDE);
        return TRUE;
    }
    return (INT_PTR)FALSE;
}

VOID CDlgUIDelay::Init(HINSTANCE hInst, HWND hWnd)
{
    hDlgUIDelay = CreateDialogParam(hInst, MAKEINTRESOURCE(IDD_DIALOG_UIDELAY), hWnd, IpfDlgProc, NULL);
    RECT rc;
    GetWindowRect(hDlgUIDelay, &rc);
    int width = 1200;
    int height = 400;

    // Get DPI scaled screen dimensions
    HDC hdc = GetDC(NULL);
    int dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
    int dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    // Scale window size and position
    width = MulDiv(width, dpiX, 96);
    height = MulDiv(height, dpiY, 96);
    int x = (GetSystemMetricsForDpi(SM_CXSCREEN, dpiX) - width) / 2;
    int y = (GetSystemMetricsForDpi(SM_CYSCREEN, dpiY) - height) / 2;

    MoveWindow(hDlgUIDelay, x, y, width, height, TRUE);

    ShowWindow(hDlgUIDelay, SW_HIDE);
    UpdateWindow(hDlgUIDelay);
}

VOID CDlgUIDelay::ShowDlg(int nCmdShow)
{
    if (hDlgUIDelay)
    {
        ShowWindow(hDlgUIDelay, nCmdShow);
        UpdateWindow(hDlgUIDelay);
    }
}

/*
{
    "Data": {
        "CursorProcessId": "5916",
        "CursorThreadId": "31968",
        "CursorType": "111",
        "DisplayTimeMs": "2515",
        "SessionId": "1"
    },
    "Provider": "Microsoft-Windows-Win32k",
    "TaskName": "WaitCursor",
    "Time": "2025-04-27 05:03:38.069"
}
{
    "Data": {
        "ClassName": "Chrome_MessageWindow",
        "DelayTimeMs": "281",
        "Flags": "线程有输入消息 |线程有可见窗口 |线程有可见窗口 |线程有窗口 ",
        "ImagePath": "C:\\Users\\Bark\\AppData\\Local\\Miwork\\app\\Miwork.exe",
        "MessageId": "1025",
        "TimeSinceInputRemoveMs": "217969",
        "TimeSinceOldestInputMs": "0",
        "TopLevelClassName": "NULL",
        "WParam": "0"
    },
    "Provider": "Microsoft-Windows-Win32k",
    "TaskName": "MessageCheckDelay",
    "Time": "2025-04-27 05:04:06.655"
}
{
    "Data": {
        "ClassName": "HwndWrapper[DefaultDomain;;f681a96f-ba0e-45b9-8983-2025e4f23b5e]",
        "Flags": "线程有输入消息 |线程有可见窗口 |线程有可见窗口 |线程有窗口 |线程有输入消息 |线程具有窗口焦点 |线程是前台线程 ",
        "ImagePath": "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\Common7\\IDE\\devenv.exe",
        "MessageId": "96",
        "TimeSinceInputRemoveMs": "360",
        "TimeSinceOldestInputMs": "235",
        "TopLevelClassName": "HwndWrapper[DefaultDomain;;f681a96f-ba0e-45b9-8983-2025e4f23b5e]",
        "WParam": "0"
    },
    "Provider": "Microsoft-Windows-Win32k",
    "TaskName": "InputProcessDelay",
    "Time": "2025-04-27 05:07:55.215"
}

{
    "Data": {
        "AppUserModelId": "CortanaUI",
        "ClassName": "Internet Explorer_Hidden",
        "DelayTimeMs": "266",
        "Flags": "线程有可见窗口 |线程有可见窗口 |线程有窗口 ",
        "MessageId": "32770",
        "PackageMoniker": "MicrosoftWindows.Client.CBS_1000.26100.48.0_x64__cw5n1h2txyewy",
        "TimeSinceInputRemoveMs": "844",
        "TimeSinceOldestInputMs": "0",
        "TopLevelClassName": "Internet Explorer_Hidden",
        "WParam": "0"
    },
    "Provider": "Microsoft-Windows-Win32k",
    "TaskName": "ImmersiveMessageCheckDelay",
    "Time": "2025-04-27 01:41:49.547"
}
*/
VOID CDlgUIDelay::AddData(const char* strCsvData)
{
    try {
        std::string strData = xsdk::util_string::wstring2string(xsdk::util_string::utf8string2wstring(strCsvData));
        ListInfoAdd(strData.c_str());
    }
    catch (const std::exception& e) {
    }
}

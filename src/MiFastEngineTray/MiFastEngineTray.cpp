// MiFastEngineTray.cpp : 定义应用程序的入口点。
//

#include "framework.h"
#include "MiFastEngineTray.h"
#include <shellapi.h>
#include <wtsapi32.h>
#include <stdio.h>
#include <string>
#include <Common.h>
#include <nlohmann/json.hpp>
#include <powersetting.h>

#include <winrt/Windows.Management.Deployment.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Foundation.Collections.h>

#include "MiInterfaceHelper.h"

#include "Util_UI.h"
#include "Util_Fix.h"
#include "Util_Token.h"

#include "CDlgIPF.h"
#include "CDlgUIDelay.h"
#include "CDlgProcess.h"

#include "Worker_IPC.h"
#include "Worker_CheckHandle.h"
#include "Worker_PerfCounter.h"
#include "Worker_CheckHang.h"
#include "Worker_CheckExplorer.h"
#include "Worker_MonitorWnd.h"
#include "Worker_MonitorPower.h"
#include "Worker_IPF.h"
#include "Worker_Wallpaper.h"
#include "Worker_CheckPowerMode.h"

#define MAX_LOADSTRING 100

#define WM_NOTIFYICON	(WM_USER + 1)
#define WM_EXIT			(WM_USER + 2)

HMENU g_hMenu = NULL;
HWND g_hWnd = NULL;
HWND statusbar;
HWND listview1;

static UINT32 g_uCallbackMsg = 0;
static std::vector<HPOWERNOTIFY> vecNotify;

static HANDLE hEffectivePowerModeNotify = NULL;

bool g_bShowTray = true;
bool g_bExiting = false;
//HWND    hEdit;
HWND    g_hDlg;
RECT    rcDlg;

VOID OnCreate(HWND hWnd);
VOID OnDestroy(HWND hWnd);
VOID OnTimer(HWND hWnd);
// 全局变量:
HINSTANCE hInst;                                // 当前实例
WCHAR szTitle[MAX_LOADSTRING];                  // 标题栏文本
WCHAR szWindowClass[MAX_LOADSTRING];            // 主窗口类名

// 此代码模块中包含的函数的前向声明:
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK    About(HWND, UINT, WPARAM, LPARAM);

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR    lpCmdLine,
                     _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    log_init("MiFastEngineTray", "C:\\ProgramData\\MiFastEngine\\Log\\tray.log", LEVEL_TRACE);

    // 初始化WinRT环境（必须）
    winrt::init_apartment();

    TCHAR szCmdLine[MAX_PATH] = { 0 };
    _tcscpy_s(szCmdLine, lpCmdLine);
    if (_tcslen(szCmdLine) > 0)
    {
        // 解析命令行参数，分割参数
        TCHAR* next_token = NULL;
        TCHAR* token = NULL;

        token = _tcstok_s(lpCmdLine, L" ", &next_token);
        if (_tcsicmp(token, _T("fix")) == 0)     //parse cmdline "fix eventID"
        {
            TCHAR* eventID = _tcstok_s(NULL, L" ", &next_token);
            // 处理 eventID
            if (eventID != NULL)
            {
                // 提升SE_PROF_SINGLE_PROCESS_NAME特权
                if (Util_Token::EnablePrivilege(SE_PROF_SINGLE_PROCESS_NAME, TRUE))
                {
                    LOG_INFO("EnablePrivilege success!");
                }
                else
                {
                    LOG_ERROR("EnablePrivilege failed!");
                }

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
        else if (_tcsicmp(token, _T("hidetray")) == 0)
        {
            g_bShowTray = false;
        }
        else
        {
            LOG_ERROR("Error: Unknown command.");
            return -1; // 错误：未知命令
        }
    }

    // 初始化全局字符串
    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_MIFASTENGINETRAY, szWindowClass, MAX_LOADSTRING);

#ifndef _DEBUG
    //单实例检测
    DWORD dwSessionID = WTSGetActiveConsoleSessionId();
    TCHAR szMutexName[64] = { 0 };
    _stprintf_s(szMutexName, _T("Global\\MiFastEngineTray_%d"), dwSessionID);
    HANDLE hMutex = CreateMutex(NULL, TRUE, szMutexName);
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        //已经有一个实例在运行, 找到窗口并激活
        HWND hPrevWnd = FindWindow(szWindowClass, NULL);
        if (hPrevWnd)
        {
            ShowWindow(hPrevWnd, SW_SHOW);
            //如果是最小化, 还原
            if (IsIconic(hPrevWnd))
            {
                ShowWindow(hPrevWnd, SW_RESTORE);
            }
            SetForegroundWindow(hPrevWnd);
        }

        return 1;
    }
#endif

    // TODO: 在此处放置代码。
    SetProcessDPIAware();

    setlocale(LC_ALL, "");

    LOG_INFO("-------------[MiFastEngineTray]-------------");
    MiInterfaceHelper::Init();

    //判断用户是否有管理员权限
    if (IsUserAnAdmin())
    {
        _tcscat_s(szTitle, _T(" (管理员)"));
    }

    // 提升SE_PROF_SINGLE_PROCESS_NAME特权, Empty Working Set使用
    if (Util_Token::EnablePrivilege(SE_PROF_SINGLE_PROCESS_NAME, TRUE))
    {
        LOG_INFO("EnablePrivilege success!");
    }
    else
    {
        LOG_ERROR("EnablePrivilege failed!");
    }

    // 提升SE_DEBUG_NAME特权
    if (Util_Token::EnablePrivilege(SE_DEBUG_NAME, TRUE))
    {
        LOG_INFO("EnablePrivilege SE_DEBUG_NAME success!");
    }
    else
    {
        LOG_ERROR("EnablePrivilege SE_DEBUG_NAME failed!");
    }

    MyRegisterClass(hInstance);

    // 执行应用程序初始化:
    if (!InitInstance (hInstance, nCmdShow))
    {
        return FALSE;
    }

    HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_MIFASTENGINETRAY));

    MSG msg;

    // 主消息循环:
    while (GetMessage(&msg, nullptr, 0, 0))
    {
        if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    MiInterfaceHelper::UnInit();

    return (int) msg.wParam;
}



//
//  函数: MyRegisterClass()
//
//  目标: 注册窗口类。
//
ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style          = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc    = WndProc;
    wcex.cbClsExtra     = 0;
    wcex.cbWndExtra     = 0;
    wcex.hInstance      = hInstance;
    wcex.hIcon          = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_MIFASTENGINETRAY));
    wcex.hCursor        = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground  = (HBRUSH)(COLOR_WINDOW+1);
    wcex.lpszMenuName   = MAKEINTRESOURCEW(IDC_MIFASTENGINETRAY);
    wcex.lpszClassName  = szWindowClass;
    wcex.hIconSm        = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

    return RegisterClassExW(&wcex);
}

//
//   函数: InitInstance(HINSTANCE, int)
//
//   目标: 保存实例句柄并创建主窗口
//
//   注释:
//
//        在此函数中，我们在全局变量中保存实例句柄并
//        创建和显示主程序窗口。
//
BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
   hInst = hInstance; // 将实例句柄存储在全局变量中

   HWND hWnd = CreateWindowW(szWindowClass, szTitle, WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT, 0, CW_USEDEFAULT, 0, nullptr, nullptr, hInstance, nullptr);

   if (!hWnd)
   {
      return FALSE;
   }

   g_hWnd = hWnd;
   ShowWindow(hWnd, nCmdShow);
   UpdateWindow(hWnd);

   return TRUE;
}

//
//  函数: WndProc(HWND, UINT, WPARAM, LPARAM)
//
//  目标: 处理主窗口的消息。
//
//  WM_COMMAND  - 处理应用程序菜单
//  WM_PAINT    - 绘制主窗口
//  WM_DESTROY  - 发送退出消息并返回
//
//
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == g_uCallbackMsg)
    {
        if (wParam == ABN_FULLSCREENAPP)
        {
            nlohmann::json root;

            if (labs(lParam) == 1)
            {
                LOG_INFO("Enter Full Screen");
                ListLogA("FullScreen", "进入全屏。", REC_TYPE_INFO);
                root["is_fullscreen"] = 1;

            }
            else
            {
                LOG_INFO("Exit Full Screen");
                ListLogA("FullScreen", "退出全屏。", REC_TYPE_INFO);
                root["is_fullscreen"] = 0;
            }
            
            std::string strJson = root.dump();

            IPC_DATA ipcData = { 0 };
            ipcData.header.dataType = IPC_DATA_TYPE::IPF_DATA;
            ipcData.header.dataLen = strJson.length();
            memcpy(ipcData.Data, strJson.c_str(), strJson.length());

            Worker_IPC::SendMsg(&ipcData, sizeof(IPC_DATA));
        }
        return 0;
    }

    switch (message)
    {
    case WM_CREATE:
    {
        RECT rcClient;
        GetClientRect(hWnd, &rcClient);     //获取父窗口矩形

        //获取IDD_DIALOG1的句柄
        g_hDlg = CreateDialog(hInst, MAKEINTRESOURCE(IDD_DIALOG1), hWnd, WndProc);
        //获取对话框的矩形
        GetClientRect(g_hDlg, &rcDlg);
        //UINT dpi = GetDpiForWindow(hDlg);
        //rcDlg.bottom = rcDlg.bottom / (dpi / 96.0);

        //设置界面宽度和位置
        RECT rcDesktop;
        SystemParametersInfo(SPI_GETWORKAREA, 0, &rcDesktop, 0);
        MoveWindow(hWnd, (rcDesktop.right - rcDlg.right + 25) / 2, (rcDesktop.bottom - rcClient.bottom) / 2, rcDlg.right + 25, rcClient.bottom, TRUE);

        //设置对话框位置
        MoveWindow(g_hDlg, 0, 0, rcClient.right, rcDlg.bottom, TRUE);
        ShowWindow(g_hDlg, SW_SHOW);

        ////创建Edit控件
        //hEdit = CreateWindowEx(WS_EX_CLIENTEDGE, _T("EDIT"), _T(""),
        //    WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL,
        //    0, rcDlg.bottom, rcClient.right, rcClient.bottom - rcDlg.bottom, hWnd, NULL, hInst, NULL);

        ////设置窗口函数
        //OldEditWndProc = SetWindowLongPtr(hEdit, GWLP_WNDPROC, (LONG_PTR)EditWindowProc);

        ////设置字体
        //HFONT hFont = CreateFont(30, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        //    OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, _T("Consolas"));
        //SendMessage(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

        statusbar = createStatusBar(hWnd, hInst);
        //listview1 = createListView(hWnd, hInst);

        //创建listview
        listview1 = CreateWindowEx(
            WS_EX_STATICEDGE,
            WC_LISTVIEW/*TEXT("SysListView32")*/,
            NULL,
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_AUTOARRANGE,
            0, rcDlg.bottom, rcClient.right, rcClient.bottom - rcDlg.bottom,
            hWnd,
            (HMENU)ID_LIST_VIEW,
            hInst/*(HINSTANCE)GetWindowLong(hWnd, GWL_HINSTANCE)*/,
            NULL
        );

        ListView_SetExtendedListViewStyle(listview1, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        
        OnCreate(hWnd);
    }
    break;
    case WM_NOTIFYICON:
    {
        switch (lParam)
        {
        case WM_RBUTTONDOWN:
        {
            if (g_hMenu)
            {
                POINT pt;
                GetCursorPos(&pt);
                TrackPopupMenu(g_hMenu, TPM_LEFTALIGN, pt.x, pt.y, 0, hWnd, NULL);
            }
        }
        break;
        case WM_LBUTTONDBLCLK:
        {
            ShowWindow(hWnd, SW_SHOW);
            //bring to front
            SetForegroundWindow(hWnd);
        }
        break;
        }
    }
        break;
    case WM_WTSSESSION_CHANGE:
    {
        if (wParam == WTS_SESSION_LOGON)
        {
            //用户登录
            LOG_INFO("User logon");
            ListLogA("User", "用户登录。", REC_TYPE_INFO);
        }
        else if (wParam == WTS_SESSION_LOGOFF)
        {
            //用户注销
            LOG_INFO("User logoff");
            ListLogA("User", "用户注销。", REC_TYPE_INFO);
        }
        else if (wParam == WTS_SESSION_LOCK)
        {
            //用户锁定
            LOG_INFO("User lock");
            ListLogA("User", "用户锁定。", REC_TYPE_INFO);
        }
        else if (wParam == WTS_SESSION_UNLOCK)
        {
            //用户解锁
            LOG_INFO("User unlock");
            ListLogA("User", "用户解锁。", REC_TYPE_INFO);
        }
        else if (wParam == WTS_REMOTE_CONNECT)
        {
            //远程连接
            LOG_INFO("User remote connect");
            ListLogA("User", "远程连接。", REC_TYPE_INFO);
        }
        else if (wParam == WTS_REMOTE_DISCONNECT)
        {
            //远程断开
            LOG_INFO("User remote disconnect");
            ListLogA("User", "远程断开。", REC_TYPE_INFO);
        }
    }
    break;
    case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            // 分析菜单选择:
            switch (wmId)
            {
            case IDC_BUTTON_FIX_PL1:
                ListLogA("Fix", "正在重置PL1...", REC_TYPE_INFO);
                if (Util_Fix::Fix((int)MFE_warning::cpu_low_pl1))
                {
                    ListLogA("Fix", "重置失败！", REC_TYPE_ERROR);
                }
                else
                {
                    ListLogA("Fix", "重置成功！", REC_TYPE_INFO);
                }
                break;
            case IDC_BUTTON_FIX_MEM:
                ListLogA("Fix", "释放内存中...", REC_TYPE_INFO);
                if (Util_Fix::Fix((int)MFE_warning::memory_high_usage))
                {
                    ListLogA("Fix", "释放失败！", REC_TYPE_ERROR);
                }
                else
                {
                    ListLogA("Fix", "释放成功！", REC_TYPE_INFO);
                }
                break;
            case IDC_BUTTON_SHOW_IPF:
                CDlgIPF::ShowDlg(SW_SHOW);
                break;
            case IDC_BUTTON_SHOW_UIDELAY:
                CDlgUIDelay::ShowDlg(SW_SHOW);
                break;
            case ID_CHECK_HANDLE:
                Worker_CheckHandle::Check();
                break;
            case ID_SHOW_PROC:
                CDlgProcess::ShowDlg(SW_SHOW);
                break;
            case IDM_ABOUT:
                DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
                break;
            case ID_NOTIFY_SHOW:
                ShowWindow(hWnd, SW_SHOW);
                //bring to front
                SetForegroundWindow(hWnd);
                break;
            case ID_NOTIFY_EXIT:
                OnDestroy(hWnd);
                PostQuitMessage(0);
                break;
            case IDM_EXIT:
                DestroyWindow(hWnd);
                break;
            default:
                return DefWindowProc(hWnd, message, wParam, lParam);
            }
        }
        break;
    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            // TODO: 在此处添加使用 hdc 的任何绘图代码...
            EndPaint(hWnd, &ps);
        }
        break;
    case WM_POWERBROADCAST:
    {
        DWORD dwEventID = wParam;
        LPVOID lpEventData = (LPVOID)lParam;
        PowerEventCallback::OnPowerEvent(dwEventID, lpEventData);
    }
        break;
    case WM_NOTIFY:
    {
        int wmId = LOWORD(wParam);
        if (wmId == ID_LIST_VIEW)
        {
            NM_LISTVIEW* pnmv = (NM_LISTVIEW FAR*) lParam;
            LPNMLVCUSTOMDRAW lpNMCustomDraw = NULL;
            //LVCOLUMN col = { 0 };

            switch (pnmv->hdr.code)
            {
            case NM_CUSTOMDRAW:
                lpNMCustomDraw = (LPNMLVCUSTOMDRAW)lParam;

                //   First thing - check the draw stage. If it's the control's prepaint   
                //   stage, then tell Windows we want messages for every item.   
                if (CDDS_PREPAINT == lpNMCustomDraw->nmcd.dwDrawStage)
                {
                    return CDRF_NOTIFYITEMDRAW;
                }
                else if (CDDS_ITEMPREPAINT == lpNMCustomDraw->nmcd.dwDrawStage)
                {
                    TCHAR szText[MAX_PATH] = { 0 };

                    ListView_GetItemText(lpNMCustomDraw->nmcd.hdr.hwndFrom, lpNMCustomDraw->nmcd.dwItemSpec,
                        0, szText, MAX_PATH);

                    int type = _ttoi(szText);
                    if (type == REC_TYPE_ERROR)
                    {
                        //   This is the prepaint stage for an item. Here's where we set the   
                        //   item's text color. Our return value will tell Windows to draw the   
                        //   item itself, but it will use the new color we set here. 
                        lpNMCustomDraw->clrText = RGB(255, 0, 0);
                        lpNMCustomDraw->clrTextBk = RGB(255, 255, 0);

                        //   Tell Windows to paint the control itself.   
                        return CDRF_DODEFAULT;
                    }
                    else if (type == REC_TYPE_WARNING)
                    {
                        //yellow text on blue background
                        lpNMCustomDraw->clrText = RGB(0, 0, 255);
                        lpNMCustomDraw->clrTextBk = RGB(255, 255, 0);
                        return CDRF_DODEFAULT;
                    }

                }
                break;
            default:
                break;
            }
        }
    }
    break;
    case WM_SIZE:
        //MoveWindow(listview1, 0, 0, LOWORD(lParam), HIWORD(lParam) - 40, TRUE);  //不加没有滚动条。。。
        RECT rc;
        GetClientRect(hWnd, &rc);

        MoveWindow(g_hDlg, 0, 0, rc.right, rcDlg.bottom, TRUE);
        MoveWindow(listview1, 0, rcDlg.bottom, rc.right, rc.bottom - rcDlg.bottom - 40, TRUE);
        
        MoveWindow(statusbar, 0, 0, 0, 0, TRUE);    //不加，窗口大小改变，状态栏消失
        //SendMessage(statusbar, message, wParam, lParam);  //或者加上这一行

        MoveWindow(GetDlgItem(g_hDlg, IDC_STATIC_GROUP), 10, 0, rc.right - 20, rcDlg.bottom - 11, TRUE);
        break;
    case WM_TIMER:
    {
        OnTimer(hWnd);
    }
    break;

    case WM_CLOSE:
    {
        //hide the window
        ShowWindow(hWnd, SW_HIDE);
    }
        break;

    case WM_DESTROY:
        OnDestroy(hWnd);
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

// “关于”框的消息处理程序。
INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}

//////////////////////////////////////////////////////////
// 以下是自定义函数
//////////////////////////////////////////////////////////

VOID ListInfoInit()
{
    LVCOLUMN list1;
    int col = 0;

    //创建列
    list1.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT;//掩码
    list1.fmt = LVCFMT_LEFT;//左对齐
    list1.cx = 0;//列宽
    list1.pszText = TEXT("隐藏");
    SendMessage(listview1, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);//创建列
    list1.pszText = TEXT("序号");
    list1.cx = 150;
    SendMessage(listview1, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("时间");
    list1.cx = 300;
    SendMessage(listview1, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("事件");
    list1.cx = 300;
    SendMessage(listview1, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("描述");
    list1.cx = 800;
    SendMessage(listview1, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("状态");
    list1.cx = 200;
    SendMessage(listview1, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
}

//////////////////////////////////////////////////////////////////////////

//VOID LogToEdit(HWND hEdit, const TCHAR* szText)
//{
//    //获取当前文本长度
//    int nLength = GetWindowTextLength(hEdit);
//    //设置光标到文本末尾
//    SendMessage(hEdit, EM_SETSEL, nLength, nLength);
//    //插入文本
//    SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)szText);
//}
//
//VOID LogOut(const TCHAR* fmt, ...)
//{
//    TCHAR szBuffer[1024] = { 0 };
//    va_list args;
//    va_start(args, fmt);
//    _vstprintf_s(szBuffer, fmt, args);
//    va_end(args);
//
//    SYSTEMTIME ct;
//    GetLocalTime(&ct);
//    TCHAR szTime[32] = { 0 };
//    _stprintf_s(szTime, _T("[%02d:%02d:%02d.%03d]"), ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);
//
//    TCHAR szLog[1024] = { 0 };
//    _stprintf_s(szLog, _T("%s %s\r\n"), szTime, szBuffer);
//
//    LogToEdit(hEdit, szLog);
//}

static LONG_PTR OldEditWndProc = 0;

LRESULT CALLBACK EditWindowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_KEYDOWN)
    {
        if (GetKeyState(VK_CONTROL) < 0 && wParam == 'A')
        {
            SendMessage(hWnd, EM_SETSEL, 0, -1);
            return 0;
        }

        //Ctrl + X to clear content
        if (GetKeyState(VK_CONTROL) < 0 && wParam == 'X')
        {
            SendMessage(hWnd, WM_SETTEXT, 0, (LPARAM)_T(""));
            return 0;
        }
    }

    return CallWindowProc((WNDPROC)OldEditWndProc, hWnd, message, wParam, lParam);
}

void ShowBiosPerfMode(int mode)
{
    switch (mode)
    {
    case 1: //Balance mode
        LOG_INFO("Performance mode: Balance mode");
        ListLogA("Performance", "BIOS性能模式：均衡(Balance mode)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"均衡模式(Balance mode)");
        break;
    case 2: //Silence mode
        LOG_INFO("Performance mode: Silence mode");
        ListLogA("Performance", "BIOS性能模式：静音(Silence mode)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"静音模式(Silence mode)");
        break;
    case 3: //Turbo mode
        LOG_INFO("Performance mode: Turbo mode");
        ListLogA("Performance", "BIOS性能模式：极速(Turbo mode)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"极速模式(Turbo mode)");
        break;
    case 4: //Full Speed mode
        LOG_INFO("Performance mode: Full Speed mode");
        ListLogA("Performance", "BIOS性能模式：全速(Full Speed mode)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"全速模式(Full Speed mode)");
        break;
    case 5: //Smart mode1(EPO DC 1)
        LOG_INFO("Performance mode: Smart mode 1 (EPO DC 1)");
        ListLogA("Performance", "BIOS性能模式：智能模式1(EPO DC 1)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"智能模式1(EPO DC 1)");
        break;
    case 6: //Smart mode2(EPO DC 7)
        LOG_INFO("Performance mode: Smart mode 2 (EPO DC 7)");
        ListLogA("Performance", "BIOS性能模式：智能模式2(EPO DC 7)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"智能模式2(EPO DC 7)");
        break;
    case 7: //Smart mode3-Turbo
        LOG_INFO("Performance mode: Smart mode 3 (Turbo)");
        ListLogA("Performance", "BIOS性能模式：智能模式3(Turbo)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"智能模式3(Turbo)");
        break;
    case 8: //Smart mode4-Balance
        LOG_INFO("Performance mode: Smart mode 4 (Balance)");
        ListLogA("Performance", "BIOS性能模式：智能模式4(Balance)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"智能模式4(Balance)");
        break;
    case 9: //Intelligent mode
        LOG_INFO("Performance mode: Intelligent mode");
        ListLogA("Performance", "BIOS性能模式：智能模式(Intelligent mode)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"智能模式(Intelligent mode)");
        break;
    case 0xA: //Long battery life mode
        LOG_INFO("Performance mode: Long battery life mode");
        ListLogA("Performance", "BIOS性能模式：长续航模式(Long battery life mode)。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"长续航模式(Long battery life mode)");
        break;
    case 0xB: //Smart mode5
        LOG_INFO("Performance mode: Smart mode 5");
        ListLogA("Performance", "BIOS性能模式：智能模式5。", REC_TYPE_INFO);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"智能模式5");
        break;
    default:
        LOG_INFO("Performance mode: Unknown (%d)", mode);
        ListLogA("Performance", "BIOS性能模式：未知。", REC_TYPE_WARNING);
        //IDC_STATIC_BIOS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_BIOS_PERF), WM_SETTEXT, 0, (LPARAM)L"未知模式");
        break;
    }

}

HANDLE g_hNotifyEvent20 = NULL;

static void Event20Handler(std::vector<BYTE> vecData)
{
    std::string strData;
    for (int i = 0; i < vecData.size(); i++) {
        CHAR szTemp[4] = { 0 };
        sprintf_s(szTemp, "%02X ", vecData[i]);
        strData += szTemp;
    }

    BYTE funcType = vecData[0];
    BYTE funcData = vecData[1];
    BYTE funcData2 = vecData[2]; //可能有用

    if (funcType == 0x01)
    {
        if (funcData == 0x12)  //Fn+1
        {
            ShowWindow(g_hWnd, SW_SHOW);
            //bring to front
            SetForegroundWindow(g_hWnd);
        }
        else if(funcData == 0x16) //perf mode
        {
            ShowBiosPerfMode(funcData2);
        }
    }

    LOG_INFO("%hs", strData.c_str());
}

//EFFECTIVE_POWER_MODE_CALLBACK 
_Function_class_(EFFECTIVE_POWER_MODE_CALLBACK)  
VOID WINAPI EffectivePowerModeCallback(  
    _In_ EFFECTIVE_POWER_MODE Mode,  
    _In_opt_ VOID* Context  
)
{
    switch (Mode)
    {
    case EffectivePowerModeBatterySaver:
    {
        LOG_INFO("EffectivePowerModeBatterySaver\n");
        ListLogW(L"电源事件", L"电源模式：EffectivePowerModeBatterySaver。", REC_TYPE_INFO);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"电池节能模式(BatterySaver)");
        break;
    }
    case EffectivePowerModeBetterBattery:  //最佳能效
    {
        LOG_INFO("EffectivePowerModeBetterBattery\n");
        ListLogW(L"电源事件", L"电源模式：最佳能效(EffectivePowerModeBetterBattery)。", REC_TYPE_INFO);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"最佳能效(BetterBattery)");
        break;
    }
    case EffectivePowerModeBalanced:   //平衡
    {
        LOG_INFO("EffectivePowerModeBalanced\n");
        ListLogW(L"电源事件", L"电源模式：平衡(EffectivePowerModeBalanced)。", REC_TYPE_INFO);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"平衡(Balanced)");
        break;
    }
    case EffectivePowerModeHighPerformance:
    {
        LOG_INFO("EffectivePowerModeHighPerformance\n");
        ListLogW(L"电源事件", L"电源模式：EffectivePowerModeHighPerformance。", REC_TYPE_INFO);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"高性能(HighPerformance)");
        break;
    }
    case EffectivePowerModeMaxPerformance:   //最佳性能
    {
        LOG_INFO("EffectivePowerModeMaxPerformance\n");
        ListLogW(L"电源事件", L"电源模式：最佳性能(EffectivePowerModeMaxPerformance)。", REC_TYPE_INFO);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"最佳性能(MaxPerformance)");
        break;
    }
    case EffectivePowerModeGameMode:
    {
        LOG_INFO("EffectivePowerModeGameMode\n");
        ListLogW(L"电源事件", L"电源模式：EffectivePowerModeGameMode。", REC_TYPE_INFO);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"游戏模式(GameMode)");
        break;
    }
    case EffectivePowerModeMixedReality:
    {
        LOG_INFO("EffectivePowerModeMixedReality\n");
        ListLogW(L"电源事件", L"电源模式：EffectivePowerModeMixedReality。", REC_TYPE_INFO);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"混合现实模式(MixedReality)");
        break;
    }
    default:
    {
        LOG_INFO("Unknown effective power mode\n");

        WCHAR buf[1024];
        swprintf_s(buf, _countof(buf), L"Unknown effective power mode: %d", (DWORD)Mode);
        ListLogW(L"电源事件", buf, REC_TYPE_WARNING);
        //IDC_STATIC_OS_PERF
        SendMessage(GetDlgItem(g_hDlg, IDC_STATIC_OS_PERF), WM_SETTEXT, 0, (LPARAM)L"未知电源模式");
        break;
    }
    }
}

VOID OnCreate(HWND hWnd)
{
    LOG_INFO("OnCreate");

    CDlgIPF::Init(hInst, hWnd);
    CDlgUIDelay::Init(hInst, hWnd);
    CDlgProcess::Init(hInst, hWnd);

    ListInfoInit();

    g_uCallbackMsg = RegisterWindowMessage(L"FullScreenCheck");

    APPBARDATA abd = { 0 };
    abd.cbSize = sizeof(APPBARDATA);
    abd.hWnd = hWnd;
    abd.uCallbackMessage = g_uCallbackMsg;
    UINT_PTR uState = SHAppBarMessage(ABM_NEW, &abd);

    const GUID power_guids[] = {
        GUID_ACDC_POWER_SOURCE,
        GUID_POWER_SAVING_STATUS,
        GUID_BATTERY_PERCENTAGE_REMAINING,
        GUID_GLOBAL_USER_PRESENCE,
        GUID_SESSION_USER_PRESENCE,
        GUID_IDLE_BACKGROUND_TASK,
        GUID_LIDSWITCH_STATE_CHANGE,
        GUID_MONITOR_POWER_ON,
        GUID_CONSOLE_DISPLAY_STATE,
        GUID_SESSION_DISPLAY_STATUS,
        GUID_POWERSCHEME_PERSONALITY,
        GUID_SYSTEM_AWAYMODE,
    };

    for (auto guid : power_guids)
    {
        HPOWERNOTIFY hNotify = RegisterPowerSettingNotification(hWnd, &guid, DEVICE_NOTIFY_WINDOW_HANDLE);
        if (hNotify == NULL)
        {
            LOG_ERROR("RegisterPowerSettingNotification failed for %s: %d!", guid.Data1, GetLastError());
        }
        else
        {
            vecNotify.push_back(hNotify);
        }
    }

    PowerRegisterForEffectivePowerModeNotifications(EFFECTIVE_POWER_MODE_V2,
        EffectivePowerModeCallback,
        NULL,
        &hEffectivePowerModeNotify);

    //注册session change事件
    if (!WTSRegisterSessionNotification(hWnd, NOTIFY_FOR_THIS_SESSION))
    {
        LOG_ERROR("WTSRegisterSessionNotification failed: %d!", GetLastError());
    }

    int mode = MiInterfaceHelper::GetPerformanceMode();
    ShowBiosPerfMode(mode);

    g_hNotifyEvent20 = MiInterfaceHelper::RegisterEVENT20(Event20Handler);
    if (g_hNotifyEvent20 == NULL)
    {
        LOG_ERROR("Register EVENT20 failed!");
        g_bShowTray = true; //如果注册失败，显示托盘图标
    }
    Worker_IPC::StartClient();
    Worker_PerfCounter::start();
    Worker_CheckHang::start();
    Worker_CheckExplorer::start();
    Worker_MonitorWnd::start();
    Worker_MonitorPower::start();
    Worker_IPF::start();
    Worker_Wallpaper::start();

    // Set up 1 second timer
    SetTimer(hWnd, 1, 1000, NULL);

    if (g_bShowTray)
    {
        //add notify icon
        NOTIFYICONDATA nid;
        nid.cbSize = sizeof(NOTIFYICONDATA);
        nid.hWnd = hWnd;
        nid.uID = 1;
        nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        nid.uCallbackMessage = WM_NOTIFYICON;
        nid.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_MIFASTENGINETRAY));
        wcscpy_s(nid.szTip, L"双击显示主界面");
        Shell_NotifyIcon(NIM_ADD, &nid);

        HMENU hMenu = LoadMenuA(GetModuleHandle(NULL), MAKEINTRESOURCEA(IDR_MENU1));
        if (hMenu)
        {
            g_hMenu = GetSubMenu(hMenu, 0);
        }
    }
}


VOID OnDestroy(HWND hWnd)
{
    LOG_INFO("OnDestroy");
    g_bExiting = true;

    KillTimer(hWnd, 1);

    if (g_bShowTray)
    {
        NOTIFYICONDATA nid;
        nid.cbSize = sizeof(NOTIFYICONDATA);
        nid.hWnd = hWnd;
        nid.uID = 1;
        Shell_NotifyIcon(NIM_DELETE, &nid);

        DestroyMenu(g_hMenu);
    }

    if (hEffectivePowerModeNotify)
    {
        PowerUnregisterFromEffectivePowerModeNotifications(hEffectivePowerModeNotify);
        hEffectivePowerModeNotify = NULL;
    }

    for(auto hNotify : vecNotify)
    {
        if (hNotify)
        {
            UnregisterPowerSettingNotification(hNotify);
        }
    }

    Worker_Wallpaper::stop();
    Worker_IPF::stop();
    Worker_MonitorPower::stop();
    Worker_MonitorWnd::stop();
    Worker_CheckExplorer::stop();
    Worker_CheckHang::stop();
    Worker_PerfCounter::stop();
    Worker_IPC::StopClient();
    MiInterfaceHelper::UnRegisterEVENT20(g_hNotifyEvent20);
}

VOID ShowIPFData(int PL1, int PL2, int power, float temprature, int tdp)
{
    if (g_bExiting)
    {
        return;
    }

    CHAR szText[64] = {0};
    
    // Update PL1 value
    sprintf_s(szText, "%d W", PL1);
    SetDlgItemTextA(g_hDlg, IDC_STATIC_PL1, szText);
    
    // Update PL2 value
    sprintf_s(szText, "%d W", PL2);
    SetDlgItemTextA(g_hDlg, IDC_STATIC_PL2, szText);
    
    // Update Power value
    sprintf_s(szText, "%d W", power);
    SetDlgItemTextA(g_hDlg, IDC_STATIC_PWR, szText);
    
    // Update Temperature value
    sprintf_s(szText, "%.1f ℃", temprature);
    SetDlgItemTextA(g_hDlg, IDC_STATIC_TEMP, szText);
    
    // Update TDP value
    sprintf_s(szText, "%d W", tdp);
    SetDlgItemTextA(g_hDlg, IDC_STATIC_TDP, szText);
}

VOID ShowUIDelayData(std::string process, std::string type, std::string strData)
{
    if (g_bExiting)
    {
        return;
    }

    std::string strInfo;
    //get process name from full path
    std::string procName = process.substr(process.find_last_of("\\") + 1);
    strInfo += procName + "发生了严重的 " + type +" 事件, " + strData;

    SetDlgItemTextA(g_hDlg, IDC_STATIC_PROC, procName.c_str());
    SetDlgItemTextA(g_hDlg, IDC_STATIC_DELAY_TYPE, type.c_str());

    ListLogA("UI_DELAY", (char*)strInfo.c_str(), REC_TYPE_WARNING);

    Worker_CheckPowerMode::start();
}

VOID ShowCpuData(double cpuUtility, double cpuUsage)
{
    if (g_bExiting)
    {
        return;
    }
    CHAR szText[64] = { 0 };
    sprintf_s(szText, " CPU 利用率: %.2f%%, CPU 占用率: %.2f%%", cpuUtility, cpuUsage);
    SendMessage(statusbar, SB_SETTEXTA, 0, (LPARAM)szText);
}

VOID OnTimer(HWND hWnd)
{
    MEMORYSTATUSEX memStatus;
    memStatus.dwLength = sizeof(memStatus);
    GlobalMemoryStatusEx(&memStatus);

    // Calculate physical memory usage percentage
    DWORDLONG physUsed = memStatus.ullTotalPhys - memStatus.ullAvailPhys;
    float physPercent = (float)physUsed / (float)memStatus.ullTotalPhys * 100.0f;

    // Calculate virtual memory usage percentage
    DWORDLONG virtUsed = memStatus.ullTotalPageFile - memStatus.ullAvailPageFile;
    float virtPercent = (float)virtUsed / (float)memStatus.ullTotalPageFile * 100.0f;

    // Format the memory info string
    CHAR szText[256] = {0};
    sprintf_s(szText, " 物理内存: %.1f%% (%.1f/%.1f GB), 虚拟内存: %.1f%% (%.1f/%.1f GB)",
        physPercent,
        (float)physUsed / (1024 * 1024 * 1024),
        (float)memStatus.ullTotalPhys / (1024 * 1024 * 1024),
        virtPercent,
        (float)virtUsed / (1024 * 1024 * 1024),
        (float)memStatus.ullTotalPageFile / (1024 * 1024 * 1024));

    // Update status bar text
    SendMessage(statusbar, SB_SETTEXTA, 1, (LPARAM)szText);
}
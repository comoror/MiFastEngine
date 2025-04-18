// MiFastEngineTray.cpp : 定义应用程序的入口点。
//

#include "framework.h"
#include "MiFastEngineTray.h"
#include "Util_UI.h"
#include "Worker_IPC.h"
#include "Worker_CheckHandle.h"
#include "CmdLineParse.h"
#include <shellapi.h>
#include <stdio.h>

#define MAX_LOADSTRING 100

#define WM_NOTIFYICON	(WM_USER + 1)
#define WM_EXIT			(WM_USER + 2)

HMENU g_hMenu = NULL;
HWND statusbar;
HWND listview1;

VOID OnCreate(HWND hWnd);
VOID OnDestroy(HWND hWnd);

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

    //parse cmdline "fix eventID"
    TCHAR szCmdLine[MAX_PATH] = { 0 };
    _tcscpy_s(szCmdLine, lpCmdLine);
    if (_tcslen(szCmdLine) > 0)
    {
        log_init("MiFastEngineTray", "C:\\ProgramData\\MiFastEngine\\Log\\tray.log", LEVEL_TRACE);

        return CmdLine::Parse(szCmdLine);
    }

    // 初始化全局字符串
    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_MIFASTENGINETRAY, szWindowClass, MAX_LOADSTRING);

    //单实例检测
    HANDLE hMutex = CreateMutex(NULL, TRUE, L"Global\\MiFastEngineTray");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        //已经有一个实例在运行, 找到窗口并激活
        HWND hPrevWnd = FindWindow(szWindowClass, szTitle);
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

        return 0;
    }

    // TODO: 在此处放置代码。
    SetProcessDPIAware();
    log_init("MiFastEngineTray", "C:\\ProgramData\\MiFastEngine\\Log\\tray.log", LEVEL_TRACE);

    LOG_INFO("-------------[MiFastEngineTray]-------------");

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
    switch (message)
    {
    case WM_CREATE:
        OnCreate(hWnd);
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
    case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            // 分析菜单选择:
            switch (wmId)
            {
            case ID_CHECK_HANDLE:
                Worker_CheckHandle::Check();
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
                        4, szText, MAX_PATH);
                    if (_tcsicmp(szText, _T("错误")) == 0)
                    {
                        //   This is the prepaint stage for an item. Here's where we set the   
                        //   item's text color. Our return value will tell Windows to draw the   
                        //   item itself, but it will use the new color we set here. 
                        lpNMCustomDraw->clrText = RGB(255, 0, 0);
                        lpNMCustomDraw->clrTextBk = RGB(255, 255, 0);

                        //   Tell Windows to paint the control itself.   
                        return CDRF_DODEFAULT;
                    }
                    else if (_tcsicmp(szText, _T("警告")) == 0)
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
        MoveWindow(listview1, 0, 0, LOWORD(lParam), HIWORD(lParam) - 40, TRUE);  //不加没有滚动条。。。
        MoveWindow(statusbar, 0, 0, 0, 0, TRUE);    //不加，窗口大小改变，状态栏消失
        //SendMessage(statusbar, message, wParam, lParam);  //或者加上这一行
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

static int g_listIndex = 0;

VOID ListInfoInit()
{
    LVCOLUMN list1;
    int col = 0;

    //创建列
    list1.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT;//掩码
    list1.fmt = LVCFMT_LEFT;//左对齐
    list1.cx = 150;//列宽
    list1.pszText = TEXT("序号");
    SendMessage(listview1, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);//创建列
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

VOID ListInfoAdd(const char* event, const char* desc, const char* type)
{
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


    LVITEMA item;
    item.mask = LVIF_TEXT;
    item.iItem = g_listIndex++;
    item.iSubItem = 0;
    item.pszText = (LPSTR)szIndex;
    SendMessage(listview1, LVM_INSERTITEMA, 0, (LPARAM)&item);

    item.iSubItem = 1;
    item.pszText = (LPSTR)szTime;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    item.iSubItem = 2;
    item.pszText = (LPSTR)event;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    item.iSubItem = 3;
    item.pszText = (LPSTR)desc;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    item.iSubItem = 4;
    item.pszText = (LPSTR)type;
    SendMessage(listview1, LVM_SETITEMA, 0, (LPARAM)&item);

    // Auto-scroll to the last item
    SendMessage(listview1, LVM_ENSUREVISIBLE, g_listIndex - 1, FALSE);
}

VOID OnCreate(HWND hWnd)
{
    LOG_INFO("OnCreate");

    statusbar = createStatusBar(hWnd, hInst);
    listview1 = createListView(hWnd, hInst);

    ListInfoInit();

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

    Worker_IPC::StartClient();
}


VOID OnDestroy(HWND hWnd)
{
    LOG_INFO("OnDestroy");

    NOTIFYICONDATA nid;
    nid.cbSize = sizeof(NOTIFYICONDATA);
    nid.hWnd = hWnd;
    nid.uID = 1;
    Shell_NotifyIcon(NIM_DELETE, &nid);

    Worker_IPC::StopClient();
}
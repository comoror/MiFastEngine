// IPFTestApp.cpp : 定义应用程序的入口点。
//

#include "framework.h"
#include "IPFTestApp.h"

void OnCPUID();
void OnMSR();
void OnButtonExec();

#define MAX_LOADSTRING 100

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

    // TODO: 在此处放置代码。
    SetProcessDPIAware();

    // 初始化全局字符串
    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_IPFTESTAPP, szWindowClass, MAX_LOADSTRING);
    MyRegisterClass(hInstance);

    // 执行应用程序初始化:
    if (!InitInstance (hInstance, nCmdShow))
    {
        return FALSE;
    }

    HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_IPFTESTAPP));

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
    wcex.hIcon          = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_IPFTESTAPP));
    wcex.hCursor        = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground  = (HBRUSH)(COLOR_WINDOW+1);
    wcex.lpszMenuName   = MAKEINTRESOURCEW(IDC_IPFTESTAPP);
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

HWND    hEdit;
HWND    hDlg;
RECT    rcDlg;

VOID LogOut(const TCHAR* fmt, ...);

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
    {
        RECT rcClient;
        GetClientRect(hWnd, &rcClient);     //获取父窗口矩形

        //获取IDD_DIALOG1的句柄
        hDlg = CreateDialog(hInst, MAKEINTRESOURCE(IDD_DIALOG1), hWnd, WndProc);
        //获取对话框的矩形
        GetClientRect(hDlg, &rcDlg);
        //UINT dpi = GetDpiForWindow(hDlg);
        //rcDlg.bottom = rcDlg.bottom / (dpi / 96.0);

        //设置界面宽度和位置
        RECT rcDesktop;
        SystemParametersInfo(SPI_GETWORKAREA, 0, &rcDesktop, 0);
        MoveWindow(hWnd, (rcDesktop.right - rcDlg.right + 25) / 2, (rcDesktop.bottom - rcClient.bottom) / 2, rcDlg.right + 25, rcClient.bottom, TRUE);

        //设置对话框位置
        MoveWindow(hDlg, 0, 0, rcClient.right, rcDlg.bottom, TRUE);
        ShowWindow(hDlg, SW_SHOW);

        //创建Edit控件
        hEdit = CreateWindowEx(WS_EX_CLIENTEDGE, _T("EDIT"), _T(""),
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL,
            0, rcDlg.bottom, rcClient.right, rcClient.bottom - rcDlg.bottom, hWnd, NULL, hInst, NULL);

        //设置窗口函数
        OldEditWndProc = SetWindowLongPtr(hEdit, GWLP_WNDPROC, (LONG_PTR)EditWindowProc);

        //设置字体
        HFONT hFont = CreateFont(30, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, _T("Consolas"));
        SendMessage(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

        SetDlgItemTextA(hDlg, IDC_EDIT_PRIMITIVE, "execute-primitive TCPU GET_PLATFORM_POWER_LIMIT_1");

        //设置焦点
        SetFocus(hEdit);
    }
    break;
    case WM_SIZE:
    {
        RECT rc;
        GetClientRect(hWnd, &rc);

        MoveWindow(hDlg, 0, 0, rc.right, rcDlg.bottom, TRUE);
        MoveWindow(hEdit, 0, rcDlg.bottom, rc.right, rc.bottom - rcDlg.bottom, TRUE);
    }
    break;
    case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            // 分析菜单选择:
            switch (wmId)
            {
            case IDC_BUTTON_MSR:
                OnMSR();
            case IDC_BUTTON_CPUID:
                OnCPUID();
                break;
            case IDC_BUTTON_EXEC:
                OnButtonExec();
                break;
            case IDM_ABOUT:
                DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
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
    case WM_DESTROY:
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

//////////////////////////////////////////////////////////////////////////

VOID LogToEdit(HWND hEdit, const TCHAR* szText)
{
    //获取当前文本长度
    int nLength = GetWindowTextLength(hEdit);
    //设置光标到文本末尾
    SendMessage(hEdit, EM_SETSEL, nLength, nLength);
    //插入文本
    SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)szText);
}

VOID LogOut(const TCHAR* fmt, ...)
{
    TCHAR szBuffer[1024] = { 0 };
    va_list args;
    va_start(args, fmt);
    _vstprintf_s(szBuffer, fmt, args);
    va_end(args);

    SYSTEMTIME ct;
    GetLocalTime(&ct);
    TCHAR szTime[32] = { 0 };
    _stprintf_s(szTime, _T("[%02d:%02d:%02d.%03d]"), ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

    TCHAR szLog[1024] = { 0 };
    _stprintf_s(szLog, _T("%s %s\r\n"), szTime, szBuffer);

    LogToEdit(hEdit, szLog);
}

#include "../PluginIPF/PluginIPF.h"
#include "../PluginIPF/IPF/include/esif_sdk_data_type.h"

#include <intrin.h>  // Add this line for __cpuid

void OnCPUID()
{
    int regs[4] = { 0 };
    int pl1 = 0, pl2 = 0;

    // Get PL1 (Power Limit 1)
    __cpuid(regs, 0x00000606);
    pl1 = regs[0];

    // Get PL2 (Power Limit 2)
    __cpuid(regs, 0x00000607);
    pl2 = regs[0];

    LogOut(_T("PL1: %d"), pl1);
    LogOut(_T("PL2: %d"), pl2);
}

void OnMSR()
{
    __int64 pl = __readmsr(0x65c);

    LogOut(_T("pl: 0x%X"), pl);
}

void OnButtonExec()
{
    CHAR szPrimitive[MAX_PATH] = { 0 };
    GetDlgItemTextA(hDlg, IDC_EDIT_PRIMITIVE, szPrimitive, MAX_PATH);

    //连接IPF
    if(Ipf_Connect("IPFTestApp", "test ipf primitive"))
    {
        unsigned data = 0;
        LogOut(_T("primitive: %hs"), szPrimitive);
        if (Ipf_GetData(szPrimitive, ESIF_DATA_POWER, &data))
        {
            LogOut(_T("result: %d"), data);
        }
        else
        {
            LogOut(_T("Ipf_GetData failed"));
        }

        Ipf_DisConnect();
    }
    else
    {
        LogOut(_T("Ipf_Connect failed"));
    }
}

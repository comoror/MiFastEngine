#include "framework.h"
#include "Util_UI.h"

#pragma comment(lib, "comctl32.lib")

HWND createStatusBar(HWND hWnd, HINSTANCE hInst)
{
    HWND hStatusBar = CreateWindowEx(
        0,
        STATUSCLASSNAME,	//控件的类名
        NULL,
        WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP/*显示可调节父窗口大小的边缘*/,
        0, 0,
        0, 0,
        hWnd,
        (HMENU)ID_STATUS_BAR,	/*控件唯一标识符*/
        hInst,
        NULL);

    //可以将下面部分放入WM_SIZE中，每次刷新重绘
    RECT rcClient;
    GetClientRect(hWnd, &rcClient);     //获取父窗口矩形

    int width[3];                       //状态栏分割数组，数组值代表每部分结束的坐标，-1表示剩下的部分
    width[0] = rcClient.right / 3;
    width[1] = rcClient.right * 3 / 4;
    width[2] = -1;

    //根据width数组来设置状态栏
    SendMessage(hStatusBar, SB_SETPARTS, 3, (LPARAM)(LPINT)width);

    return hStatusBar;
}

HWND createListView(HWND hWnd, HINSTANCE hInst)
{
    RECT rcClient;
    GetClientRect(hWnd, &rcClient);     //获取父窗口矩形

    //创建listview
    HWND hListView = CreateWindowEx(
        WS_EX_STATICEDGE,
        WC_LISTVIEW/*TEXT("SysListView32")*/,
        NULL,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_AUTOARRANGE,
        0, 0,
        /*LOWORD(lParam), HIWORD(lParam),*/
        rcClient.right,
        rcClient.bottom,
        hWnd,
        (HMENU)ID_LIST_VIEW,
        hInst/*(HINSTANCE)GetWindowLong(hWnd, GWL_HINSTANCE)*/,
        NULL
    );

    ListView_SetExtendedListViewStyle(hListView, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    return hListView;
}

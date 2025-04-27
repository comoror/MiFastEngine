#include "framework.h"
#include "CDlgIPF.h"
#include "resource.h"
#include <CommCtrl.h>
#include <stdio.h>
#include <nlohmann/json.hpp>

static HWND hDlgIpf = NULL;
static HWND listIPF = NULL;
static int g_listIndex = 0;

extern VOID ShowIPFData(int PL1, int PL2, int power, float temprature, int tdp);

static VOID ListInfoInit()
{
    LVCOLUMN list1;
    int col = 0;

    //创建列
    list1.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT;//掩码
    list1.fmt = LVCFMT_LEFT;//左对齐
    list1.cx = 150;//列宽
    list1.pszText = TEXT("序号");
    SendMessage(listIPF, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);//创建列
    list1.pszText = TEXT("时间");
    list1.cx = 300;
    SendMessage(listIPF, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("PL1(W)");
    list1.cx = 200;
    SendMessage(listIPF, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("PL2(W)");
    list1.cx = 200;
    SendMessage(listIPF, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("Power(W)");
    list1.cx = 200;
    SendMessage(listIPF, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("温度(℃)");
    list1.cx = 200;
    SendMessage(listIPF, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
    list1.pszText = TEXT("TDP(W)");
    list1.cx = 200;
    SendMessage(listIPF, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);
}

static VOID ListInfoAdd(int PL1, int PL2, int power, float temprature, int tdp)
{
    if (g_listIndex >= 1000)
    {
        SendMessage(listIPF, LVM_DELETEALLITEMS, 0, 0);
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
    SendMessage(listIPF, LVM_INSERTITEMA, 0, (LPARAM)&item);

    item.iSubItem = 1;
    item.pszText = (LPSTR)szTime;
    SendMessage(listIPF, LVM_SETITEMA, 0, (LPARAM)&item);

    CHAR szPL1[64] = { 0 };
    sprintf_s(szPL1, "%d", PL1);
    item.iSubItem = 2;
    item.pszText = (LPSTR)szPL1;
    SendMessage(listIPF, LVM_SETITEMA, 0, (LPARAM)&item);

    CHAR szPL2[64] = { 0 };
    sprintf_s(szPL2, "%d", PL2);
    item.iSubItem = 3;
    item.pszText = (LPSTR)szPL2;
    SendMessage(listIPF, LVM_SETITEMA, 0, (LPARAM)&item);

    CHAR szPower[64] = { 0 };
    sprintf_s(szPower, "%d", power);
    item.iSubItem = 4;
    item.pszText = (LPSTR)szPower;
    SendMessage(listIPF, LVM_SETITEMA, 0, (LPARAM)&item);

    CHAR szTemperature[64] = { 0 };
    sprintf_s(szTemperature, "%.1f", temprature);
    item.iSubItem = 5;
    item.pszText = (LPSTR)szTemperature;
    SendMessage(listIPF, LVM_SETITEMA, 0, (LPARAM)&item);

    CHAR szTDP[64] = { 0 };
    sprintf_s(szTDP, "%d", tdp);
    item.iSubItem = 6;
    item.pszText = (LPSTR)szTDP;
    SendMessage(listIPF, LVM_SETITEMA, 0, (LPARAM)&item);

    // Auto-scroll to the last item
    SendMessage(listIPF, LVM_ENSUREVISIBLE, g_listIndex - 1, FALSE);
}


static INT_PTR CALLBACK IpfDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        listIPF = GetDlgItem(hDlg, IDC_LIST1);
        if (listIPF)
        {
            ListView_SetExtendedListViewStyle(listIPF, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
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

        MoveWindow(listIPF, 10, 10, rc.right - 20, rc.bottom - 20, TRUE);
        return (INT_PTR)TRUE;
    }
    case WM_CLOSE:
        ShowWindow(hDlg, SW_HIDE);
        return TRUE;
    }
    return (INT_PTR)FALSE;
}

VOID CDlgIPF::Init(HINSTANCE hInst,HWND hWnd)
{    
    hDlgIpf = CreateDialogParam(hInst, MAKEINTRESOURCE(IDD_DIALOG_IPF), hWnd, IpfDlgProc, NULL);
    RECT rc;
    GetWindowRect(hDlgIpf, &rc);
    int width = 800;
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
    
    MoveWindow(hDlgIpf, x, y, width, height, TRUE);

    ShowWindow(hDlgIpf, SW_HIDE);
    UpdateWindow(hDlgIpf);
}

VOID CDlgIPF::ShowDlg(int nCmdShow)
{
    if (hDlgIpf)
    {
        ShowWindow(hDlgIpf, nCmdShow);
        UpdateWindow(hDlgIpf);
    }
}

/*
{
    "cpu_pl1": 50000,
    "cpu_pl1_0": 222000,
    "cpu_pl2": 115000,
    "cpu_pl2_0": 267000,
    "cpu_power": 17845,
    "cpu_tdp": 28000,
    "cpu_temp": 61.050018310546878
}
*/
VOID CDlgIPF::AddData(const char* strJsonData)
{
    try {
        auto jsonData = nlohmann::json::parse(strJsonData);
        int pl1 = jsonData["cpu_pl1"] / 1000;
        int pl2 = jsonData["cpu_pl2"] / 1000;
        int power = jsonData["cpu_power"] / 1000;
        float temperature = jsonData["cpu_temp"];
        int tdp = jsonData["cpu_tdp"] / 1000;
        
        ListInfoAdd(pl1, pl2, power, temperature, tdp);
        ShowIPFData(pl1, pl2, power, temperature, tdp);
    } catch (const std::exception& e) {
        // Handle JSON parse error
        LOG_ERROR("parse json error: %hs", e.what());
    }
}

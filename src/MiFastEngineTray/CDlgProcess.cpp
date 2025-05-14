#include "framework.h"
#include "CDlgProcess.h"
#include "resource.h"
#include <TlHelp32.h>
#include <CommCtrl.h>
#include <stdio.h>
#include <vector>
#include <map>
#include <string>
#include <tuple>
#include <Psapi.h>
#include <xsdk.h>
#include "CDlgDll.h"
#include "CDlgHandle.h"

#define     PROC_OS             0x00000001
#define     PROC_MS             0x00000002
#define     PROC_OTHER          0x00000004

#define     PROC_EX_CONSOLE     0x00000100
#define     PROC_EX_SERVICE     0x00000200
#define     PROC_EX_WIN32       0x00000400

#define     PROC_x86            0x00010000
#define     PROC_x64            0x00020000

extern HINSTANCE hInst;                                // 当前实例

static HWND hDlgProcess = NULL;
static HWND listProcess = NULL;
static bool sortFlag = false;
//std::mutex g_mtxVec;
std::vector<std::tuple<int, std::wstring, DWORD, std::wstring, std::wstring, std::wstring, int, int, std::wstring>> g_vecProcessList;
std::map<DWORD, std::tuple<std::wstring, std::wstring>> g_mapRunningServices;

DWORD xEnumServices()
{
    g_mapRunningServices.clear();

    SC_HANDLE hSvcCtlMgr;
    BOOL returnValue;

    LPENUM_SERVICE_STATUS_PROCESS pServiceList = NULL;
    DWORD dwByteCount = 0;
    DWORD dwEntryCount = 0;
    DWORD hEnumHandle = 0;
    hSvcCtlMgr = OpenSCManager(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE | SC_MANAGER_CONNECT);
    if (hSvcCtlMgr == NULL)
    {
        return GetLastError();
    }
    returnValue = EnumServicesStatusEx(
        hSvcCtlMgr,
        SC_ENUM_PROCESS_INFO,
        SERVICE_WIN32,
        SERVICE_ACTIVE | SERVICE_INACTIVE,
        (LPBYTE)pServiceList,
        dwByteCount,
        (LPDWORD)&dwByteCount,
        (LPDWORD)&dwEntryCount,
        (LPDWORD)&hEnumHandle,
        NULL);

    if (!returnValue)
    {
        DWORD lastError = GetLastError();
        if ((lastError == ERROR_INSUFFICIENT_BUFFER) || (lastError == ERROR_MORE_DATA))
        {
            pServiceList = (LPENUM_SERVICE_STATUS_PROCESS)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, dwByteCount);
            if (pServiceList == NULL)
            {
                CloseServiceHandle(hSvcCtlMgr);
                return GetLastError();
            }

            memset(pServiceList, 0, dwByteCount);
            returnValue = EnumServicesStatusEx(
                hSvcCtlMgr,
                SC_ENUM_PROCESS_INFO,
                SERVICE_WIN32,
                SERVICE_ACTIVE,
                (LPBYTE)pServiceList,
                dwByteCount,
                (LPDWORD)&dwByteCount,
                (LPDWORD)&dwEntryCount,
                (LPDWORD)&hEnumHandle,
                NULL);

            if (!returnValue)
            {
                HeapFree(GetProcessHeap(), 0, pServiceList);
                CloseServiceHandle(hSvcCtlMgr);
                return GetLastError();
            }
        }
        else
        {
            CloseServiceHandle(hSvcCtlMgr);
            return GetLastError();
        }
    }
    else
    {
        CloseServiceHandle(hSvcCtlMgr);
        return GetLastError();
    }

    // Enumerating through all services and finding the ones which has process ID = handleID
    for (DWORD iCount = 0; iCount < dwEntryCount; iCount++)
    {
        if (pServiceList[iCount].ServiceStatusProcess.dwCurrentState == SERVICE_RUNNING)
        {
            g_mapRunningServices[pServiceList[iCount].ServiceStatusProcess.dwProcessId] =
                std::make_tuple(std::wstring(pServiceList[iCount].lpServiceName), 
                std::wstring(pServiceList[iCount].lpDisplayName));
        }
    }

    HeapFree(GetProcessHeap(), 0, pServiceList);
    CloseServiceHandle(hSvcCtlMgr);

    return 0;
}

int xEnumProcesses()
{
    //std::lock_guard<std::mutex> lock(g_mtxVec);
    g_vecProcessList.clear();

    // 获取进程快照
    HANDLE hSnapProcess = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapProcess == INVALID_HANDLE_VALUE)
    {
        return 1;
    }

    // 获取第一个进程
    PROCESSENTRY32 pe32 = { sizeof(pe32) };
    if (!Process32First(hSnapProcess, &pe32))
    {
        CloseHandle(hSnapProcess);
        return 1;
    }

    int GdiTotal = 0;
    int UserTotal = 0;
    // 遍历进程
    do
    {
        int type = 0;
        int GdiObjectCount = -1;
        int GdiObjectCountPeak = -1;
        int UserObjectCount = -1;
        int UserObjectCountPeak = -1;
        WCHAR szFullPath[MAX_PATH] = { 0 };
        WCHAR szCompanyName[MAX_PATH] = { 0 };
        WCHAR szProductName[MAX_PATH] = { 0 };
        WCHAR szDescription[MAX_PATH] = { 0 };

        // 获取进程句柄
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe32.th32ProcessID);
        if (hProcess != NULL)
        {
            USHORT ulImageType = 0;
            USHORT ulMachineType = 0;
            if (IsWow64Process2(hProcess, &ulImageType, &ulMachineType))
            {
                if (ulImageType == IMAGE_FILE_MACHINE_I386)
                {
                    type |= PROC_x86;
                }
                else if (ulImageType == IMAGE_FILE_MACHINE_UNKNOWN)
                {
                    type |= PROC_x64;
                }
            }

            // 获取全路径
            if (GetModuleFileNameEx(hProcess, NULL, szFullPath, MAX_PATH) > 0)
            {
                // 获取公司名称、产品名称和描述
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("CompanyName"), szCompanyName, MAX_PATH);
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("ProductName"), szProductName, MAX_PATH);
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("FileDescription"), szDescription, MAX_PATH);
            }
            GdiObjectCount = GetGuiResources(hProcess, GR_GDIOBJECTS);
            GdiObjectCountPeak = GetGuiResources(hProcess, GR_GDIOBJECTS_PEAK);
            UserObjectCount = GetGuiResources(hProcess, GR_USEROBJECTS);
            UserObjectCountPeak = GetGuiResources(hProcess, GR_USEROBJECTS_PEAK);
            CloseHandle(hProcess);

            GdiTotal += GdiObjectCount;
            UserTotal += UserObjectCount;

            if (_wcsicmp(szCompanyName, L"Microsoft Corporation") == 0)
            {
                if (_wcsicmp(szProductName, L"Microsoft® Windows® Operating System") == 0)
                {
                    type |= PROC_OS; // OS system
                }
                else
                {
                    type |= PROC_MS; // Microsoft other
                }
            } 
            else if (wcslen(pe32.szExeFile) > 4 &&
                _wcsnicmp(pe32.szExeFile + (wcslen(pe32.szExeFile) - 4), L".exe", 4) != 0)
            {
                //判断System, Registry等系统进程
                type |= PROC_OS; // OS system
            }
            else
            {
                type |= PROC_OTHER;
            }

            if (GdiObjectCount <= 0)
            {
                type |= PROC_EX_CONSOLE;
            }
            else
            {
                type |= PROC_EX_WIN32;
            }
        }
        else
        {
            //判断System, Registry等系统进程
            if (wcslen(pe32.szExeFile) > 4 &&
                _wcsnicmp(pe32.szExeFile + (wcslen(pe32.szExeFile) - 4), L".exe", 4) != 0)
            {
                type |= PROC_OS; // OS system
            }

            DWORD dwErr = GetLastError();
            if (dwErr == ERROR_ACCESS_DENIED)
            {
                //LOG_ERROR("Open Process failed: %d", dwErr);
            }
            else if (dwErr == ERROR_INVALID_PARAMETER)
            {
                //Idle进程
                if (pe32.th32ProcessID != 0)
                {
                    // Invalid parameter, skip this process
                    continue;
                }
            }
        }

        g_vecProcessList.push_back(std::make_tuple(type, std::wstring(pe32.szExeFile), pe32.th32ProcessID,
            std::wstring(szCompanyName), std::wstring(szProductName), std::wstring(szDescription),
            GdiObjectCount, UserObjectCount, std::wstring(szFullPath)));
    } while (Process32Next(hSnapProcess, &pe32));

    CloseHandle(hSnapProcess);

    return 0;
}

VOID InitDlg(HWND hDlg)
{
    // Initialize the dialog box
    listProcess = GetDlgItem(hDlg, IDC_LIST_PROCESS);
    if (listProcess == NULL)
    {
        return;
    }
    ListView_SetExtendedListViewStyle(listProcess, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    LVCOLUMN list1;
    int col = 0;
    // Create columns
    list1.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT; // Mask
    list1.fmt = LVCFMT_LEFT; // Left align
    list1.cx = 0; // Column width
    list1.pszText = TEXT("隐藏");
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1); // Create column

    list1.pszText = TEXT("进程名");
    list1.cx = 300;
    list1.fmt = LVCFMT_LEFT;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("PID");
    list1.cx = 100;
    list1.fmt = LVCFMT_RIGHT;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("GDI对象");
    list1.cx = 100;
    list1.fmt = LVCFMT_RIGHT;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("句柄");
    list1.cx = 100;
    list1.fmt = LVCFMT_RIGHT;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("全路径");
    list1.cx = 600;
    list1.fmt = LVCFMT_LEFT; // Left align
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("服务");
    list1.cx = 150;
    list1.fmt = LVCFMT_LEFT;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("服务名称");
    list1.cx = 200;
    list1.fmt = LVCFMT_LEFT;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("架构");
    list1.cx = 100;
    list1.fmt = LVCFMT_CENTER;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("公司名称");
    list1.cx = 300;
    list1.fmt = LVCFMT_LEFT; // Left align
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("产品名称");
    list1.cx = 300;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("描述");
    list1.cx = 300;
    SendMessage(listProcess, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

}

static VOID FillList(HWND hDlg, BOOL bShowSystemProcess)
{
    ListView_DeleteAllItems(listProcess); // Clear the list view

    int idx = 0;
    for (const auto& process : g_vecProcessList)
    {
        int type = std::get<0>(process);
        if (!bShowSystemProcess)
        {
            if (type & PROC_OS)
            {
                continue;
            }
        }

        int dwPid = std::get<2>(process);
        int iGdiHandles = std::get<6>(process);
        int iUserHandles = std::get<7>(process);

        std::wstring strService = L"";
        std::wstring strServiceDisplay = L"";

        if (g_mapRunningServices.find(dwPid) != g_mapRunningServices.end())
        {
            type |= PROC_EX_SERVICE;
            strService = std::get<0>(g_mapRunningServices[dwPid]);
            strServiceDisplay = std::get<1>(g_mapRunningServices[dwPid]);
        }

        std::wstring strArch = L"";
        if (type & PROC_x64)
        {
            strArch = L"x64";
        }
        else if (type & PROC_x86)
        {
            strArch = L"x86";
        }

        TCHAR szType[10] = { 0 };
        _itot_s(type, szType, 10);

        int subIdx = 0;
        // Insert into list view
        LVITEM lvItem = { 0 };
        lvItem.mask = LVIF_TEXT;
        lvItem.iItem = idx;
        lvItem.iSubItem = subIdx++;
        lvItem.pszText = szType;
        ListView_InsertItem(listProcess, &lvItem);

        TCHAR szPid[64] = { 0 };
        TCHAR szGdiHandles[64] = { 0 };
        TCHAR szUserHandles[64] = { 0 };

        _stprintf_s(szPid, TEXT("%d"), dwPid);
        if (iGdiHandles >= 0)
        {
            _stprintf_s(szGdiHandles, TEXT("%d"), iGdiHandles);
        }
        if (iUserHandles >= 0)
        {
            _stprintf_s(szUserHandles, TEXT("%d"), iUserHandles);
        }

        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)std::get<1>(process).c_str());
        ListView_SetItemText(listProcess, idx, subIdx++, szPid);
        ListView_SetItemText(listProcess, idx, subIdx++, szGdiHandles);
        ListView_SetItemText(listProcess, idx, subIdx++, szUserHandles);
        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)std::get<8>(process).c_str());
        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)strService.c_str());
        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)strServiceDisplay.c_str());
        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)strArch.c_str());
        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)std::get<3>(process).c_str());
        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)std::get<4>(process).c_str());
        ListView_SetItemText(listProcess, idx, subIdx++, (LPTSTR)std::get<5>(process).c_str());
        idx++;
    }
}

static int CALLBACK CompareFunc(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort)
{
    TCHAR szText1[MAX_PATH] = { 0 };
    TCHAR szText2[MAX_PATH] = { 0 };

    ListView_GetItemText(listProcess, lParam1, lParamSort, szText1, MAX_PATH);
    ListView_GetItemText(listProcess, lParam2, lParamSort, szText2, MAX_PATH);

    if (sortFlag)
    {
        if (lParamSort == 2 || lParamSort == 3 || lParamSort == 4)
        {
            return _ttoi(szText1) - _ttoi(szText2);
        }
        return _tcsicmp(szText1, szText2);
    }
    else
    {
        if (lParamSort == 2 || lParamSort == 3 || lParamSort == 4)
        {
            return _ttoi(szText2) - _ttoi(szText1);
        }
        return _tcsicmp(szText2, szText1);
    }
}


static LRESULT CALLBACK processDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    static TCHAR szExePath[MAX_PATH] = { 0 };
    static TCHAR szPid[MAX_PATH] = { 0 };

    switch (message)
    {
    case WM_INITDIALOG:
        InitDlg(hDlg);
        return TRUE;
    case WM_SIZE:
    {
        RECT rc;
        GetClientRect(hDlg, &rc);

        MoveWindow(listProcess, 20, 100, rc.right - 40, rc.bottom - 120, TRUE);
    }
        break;
    case WM_TIMER:
        //FillList(hDlg); // Fill the list with process information
        break;
    case WM_NOTIFY:
    {
        int wmId = LOWORD(wParam);
        if (wmId == IDC_LIST_PROCESS)
        {
            NM_LISTVIEW* pnmv = (NM_LISTVIEW FAR*) lParam;
            LPNMLVCUSTOMDRAW lpNMCustomDraw = NULL;
            //LVCOLUMN col = { 0 };

            switch (pnmv->hdr.code)
            {
            case LVN_COLUMNCLICK:	//单击标题栏
                ListView_SortItemsEx(pnmv->hdr.hwndFrom, CompareFunc, pnmv->iSubItem);
                sortFlag = !sortFlag;
                break;
            case NM_RCLICK:		//右键单击某item
            {
                ListView_GetItemText(pnmv->hdr.hwndFrom, pnmv->iItem, 5, szExePath, MAX_PATH);
                ListView_GetItemText(pnmv->hdr.hwndFrom, pnmv->iItem, 2, szPid, MAX_PATH);

                //弹出右键菜单
                HMENU hMenu = LoadMenu(hInst, MAKEINTRESOURCE(IDR_MENU2));
                HMENU hSubMenu = GetSubMenu(hMenu, 0);
                POINT pt;
                GetCursorPos(&pt);
                TrackPopupMenu(hSubMenu, TPM_LEFTALIGN, pt.x, pt.y, 0, hDlg, NULL);
            }
            break;
            //双击
            case NM_DBLCLK:
            {
                ListView_GetItemText(pnmv->hdr.hwndFrom, pnmv->iItem, 5, szExePath, MAX_PATH);
                if (PathFileExists(szExePath))
                {
                    //打开文件
                    CHAR szCmd[MAX_PATH] = { 0 };
                    sprintf_s(szCmd, "explorer.exe /select,%ws", szExePath);
                    WinExec(szCmd, SW_SHOW);
                }
                else
                {
                    MessageBoxW(hDlg, L"文件不存在", L"MiFastEngine", MB_OK);
                }
            }
            break;
            case NM_CUSTOMDRAW:
                lpNMCustomDraw = (LPNMLVCUSTOMDRAW)lParam;

                //   First thing - check the draw stage. If it's the control's prepaint   
                //   stage, then tell Windows we want messages for every item.   
                if (CDDS_PREPAINT == lpNMCustomDraw->nmcd.dwDrawStage)
                {
                    SetWindowLongPtr(hDlg, DWLP_MSGRESULT, CDRF_NOTIFYITEMDRAW);
                    return CDRF_NOTIFYITEMDRAW;
                }
                else if (CDDS_ITEMPREPAINT == lpNMCustomDraw->nmcd.dwDrawStage)
                {
                    TCHAR szText[MAX_PATH] = { 0 };

                    ListView_GetItemText(lpNMCustomDraw->nmcd.hdr.hwndFrom, lpNMCustomDraw->nmcd.dwItemSpec,
                        0, szText, MAX_PATH);

                    int type = _ttoi(szText);
                    //   This is the prepaint stage for an item. Here's where we set the   
                    //   item's text color. Our return value will tell Windows to draw the   
                    //   item itself, but it will use the new color we set here. 
                    if (type & PROC_OTHER)
                    {
                        lpNMCustomDraw->clrText = RGB(0, 0, 255);

                        //   Tell Windows to paint the control itself.   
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
    case WM_CLOSE:
        EndDialog(hDlg, 0);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, 0);
            return TRUE;
        }
        else
        {
            WORD wID = LOWORD(wParam);
            switch (wID)
            {
            case IDC_CHECK1:
                //获取控件的勾选状态
                if (BST_CHECKED == IsDlgButtonChecked(hDlg, IDC_CHECK1))
                {
                    FillList(hDlg, FALSE);
                }
                else
                {
                    FillList(hDlg, TRUE);
                }
                break;
            case IDC_BUTTON_REFRESH:
            {
                EnableWindow(GetDlgItem(hDlgProcess, IDC_BUTTON_REFRESH), FALSE);
                SetDlgItemText(hDlgProcess, IDC_STATIC_TIPS, TEXT("正在获取进程列表，请稍侯……"));
                xEnumProcesses();
                xEnumServices();
                if (BST_CHECKED == IsDlgButtonChecked(hDlg, IDC_CHECK1))
                {
                    FillList(hDlg, FALSE);
                }
                else
                {
                    FillList(hDlg, TRUE);
                }
                SetDlgItemText(hDlgProcess, IDC_STATIC_TIPS, TEXT("进程列表获取完毕。"));
                EnableWindow(GetDlgItem(hDlgProcess, IDC_BUTTON_REFRESH), TRUE);
            }
                break;
            case ID_OPEN_FOLDER:
                if (PathFileExists(szExePath))
                {
                    //打开文件
                    CHAR szCmd[MAX_PATH] = { 0 };
                    sprintf_s(szCmd, "explorer.exe /select,%ws", szExePath);
                    WinExec(szCmd, SW_SHOW);
                }
                else
                {
                    MessageBoxW(hDlg, L"文件不存在", L"MiFastEngine", MB_OK);
                }
                break;
            case ID_OPEN_DLL:
                //if (PathFileExists(szExePath))
                {
                    DWORD dwPid = _ttoi(szPid);
                    CDlgDll::ShowModal(hDlg, dwPid);
                }
                //else
                //{
                //    MessageBoxW(hDlg, L"文件不存在", L"MiFastEngine", MB_OK);
                //}
                break;
            case ID_OPEN_HANDLE:
                if (PathFileExists(szExePath))
                {
                    DWORD dwPid = _ttoi(szPid);
                    CDlgHandle::ShowModal(hDlg, dwPid);
                }
                else
                {
                    MessageBoxW(hDlg, L"文件不存在", L"MiFastEngine", MB_OK);
                }
                break;
            case ID_OPEN_ATTR:
                if (PathFileExists(szExePath))
                {
                    //打开文件属性
                    SHELLEXECUTEINFO sei = { 0 };
                    sei.cbSize = sizeof(SHELLEXECUTEINFO);
                    sei.fMask = SEE_MASK_INVOKEIDLIST;
                    sei.hwnd = NULL;
                    sei.lpVerb = _T("properties");
                    sei.lpFile = szExePath;
                    sei.nShow = SW_SHOWNORMAL;

                    ShellExecuteEx(&sei);
                }
                else
                {
                    MessageBoxW(hDlg, L"文件不存在", L"xDrvTool", MB_OK);
                }
                break;
            default:
                break;
            }
        }
        break;
    }
    return FALSE;
}

VOID CenterDlg(HWND hDlg, int width, int height)
{
    RECT rc;
    GetWindowRect(hDlg, &rc);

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

    MoveWindow(hDlg, x, y, width, height, TRUE);
    UpdateWindow(hDlgProcess);
}

VOID CDlgProcess::Init(HINSTANCE hInst, HWND hWnd)
{
    hDlgProcess = CreateDialogParam(hInst, MAKEINTRESOURCE(IDD_DIALOG_PROC), hWnd, processDlgProc, NULL);

    HICON hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_MIFASTENGINETRAY));
    SendMessage(hDlgProcess, WM_SETICON, FALSE, (LPARAM)hIcon);

    CenterDlg(hDlgProcess, 1200, 800);
    ShowWindow(hDlgProcess, SW_HIDE);

    //std::thread t = std::thread(thread_enum_processes);
    //t.detach();

    EnableWindow(GetDlgItem(hDlgProcess, IDC_BUTTON_REFRESH), FALSE);
    SetDlgItemText(hDlgProcess, IDC_STATIC_TIPS, TEXT("正在获取进程列表，请稍侯……"));
    xEnumProcesses();
    xEnumServices();
    FillList(hDlgProcess, TRUE);
    SetDlgItemText(hDlgProcess, IDC_STATIC_TIPS, TEXT("进程列表获取完毕。"));
    EnableWindow(GetDlgItem(hDlgProcess, IDC_BUTTON_REFRESH), TRUE);

    //SetTimer(hDlgProcess, 1, 1000, NULL); // Set a timer to refresh the list every second
}

VOID CDlgProcess::ShowDlg(int nCmdShow)
{
    if (hDlgProcess)
    {
        ShowWindow(hDlgProcess, nCmdShow);
        UpdateWindow(hDlgProcess);
    }
}

#include "framework.h"
#include "CDlgDll.h"
#include "resource.h"
#include <Psapi.h>
#include <vector>
#include <string>
#include <xsdk.h>
#include <TlHelp32.h>

extern HINSTANCE hInst;                                // 当前实例

extern VOID CenterDlg(HWND hDlg, int width, int height);

static HWND hList = NULL;
static std::vector<std::tuple<int, std::wstring, std::wstring, std::wstring, std::wstring>> vecModules;

static VOID FillList(HWND hDlg, BOOL bShowSystemDll)
{
    ListView_DeleteAllItems(hList); // Clear the list view

    int idx = 0;
    for (const auto& dll : vecModules)
    {
        int type = std::get<0>(dll);
        if (idx > 0 && !bShowSystemDll && type == 0)
        {
            continue;
        }
        TCHAR buf[10] = { 0 };
        _itot_s(type, buf, 10);

        int subIdx = 0;
        // Insert into list view
        LVITEM lvItem = { 0 };
        lvItem.mask = LVIF_TEXT;
        lvItem.iItem = idx;
        lvItem.iSubItem = subIdx++;
        lvItem.pszText = buf;
        ListView_InsertItem(hList, &lvItem);

        memset(buf, 0, sizeof(buf));
        _itot_s(idx + 1, buf, 10);

        ListView_SetItemText(hList, idx, subIdx++, buf);
        ListView_SetItemText(hList, idx, subIdx++, (LPTSTR)std::get<1>(dll).c_str());
        ListView_SetItemText(hList, idx, subIdx++, (LPTSTR)std::get<2>(dll).c_str());
        ListView_SetItemText(hList, idx, subIdx++, (LPTSTR)std::get<3>(dll).c_str());
        ListView_SetItemText(hList, idx, subIdx++, (LPTSTR)std::get<4>(dll).c_str());
        idx++;
    }
}

static VOID InitDlg(HWND hDlg, DWORD dwPid)
{
    HICON hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_MIFASTENGINETRAY));
    SendMessage(hDlg, WM_SETICON, FALSE, (LPARAM)hIcon);

    CenterDlg(hDlg, 1100, 700);
    CheckDlgButton(hDlg, IDC_CHECK1, BST_CHECKED);

    hList = GetDlgItem(hDlg, IDC_LIST1);
    if (hList == NULL)
    {
        return;
    }
    //设置list接收CDDS_ITEMPREPAINT消息

    ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    LVCOLUMN list1;
    int col = 0;
    // Create columns
    list1.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT; // Mask
    list1.fmt = LVCFMT_LEFT; // Left align
    list1.cx = 0; // Column width
    list1.pszText = TEXT("隐藏");
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1); // Create column

    list1.pszText = TEXT("序号");
    list1.cx = 100;
    list1.fmt = LVCFMT_LEFT;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("模块路径");
    list1.cx = 700;
    list1.fmt = LVCFMT_LEFT;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("公司名称");
    list1.cx = 300;
    list1.fmt = LVCFMT_LEFT; // Left align
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("产品名称");
    list1.cx = 300;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("描述");
    list1.cx = 500;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    //HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, dwPid);
    //if (hProcess == NULL) {
    //    return;
    //}

    //WCHAR szExePath[MAX_PATH] = { 0 };
    //GetModuleFileNameEx(hProcess, NULL, szExePath, MAX_PATH);
    //std::wstring wstrTitle = L"模块信息 ";
    //wstrTitle += szExePath;
    //SetWindowText(hDlg, (LPTSTR)wstrTitle.c_str());

    //PathRemoveFileSpec(szExePath);
    vecModules.clear();
    WCHAR szExePath[MAX_PATH] = { 0 };

    HANDLE hModuleSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, dwPid);
    if (hModuleSnapshot != INVALID_HANDLE_VALUE)
    {
        MODULEENTRY32 me32;
        me32.dwSize = sizeof(MODULEENTRY32);

        if (Module32First(hModuleSnapshot, &me32))
        {
            int count = 1;
            do
            {
                int type = -1;
                WCHAR szFullPath[MAX_PATH] = { 0 };
                WCHAR szCompanyName[MAX_PATH] = { 0 };
                WCHAR szProductName[MAX_PATH] = { 0 };
                WCHAR szDescription[MAX_PATH] = { 0 };

                if (count == 1)
                {
                    wcscpy_s(szExePath, me32.szExePath);

                    std::wstring wstrTitle = L"模块信息 ";
                    wstrTitle += szExePath;
                    wstrTitle += L" : ";
                    wstrTitle += std::to_wstring(dwPid);
                    SetWindowText(hDlg, (LPTSTR)wstrTitle.c_str());

                    PathRemoveFileSpec(szExePath);
                }

                wcscpy_s(szFullPath, me32.szExePath);
                                
                // 获取公司名称、产品名称和描述
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("CompanyName"), szCompanyName, MAX_PATH);
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("ProductName"), szProductName, MAX_PATH);
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("FileDescription"), szDescription, MAX_PATH);

                if (_wcsicmp(szCompanyName, L"Microsoft Corporation") == 0)
                {
                    if (_wcsicmp(szProductName, L"Microsoft® Windows® Operating System") == 0)
                    {
                        type = 0; // OS system
                    }
                }
                else
                {
                    if (_wcsnicmp(szFullPath, szExePath, wcslen(szExePath)) == 0)
                    {
                        type = 1; //self module
                    }
                }

                vecModules.push_back(std::make_tuple(type, szFullPath, szCompanyName, szProductName, szDescription));
                count++;
            } while (Module32Next(hModuleSnapshot, &me32));
        }

        CloseHandle(hModuleSnapshot);
    }
    else
    {
        MessageBox(hDlg, TEXT("无访问权限！"), TEXT("MiFastEngine"), MB_ICONERROR);

        SendMessage(hDlg, WM_CLOSE, 0, 0);
        return;
    }
/*
    HMODULE hModules[1024];
    DWORD cbNeeded;
    std::vector<std::tuple<int, std::wstring, std::wstring, std::wstring, std::wstring>> vecModules;

    if (EnumProcessModules(hProcess, hModules, sizeof(hModules), &cbNeeded))
    {
        for (unsigned int i = 0; i < (cbNeeded / sizeof(HMODULE)); i++)
        {
            int type = -1;
            WCHAR szFullPath[MAX_PATH] = { 0 };
            WCHAR szCompanyName[MAX_PATH] = { 0 };
            WCHAR szProductName[MAX_PATH] = { 0 };
            WCHAR szDescription[MAX_PATH] = { 0 };
            if (GetModuleFileNameEx(hProcess, hModules[i], szFullPath, MAX_PATH))
            {
                // 获取公司名称、产品名称和描述
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("CompanyName"), szCompanyName, MAX_PATH);
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("ProductName"), szProductName, MAX_PATH);
                xsdk::Util_File::GetFileVersionString(szFullPath, _T("FileDescription"), szDescription, MAX_PATH);

                if (_wcsicmp(szCompanyName, L"Microsoft Corporation") == 0)
                {
                    if (_wcsicmp(szProductName, L"Microsoft® Windows® Operating System") == 0)
                    {
                        type = 0; // OS system
                    }
                }
                else
                {
                    if (_wcsnicmp(szFullPath, szExePath, wcslen(szExePath)) == 0)
                    {
                        type = 1; //self module
                    }
                }

                vecModules.push_back(std::make_tuple(type, szFullPath, szCompanyName, szProductName, szDescription));
            }
        }
    }
    else {
    }

    CloseHandle(hProcess);
*/

    FillList(hDlg, FALSE);

}

static bool sortFlag = false;
static int CALLBACK CompareFunc(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort)
{
    TCHAR szText1[MAX_PATH] = { 0 };
    TCHAR szText2[MAX_PATH] = { 0 };

    ListView_GetItemText(hList, lParam1, lParamSort, szText1, MAX_PATH);
    ListView_GetItemText(hList, lParam2, lParamSort, szText2, MAX_PATH);

    if (sortFlag)
    {
        if (lParamSort == 0)
        {
            return _ttoi(szText1) - _ttoi(szText2);
        }
        return _tcsicmp(szText1, szText2);
    }
    else
    {
        if (lParamSort == 0)
        {
            return _ttoi(szText2) - _ttoi(szText1);
        }
        return _tcsicmp(szText2, szText1);
    }
}

static LRESULT CALLBACK DlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_INITDIALOG:
        InitDlg(hDlg, (DWORD)lParam);
        return TRUE;
    case WM_CLOSE:
        EndDialog(hDlg, 0);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wParam))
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

        case IDOK:
            EndDialog(hDlg, 0);
            return TRUE;
        }
        break;
    case WM_SIZE:
    {
        RECT rc;
        GetClientRect(hDlg, &rc);
        HWND hList = GetDlgItem(hDlg, IDC_LIST1);
        if (hList)
        {
            MoveWindow(hList, 20, 20 + 50, rc.right - 40, rc.bottom - 40 - 50, TRUE);
        }
    }
    break;
    case WM_NOTIFY:
    {
        int wmId = LOWORD(wParam);
        if (wmId == IDC_LIST1)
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
                    TCHAR szText2[MAX_PATH] = { 0 };

                    ListView_GetItemText(lpNMCustomDraw->nmcd.hdr.hwndFrom, lpNMCustomDraw->nmcd.dwItemSpec,
                        0, szText, MAX_PATH); 
                    ListView_GetItemText(lpNMCustomDraw->nmcd.hdr.hwndFrom, lpNMCustomDraw->nmcd.dwItemSpec,
                        3, szText2, MAX_PATH);
                    if (_tcsicmp(szText, _T("-1")) == 0)
                    {
                        //   This is the prepaint stage for an item. Here's where we set the   
                        //   item's text color. Our return value will tell Windows to draw the   
                        //   item itself, but it will use the new color we set here. 

                        if (_tcsicmp(szText2, _T("Microsoft Corporation")) == 0)
                        {
                            lpNMCustomDraw->clrText = RGB(0, 0, 255);
                            //lpNMCustomDraw->clrTextBk = RGB(255, 255, 0);
                        }
                        else
                        {
                            lpNMCustomDraw->clrText = RGB(255, 0, 0);
                            lpNMCustomDraw->clrTextBk = RGB(255, 255, 0);
                        }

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

    }
    return FALSE;
}

VOID CDlgDll::ShowModal(HWND hParentDlg, DWORD dwPid)
{
    DialogBoxParam(hInst, MAKEINTRESOURCE(IDD_DIALOG_DLLS), hParentDlg, DlgProc, (LPARAM)dwPid);
}

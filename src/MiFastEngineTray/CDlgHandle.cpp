#include <phnt_windows.h>
#include <phnt.h>
#include <windows.h>
#include "CDlgHandle.h"
#include "resource.h"
#include <Psapi.h>
#include <vector>
#include <string>
#include <xsdk.h>
#include <map>
#include <ShlObj.h>
#include <algorithm>

extern HINSTANCE hInst;                                // 当前实例

extern VOID CenterDlg(HWND hDlg, int width, int height);

static HWND hList = NULL;

static std::map<int, std::wstring> mapObjectType;
static std::vector<std::tuple<std::wstring, std::wstring, SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX>> vecHandleList;


static NTSTATUS xGetObjectName(
    _In_ HANDLE Handle,
    _Out_ std::wstring& ObjectName
)
{
    NTSTATUS status;
    POBJECT_NAME_INFORMATION buffer;
    ULONG bufferSize;

    bufferSize = 0x200;
    buffer = (POBJECT_NAME_INFORMATION)malloc(bufferSize);
    memset(buffer, 0, bufferSize);

    // A loop is needed because the I/O subsystem likes to give us the wrong return lengths...
    do
    {
        status = NtQueryObject(
            Handle,
            ObjectNameInformation,
            buffer,
            bufferSize,
            &bufferSize
        );

        if (status == STATUS_BUFFER_OVERFLOW || status == STATUS_INFO_LENGTH_MISMATCH ||
            status == STATUS_BUFFER_TOO_SMALL)
        {
            free(buffer);
            buffer = (POBJECT_NAME_INFORMATION)malloc(bufferSize);
            memset(buffer, 0, bufferSize);
        }
        else
        {
            break;
        }
    } while (FALSE);

    if (NT_SUCCESS(status) && buffer->Name.Buffer != NULL)
    {
        ObjectName = std::wstring(buffer->Name.Buffer);
    }

    free(buffer);

    return status;
}

static NTSTATUS xGetFileObjectName(
    _In_ HANDLE FileHandle,
    _Out_ std::wstring& FileName
)
{
    NTSTATUS status;
    ULONG bufferSize;
    PFILE_NAME_INFORMATION buffer;
    IO_STATUS_BLOCK isb;

    bufferSize = sizeof(FILE_NAME_INFORMATION) + MAX_PATH;
    buffer = (PFILE_NAME_INFORMATION)malloc(bufferSize);
    memset(buffer, 0, bufferSize);

    status = NtQueryInformationFile(
        FileHandle,
        &isb,
        buffer,
        bufferSize,
        FileNameInformation
    );

    if (status == STATUS_BUFFER_OVERFLOW)
    {
        bufferSize = sizeof(FILE_NAME_INFORMATION) + buffer->FileNameLength + sizeof(UNICODE_NULL);
        free(buffer);
        buffer = (PFILE_NAME_INFORMATION)malloc(bufferSize);
        memset(buffer, 0, bufferSize);

        status = NtQueryInformationFile(
            FileHandle,
            &isb,
            buffer,
            bufferSize,
            FileNameInformation
        );
    }

    if (!NT_SUCCESS(status))
    {
        free(buffer);
        return status;
    }

    if(buffer && buffer->FileName != NULL)
        FileName = std::wstring(buffer->FileName);
    free(buffer);

    return status;
}

typedef struct X_THREAD_PARAM_
{
    HANDLE FileHandle;
    WCHAR wszName[MAX_PATH];
}X_THREAD_PARAM, *PX_THREAD_PARAM;

DWORD threadGetFileObjectName(
    LPVOID lpThreadParameter
)
{
    PX_THREAD_PARAM pParam = (PX_THREAD_PARAM)lpThreadParameter;

    NTSTATUS status;
    ULONG bufferSize;
    PFILE_NAME_INFORMATION buffer;
    IO_STATUS_BLOCK isb;

    bufferSize = sizeof(FILE_NAME_INFORMATION) + MAX_PATH;
    buffer = (PFILE_NAME_INFORMATION)malloc(bufferSize);
    memset(buffer, 0, bufferSize);

    status = NtQueryInformationFile(
        pParam->FileHandle,
        &isb,
        buffer,
        bufferSize,
        FileNameInformation
    );

    if (status == STATUS_BUFFER_OVERFLOW)
    {
        bufferSize = sizeof(FILE_NAME_INFORMATION) + buffer->FileNameLength + sizeof(UNICODE_NULL);
        free(buffer);
        buffer = (PFILE_NAME_INFORMATION)malloc(bufferSize);
        memset(buffer, 0, bufferSize);

        status = NtQueryInformationFile(
            pParam->FileHandle,
            &isb,
            buffer,
            bufferSize,
            FileNameInformation
        );
    }

    if (!NT_SUCCESS(status))
    {
        free(buffer);
        return status;
    }

    if (buffer && buffer->FileName != NULL && buffer->FileNameLength < MAX_PATH)
    {
        wcsncpy_s(pParam->wszName, buffer->FileName, buffer->FileNameLength);
    }
    free(buffer);

    return status;
}

static NTSTATUS xGetFileObjectNameTimeout(
    _In_ HANDLE FileHandle,
    _Out_ std::wstring& FileName,
    _In_ DWORD dwTimeoutMs
)
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;

    PX_THREAD_PARAM pParam = (PX_THREAD_PARAM)malloc(sizeof(X_THREAD_PARAM));
    memset(pParam, 0, sizeof(X_THREAD_PARAM));
    pParam->FileHandle = FileHandle;

    HANDLE hThread = CreateThread(NULL, 0, threadGetFileObjectName, pParam, NULL, NULL);
    if (hThread)
    {
        DWORD dwRet = WaitForSingleObject(hThread, dwTimeoutMs);
        if (dwRet == WAIT_TIMEOUT)
        {
            TerminateThread(hThread, -1);
            status = STATUS_TIMEOUT;
        }
        else
        {
            FileName = std::wstring(pParam->wszName);
            status = STATUS_SUCCESS;
        }
        CloseHandle(hThread);
    }

    free(pParam);

    return status;
}

static VOID xEnumObjectTypeName()
{
#define PTR_ADD_OFFSET(Pointer, Offset) ((PVOID)((ULONG_PTR)(Pointer) + (ULONG_PTR)(Offset)))
#define ALIGN_UP_BY(Address, Align) (((ULONG_PTR)(Address) + (Align) - 1) & ~((Align) - 1))
#define ALIGN_UP(Address, Type) ALIGN_UP_BY(Address, sizeof(Type))

#define PH_FIRST_OBJECT_TYPE(pObjectTypes) \
    PTR_ADD_OFFSET((pObjectTypes), ALIGN_UP(sizeof(OBJECT_TYPES_INFORMATION), ULONG_PTR))

#define PH_NEXT_OBJECT_TYPE(ObjectType) \
    PTR_ADD_OFFSET((ObjectType), sizeof(OBJECT_TYPE_INFORMATION) + \
    ALIGN_UP((ObjectType)->TypeName.MaximumLength, ULONG_PTR))

    NTSTATUS status = 0;
    ULONG returnLength = 0;
    UCHAR retTypeIndex = -1;

    //query object type information
    POBJECT_TYPES_INFORMATION pObjectTypes = NULL;

    while ((status = NtQueryObject(
        NULL,
        ObjectTypesInformation,
        pObjectTypes,
        returnLength,
        &returnLength
    )) == STATUS_INFO_LENGTH_MISMATCH)
    {
        if (pObjectTypes)
            free(pObjectTypes);

        pObjectTypes = (POBJECT_TYPES_INFORMATION)malloc(returnLength);
        memset(pObjectTypes, 0, returnLength);
    }

    if (NT_SUCCESS(status) && pObjectTypes)
    {
        //printf("NumberOfTypes: %d\n", pObjectTypes->NumberOfTypes);
        if (pObjectTypes)
        {
            POBJECT_TYPE_INFORMATION pObjectType = (POBJECT_TYPE_INFORMATION)PH_FIRST_OBJECT_TYPE(pObjectTypes);

            mapObjectType.clear();
            for (ULONG i = 0; i < pObjectTypes->NumberOfTypes; i++)
            {
                mapObjectType[pObjectType->TypeIndex] =
                    std::wstring(pObjectType->TypeName.Buffer);

                pObjectType = (POBJECT_TYPE_INFORMATION)PH_NEXT_OBJECT_TYPE(pObjectType);
            }
        }
    }
    else
    {
        printf("xEnumpObjectTypes failed, status: 0x%08X\n", status);
    }

    if (pObjectTypes)
        free(pObjectTypes);
}

static VOID xEnumProcessHandles(DWORD dwPid)
{
    xEnumObjectTypeName();

    NTSTATUS status;
    PSYSTEM_HANDLE_INFORMATION_EX pSystemHandleInformationEx = NULL;
    ULONG ulReturnLength = 0;

    while ((status = NtQuerySystemInformation(SystemExtendedHandleInformation,
        pSystemHandleInformationEx,
        ulReturnLength,
        &ulReturnLength)) == STATUS_INFO_LENGTH_MISMATCH)
    {
        if (pSystemHandleInformationEx)
            free(pSystemHandleInformationEx);
        pSystemHandleInformationEx = (PSYSTEM_HANDLE_INFORMATION_EX)malloc(ulReturnLength);
        memset(pSystemHandleInformationEx, 0, ulReturnLength);
    }

    if (NT_SUCCESS(status) && pSystemHandleInformationEx)
    {
        HANDLE hProcessHandle = OpenProcess(PROCESS_DUP_HANDLE, FALSE, dwPid);

        vecHandleList.clear();
        for (ULONG i = 0; i < pSystemHandleInformationEx->NumberOfHandles; i++)
        {
            SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX HandleInfo = pSystemHandleInformationEx->Handles[i];
            //filte other handle
            if (HandleInfo.UniqueProcessId != dwPid)
                continue;

            HANDLE dupHandle = NULL;
            if (hProcessHandle != NtCurrentProcess())
            {
                status = NtDuplicateObject(
                    hProcessHandle,
                    (HANDLE)HandleInfo.HandleValue,
                    NtCurrentProcess(),
                    &dupHandle,
                    0,
                    0,
                    0
                );
            }

            std::wstring wstrTypeName = L"";
            if (mapObjectType.find(HandleInfo.ObjectTypeIndex) != mapObjectType.end())
            {
                wstrTypeName = mapObjectType[HandleInfo.ObjectTypeIndex];
            }

            std::wstring wstrHandleName = L"";
            if (dupHandle)
            {
                if (wstrTypeName == std::wstring(L"File"))
                {
                    if ((HandleInfo.GrantedAccess & SYNCHRONIZE) != 0)
                    {
                        status = xGetFileObjectNameTimeout(dupHandle, wstrHandleName, 50);
                    }
                    else
                    {
                        status = xGetFileObjectName(dupHandle, wstrHandleName);
                    }
                }
                else
                {
                    status = xGetObjectName(dupHandle, wstrHandleName);
                }
            }

            vecHandleList.push_back(std::make_tuple(
                wstrTypeName,
                wstrHandleName,
                pSystemHandleInformationEx->Handles[i]
                ));

            if (dupHandle && hProcessHandle != NtCurrentProcess())
                NtClose(dupHandle);
        }

        if (hProcessHandle)
        {
            CloseHandle(hProcessHandle);
        }

        //sort by type name
        std::sort(vecHandleList.begin(), vecHandleList.end(),
            [](const std::tuple<std::wstring, std::wstring, SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX>& a,
                const std::tuple<std::wstring, std::wstring, SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX>& b)
            {
                return std::get<0>(a) < std::get<0>(b);
            });
    }
    else
    {
        printf("NtQuerySystemInformation failed, status: 0x%08X", status);
    }

    if (pSystemHandleInformationEx != NULL)
        free(pSystemHandleInformationEx);
}

static VOID UpdateList(HWND hDlg, BOOL bShowNoName)
{
    int idx = 0;
    for (const auto& handle : vecHandleList)
    {
        std::wstring wstrTypeName = std::get<0>(handle);
        std::wstring wstrHandleName = std::get<1>(handle);
        SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX handleInfoEx = std::get<2>(handle);

        if (wstrHandleName.empty() && !bShowNoName)
        {
            continue;
        }

        TCHAR buf[64] = { 0 };
        _itot_s(idx + 1, buf, 10);

        int subIdx = 0;
        // Insert into list view
        LVITEM lvItem = { 0 };
        lvItem.mask = LVIF_TEXT;
        lvItem.iItem = idx;
        lvItem.iSubItem = subIdx++;
        lvItem.pszText = buf; ;
        ListView_InsertItem(hList, &lvItem);

        ListView_SetItemText(hList, idx, subIdx++, (LPTSTR)wstrTypeName.c_str());
        ListView_SetItemText(hList, idx, subIdx++, (LPTSTR)wstrHandleName.c_str());

        memset(buf, 0, sizeof(buf));
        _stprintf_s(buf, TEXT("0x%08X"), (DWORD)handleInfoEx.HandleValue);
        ListView_SetItemText(hList, idx, subIdx++, buf);

        memset(buf, 0, sizeof(buf));
        _stprintf_s(buf, TEXT("0x%08X"), handleInfoEx.HandleAttributes);
        ListView_SetItemText(hList, idx, subIdx++, buf);

        memset(buf, 0, sizeof(buf));
        _stprintf_s(buf, TEXT("0x%p"), handleInfoEx.Object);
        ListView_SetItemText(hList, idx, subIdx++, buf);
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
    list1.cx = 100; // Column width
    list1.pszText = TEXT("序号");
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1); // Create column

    list1.pszText = TEXT("类型");
    list1.cx = 200;
    list1.fmt = LVCFMT_LEFT;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("名称");
    list1.cx = 1000;
    list1.fmt = LVCFMT_LEFT; // Left align
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("值");
    list1.cx = 200;
    list1.fmt = LVCFMT_RIGHT;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("属性");
    list1.cx = 200;
    list1.fmt = LVCFMT_RIGHT;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    list1.pszText = TEXT("地址");
    list1.cx = 250;
    list1.fmt = LVCFMT_RIGHT;
    SendMessage(hList, LVM_INSERTCOLUMN, col++, (LPARAM)&list1);

    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, dwPid);
    if (hProcess == NULL) {
        MessageBox(hDlg, TEXT("无访问权限！"), TEXT("MiFastEngine"), MB_ICONERROR);

        SendMessage(hDlg, WM_CLOSE, 0, 0);
        return;
    }

    WCHAR szExePath[MAX_PATH] = { 0 };
    GetModuleFileNameEx(hProcess, NULL, szExePath, MAX_PATH);
    std::wstring wstrTitle = L"句柄信息 ";
    wstrTitle += szExePath;
    wstrTitle += L" : ";
    wstrTitle += std::to_wstring(dwPid);
    SetWindowText(hDlg, (LPTSTR)wstrTitle.c_str());
    
    CloseHandle(hProcess);

    xEnumProcessHandles(dwPid);

    UpdateList(hDlg, FALSE);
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
            ListView_DeleteAllItems(hList);

            //获取控件的勾选状态
            if (BST_CHECKED == IsDlgButtonChecked(hDlg, IDC_CHECK1))
            {
                UpdateList(hDlg, FALSE);
            }
            else
            {
                UpdateList(hDlg, TRUE);
            }
            break;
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

VOID CDlgHandle::ShowModal(HWND hParentDlg, DWORD dwPid)
{
    DialogBoxParam(hInst, MAKEINTRESOURCE(IDD_DIALOG_HANDLES), hParentDlg, DlgProc, (LPARAM)dwPid);
}

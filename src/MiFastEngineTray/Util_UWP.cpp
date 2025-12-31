#include "Util_UWP.h"
#include <iostream>
#include <string>
#include <appmodel.h>
#include "Log.h"

// 用于EnumChildWindows的回调数据结构
struct EnumWindowsCallbackArgs
{
    DWORD targetProcessId;
    HWND coreWindowHwnd;
};

// 枚举子窗口的回调函数，查找CoreWindow
BOOL CALLBACK EnumChildWindowsCallback(HWND hWnd, LPARAM lParam)
{
    EnumWindowsCallbackArgs* args = reinterpret_cast<EnumWindowsCallbackArgs*>(lParam);
    
    DWORD windowProcessId = 0;
    GetWindowThreadProcessId(hWnd, &windowProcessId);
    
    // 获取窗口类名
    WCHAR className[256] = { 0 };
    GetClassName(hWnd, className, 256);
    
    // 查找CoreWindow类型的窗口（UWP应用的主窗口）
    if (wcscmp(className, L"Windows.UI.Core.CoreWindow") == 0)
    {
        args->coreWindowHwnd = hWnd;
        return FALSE; // 找到后停止枚举
    }
    
    return TRUE; // 继续枚举
}

// 获取当前在 ApplicationFrameHost.exe 中运行的 UWP 应用信息
UwpAppInfo Util_UWP::GetCurrentUwpAppInAppFrameHost(HWND hWnd, DWORD AppHostProcessId)
{
    UwpAppInfo appInfo{};

    try
    {
        // 1. 枚举ApplicationFrameHost窗口的子窗口，查找CoreWindow
        EnumWindowsCallbackArgs args{};
        args.targetProcessId = AppHostProcessId;
        args.coreWindowHwnd = nullptr;
        
        EnumChildWindows(hWnd, EnumChildWindowsCallback, reinterpret_cast<LPARAM>(&args));
        
        if (args.coreWindowHwnd == nullptr)
        {
            // 未找到CoreWindow，可能不是UWP应用或应用未完全加载
            LOG_WARN("未找到CoreWindow，可能不是UWP应用或应用未完全加载");
            return appInfo;
        }
        
        // 2. 获取CoreWindow的进程ID（这是实际的UWP应用进程）
        DWORD uwpProcessId = 0;
        GetWindowThreadProcessId(args.coreWindowHwnd, &uwpProcessId);
        
        if (uwpProcessId == 0 || uwpProcessId == AppHostProcessId)
        {
            LOG_WARN("获取UWP进程ID失败或进程ID无效");
            return appInfo;
        }
        
        LOG_INFO("找到UWP应用进程ID: %d", uwpProcessId);
        appInfo.ProcessId = uwpProcessId;
        
        // 3. 获取窗口标题作为应用名称的备选方案
        WCHAR windowTitle[512] = { 0 };
        GetWindowText(args.coreWindowHwnd, windowTitle, 512);
        
        // 4. 打开UWP应用进程，获取PackageFamilyName
        HANDLE hUwpProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, uwpProcessId);
        if (hUwpProcess)
        {
            WCHAR szFullName[MAX_PATH] = { 0 };
            DWORD dwSize = MAX_PATH;
            // 获取ImageFileName
            if (QueryFullProcessImageName(hUwpProcess, 0, szFullName, &dwSize))
            {
                wcscpy_s(appInfo.ExeName, szFullName);
            }

            WCHAR packageFamilyName[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1] = { 0 };
            UINT32 packageFamilyNameLength = PACKAGE_FAMILY_NAME_MAX_LENGTH + 1;
            
            LONG result = GetPackageFamilyName(hUwpProcess, &packageFamilyNameLength, packageFamilyName);
            
            if (result == ERROR_SUCCESS)
            {
                LOG_INFO("获取到PackageFamilyName: %ws", packageFamilyName);
                
                // 5. 使用PackageFamilyName查找对应的Package
                wmd::PackageManager packageManager;
                wfc::IIterable<wam::Package> packages = packageManager.FindPackagesForUser(L"");
                
                for (const auto& package : packages)
                {
                    try
                    {
                        winrt::hstring familyName = package.Id().FamilyName();
                        
                        if (familyName == winrt::hstring(packageFamilyName))
                        {
                            appInfo.Package = package;
                            
                            LOG_INFO("找到匹配的包: %ws", package.DisplayName().c_str());
                            
                            // 获取安装路径
                            try
                            {
                                winrt::Windows::Storage::StorageFolder installLocation = package.InstalledLocation();
                                LOG_INFO("包安装路径: %ws", installLocation.Path().c_str());
                            }
                            catch (...)
                            {
                                // 某些包可能无法访问安装位置
                                LOG_WARN("无法访问包的安装位置");
                            }
                            
                            // 尝试获取AppInfo
                            try
                            {
                                winrt::Windows::Foundation::IAsyncOperation<wfc::IVectorView<winrt::Windows::ApplicationModel::Core::AppListEntry>> asyncOp = 
                                    package.GetAppListEntriesAsync();
                                wfc::IVectorView<winrt::Windows::ApplicationModel::Core::AppListEntry> appListEntries = asyncOp.get();
                                
                                if (appListEntries.Size() > 0)
                                {
                                    winrt::Windows::ApplicationModel::Core::AppListEntry appEntry = appListEntries.GetAt(0);
                                    
                                    // 获取AppInfo
                                    wam::AppInfo appInfoObj = appEntry.AppInfo();
                                    if (appInfoObj)
                                    {
                                        appInfo.AppInfo = appInfoObj;
                                    }
                                    
                                    // 更新DisplayName为更准确的应用名称
                                    try
                                    {
                                        wam::AppDisplayInfo displayInfo = appEntry.DisplayInfo();
                                        LOG_INFO("更新显示名称为: %ws", displayInfo.DisplayName().c_str());
                                    }
                                    catch (...)
                                    {
                                        LOG_WARN("无法获取应用显示信息");
                                    }
                                }
                            }
                            catch (...)
                            {
                                // 忽略获取AppListEntries失败的情况
                                LOG_WARN("无法获取应用列表条目");
                            }
                            
                            break;
                        }
                    }
                    catch (...)
                    {
                        // 忽略单个包处理失败
                        continue;
                    }
                }
            }
            else if (result == APPMODEL_ERROR_NO_PACKAGE)
            {
                // 不是UWP应用
                LOG_WARN("进程 %d 不是UWP应用", uwpProcessId);
            }
            else
            {
                LOG_ERROR("GetPackageFamilyName失败，错误码: 0x%08X", result);
            }
            
            CloseHandle(hUwpProcess);
        }
        else
        {
            LOG_ERROR("打开进程 %d 失败，错误码: %d", uwpProcessId, GetLastError());
        }
    }
    catch (winrt::hresult_error const& ex)
    {
        LOG_ERROR("枚举UWP包时出错: %ws (HRESULT: 0x%08X)", ex.message().c_str(), ex.code());
    }
    catch (...)
    {
        LOG_ERROR("枚举UWP包时发生未知错误");
    }

    return appInfo;
}

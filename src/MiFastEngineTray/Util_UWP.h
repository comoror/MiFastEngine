#pragma once

#include <Windows.h>
#include <winrt/Windows.Management.Deployment.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Foundation.Collections.h>

#pragma comment(lib, "WindowsApp.lib")  // 链接Windows应用库

// 命名空间别名，简化代码
namespace wmd = winrt::Windows::Management::Deployment;
namespace wam = winrt::Windows::ApplicationModel;
namespace wfc = winrt::Windows::Foundation::Collections;

// 定义存储UWP应用信息的结构体（对应C#的元组）
struct UwpAppInfo
{
    DWORD ProcessId{ 0 };
    WCHAR ExeName[MAX_PATH]{ 0 };
    wam::Package Package{ nullptr };
    wam::AppInfo AppInfo{ nullptr };
};

namespace Util_UWP
{
    UwpAppInfo GetCurrentUwpAppInAppFrameHost(HWND hWnd, DWORD AppHostProcessId);
};


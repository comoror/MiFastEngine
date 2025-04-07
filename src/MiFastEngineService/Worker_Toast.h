#pragma once
#include <string>

namespace Worker_Toast
{
    void ShowToast(int eventType);
    void ShowToastEx(int eventType, const std::wstring& title, const std::wstring& content);
};


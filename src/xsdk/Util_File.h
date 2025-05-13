#pragma once

#include <string>

namespace xsdk
{
	namespace Util_File
	{
		time_t GetFileCreateTimeA(std::string strFile);

		BOOL	GetFileVersionString(LPCTSTR pFileName, LPCTSTR pName /* = NULL */, LPTSTR ptBuf, UINT lenBuf);
		INT64	GetFileSize(LPCTSTR pFileName);
	}
};


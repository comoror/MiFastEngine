#include <iostream>
#include <io.h>
#include "CCsvLogger.h"
#include "Util_String.h"

CCsvLogger::CCsvLogger():_bIsClosing(false)
{
	char buffer[MAX_PATH] = { 0 };

	GetModuleFileNameA(NULL, buffer, MAX_PATH);
	char* p = strrchr(buffer, '\\');
	*p = 0;
	_strLogPath = std::string(buffer).append("\\");
}

CCsvLogger::~CCsvLogger()
{
	LogClose();
}

void CCsvLogger::LogConfig(const char* log_path)
{
	if ((log_path != NULL) && (strnlen_s(log_path, MAX_PATH) > 0) && (_access_s(log_path, 0) != ENOENT))
	{
		_strLogPath = log_path;
	}

}

void CCsvLogger::CsvConfig(const char* log_name, const char* csvheader, int maxfilesize)
{
	std::unique_lock<std::mutex>	lock(_mtxMap);

	SYSTEMTIME ct;
	GetLocalTime(&ct);

	if (maxfilesize == 0)
	{
		maxfilesize = MAX_LOG_SIZE_DEFAULT;
	}

	if (_mapThreadLog.find(log_name) == _mapThreadLog.end())
	{
		CThreadCsvLog* pLog = new CThreadCsvLog(_strLogPath.c_str(), log_name, csvheader, ct, maxfilesize);
		_mapThreadLog[log_name] = pLog;
	}
}

void CCsvLogger::LogClose()
{
	std::unique_lock<std::mutex>	lock(_mtxMap);
	_bIsClosing = true;

	for (auto& it : _mapThreadLog)
	{
		CThreadCsvLog* pLog = it.second;
		delete pLog;
		pLog = NULL;
	}

	_mapThreadLog.clear();
}

//void CCsvLogger::LogCreate(const char* filename)
//{
//	std::unique_lock<std::mutex>	lock(_mtxMap);
//	_bIsClosing = false;
//
//	if (_mapThreadLog.find(filename) == _mapThreadLog.end())
//	{
//		CThreadCsvLog* pLog = new CThreadCsvLog(_strLogPath.c_str(), filename);
//		_mapThreadLog[filename] = pLog;
//	}
//}
//
//void CCsvLogger::LogClose(const char* filename)
//{
//	std::unique_lock<std::mutex>	lock(_mtxMap);
//
//	if (_mapThreadLog.find(filename) != _mapThreadLog.end())
//	{
//		_mapThreadLog[filename]->Stop();
//		_mapThreadLog.erase(filename);
//	}
//}

void CCsvLogger::Log(const char* filename, const char* buf, size_t buf_len)
{
	if (_bIsClosing)
	{
		return;
	}

	{
		std::unique_lock<std::mutex>	lock(_mtxMap);

		if (_mapThreadLog.find(filename) == _mapThreadLog.end())
		{
			return;
		}
		else
		{
			SYSTEMTIME ct;
			GetLocalTime(&ct);
			_mapThreadLog[filename]->WriteLog(ct, buf, buf_len);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////////
//
/////////////////////////////////////////////////////////////////////////////////////////////////

CThreadCsvLog::CThreadCsvLog(const char* filepath, const char* filename, const char* csvheader, SYSTEMTIME ct, int maxfilesize):
	_uPid(0),
	_hFile(nullptr),
	_strPath(filepath),
	_strFile(filename),
	_strCsvHeader(csvheader),
	_iMaxFileSize(maxfilesize),
	_bExit(false)
{
	char szTime[128];
	sprintf_s(szTime, _countof(szTime), "-%4d-%02d-%02d-%02d-%02d-%02d",
		ct.wYear, ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond);

	std::string strFilePath = "";
	strFilePath.append(_strPath).append(_strFile).append(szTime).append(".csv");

	_hFile = _fsopen(strFilePath.c_str(), "a+, ccs=UTF-8", _SH_DENYWR);
	if (_hFile != NULL)
	{
		_uPid = GetCurrentProcessId();

		std::wstring wstrHeader = util_string::string2wstring(_strCsvHeader);
		fwrite(wstrHeader.c_str(), 2, wstrHeader.length(), _hFile);
		fflush(_hFile);

		Run();
	}
}

CThreadCsvLog::~CThreadCsvLog()
{
	Stop();
}

void CThreadCsvLog::Run()
{
	_thread = std::thread([&]()
	{
		while (true)
		{
			{
				std::lock_guard<std::mutex>	lock(_mtxQueue);

				while (!_queueLog.empty())
				{
					auto p = _queueLog.front();

					try
					{
						std::string strLog = std::string(p.buf);
						if (!strLog.empty())
						{
							if (_hFile)
							{
								std::wstring wstr = util_string::utf8string2wstring(strLog);
								fwrite(wstr.c_str(), 2, wstr.length(), _hFile);
								fflush(_hFile);

								long pos = ftell(_hFile);
								if (pos > _iMaxFileSize)
								{
									fclose(_hFile);
									_hFile = NULL;

									SYSTEMTIME ct;
									GetLocalTime(&ct);

									char szTime[128];
									sprintf_s(szTime, _countof(szTime), "-%4d-%02d-%02d-%02d-%02d-%02d",
										ct.wYear, ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond);

									std::string strFilePath = "";
									strFilePath.append(_strPath).append(_strFile).append(szTime).append(".csv");

									_hFile = _fsopen(strFilePath.c_str(), "w+, ccs=UTF-8", _SH_DENYWR);
									if (_hFile)
									{
										std::wstring wstrHeader = util_string::string2wstring(_strCsvHeader);
										fwrite(wstrHeader.c_str(), 2, wstrHeader.length(), _hFile);
										fflush(_hFile);
									}
								}
							}
						}

						if (p.buf)
						{
							free(p.buf);
						}
					}
					catch (...)
					{

					}

					_queueLog.pop();
				}
			}

			if(_bExit)
			{
				break;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
	});
}

void CThreadCsvLog::Stop()
{
	_bExit = true;

	if (_thread.joinable())
	{
		_thread.join();
	}
	if (_hFile)
	{
		fclose(_hFile);
		_hFile = NULL;
	}
}

void CThreadCsvLog::WriteLog(SYSTEMTIME ct, const char* buf, size_t buf_len)
{
	if (_hFile == NULL)
	{
		return;
	}

	STRUCT_LOG log = { 0 };
	//log.sTime = ct;
	//log.uTid = GetCurrentThreadId();
	log.buf = (char*)malloc(buf_len + 1);
	if (log.buf)
	{
		memset(log.buf, 0, buf_len + 1);
		memcpy_s(log.buf, buf_len + 1, buf, buf_len);
	}

	{
		std::lock_guard<std::mutex>	lock(_mtxQueue);
		_queueLog.push(log);
	}
}
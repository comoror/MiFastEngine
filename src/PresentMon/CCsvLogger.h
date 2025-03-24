#pragma once

#include <map>
#include <string>
#include <future>
#include <queue>
#include <mutex>
#include <Windows.h>

#define MAX_LOG_SIZE_DEFAULT	1024*1024*100	//10M

struct STRUCT_LOG
{
	//SYSTEMTIME	sTime;			
	//uint32_t	uTid;
	char*		buf;
};

class CThreadCsvLog
{
public:
	CThreadCsvLog(const char* filepath, const char* filename, const char* csvheader, SYSTEMTIME ct, int maxfilesize);
	~CThreadCsvLog();

	void WriteLog(SYSTEMTIME ct, const char* buf, size_t buf_len);
	void Stop();

private:
	void Run();

private:
	uint32_t			_uPid;
	FILE*				_hFile;
	std::string			_strPath;
	std::string			_strFile;
	std::string			_strCsvHeader;
	int					_iMaxFileSize;

	bool				_bExit;
	std::thread			_thread;

	std::mutex						_mtxQueue;
	std::queue<STRUCT_LOG>			_queueLog;
};

class CCsvLogger
{
public:
	static CCsvLogger& getInstance()
	{
		static CCsvLogger _singleInstance;
		return _singleInstance;
	}

private:
	CCsvLogger();
	~CCsvLogger();

public:
	void LogConfig(const char* log_path);
	void CsvConfig(const char* log_name, const char* csvheader, int maxfilesize = 0);
	void LogClose();

	//void LogCreate(const char* filename);	//主动创建一个日志
	//void LogClose(const char* filename);	//主动关闭一个日志
	void Log(const char* filename,const char* buf, size_t buf_len);

private:
	bool								_bIsClosing;
	std::string							_strLogPath;

	std::mutex							_mtxMap;
	std::map<std::string, CThreadCsvLog*>	_mapThreadLog;
};


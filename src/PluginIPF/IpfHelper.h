#pragma once

#include <ipf_core_api.h>

class IpfHelper
{
private:
	IpfHelper();
	~IpfHelper();

	IpfHelper(const IpfHelper&) = delete;
	IpfHelper& operator=(const IpfHelper&) = delete;

public:
	static IpfHelper& getInstance()
	{
		static IpfHelper _singleInstance;
		return _singleInstance;
	}

	bool Connect(const char* app_name, const char* app_desp);
	void Disconnect();

	bool IsConnected();
	bool GetData(const char* cmd, esif_data_type_t dataType, unsigned int* data);
	bool SetData(const char* cmd, esif_data_type_t dataType, unsigned int* data);

private:
	bool ReConnect();

	char m_app_name[ESIF_NAME_LEN] = { 0 };
	char m_app_desc[ESIF_DESC_LEN] = { 0 };

	IpfSession_t session = IPF_INVALID_SESSION;
	IpfSessionInfo session_info = { 0 };
};


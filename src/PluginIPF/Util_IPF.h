#pragma once

#include <ipf_core_api.h>

namespace Util_IPF
{
	bool Connect(const char* app_name, const char* app_desp);
	void Disconnect();

	bool IsConnected();
	bool GetData(const char* cmd, esif_data_type_t dataType, unsigned int* data);
};


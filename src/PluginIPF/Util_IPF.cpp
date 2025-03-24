#include "pch.h"
#include "Util_IPF.h"
#include <ipf_core_api.h>

#ifdef _WIN64
    #ifdef _DEBUG
        #pragma comment(lib, "x64/Debug/ipfcorelib.lib")
    #else
        #pragma comment(lib, "x64/Release/ipfcorelib.lib")
    #endif
#endif

#pragma comment(lib, "Cfgmgr32.lib")

#define IPF_SESSIONINFO_REVISION_V1     1   // First Revision
#define IPF_SESSIONINFO_REVISION        IPF_SESSIONINFO_REVISION_V1

#define PROGRAM_VERSION             IPF_APP_VERSION
#define PROGRAM_SERVERADDR          PUBLIC_SERVERADDR   // Use PUBLIC_SERVERADDR for operations requiring only read permission

#define IPF_SESSION_START_RETRIES   10       // By default, we do not retry connection

static IpfSession_t session = IPF_INVALID_SESSION;
static IpfSessionInfo session_info = { 0 };

bool Util_IPF::Connect(const char* app_name, const char* app_desp)
{
    session_info.v1.revision = IPF_SESSIONINFO_REVISION;
    strcpy_s(session_info.v1.appName, app_name);
    strcpy_s(session_info.v1.appDescription, app_desp);
    strcpy_s(session_info.v1.serverAddr, ELEVATED_SERVERADDR);
    strcpy_s(session_info.v1.appVersion, PROGRAM_VERSION);

    esif_error_t rc = IpfCore_Init();
    if (ESIF_OK != rc) 
    {
        LOG_INFO("=================IpfCore_Init failed err:%ld\n=================", rc);
        return false;
    }

    int startRetries = 0;
    //
    // Creates a session object for use when connecting to the server using
    // IpfCore_SessionConnect.
    //
    // SessionInfo parameter contains the AppName, which must be unique within ESIF.
    // If AppName is blank, pass NULL as sessionInfo, which will use the IPF defaults.
    // The Server SDK Version will be returned to the caller if SessionInfo is not NULL.
    //
    IpfSessionInfo* info = (session_info.v1.appName[0] ? &session_info : NULL);
    session = IpfCore_SessionCreate(info);
    LOG_INFO("Connecting to %s (SDK %s)...\n", (info
        && info->v1.serverAddr[0] ? info->v1.serverAddr : DEFAULT_SERVERADDR), (info
            && info->v1.sdkVersion[0] ? info->v1.sdkVersion : "NA"));

    if (session != IPF_INVALID_SESSION) 
    {
        //
        // Establish a connection with the server using the specified session object
        //
        // We try multiple times in case the server is not running initially
        // Note:  Default is to try only once!
        //

        do 
        {
            static int i = 0;
            rc = IpfCore_SessionConnect(session);
            if (rc != ESIF_OK) 
            {
                LOG_INFO("=================IpfCore_SessionConnect[%d] failed err:%ld\n=================", ++i, rc);
                Sleep(100);
            }
        } while (rc != ESIF_OK && (++startRetries < IPF_SESSION_START_RETRIES) && rc != ESIF_E_SESSION_ALREADY_STARTED);
    }
    if (rc == ESIF_E_SESSION_ALREADY_STARTED || rc == ESIF_OK) 
    {
        return true;
    }

    return false;
}

void Util_IPF::Disconnect()
{
    //
    // Stop the session and close the connection associated with the session
    //
    // After IpfCore_SessionDisconnect is called, the session object may not be used
    // for access until IpfCore_SessionConnect is called again with the object to open
    // a new session
    //
    IpfCore_SessionDisconnect(session);
    IpfCore_SessionDestroy(session);
    session = IPF_INVALID_SESSION;

    //
    // Clean up the CORE API after use.
    // IpfCore_Exit should be called after all other CORE API functions.
    //
    IpfCore_Exit();
}

bool Util_IPF::IsConnected()
{
    return (session != IPF_INVALID_SESSION);
}

bool GetData(const char* cmd, esif_data_type_t dataType, unsigned int* data)
{
	if (session == IPF_INVALID_SESSION)
	{
		return false;
	}

    esif_error_t rc = ESIF_E_NO_MEMORY;

    EsifData command = { ESIF_DATA_STRING, (void*)cmd, strlen(cmd) + 1, strlen(cmd)};
    u32 response_value = 0;

    /* Note use of ESIF_DATA_POWER as the type.  This is required for correct units for the power */
    EsifData response = { dataType, data, sizeof(response_value), 0 };

    rc = IpfCore_SessionExecute(session, &command, NULL, &response);
    if (ESIF_OK != rc)
    {
        LOG_INFO("cmd(%s) failed: %s(%d)\n", cmd, esif_rc_str(rc), rc);
        Util_IPF::Disconnect();
        if (Util_IPF::Connect(session_info.v1.appName, session_info.v1.appDescription))
        {
            rc = IpfCore_SessionExecute(session, &command, NULL, &response);
            if (ESIF_OK != rc)
            {
                LOG_INFO("cmd(%s) failed again: %s(%d)", cmd, esif_rc_str(rc), rc);
            }
        }
        else
        {
            LOG_INFO("IpfConnect retry failed.");
        }
    }

    return rc == ESIF_OK;
}

bool Util_IPF::GetCpuPower(unsigned int* cpu_power)
{
	return GetData("execute-primitive TCPU GET_RAPL_POWER", ESIF_DATA_POWER, cpu_power);
}

bool Util_IPF::GetCpuTDP(unsigned int* cpu_tdp)
{
	return GetData("execute-primitive TCPU GET_PROC_THERMAL_DESIGN_POWER", ESIF_DATA_POWER, cpu_tdp);
}

bool Util_IPF::GetCpuPowerLimit1(unsigned int* cpu_pl1)
{
	return GetData("execute-primitive TCPU GET_RAPL_POWER_LIMIT_1", ESIF_DATA_POWER, cpu_pl1);
}

bool Util_IPF::GetCpuPowerLimit2(unsigned int* cpu_pl2)
{
	return GetData("execute-primitive TCPU GET_RAPL_POWER_LIMIT_2", ESIF_DATA_POWER, cpu_pl2);
}

bool Util_IPF::GetCpuTemperature(unsigned int* cpu_temp)
{
	return GetData("execute-primitive TCPU GET_TEMPERATURE", ESIF_DATA_TEMPERATURE, cpu_temp);
}


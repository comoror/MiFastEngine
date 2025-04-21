#include "pch.h"
#include "IpfHelper.h"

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

bool IpfHelper::Connect(const char* app_name, const char* app_desp)
{
    strcpy_s(m_app_name, app_name);
    strcpy_s(m_app_desc, app_desp);

    return ReConnect();
}

bool IpfHelper::ReConnect()
{
    session_info.v1.revision = IPF_SESSIONINFO_REVISION;
    strcpy_s(session_info.v1.appName, m_app_name);
    strcpy_s(session_info.v1.appDescription, m_app_desc);
    strcpy_s(session_info.v1.serverAddr, ELEVATED_SERVERADDR);
    strcpy_s(session_info.v1.appVersion, PROGRAM_VERSION);

    esif_error_t rc = IpfCore_Init();
    if (ESIF_OK != rc) 
    {
        LOG_ERROR("IpfCore_Init failed err:%ld", rc);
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
    LOG_INFO("Connecting to %s (SDK %s)...", (info
        && info->v1.serverAddr[0] ? info->v1.serverAddr : DEFAULT_SERVERADDR), (info
            && info->v1.sdkVersion[0] ? info->v1.sdkVersion : "NA"));

    if (session != IPF_INVALID_SESSION)
    {
        rc = IpfCore_SessionConnect(session);
        if (rc != ESIF_OK)
        {
            LOG_ERROR("IpfCore_SessionConnect failed err:%ld", rc);
        }
    }
    if (rc == ESIF_E_SESSION_ALREADY_STARTED || rc == ESIF_OK) 
    {
        LOG_INFO("Connect IPF ok");
        return true;
    }
    return false;
}

void IpfHelper::Disconnect()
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

bool IpfHelper::IsConnected()
{
    return (session != IPF_INVALID_SESSION);
}

bool IpfHelper::GetData(const char* cmd, esif_data_type_t dataType, unsigned int* data)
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
        LOG_ERROR("cmd(%s) failed: %s(%d)", cmd, esif_rc_str(rc), rc);
        Disconnect();
        if (ReConnect())
        {
            rc = IpfCore_SessionExecute(session, &command, NULL, &response);
            if (ESIF_OK != rc)
            {
                LOG_ERROR("cmd(%s) failed again: %s(%d)", cmd, esif_rc_str(rc), rc);
            }
            else
            {
                //LOG_INFO("cmd(%s) success.", cmd);
            }
        }
        else
        {
            LOG_ERROR("IpfConnect retry failed.");
        }
    }
    else
    {
        //LOG_INFO("cmd(%s) success.", cmd);
    }

    return rc == ESIF_OK;
}

bool IpfHelper::SetData(const char* cmd, esif_data_type_t dataType, unsigned int* data)
{
    if (session == IPF_INVALID_SESSION)
    {
        return false;
    }

    esif_error_t rc = ESIF_E_NO_MEMORY;

    EsifData command = { ESIF_DATA_STRING, (void*)cmd, strlen(cmd) + 1, strlen(cmd) };
    u32 request_value = 0;

    /* Note use of ESIF_DATA_POWER as the type.  This is required for correct units for the power */
    EsifData request = { dataType, NULL, sizeof(request_value), sizeof(request_value) };
    //
    // Initialize the request buffer to point to the limit settings
    //
    request.buf_ptr = data;

    rc = IpfCore_SessionExecute(session, &command, &request, NULL);
    if (ESIF_OK != rc)
    {
        LOG_ERROR("cmd(%s) failed: %s(%d)", cmd, esif_rc_str(rc), rc);
        Disconnect();
        if (ReConnect())
        {
            rc = IpfCore_SessionExecute(session, &command, &request, NULL);
            if (ESIF_OK != rc)
            {
                LOG_ERROR("cmd(%s) failed again: %s(%d)", cmd, esif_rc_str(rc), rc);
            }
            else
            {
                LOG_INFO("cmd(%s) success.", cmd);
            }
        }
        else
        {
            LOG_ERROR("IpfConnect retry failed.");
        }
    }
    else
    {
        LOG_INFO("cmd(%s) success.", cmd);
    }

    return rc == ESIF_OK;
}

IpfHelper::IpfHelper()
{
}
IpfHelper::~IpfHelper()
{
    Disconnect();
}

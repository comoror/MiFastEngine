#include "pch.h"
#include "MonitorEtw.h"
#include "DecoderContext.hpp"

#include <evntrace.h>
#include <strsafe.h>
#include <locale.h>

#define UIUnresponsiveness 0x40000

#define LOGSESSION_NAME L"MiFastEngine-UIDelay"


static TRACEHANDLE traceHandle;
static HANDLE g_hExitEvent = NULL;
static HANDLE g_hReadyEvent = NULL;
static std::thread g_thread;

// {1BBF11AA-E9E4-4CD5-9E03-751FC40B81C1}
static const GUID SessionGuid =
{ 0x1bbf11aa, 0xe9e4, 0x4cd5, { 0x9e, 0x3, 0x75, 0x1f, 0xc4, 0xb, 0x81, 0xc1 } };


//Microsoft-Windows-Win32k {8C416C79-D49B-4F01-A467-E56D3AA8234C}
static const GUID ETW_PROVIDER_GUID =
{ 0x8C416C79, 0xD49B, 0x4F01, { 0xA4, 0x67, 0xE5, 0x6D, 0x3A, 0xA8, 0x23, 0x4C } };


VOID WINAPI EventRecordCallback1(PEVENT_RECORD pEventRecord) {
    if (!IsEqualGUID(pEventRecord->EventHeader.ProviderId, ETW_PROVIDER_GUID)) {
        return;
    }

    try {
        // We expect that the EVENT_TRACE_LOGFILE.Context pointer was set with a
        // pointer to a DecoderContext. ProcessTrace will put the Context value
        // into EVENT_RECORD.UserContext.
        DecoderContext* pContext = static_cast<DecoderContext*>(pEventRecord->UserContext);

        // The actual decoding work is done in PrintEventRecord.
        pContext->PrintEventRecord(pEventRecord);
    } catch (std::exception const& ex) {
        wprintf(L"\nERROR: %hs\n", ex.what());
    }
}

static DWORD WINAPI Win32TracingThread(LPVOID Parameter) {
    LOG_INFO("processing trace...\n");
    auto ptStatus = ProcessTrace(&traceHandle, 1, NULL, NULL);
    if (ptStatus != ERROR_SUCCESS && ptStatus != ERROR_CANCELLED) {
        LOG_INFO("ProcessTrace ´íÎó´úÂë: %d\n", ptStatus);
    }
    return (0);
}

static void EventConsume(CONST WCHAR* wszSessionName, HANDLE hReadyEvent) {
    //Event consumers should :
    //1. Initialize the memory for this structure to zero.

    EVENT_TRACE_LOGFILE loggerInfo = { 0 };

    //2. If reading from an ETL file, set LogFileName to the path to the file.Otherwise(i.e.
    // if reading from a real - time session), set LoggerName to the name of the session and
    // set ProcessTraceMode to PROCESS_TRACE_MODE_REAL_TIME.

    loggerInfo.LoggerName = (LPWSTR)wszSessionName;
    loggerInfo.ProcessTraceMode = EVENT_TRACE_REAL_TIME_MODE | PROCESS_TRACE_MODE_EVENT_RECORD;

    //3. If using EventRecordCallback(recommended), set EventRecordCallback to the address of
    // your event record callback function, set Context to a value to be provided to your
    // callback, and add PROCESS_TRACE_MODE_EVENT_RECORD to ProcessTraceMode.Otherwise(i.e.
    // if using EventCallback), set EventCallback to the address of your event callback function.

    //loggerInfo.EventRecordCallback = (PEVENT_RECORD_CALLBACK)EventRecordCallback;
    //loggerInfo.Context = NULL;

    DecoderContext context(NULL);
    loggerInfo.EventRecordCallback = (PEVENT_RECORD_CALLBACK)EventRecordCallback1;
    loggerInfo.Context = &context;

    //DecoderContext2 context(NULL);
    //loggerInfo.EventRecordCallback = (PEVENT_RECORD_CALLBACK)EventRecordCallback2;
    //loggerInfo.Context = &context;

    //4. If you need a callback after each buffer is processed, set BufferCallback to the
    // address of your buffer callback function.

    //loggerInfo.BufferCallback = BufferCallback;

    //5. If you want the original raw timestamp data instead of the processed timestamp,
    // add PROCESS_TRACE_MODE_RAW_TIMESTAMP to ProcessTraceMode.

    LOG_INFO("opening trace...\n");
    //6. Call OpenTrace.Note that if successful, OpenTrace function will fill in members
    // of this structure with information from the trace data source.
    traceHandle = OpenTrace(&loggerInfo);

    //7. Call ProcessTrace with the handle returned by OpenTrace.
    //      - ProcessTrace will invoke your event callback function for each event.
    //      - ProcessTrace will invoke your buffer callback function(if provided) after
    //          finishing each buffer and will include an instance of the EVENT_TRACE_LOGFILE
    //          structure with trace processing status information.

    // calling thread will be blocked until BufferCallback returns FALSE or all events are delivered
    // or CloseTrace is called
    DWORD ThreadID;
    HANDLE ThreadHandle = CreateThread(0, 0, Win32TracingThread, 0, 0, &ThreadID);

    SetEvent(hReadyEvent);
    WaitForSingleObject(g_hExitEvent, INFINITE);

    //8. After trace processing completes, call CloseTrace to close the handle that was returned by OpenTrace.
    if ((TRACEHANDLE)INVALID_HANDLE_VALUE != traceHandle) {
        LOG_INFO("in cleanup...\n");
        ULONG ctStatus = CloseTrace(traceHandle);
        LOG_INFO("trace closing... 0x%08X\n", ctStatus);
    }
    if (ThreadHandle != NULL) {
        WaitForSingleObject(ThreadHandle, INFINITE);
        CloseHandle(ThreadHandle);
    }
    LOG_INFO("exit EventConsume\n");
}

int threadEtwMonitor(HANDLE hReadyEvent) {
    setlocale(LC_ALL, "chs");

    LOG_INFO("entering main program...\n");

    int bufferSize = sizeof(EVENT_TRACE_PROPERTIES) + sizeof(LOGSESSION_NAME) + sizeof(WCHAR);
    auto pSessionProperties = static_cast<PEVENT_TRACE_PROPERTIES>(malloc(bufferSize));
    if (NULL == pSessionProperties) {
        LOG_ERROR("malloc failed\n");
        return -1;
    }

    ZeroMemory(pSessionProperties, bufferSize);

    pSessionProperties->Wnode.BufferSize = bufferSize;

    pSessionProperties->Wnode.Guid = SessionGuid;
    pSessionProperties->Wnode.ClientContext = 1; //QPC clock resolution
    pSessionProperties->Wnode.Flags = WNODE_FLAG_TRACED_GUID;

    //pSessionProperties->FlushTimer = 0;
    //pSessionProperties->EnableFlags = EVENT_TRACE_FLAG_PROCESS | EVENT_TRACE_FLAG_PROCESS_COUNTERS;
    pSessionProperties->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    pSessionProperties->LogFileNameOffset = 0;
    pSessionProperties->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
    StringCbCopy((STRSAFE_LPWSTR)((char*)pSessionProperties + pSessionProperties->LoggerNameOffset), sizeof(LOGSESSION_NAME), LOGSESSION_NAME);

    // stop any previous session
    ControlTrace(0, LOGSESSION_NAME, pSessionProperties, EVENT_TRACE_CONTROL_STOP);

    LOG_INFO("starting trace...\n");

    ULONG ulStatus = 0;
    TRACEHANDLE sessionHandle = NULL;

    ulStatus = StartTraceW(static_cast<PTRACEHANDLE>(&sessionHandle), LOGSESSION_NAME, pSessionProperties);
    _ASSERT(ulStatus == ERROR_SUCCESS);
    _ASSERT(sessionHandle != NULL);

    LOG_INFO("enabling trace...\n");

    // Enable the provider with Custom flags and level
    ENABLE_TRACE_PARAMETERS params = { 0 };
    params.Version = ENABLE_TRACE_PARAMETERS_VERSION_2;

    ulStatus = EnableTraceEx2(sessionHandle,
                              &ETW_PROVIDER_GUID,
                              EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                              TRACE_LEVEL_INFORMATION,
                              UIUnresponsiveness,
                              0,
                              0,
                              &params);
    _ASSERT(ulStatus == ERROR_SUCCESS);

    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (g_hExitEvent != NULL) {
        EventConsume(LOGSESSION_NAME, hReadyEvent);
    } else {
        LOG_ERROR("CreateEvent failed\n");
    }

    ulStatus = EnableTraceEx2(sessionHandle, &ETW_PROVIDER_GUID, EVENT_CONTROL_CODE_DISABLE_PROVIDER, 0, 0, 0, 0, nullptr);
    _ASSERT(ulStatus == ERROR_SUCCESS);

    ulStatus = ControlTrace(sessionHandle, nullptr, pSessionProperties, EVENT_TRACE_CONTROL_STOP);
    _ASSERT(ulStatus == ERROR_SUCCESS);

    free(pSessionProperties);

    LOG_INFO("exiting main program...\n");

    return 0;
}


int StartMonitorEtw() {
    if (g_hExitEvent != NULL) {
        SetEvent(g_hExitEvent);

        //wait thread exit
        if (g_thread.joinable()) {
            g_thread.join();
        }

        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }

    if (g_hReadyEvent == NULL) {
        g_hReadyEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    }
    g_thread = std::thread(threadEtwMonitor, g_hReadyEvent);

    DWORD dwRet = WaitForSingleObject(g_hReadyEvent, 10000);
    if (dwRet == WAIT_OBJECT_0) {
        LOG_INFO("EtwMonitor start success\n");
        return 0;
    } else {
        LOG_ERROR("EtwMonitor start fail: %d\n", dwRet);
        return -1;
    }
}


int StopMonitorEtw() {
    if (g_hExitEvent != NULL) {
        SetEvent(g_hExitEvent);

        //wait thread exit
        if (g_thread.joinable()) {
            g_thread.join();
        }

        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }

    if (g_hReadyEvent != NULL) {
        CloseHandle(g_hReadyEvent);
        g_hReadyEvent = NULL;
    }

    return 0;
}
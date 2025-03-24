

#include <fltKernel.h>
#include <dontuse.h>

#include "common.h"
#include "reg.h"

#pragma prefast(disable:__WARNING_ENCODE_MEMBER_FUNCTION_POINTER, "Not valid for kernel mode drivers")

PFLT_FILTER gFilterHandle = NULL;
ULONG_PTR OperationStatusCtx = 1;

PFLT_PORT 	gServerPort = NULL;
PFLT_PORT 	gClientPort = NULL;
ULONG       gTraceFlags = 0;


#define LOG_ERROR       0x00000001
#define LOG_INFO		0x00000002
#define LOG_TRACE		0x00000004
#define LOG_DEBUG		0x00000008

#define MyDbg(format,...)	DbgPrint("[MiFastEngineDrv]%s(%d)!"##format,__FUNCTION__,__LINE__, __VA_ARGS__)
#define DBG_PRINT( _dbgLevel, _string )          \
    (FlagOn(gTraceFlags,(_dbgLevel)) ?              \
        MyDbg _string :                          \
        ((int)0))

/*************************************************************************
    Prototypes
*************************************************************************/

EXTERN_C_START

DRIVER_INITIALIZE DriverEntry;
NTSTATUS
DriverEntry (
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath
    );

NTSTATUS
MiFastEngineDrvInstanceSetup (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_SETUP_FLAGS Flags,
    _In_ DEVICE_TYPE VolumeDeviceType,
    _In_ FLT_FILESYSTEM_TYPE VolumeFilesystemType
    );

VOID
MiFastEngineDrvInstanceTeardownStart (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_TEARDOWN_FLAGS Flags
    );

VOID
MiFastEngineDrvInstanceTeardownComplete (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_TEARDOWN_FLAGS Flags
    );

NTSTATUS
MiFastEngineDrvUnload (
    _In_ FLT_FILTER_UNLOAD_FLAGS Flags
    );

NTSTATUS
MiFastEngineDrvInstanceQueryTeardown (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_QUERY_TEARDOWN_FLAGS Flags
    );

FLT_PREOP_CALLBACK_STATUS
MiFastEngineDrvPreOperation (
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _Flt_CompletionContext_Outptr_ PVOID *CompletionContext
    );

VOID
MiFastEngineDrvOperationStatusCallback (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ PFLT_IO_PARAMETER_BLOCK ParameterSnapshot,
    _In_ NTSTATUS OperationStatus,
    _In_ PVOID RequesterContext
    );

FLT_POSTOP_CALLBACK_STATUS
MiFastEngineDrvPostOperation (
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_opt_ PVOID CompletionContext,
    _In_ FLT_POST_OPERATION_FLAGS Flags
    );

FLT_PREOP_CALLBACK_STATUS
MiFastEngineDrvPreOperationNoPostOperation (
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _Flt_CompletionContext_Outptr_ PVOID *CompletionContext
    );

BOOLEAN
MiFastEngineDrvDoRequestOperationStatus(
    _In_ PFLT_CALLBACK_DATA Data
    );

FLT_POSTOP_CALLBACK_STATUS
MiFastEngineDrvPostCreate(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_opt_ PVOID CompletionContext,
    _In_ FLT_POST_OPERATION_FLAGS Flags
);

EXTERN_C_END

//
//  Assign text sections for each routine.
//

#ifdef ALLOC_PRAGMA
#pragma alloc_text(INIT, DriverEntry)
#pragma alloc_text(PAGE, MiFastEngineDrvUnload)
#pragma alloc_text(PAGE, MiFastEngineDrvInstanceQueryTeardown)
#pragma alloc_text(PAGE, MiFastEngineDrvInstanceSetup)
#pragma alloc_text(PAGE, MiFastEngineDrvInstanceTeardownStart)
#pragma alloc_text(PAGE, MiFastEngineDrvInstanceTeardownComplete)
#endif

//
//  operation registration
//

CONST FLT_OPERATION_REGISTRATION Callbacks[] = {

    { IRP_MJ_CREATE,
      0,
      NULL,
      MiFastEngineDrvPostCreate },

#if 0 // TODO - List all of the requests to filter.
    { IRP_MJ_CREATE_NAMED_PIPE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_CLOSE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_READ,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_WRITE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_QUERY_INFORMATION,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_SET_INFORMATION,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_QUERY_EA,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_SET_EA,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_FLUSH_BUFFERS,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_QUERY_VOLUME_INFORMATION,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_SET_VOLUME_INFORMATION,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_DIRECTORY_CONTROL,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_FILE_SYSTEM_CONTROL,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_DEVICE_CONTROL,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_INTERNAL_DEVICE_CONTROL,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_SHUTDOWN,
      0,
      MiFastEngineDrvPreOperationNoPostOperation,
      NULL },                               //post operations not supported

    { IRP_MJ_LOCK_CONTROL,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_CLEANUP,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_CREATE_MAILSLOT,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_QUERY_SECURITY,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_SET_SECURITY,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_QUERY_QUOTA,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_SET_QUOTA,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_PNP,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_ACQUIRE_FOR_SECTION_SYNCHRONIZATION,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_RELEASE_FOR_SECTION_SYNCHRONIZATION,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_ACQUIRE_FOR_MOD_WRITE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_RELEASE_FOR_MOD_WRITE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_ACQUIRE_FOR_CC_FLUSH,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_RELEASE_FOR_CC_FLUSH,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_FAST_IO_CHECK_IF_POSSIBLE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_NETWORK_QUERY_OPEN,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_MDL_READ,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_MDL_READ_COMPLETE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_PREPARE_MDL_WRITE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_MDL_WRITE_COMPLETE,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_VOLUME_MOUNT,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

    { IRP_MJ_VOLUME_DISMOUNT,
      0,
      MiFastEngineDrvPreOperation,
      MiFastEngineDrvPostOperation },

#endif // TODO

    { IRP_MJ_OPERATION_END }
};

//
//  This defines what we want to filter with FltMgr
//

CONST FLT_REGISTRATION FilterRegistration = {

    sizeof( FLT_REGISTRATION ),         //  Size
    FLT_REGISTRATION_VERSION,           //  Version
    0,                                  //  Flags

    NULL,                               //  Context
    Callbacks,                          //  Operation callbacks

    MiFastEngineDrvUnload,                           //  MiniFilterUnload

    MiFastEngineDrvInstanceSetup,                    //  InstanceSetup
    MiFastEngineDrvInstanceQueryTeardown,            //  InstanceQueryTeardown
    MiFastEngineDrvInstanceTeardownStart,            //  InstanceTeardownStart
    MiFastEngineDrvInstanceTeardownComplete,         //  InstanceTeardownComplete

    NULL,                               //  GenerateFileName
    NULL,                               //  GenerateDestinationFileName
    NULL                                //  NormalizeNameComponent

};



NTSTATUS
MiFastEngineDrvInstanceSetup (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_SETUP_FLAGS Flags,
    _In_ DEVICE_TYPE VolumeDeviceType,
    _In_ FLT_FILESYSTEM_TYPE VolumeFilesystemType
    )
/*++

Routine Description:

    This routine is called whenever a new instance is created on a volume. This
    gives us a chance to decide if we need to attach to this volume or not.

    If this routine is not defined in the registration structure, automatic
    instances are always created.

Arguments:

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance and its associated volume.

    Flags - Flags describing the reason for this attach request.

Return Value:

    STATUS_SUCCESS - attach
    STATUS_FLT_DO_NOT_ATTACH - do not attach

--*/
{
    UNREFERENCED_PARAMETER( FltObjects );
    UNREFERENCED_PARAMETER( Flags );
    UNREFERENCED_PARAMETER( VolumeDeviceType );
    UNREFERENCED_PARAMETER( VolumeFilesystemType );

    PAGED_CODE();

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvInstanceSetup: Entered\n") );

    return STATUS_SUCCESS;
}


NTSTATUS
MiFastEngineDrvInstanceQueryTeardown (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_QUERY_TEARDOWN_FLAGS Flags
    )
/*++

Routine Description:

    This is called when an instance is being manually deleted by a
    call to FltDetachVolume or FilterDetach thereby giving us a
    chance to fail that detach request.

    If this routine is not defined in the registration structure, explicit
    detach requests via FltDetachVolume or FilterDetach will always be
    failed.

Arguments:

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance and its associated volume.

    Flags - Indicating where this detach request came from.

Return Value:

    Returns the status of this operation.

--*/
{
    UNREFERENCED_PARAMETER( FltObjects );
    UNREFERENCED_PARAMETER( Flags );

    PAGED_CODE();

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvInstanceQueryTeardown: Entered\n") );

    return STATUS_SUCCESS;
}


VOID
MiFastEngineDrvInstanceTeardownStart (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_TEARDOWN_FLAGS Flags
    )
/*++

Routine Description:

    This routine is called at the start of instance teardown.

Arguments:

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance and its associated volume.

    Flags - Reason why this instance is being deleted.

Return Value:

    None.

--*/
{
    UNREFERENCED_PARAMETER( FltObjects );
    UNREFERENCED_PARAMETER( Flags );

    PAGED_CODE();

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvInstanceTeardownStart: Entered\n") );
}


VOID
MiFastEngineDrvInstanceTeardownComplete (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ FLT_INSTANCE_TEARDOWN_FLAGS Flags
    )
/*++

Routine Description:

    This routine is called at the end of instance teardown.

Arguments:

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance and its associated volume.

    Flags - Reason why this instance is being deleted.

Return Value:

    None.

--*/
{
    UNREFERENCED_PARAMETER( FltObjects );
    UNREFERENCED_PARAMETER( Flags );

    PAGED_CODE();

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvInstanceTeardownComplete: Entered\n") );
}


/*************************************************************************
    MiniFilter initialization and unload routines.
*************************************************************************/

NTSTATUS
DriverEntry (
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath
    )
/*++

Routine Description:

    This is the initialization routine for this miniFilter driver.  This
    registers with FltMgr and initializes all global data structures.

Arguments:

    DriverObject - Pointer to driver object created by the system to
        represent this driver.

    RegistryPath - Unicode string identifying where the parameters for this
        driver are located in the registry.

Return Value:

    Routine can return non success error codes.

--*/
{
    NTSTATUS status;

    PSECURITY_DESCRIPTOR sd = NULL;
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING uniPortString;		//应用层通信端口名

    UNREFERENCED_PARAMETER( RegistryPath );
    DbgPrint("MiFastEngineDrv!DriverEntry: Entered\n");

    //get trace flags from registry
    status = xGetValueKey(RegistryPath->Buffer, L"DebugFlags", REG_DWORD, &gTraceFlags, sizeof(ULONG), NULL);
    if (!NT_SUCCESS(status))
    {
        DbgPrint("MiFastEngineDrv!DriverEntry: xGetValueKey failed:%08x\n", status);
        gTraceFlags = 0;
    }
    else
    {
        DbgPrint("MiFastEngineDrv!DriverEntry: gTraceFlags:%08x\n", gTraceFlags);
    }

    //
    //  Register with FltMgr to tell it our callback routines
    //

    status = FltRegisterFilter(DriverObject,
        &FilterRegistration,
        &gFilterHandle);

    FLT_ASSERT(NT_SUCCESS(status));

    if (!NT_SUCCESS(status))
    {
        DBG_PRINT(LOG_TRACE, ("FltRegisterFilter fail:0x%08x.\n", status));
        goto End;
    }

    //与应用层通信接口
    status = FltBuildDefaultSecurityDescriptor(&sd, FLT_PORT_ALL_ACCESS);

    if (!NT_SUCCESS(status))
    {
        DBG_PRINT(LOG_TRACE, ("FltBuildDefaultSecurityDescriptor fail:0x%08x.\n", status));
        goto End;
    }

    RtlInitUnicodeString(&uniPortString, MINI_PORT_NAME);

    InitializeObjectAttributes(&oa,
        &uniPortString,
        OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE,
        NULL,
        sd);

    status = FltCreateCommunicationPort(gFilterHandle,
        &gServerPort,
        &oa,
        NULL,
        MyMiniConnect,
        MyMiniDisconnect,
        MyMiniRecvMessage,
        1);
    if (NT_SUCCESS(status))
    {
        DBG_PRINT(LOG_TRACE, ("FltCreateCommunicationPort ok.\n"));
        DBG_PRINT(LOG_TRACE, ("======================\n"));
    }
    else
    {
        DBG_PRINT(LOG_TRACE, ("FltCreateCommunicationPort fail:0x%08x.\n", status));
        goto End;
    }

    status = FltStartFiltering(gFilterHandle);
    if (!NT_SUCCESS(status))
    {
        DBG_PRINT(LOG_TRACE, ("FltStartFiltering fail:0x%08x.\n", status));
        goto End;
    }

End:
    if (sd)
        FltFreeSecurityDescriptor(sd);

    if (!NT_SUCCESS(status)) {

        if (NULL != gServerPort) {
            FltCloseCommunicationPort(gServerPort);
        }

        if (NULL != gFilterHandle) {
            FltUnregisterFilter(gFilterHandle);
        }

        DeleteDevice();
        xMiniNameUnInit();
    }


    return status;
}

NTSTATUS
MiFastEngineDrvUnload (
    _In_ FLT_FILTER_UNLOAD_FLAGS Flags
    )
/*++

Routine Description:

    This is the unload routine for this miniFilter driver. This is called
    when the minifilter is about to be unloaded. We can fail this unload
    request if this is not a mandatory unload indicated by the Flags
    parameter.

Arguments:

    Flags - Indicating if this is a mandatory unload.

Return Value:

    Returns STATUS_SUCCESS.

--*/
{
    UNREFERENCED_PARAMETER( Flags );

    PAGED_CODE();

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvUnload: Entered\n") );

    if (gServerPort)
        FltCloseCommunicationPort(gServerPort);
    if (gFilterHandle)
        FltUnregisterFilter(gFilterHandle);

    DbgPrint("MiFastEngineDrv!MiFastEngineDrvUnload: Unloaded\n");

    return STATUS_SUCCESS;
}


/*************************************************************************
    MiniFilter callback routines.
*************************************************************************/
FLT_PREOP_CALLBACK_STATUS
MiFastEngineDrvPreOperation (
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _Flt_CompletionContext_Outptr_ PVOID *CompletionContext
    )
/*++

Routine Description:

    This routine is a pre-operation dispatch routine for this miniFilter.

    This is non-pageable because it could be called on the paging path

Arguments:

    Data - Pointer to the filter callbackData that is passed to us.

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance, its associated volume and
        file object.

    CompletionContext - The context for the completion routine for this
        operation.

Return Value:

    The return value is the status of the operation.

--*/
{
    NTSTATUS status;

    UNREFERENCED_PARAMETER( FltObjects );
    UNREFERENCED_PARAMETER( CompletionContext );

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvPreOperation: Entered\n") );

    //
    //  See if this is an operation we would like the operation status
    //  for.  If so request it.
    //
    //  NOTE: most filters do NOT need to do this.  You only need to make
    //        this call if, for example, you need to know if the oplock was
    //        actually granted.
    //

    if (MiFastEngineDrvDoRequestOperationStatus( Data )) {

        status = FltRequestOperationStatusCallback( Data,
                                                    MiFastEngineDrvOperationStatusCallback,
                                                    (PVOID)(++OperationStatusCtx) );
        if (!NT_SUCCESS(status)) {

            DBG_PRINT(LOG_ERROR,
                          ("MiFastEngineDrv!MiFastEngineDrvPreOperation: FltRequestOperationStatusCallback Failed, status=%08x\n",
                           status) );
        }
    }

    // This template code does not do anything with the callbackData, but
    // rather returns FLT_PREOP_SUCCESS_WITH_CALLBACK.
    // This passes the request down to the next miniFilter in the chain.

    return FLT_PREOP_SUCCESS_WITH_CALLBACK;
}



VOID
MiFastEngineDrvOperationStatusCallback (
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_ PFLT_IO_PARAMETER_BLOCK ParameterSnapshot,
    _In_ NTSTATUS OperationStatus,
    _In_ PVOID RequesterContext
    )
/*++

Routine Description:

    This routine is called when the given operation returns from the call
    to IoCallDriver.  This is useful for operations where STATUS_PENDING
    means the operation was successfully queued.  This is useful for OpLocks
    and directory change notification operations.

    This callback is called in the context of the originating thread and will
    never be called at DPC level.  The file object has been correctly
    referenced so that you can access it.  It will be automatically
    dereferenced upon return.

    This is non-pageable because it could be called on the paging path

Arguments:

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance, its associated volume and
        file object.

    RequesterContext - The context for the completion routine for this
        operation.

    OperationStatus -

Return Value:

    The return value is the status of the operation.

--*/
{
    UNREFERENCED_PARAMETER( FltObjects );

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvOperationStatusCallback: Entered\n") );

    DBG_PRINT(LOG_ERROR,
                  ("MiFastEngineDrv!MiFastEngineDrvOperationStatusCallback: Status=%08x ctx=%p IrpMj=%02x.%02x \"%s\"\n",
                   OperationStatus,
                   RequesterContext,
                   ParameterSnapshot->MajorFunction,
                   ParameterSnapshot->MinorFunction,
                   FltGetIrpName(ParameterSnapshot->MajorFunction)) );
}


FLT_POSTOP_CALLBACK_STATUS
MiFastEngineDrvPostOperation (
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_opt_ PVOID CompletionContext,
    _In_ FLT_POST_OPERATION_FLAGS Flags
    )
/*++

Routine Description:

    This routine is the post-operation completion routine for this
    miniFilter.

    This is non-pageable because it may be called at DPC level.

Arguments:

    Data - Pointer to the filter callbackData that is passed to us.

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance, its associated volume and
        file object.

    CompletionContext - The completion context set in the pre-operation routine.

    Flags - Denotes whether the completion is successful or is being drained.

Return Value:

    The return value is the status of the operation.

--*/
{
    UNREFERENCED_PARAMETER( Data );
    UNREFERENCED_PARAMETER( FltObjects );
    UNREFERENCED_PARAMETER( CompletionContext );
    UNREFERENCED_PARAMETER( Flags );

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvPostOperation: Entered\n") );

    return FLT_POSTOP_FINISHED_PROCESSING;
}


FLT_PREOP_CALLBACK_STATUS
MiFastEngineDrvPreOperationNoPostOperation (
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _Flt_CompletionContext_Outptr_ PVOID *CompletionContext
    )
/*++

Routine Description:

    This routine is a pre-operation dispatch routine for this miniFilter.

    This is non-pageable because it could be called on the paging path

Arguments:

    Data - Pointer to the filter callbackData that is passed to us.

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance, its associated volume and
        file object.

    CompletionContext - The context for the completion routine for this
        operation.

Return Value:

    The return value is the status of the operation.

--*/
{
    UNREFERENCED_PARAMETER( Data );
    UNREFERENCED_PARAMETER( FltObjects );
    UNREFERENCED_PARAMETER( CompletionContext );

    DBG_PRINT(LOG_TRACE,
                  ("MiFastEngineDrv!MiFastEngineDrvPreOperationNoPostOperation: Entered\n") );

    // This template code does not do anything with the callbackData, but
    // rather returns FLT_PREOP_SUCCESS_NO_CALLBACK.
    // This passes the request down to the next miniFilter in the chain.

    return FLT_PREOP_SUCCESS_NO_CALLBACK;
}


BOOLEAN
MiFastEngineDrvDoRequestOperationStatus(
    _In_ PFLT_CALLBACK_DATA Data
    )
/*++

Routine Description:

    This identifies those operations we want the operation status for.  These
    are typically operations that return STATUS_PENDING as a normal completion
    status.

Arguments:

Return Value:

    TRUE - If we want the operation status
    FALSE - If we don't

--*/
{
    PFLT_IO_PARAMETER_BLOCK iopb = Data->Iopb;

    //
    //  return boolean state based on which operations we are interested in
    //

    return (BOOLEAN)

            //
            //  Check for oplock operations
            //

             (((iopb->MajorFunction == IRP_MJ_FILE_SYSTEM_CONTROL) &&
               ((iopb->Parameters.FileSystemControl.Common.FsControlCode == FSCTL_REQUEST_FILTER_OPLOCK)  ||
                (iopb->Parameters.FileSystemControl.Common.FsControlCode == FSCTL_REQUEST_BATCH_OPLOCK)   ||
                (iopb->Parameters.FileSystemControl.Common.FsControlCode == FSCTL_REQUEST_OPLOCK_LEVEL_1) ||
                (iopb->Parameters.FileSystemControl.Common.FsControlCode == FSCTL_REQUEST_OPLOCK_LEVEL_2)))

              ||

              //
              //    Check for directy change notification
              //

              ((iopb->MajorFunction == IRP_MJ_DIRECTORY_CONTROL) &&
               (iopb->MinorFunction == IRP_MN_NOTIFY_CHANGE_DIRECTORY))
             );
}


/////////////////////////////////////////////////////////////////////////////

FLT_POSTOP_CALLBACK_STATUS
MiFastEngineDrvPostCreate(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_ PCFLT_RELATED_OBJECTS FltObjects,
    _In_opt_ PVOID CompletionContext,
    _In_ FLT_POST_OPERATION_FLAGS Flags
)
/*++

Routine Description:

    This routine is the post-operation completion routine for this
    miniFilter.

    This is non-pageable because it may be called at DPC level.

Arguments:

    Data - Pointer to the filter callbackData that is passed to us.

    FltObjects - Pointer to the FLT_RELATED_OBJECTS data structure containing
        opaque handles to this filter, instance, its associated volume and
        file object.

    CompletionContext - The completion context set in the pre-operation routine.

    Flags - Denotes whether the completion is successful or is being drained.

Return Value:

    The return value is the status of the operation.

--*/
{
    UNREFERENCED_PARAMETER(Data);
    UNREFERENCED_PARAMETER(FltObjects);
    UNREFERENCED_PARAMETER(CompletionContext);
    UNREFERENCED_PARAMETER(Flags);

    DBG_PRINT(LOG_DEBUG, ("MiFastEngineDrv!MiFastEngineDrvPostCreate: Entered\n"));

    if (KeGetCurrentIrql() > PASSIVE_LEVEL)
    {
        return FLT_POSTOP_FINISHED_PROCESSING;
    }

    if (FlagOn(Flags, FLTFL_POST_OPERATION_DRAINING))	//卷正在卸载
    {
        return FLT_POSTOP_FINISHED_PROCESSING;
    }

    if (FlagOn(FltObjects->FileObject->Flags, FO_VOLUME_OPEN) ||   //卷打开
        FlagOn(Data->Flags, SL_OPEN_PAGING_FILE) ||                //分页文件
        FlagOn(Data->Iopb->Parameters.Create.Options, FILE_DIRECTORY_FILE)) //目录
    {
        return FLT_POSTOP_FINISHED_PROCESSING;
    }

    if (!NT_SUCCESS(Data->IoStatus.Status) ||
        (STATUS_REPARSE == Data->IoStatus.Status))
    {
        return FLT_POSTOP_FINISHED_PROCESSING;
    }

    NTSTATUS ntStatus;
    BOOLEAN bIsDir = FALSE;
    __try
    {
        //skip directory
        ntStatus = FltIsDirectory(FltObjects->FileObject, FltObjects->Instance, &bIsDir);
        if (!NT_SUCCESS(ntStatus))
        {
            DBG_PRINT(LOG_ERROR, ("FltIsDirectory fail:%08x\n", ntStatus));
            __leave;
        }
        
        if (bIsDir)
        {
            __leave;
        }

        //get file size
        FILE_STANDARD_INFORMATION standardInfo;
        ntStatus = FltQueryInformationFile(FltObjects->Instance,
            FltObjects->FileObject,
            &standardInfo,
            sizeof(FILE_STANDARD_INFORMATION),
            FileStandardInformation,
            NULL);
        if (!NT_SUCCESS(ntStatus))
        {
            DBG_PRINT(LOG_ERROR, ("FltQueryInformationFile fail:%08x\n", ntStatus));
            __leave;
        }

        //report file size more than 50M
        if (standardInfo.EndOfFile.QuadPart > 50 * 1024 * 1024)
        {
            //get file full path name
            PFLT_FILE_NAME_INFORMATION fileNameInfo = NULL;
            ntStatus = FltGetFileNameInformation(Data, 
                                                 FLT_FILE_NAME_NORMALIZED | FLT_FILE_NAME_QUERY_DEFAULT, 
                                                 &fileNameInfo);
            if (NT_SUCCESS(ntStatus)) {
                FltParseFileNameInformation(fileNameInfo);
                DBG_PRINT(LOG_INFO, ("File path: %wZ\n", &fileNameInfo->Name));
                FltReleaseFileNameInformation(fileNameInfo);

                DBG_PRINT(LOG_INFO, ("File size: %I64d\n", standardInfo.EndOfFile.QuadPart));
            } 
            else 
            {
                DBG_PRINT(LOG_ERROR, ("FltGetFileNameInformation fail:%08x\n", ntStatus));
                __leave;
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        DBG_PRINT(LOG_INFO, ("EXCEPTION_EXECUTE_HANDLER：0x%08X\n", GetExceptionCode()));
    }

    return FLT_POSTOP_FINISHED_PROCESSING;
}

/*************************************************************************
与应用层通信函数
*************************************************************************/

NTSTATUS
MyMiniConnect(
    __in PFLT_PORT ClientPort,
    __in PVOID ServerPortCookie,
    __in_bcount(SizeOfContext) PVOID ConnectionContext,
    __in ULONG SizeOfContext,
    __deref_out_opt PVOID* ConnectionCookie
)
{
    PAGED_CODE();
    DBG_PRINT(LOG_TRACE, ("Enter.\n"));

    UNREFERENCED_PARAMETER(ServerPortCookie);
    UNREFERENCED_PARAMETER(ConnectionContext);
    UNREFERENCED_PARAMETER(SizeOfContext);
    UNREFERENCED_PARAMETER(ConnectionCookie);

    ASSERT(gClientPort == NULL);
    gClientPort = ClientPort;
    return STATUS_SUCCESS;
}

VOID
MyMiniDisconnect(
    __in_opt PVOID ConnectionCookie
)
{
    PAGED_CODE();
    UNREFERENCED_PARAMETER(ConnectionCookie);
    
    DBG_PRINT(LOG_TRACE, ("Enter.\n"));

    //  Close our handle
    FltCloseClientPort(gFilterHandle, &gClientPort);
}

NTSTATUS
MyMiniRecvMessage(
    __in PVOID ConnectionCookie,
    __in_bcount_opt(InputBufferSize) PVOID InputBuffer,
    __in ULONG InputBufferSize,
    __out_bcount_part_opt(OutputBufferSize, *ReturnOutputBufferLength) PVOID OutputBuffer,
    __in ULONG OutputBufferSize,
    __out PULONG ReturnOutputBufferLength
)
{
    //	MINI_MSG	msg;
    MINI_CMDTYPE    msgCmd;
    MINI_SUBCMD     msgSubCmd;
    UNICODE_STRING msgContent = { 0 };
    SIZE_T recvLen = 0;

    NTSTATUS status = STATUS_SUCCESS;

    PAGED_CODE();

    UNREFERENCED_PARAMETER(ConnectionCookie);
    //UNREFERENCED_PARAMETER(InputBufferSize);
    //UNREFERENCED_PARAMETER(InputBuffer);
    UNREFERENCED_PARAMETER(OutputBufferSize);
    //UNREFERENCED_PARAMETER(OutputBuffer);
    //UNREFERENCED_PARAMETER(ReturnOutputBufferLength);

    DBG_PRINT(LOG_TRACE, ("Enter.\n"));

    //                      **** PLEASE READ ****    
    //  The INPUT and OUTPUT buffers are raw user mode addresses.  The filter
    //  manager has already done a ProbedForRead (on InputBuffer) and
    //  ProbedForWrite (on OutputBuffer) which guarentees they are valid
    //  addresses based on the access (user mode vs. kernel mode).  The
    //  minifilter does not need to do their own probe.
    //  The filter manager is NOT doing any alignment checking on the pointers.
    //  The minifilter must do this themselves if they care (see below).
    //  The minifilter MUST continue to use a try/except around any access to
    //  these buffers.    

    if ((InputBuffer != NULL) &&
        (InputBufferSize >= (FIELD_OFFSET(MINI_RECV_MSG, Info) + MAX_FLTPATH * sizeof(WCHAR))))    //检查结构体地址是否合法
    {

        try {
            //  Probe and capture input message: the message is raw user mode
            //  buffer, so need to protect with exception handler
            //  因为是从应用层传过来的参数，需要进行意外检查
            msgCmd = ((PMINI_RECV_MSG)InputBuffer)->Cmd;
            msgSubCmd = ((PMINI_RECV_MSG)InputBuffer)->SubCmd;

            recvLen = wcslen(((PMINI_RECV_MSG)InputBuffer)->Info) * 2;
            msgContent.Buffer = (PWCHAR)ExAllocatePoolWithTag(NonPagedPool, MAX_FLTPATH * 2, 'recv');
            RtlZeroMemory(msgContent.Buffer, MAX_FLTPATH * 2);
            RtlCopyMemory(msgContent.Buffer, ((PMINI_RECV_MSG)InputBuffer)->Info, recvLen);
            msgContent.Length = (USHORT)recvLen;
            msgContent.MaximumLength = MAX_FLTPATH * 2;
        }
        except(EXCEPTION_EXECUTE_HANDLER)
        {
            if (msgContent.Buffer)
                ExFreePool(msgContent.Buffer);

            DBG_PRINT(LOG_ERROR, ("EXCEPTION_EXECUTE_HANDLER:%08x\n", GetExceptionCode()));
            return GetExceptionCode();
        }

        switch (msgCmd)
        {
        case CMD_START_CAPTURE:
            DBG_PRINT(LOG_TRACE, ("CMD_START_CAPTURE:%u,%wZ\n", msgCmd, &msgContent));
            break;
        case CMD_STOP_CAPTURE:
            DBG_PRINT(LOG_TRACE, ("CMD_STOP_CAPTURE:%u,%wZ\n", msgCmd, &msgContent));
            break;
        case CMD_SET_FILTER:
            DBG_PRINT(LOG_TRACE, ("CMD_SET_FILTER:%u,%wZ\n", msgCmd, &msgContent));
            switch (msgSubCmd)
            {
            case CAPTURE_ADD:
                DBG_PRINT(LOG_TRACE, ("CAPTURE_ADD:%u,%wZ\n", msgSubCmd, &msgContent));
                break;
            case CAPTURE_DEL:
                DBG_PRINT(LOG_TRACE, ("CAPTURE_DEL:%u,%wZ\n", msgSubCmd, &msgContent));
                break;
            case CAPTURE_CLEAR:
                DBG_PRINT(LOG_TRACE, ("CAPTURE_CLEAR:%u,%wZ\n", msgSubCmd, &msgContent));
                break;
            case CAPTURE_LIST:
                DBG_PRINT(LOG_TRACE, ("CAPTURE_LIST:%u,%wZ\n", msgSubCmd, &msgContent));
                break;

            default:
                DBG_PRINT(LOG_ERROR, ("STATUS_INVALID_PARAMETER\n"));
                status = STATUS_INVALID_PARAMETER;
                break;
            }
            break;
        default:
            DBG_PRINT(LOG_ERROR, ("STATUS_INVALID_PARAMETER\n"));
            status = STATUS_INVALID_PARAMETER;
            break;
        }
    }
    else
    {
        DBG_PRINT(LOG_ERROR, ("STATUS_INVALID_PARAMETER\n"));
        status = STATUS_INVALID_PARAMETER;
    }

    if (msgContent.Buffer)
        ExFreePool(msgContent.Buffer);

    return status;
}



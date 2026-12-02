/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2016-2026
 *
 */

#include "nettools.h"

HWND UpdateDialogHandle = NULL;
HANDLE UpdateDialogThreadHandle = NULL;
PH_EVENT InitializedEvent = PH_EVENT_INIT;
BOOLEAN UpdateDatabaseType = FALSE;

// Note: We're using the built-in tar.exe on Windows 10/11 for extracting the database
// updates since SI doesn't currently ship with a tar library. (dmex)
BOOLEAN GeoLiteCheckUpdatePlatformSupported(
    VOID
    )
{
    BOOLEAN supported = FALSE;
    PPH_STRING systemDirectory;
    PPH_STRING fileName;

    if (systemDirectory = PhGetSystemDirectory())
    {
        if (fileName = PhConcatStringRefZ(&systemDirectory->sr, L"\\tar.exe"))
        {
            supported = PhDoesFileExistWin32(PhGetString(fileName));
            PhDereferenceObject(fileName);
        }

        PhDereferenceObject(systemDirectory);
    }

    return supported;
}

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID GeoLiteUpdateContextDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    //PNETWORK_GEODB_UPDATE_CONTEXT context = Object;
}

PNETWORK_GEODB_UPDATE_CONTEXT GeoLiteCreateUpdateContext(
    VOID
    )
{
    static PPH_OBJECT_TYPE UpdateContextType = NULL;
    static PH_INITONCE UpdateContextTypeInitOnce = PH_INITONCE_INIT;
    PNETWORK_GEODB_UPDATE_CONTEXT context;

    if (PhBeginInitOnce(&UpdateContextTypeInitOnce))
    {
        UpdateContextType = PhCreateObjectType(L"NetworkToolsUpdateContextObjectType", 0, GeoLiteUpdateContextDeleteProcedure);
        PhEndInitOnce(&UpdateContextTypeInitOnce);
    }

    context = PhCreateObjectZero(sizeof(NETWORK_GEODB_UPDATE_CONTEXT), UpdateContextType);
    context->WindowDpi = USER_DEFAULT_SCREEN_DPI;
    context->PortableMode = !!SystemInformer_IsPortableMode();

    return context;
}

VOID GeoLiteUpdateWindowDpi(
    _In_ PNETWORK_GEODB_UPDATE_CONTEXT Context
    )
{
    Context->WindowDpi = PhGetWindowDpi(Context->DialogHandle);
    PhSetApplicationWindowIconEx(Context->DialogHandle, Context->WindowDpi);
}

PPH_STRING GeoLiteCreateUserAgentString(
    VOID
    )
{
    PH_FORMAT format[8];
    ULONG majorVersion;
    ULONG minorVersion;
    ULONG buildVersion;
    ULONG revisionVersion;

    PhGetBuildVersionNumbers(&majorVersion, &minorVersion, &buildVersion, &revisionVersion);
    PhInitFormatS(&format[0], L"SystemInformer_");
    PhInitFormatU(&format[1], majorVersion);
    PhInitFormatC(&format[2], L'.');
    PhInitFormatU(&format[3], minorVersion);
    PhInitFormatC(&format[4], L'.');
    PhInitFormatU(&format[5], buildVersion);
    PhInitFormatC(&format[6], L'.');
    PhInitFormatU(&format[7], revisionVersion);

    return PhFormat(format, RTL_NUMBER_OF(format), 0);
}

PPH_STRING GeoLiteDatabaseNameFormatString(
    _In_ PWSTR Format
    )
{
    switch (GeoLiteDatabaseType)
    {
    default:
        return PhFormatString(Format, L"Country");
    case 1:
        return PhFormatString(Format, L"City");
    }
}

/**
 * Validates a server-supplied download file name (from the Content-Disposition
 * header) is a safe single path component before it is appended to the cache
 * directory. Rejects path separators, traversal, reserved and control characters.
 *
 * \param FileName The file name to validate.
 * \return TRUE if the file name is a safe leaf name, FALSE otherwise.
 */
BOOLEAN GeoLiteValidateFileName(
    _In_ PPH_STRING FileName
    )
{
    SIZE_T length;
    SIZE_T i;

    if (PhIsNullOrEmptyString(FileName))
        return FALSE;

    length = FileName->Length / sizeof(WCHAR);

    if (length >= 255)
        return FALSE;

    for (i = 0; i < length; i++)
    {
        WCHAR c = FileName->Buffer[i];

        // Reject path separators, reserved characters and controls.
        if (c == L'\\' || c == L'/' || c == L':' ||
            c == L'*' || c == L'?' || c == L'"' ||
            c == L'<' || c == L'>' || c == L'|' ||
            c < 32)
        {
            return FALSE;
        }

        // Reject path traversal.
        if (c == L'.' && (i + 1) < length && FileName->Buffer[i + 1] == L'.')
            return FALSE;
    }

    return TRUE;
}

NTSTATUS ExtractUpdateToFile(
    _In_ PPH_STRING WorkingDirectory,
    _In_ PPH_STRING CompressedFileName,
    _In_ PPH_STRING NewFileName
    )
{
    NTSTATUS status;
    PPH_STRING fileName;
    PPH_STRING commandLine;
    PPH_STRING systemDirectory;
    PPH_STRING databaseName;
    PH_FORMAT format[5];

    if (!(systemDirectory = PhGetSystemDirectory()))
        return STATUS_UNSUCCESSFUL;

    // tar --extract --file="GeoLite2-Country.tar.gz" --directory="%temp%\\guid" --strip-components=1 */GeoLite2-Country.mmdb
    fileName = PhConcatStringRefZ(&systemDirectory->sr, L"\\tar.exe");
    PhInitFormatS(&format[0], L" --extract --file=\"");
    PhInitFormatSR(&format[1], CompressedFileName->sr);
    PhInitFormatS(&format[2], L"\" --directory=\"");
    PhInitFormatSR(&format[3], WorkingDirectory->sr);
    databaseName = GeoLiteDatabaseNameFormatString(L"\" --strip-components=1 */GeoLite2-%s.mmdb");
    PhInitFormatSR(&format[4], databaseName->sr);
    commandLine = PhFormat(format, RTL_NUMBER_OF(format), 0);

    status = PhCreateProcessRedirection(
        &fileName->sr,
        &commandLine->sr,
        NULL,
        NULL
        );

    PhDereferenceObject(commandLine);
    PhDereferenceObject(databaseName);
    PhDereferenceObject(fileName);
    PhDereferenceObject(systemDirectory);

    return status;
}

#define SetDialogStatusText(WindowHandle, Text) \
    SendMessage((WindowHandle), TDM_UPDATE_ELEMENT_TEXT, TDE_MAIN_INSTRUCTION, (LPARAM)(Text))
#define SetDialogContentText(WindowHandle, Text) \
    SendMessage((WindowHandle), TDM_UPDATE_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)(Text))

_Success_(return)
BOOLEAN GeoLiteDownloadUpdateToFile(
    _In_ PNETWORK_GEODB_UPDATE_CONTEXT Context,
    _Out_ PPH_STRING* UpdateFileName
    )
{
    BOOLEAN success = FALSE;
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    HANDLE tempFileHandle = NULL;
    PPH_HTTP_CONTEXT httpContext = NULL;
    PPH_STRING httpString = NULL;
    PPH_STRING httpRequestString = NULL;
    PPH_STRING httpHeaderFileHash = NULL;
    PPH_STRING httpHeaderFileName = NULL;
    LARGE_INTEGER allocationSize;
    ULONG httpStatus = 0;
    ULONG httpContentLength = 0;
    PH_HASH_CONTEXT hashContext;

    PhInitializeHash(&hashContext, Md5HashAlgorithm);

    httpRequestString = GeoLiteDatabaseNameFormatString(L"GeoLite2-%s");
    PhMoveReference(&httpRequestString, PhFormatString(
        L"/geoip/databases/%s/download?suffix=tar.gz",
        PhGetString(httpRequestString)
        ));

    SetDialogStatusText(Context->DialogHandle, L"Connecting...");

    if (!NT_SUCCESS(status = PhHttpInitialize(&httpContext)))
        goto CleanupExit;
    if (!NT_SUCCESS(status = PhHttpConnect(httpContext, L"download.maxmind.com", PH_HTTP_DEFAULT_HTTPS_PORT)))
        goto CleanupExit;
    if (!NT_SUCCESS(status = PhHttpBeginRequest(httpContext, NULL, PhGetString(httpRequestString), PH_HTTP_FLAG_SECURE)))
        goto CleanupExit;

    SetDialogStatusText(Context->DialogHandle, L"Sending download request...");

    {
        PPH_STRING key = PhGetStringSetting(SETTING_NAME_GEOLITE_API_KEY);
        PPH_STRING id = PhGetStringSetting(SETTING_NAME_GEOLITE_API_ID);

        if (!PhIsNullOrEmptyString(key) && !PhIsNullOrEmptyString(id))
            status = PhHttpSetCredentials(httpContext, PhGetString(id), PhGetString(key));
        else
            status = STATUS_GENERIC_COMMAND_FAILED;

        PhClearReference(&key);
        PhClearReference(&id);

        if (!NT_SUCCESS(status))
        {
            goto CleanupExit;
        }
    }

    if (!NT_SUCCESS(status = PhHttpSendRequest(httpContext, PH_HTTP_NO_ADDITIONAL_HEADERS, 0, PH_HTTP_NO_REQUEST_DATA, 0, PH_HTTP_IGNORE_REQUEST_TOTAL_LENGTH)))
        goto CleanupExit;

    SetDialogStatusText(Context->DialogHandle, L"Waiting for response...");

    if (!NT_SUCCESS(status = PhHttpReceiveResponse(httpContext)))
        goto CleanupExit;
    if (!NT_SUCCESS(status = PhHttpQueryResponseStatus(httpContext)))
        goto CleanupExit;
    if (!NT_SUCCESS(status = PhHttpQueryHeaderUlong(httpContext, PH_HTTP_QUERY_CONTENT_LENGTH, &httpContentLength)))
        goto CleanupExit;

    // Update status message.

    httpString = GeoLiteDatabaseNameFormatString(L"Downloading GeoLite2-%s...");
    SendMessage(Context->DialogHandle, TDM_SET_MARQUEE_PROGRESS_BAR, FALSE, 0);
    SetDialogStatusText(Context->DialogHandle, PhGetString(httpString));
    PhDereferenceObject(httpString);

    // Extract the content hash from the request headers.

    httpHeaderFileHash = PhHttpQueryHeaderString(httpContext, L"ETag");

    if (PhIsNullOrEmptyString(httpHeaderFileHash))
    {
        status = STATUS_DATA_CHECKSUM_ERROR;
        goto CleanupExit;
    }

    if (PhStartsWithString2(httpHeaderFileHash, L"\"", TRUE))
        PhSkipStringRef(&httpHeaderFileHash->sr, 1 * sizeof(WCHAR));
    if (PhEndsWithString2(httpHeaderFileHash, L"\"", TRUE))
        httpHeaderFileHash->Length -= 1 * sizeof(WCHAR);

    // Extract the filename from the request headers.

    httpHeaderFileName = PhHttpQueryHeaderString(httpContext, L"content-disposition");

    if (PhIsNullOrEmptyString(httpHeaderFileName))
    {
        status = STATUS_FAIL_CHECK;
        goto CleanupExit;
    }

    if (!PhStartsWithString2(httpHeaderFileName, L"attachment; filename=", TRUE))
    {
        status = STATUS_FAIL_CHECK;
        goto CleanupExit;
    }

    PhSkipStringRef(&httpHeaderFileName->sr, 21 * sizeof(WCHAR));

    httpString = GeoLiteDatabaseNameFormatString(L"GeoLite2-%s");
    if (!PhStartsWithString(httpHeaderFileName, httpString, TRUE))
    {
        status = STATUS_FAIL_CHECK;
        PhDereferenceObject(httpString);
        goto CleanupExit;
    }
    PhDereferenceObject(httpString);

    if (!PhEndsWithString2(httpHeaderFileName, L".tar.gz", TRUE))
    {
        status = STATUS_FAIL_CHECK;
        goto CleanupExit;
    }

    // Reject a server-supplied name that is not a safe leaf (path traversal, separators).

    if (!GeoLiteValidateFileName(httpHeaderFileName))
    {
        status = STATUS_FAIL_CHECK;
        goto CleanupExit;
    }

    // Create temporary file in the cache directory.

    PhMoveReference(&httpHeaderFileName, PhCreateCacheFile(Context->PortableMode, httpHeaderFileName, FALSE));

    if (PhIsNullOrEmptyString(httpHeaderFileName))
    {
        status = STATUS_FAIL_CHECK;
        goto CleanupExit;
    }

    allocationSize.QuadPart = httpContentLength;

    status = PhCreateFileWin32Ex(
        &tempFileHandle,
        PhGetString(httpHeaderFileName),
        FILE_GENERIC_WRITE,
        &allocationSize,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ,
        FILE_OVERWRITE_IF,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Start downloading the update into the cache.
    {
        LARGE_INTEGER timeNow;
        LARGE_INTEGER timeStart;
        ULONG64 timeTicks;
        ULONG64 timeBitsPerSecond;
        ULONG bytesDownloaded = 0;
        ULONG64 bytesTotalDownloaded = 0;
        IO_STATUS_BLOCK isb;
        BYTE buffer[PAGE_SIZE];

        memset(buffer, 0, sizeof(buffer));
        PhQueryUnbiasedInterruptTime(&timeStart);

        while (TRUE)
        {
            status = PhHttpReadData(httpContext, buffer, PAGE_SIZE, &bytesDownloaded);

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            // If we get zero bytes, the file was downloaded or there was an error.
            if (bytesDownloaded == 0)
                break;

            // If the dialog was closed then cleanup and exit.
            if (!Context->DialogHandle)
            {
                status = STATUS_FAIL_CHECK;
                goto CleanupExit;
            }

            status = NtWriteFile(
                tempFileHandle,
                NULL,
                NULL,
                NULL,
                &isb,
                buffer,
                bytesDownloaded,
                NULL,
                NULL
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            // Check the downloaded was copied to the file.
            if (bytesDownloaded != isb.Information)
            {
                status = STATUS_FAIL_CHECK;
                goto CleanupExit;
            }

            // Update the hash.
            PhUpdateHash(&hashContext, buffer, bytesDownloaded);

            // Query the current time
            PhQueryUnbiasedInterruptTime(&timeNow);

            // Calculate the number of ticks
            bytesTotalDownloaded += (ULONG64)isb.Information;
            timeTicks = (ULONG64)(timeNow.QuadPart - timeStart.QuadPart);
            timeBitsPerSecond = 0;
            PhMultiplyDivide128(bytesTotalDownloaded, PH_TICKS_PER_SEC, timeTicks, 0, &timeBitsPerSecond);

            // Update download status (TODO: Update on timer callback)
            {
                ULONG64 percentValue = 0;

                PhMultiplyDivide128(bytesTotalDownloaded, 100, httpContentLength, 0, &percentValue);
                ULONG percent = (ULONG)percentValue;
                PH_FORMAT format[9];
                WCHAR string[MAX_PATH];

                // L"Downloaded: %s of %s (%.0f%%)\r\nSpeed: %s/s"
                PhInitFormatS(&format[0], L"Downloaded: ");
                PhInitFormatSize(&format[1], bytesTotalDownloaded);
                PhInitFormatS(&format[2], L" of ");
                PhInitFormatSize(&format[3], httpContentLength);
                PhInitFormatS(&format[4], L" (");
                PhInitFormatU(&format[5], percent);
                PhInitFormatS(&format[6], L"%)\r\nSpeed: ");
                PhInitFormatSize(&format[7], timeBitsPerSecond);
                PhInitFormatS(&format[8], L"/s");

                if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), string, sizeof(string), NULL))
                {
                    SendMessage(Context->DialogHandle, TDM_UPDATE_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)string);
                }

                SendMessage(Context->DialogHandle, TDM_SET_PROGRESS_BAR_POS, (WPARAM)percent, 0);
            }
        }
    }

    // Check the file hash matches the original ETag hash.
    {
        PPH_STRING finalHashString;
        UCHAR finalHashBuffer[32];

        if (!NT_SUCCESS(status = PhFinalHash(&hashContext, finalHashBuffer, 16, NULL)))
            goto CleanupExit;

        finalHashString = PhBufferToHexString(finalHashBuffer, 16);

        if (!PhEqualString(finalHashString, httpHeaderFileHash, TRUE))
        {
            status = STATUS_FAIL_CHECK;
            goto CleanupExit;
        }

        success = TRUE;

        PhClearReference(&finalHashString);
    }

CleanupExit:
    Context->ErrorCode = PhNtStatusToDosError(status);

    if (tempFileHandle)
        NtClose(tempFileHandle);
    if (httpContext)
        PhHttpDestroy(httpContext);
    if (httpHeaderFileHash)
        PhDereferenceObject(httpHeaderFileHash);
    if (httpRequestString)
        PhDereferenceObject(httpRequestString);

    if (success)
    {
        *UpdateFileName = httpHeaderFileName;
    }
    else
    {
        if (httpHeaderFileName)
        {
            PhDeleteCacheFile(httpHeaderFileName, FALSE);

            PhDereferenceObject(httpHeaderFileName);
        }
    }

    return success;
}

BOOLEAN GeoLiteMoveUpdateToFile(
    _In_ PNETWORK_GEODB_UPDATE_CONTEXT Context,
    _In_ PPH_STRING UpdateFileName
    )
{
    BOOLEAN success = FALSE;
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    PPH_STRING existingFileName = NULL;

    // Get the current database filename.

    if (SystemInformer_IsPortableMode())
    {
        if (GeoLiteDatabaseType)
            existingFileName = PhGetApplicationDirectoryFileName(&GeoDbCityFileName, FALSE);
        else
            existingFileName = PhGetApplicationDirectoryFileName(&GeoDbCountryFileName, FALSE);
    }
    else
    {
        if (GeoLiteDatabaseType)
            existingFileName = PhGetApplicationDataFileName(&GeoDbCityFileName, FALSE);
        else
            existingFileName = PhGetApplicationDataFileName(&GeoDbCountryFileName, FALSE);
    }

    if (PhIsNullOrEmptyString(existingFileName))
    {
        Context->ErrorCode = ERROR_INVALID_DATA;
        goto CleanupExit;
    }

    // Backup the current database.

    //backupFileName = PhConcatStringRefZ(&existingFileName->sr, L".backup");
    //if (!NT_SUCCESS(PhMoveFileWin32(PhGetString(existingFileName), PhGetString(backupFileName))))
    //    goto CleanupExit;

    // Delete the current database.

    if (PhDoesFileExistWin32(PhGetString(existingFileName)))
    {
        if (!NT_SUCCESS(status = PhDeleteFileWin32(PhGetString(existingFileName))))
        {
            Context->ErrorCode = PhNtStatusToDosError(status);
            goto CleanupExit;
        }
    }
    else
    {
        if (!NT_SUCCESS(status = PhCreateDirectoryFullPathWin32(&existingFileName->sr)))
        {
            Context->ErrorCode = PhNtStatusToDosError(status);
            goto CleanupExit;
        }
    }

    // Move the update from the cache to the correct location.

    if (!NT_SUCCESS(status = PhMoveFileWin32(PhGetString(UpdateFileName), PhGetString(existingFileName), FALSE)))
    {
        Context->ErrorCode = PhNtStatusToDosError(status);
        goto CleanupExit;
    }

    success = TRUE;

CleanupExit:
    if (existingFileName)
        PhDereferenceObject(existingFileName);

    return success;
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS GeoLiteUpdateThread(
    _In_ PNETWORK_GEODB_UPDATE_CONTEXT Context
    )
{
    BOOLEAN success = FALSE;
    PH_AUTO_POOL autoPool;
    PPH_STRING cacheFileName = NULL;
    PPH_STRING compressedFileName = NULL;
    PPH_STRING cacheDirectory = NULL;
    PPH_STRING updateFileName = NULL;

    PhInitializeAutoPool(&autoPool);

    // Download the update into the cache.

    if (!GeoLiteDownloadUpdateToFile(Context, &compressedFileName))
        goto CleanupExit;

    // Extract the update into the cache.

    cacheDirectory = PhGetBaseDirectory(compressedFileName);
    cacheFileName = GeoLiteDatabaseNameFormatString(L"\\GeoLite2-%s.mmdb");

    if (!NT_SUCCESS(ExtractUpdateToFile(cacheDirectory, compressedFileName, cacheFileName)))
        goto CleanupExit;

    // Check the update file was extracted.

    updateFileName = PhConcatStringRef2(&cacheDirectory->sr, &cacheFileName->sr);

    if (!PhDoesFileExistWin32(PhGetString(updateFileName)))
    {
        Context->ErrorCode = ERROR_INVALID_DATA;
        goto CleanupExit;
    }

    // Update the database to the latest version.

    if (!GeoLiteMoveUpdateToFile(Context, updateFileName))
        goto CleanupExit;

    success = TRUE;

CleanupExit:
    if (cacheFileName)
        PhDereferenceObject(cacheFileName);
    if (updateFileName)
        PhDereferenceObject(updateFileName);
    if (cacheDirectory)
        PhDereferenceObject(cacheDirectory);
    if (compressedFileName)
        PhDereferenceObject(compressedFileName);

    if (Context->DialogHandle)
    {
        PostMessage(Context->DialogHandle, success ? PH_SHOWINSTALL : PH_SHOWERROR, 0, 0);
    }

    PhDereferenceObject(Context);
    PhDeleteAutoPool(&autoPool);
    return STATUS_SUCCESS;
}

LRESULT CALLBACK GeoLiteDialogSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PNETWORK_GEODB_UPDATE_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, UCHAR_MAX)))
        return 0;

    oldWndProc = context->DefaultWindowProc;

    switch (WindowMessage)
    {
    case WM_NCDESTROY:
        {
            PhSetWindowProcedure(WindowHandle, oldWndProc);
            PhRemoveWindowContext(WindowHandle, UCHAR_MAX);

            PhUnregisterWindowCallback(WindowHandle);
        }
        break;
    case WM_DPICHANGED:
        {
            GeoLiteUpdateWindowDpi(context);
        }
        break;
    case PH_SHOWDIALOG:
        {
            if (IsMinimized(WindowHandle))
                ShowWindow(WindowHandle, SW_RESTORE);
            else
                ShowWindow(WindowHandle, SW_SHOW);
            PhUpdateWindow(WindowHandle);

            SetForegroundWindow(WindowHandle);
        }
        break;
    case PH_SHOWINSTALL:
        {
            ShowDbInstallRestartDialog(context);
        }
        break;
    case PH_SHOWERROR:
        {
            ShowDbUpdateFailedDialog(context);
        }
        break;
    }

    return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);
}

HRESULT CALLBACK GeoLiteDialogBootstrapCallback(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR dwRefData
    )
{
    PNETWORK_GEODB_UPDATE_CONTEXT context = (PNETWORK_GEODB_UPDATE_CONTEXT)dwRefData;

    switch (WindowMessage)
    {
    case TDN_DIALOG_CONSTRUCTED:
        {
            UpdateDialogHandle = context->DialogHandle = WindowHandle;
            GeoLiteUpdateWindowDpi(context);

            // Center the update window on PH if it's visible else we center on the desktop.
            PhCenterWindow(WindowHandle, context->ParentWindowHandle);

            PhRegisterWindowCallback(WindowHandle, PH_PLUGIN_WINDOW_EVENT_TYPE_TOPMOST, NULL);

            // Subclass the Taskdialog.
            context->DefaultWindowProc = PhGetWindowProcedure(WindowHandle);
            PhSetWindowContext(WindowHandle, UCHAR_MAX, context);
            PhSetWindowProcedure(WindowHandle, GeoLiteDialogSubclassProc);

            ShowDbCheckForUpdatesDialog(context);
        }
        break;
    }

    return S_OK;
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS GeoLiteUpdateTaskDialogThread(
    _In_ PVOID Parameter
    )
{
    PH_AUTO_POOL autoPool;
    PNETWORK_GEODB_UPDATE_CONTEXT context;
    TASKDIALOGCONFIG config = { sizeof(TASKDIALOGCONFIG) };

    PhInitializeAutoPool(&autoPool);

    context = GeoLiteCreateUpdateContext();
    context->ParentWindowHandle = Parameter;

    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED;
    config.pszContent = L"Initializing...";
    config.lpCallbackData = (LONG_PTR)context;
    config.pfCallback = GeoLiteDialogBootstrapCallback;

    PhShowTaskDialog(&config, NULL, NULL, NULL);

    PhDereferenceObject(context);
    PhDeleteAutoPool(&autoPool);

    if (UpdateDialogThreadHandle)
    {
        NtClose(UpdateDialogThreadHandle);
        UpdateDialogThreadHandle = NULL;
    }

    PhResetEvent(&InitializedEvent);

    return STATUS_SUCCESS;

    //SHELLEXECUTEINFO info = { sizeof(SHELLEXECUTEINFO) };
    //
    //info.lpFile = L"SystemInformer.exe";
    //info.lpParameters = L"-plugin " PLUGIN_NAME L":UpdateGeoIp";
    //info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    //info.nShow = SW_SHOWNORMAL;
    //info.WindowHandle = Parameter;
    //info.lpVerb = L"runas";
    //
    //SystemInformer_PrepareForEarlyShutdown();
    //
    //if (ShellExecuteEx(&info))
    //{
    //    LARGE_INTEGER timeout;
    //    PROCESS_BASIC_INFORMATION basic;
    //
    //    NtWaitForSingleObject(info.hProcess, FALSE, PhTimeoutFromMilliseconds(&timeout, INFINITE));
    //
    //    if (NT_SUCCESS(PhGetProcessBasicInformation(info.hProcess, &basic)))
    //    {
    //        if (basic.ExitStatus == STATUS_ALREADY_COMPLETE)
    //        {
    //            PhShellProcessHacker(
    //                Parameter,
    //                NULL,
    //                SW_SHOWNORMAL,
    //                PH_SHELL_EXECUTE_NOASYNC,
    //                PH_SHELL_APP_PROPAGATE_PARAMETERS | PH_SHELL_APP_PROPAGATE_PARAMETERS_IGNORE_VISIBILITY,
    //                0,
    //                NULL
    //                );
    //
    //            SystemInformer_Destroy();
    //        }
    //    }
    //
    //    NtClose(info.hProcess);
    //}
    //else
    //{
    //    SystemInformer_CancelEarlyShutdown();
    //}
}

HRESULT CALLBACK GeoLiteMissingKeyTaskDialogCallbackProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR dwRefData
    )
{
    switch (WindowMessage)
    {
    case TDN_HYPERLINK_CLICKED:
        {
            PWSTR hyperlink = (PWSTR)lParam;

            if (PhGetOwnTokenAttributes().TamperProtected)
                PhShellExecuteFromShellProcess(hyperlink, NULL, NULL, NULL, SW_SHOW);
            else
                PhShellExecute(WindowHandle, hyperlink, NULL);
        }
        break;
    }

    return S_OK;
}

VOID ShowGeoLiteUpdateDialog(
    _In_opt_ HWND ParentWindowHandle
    )
{
    if (!GeoLiteCheckUpdatePlatformSupported())
    {
        PhShowError2(ParentWindowHandle, L"The GeoLite updater doesn't support legacy versions of Windows.", L"%s", L"");
        return;
    }

    PPH_STRING key = PhGetStringSetting(SETTING_NAME_GEOLITE_API_KEY);
    PPH_STRING id = PhGetStringSetting(SETTING_NAME_GEOLITE_API_ID);

    if (PhIsNullOrEmptyString(key) || PhIsNullOrEmptyString(id))
    {
        PhClearReference(&key);
        PhClearReference(&id);

        TASKDIALOGCONFIG config = { sizeof(TASKDIALOGCONFIG) };
        config.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.dwCommonButtons = TDCBF_OK_BUTTON;
        config.pszMainIcon = TD_ERROR_ICON;
        config.hwndParent = ParentWindowHandle;
        config.pfCallback = GeoLiteMissingKeyTaskDialogCallbackProc;
        config.cxWidth = 200;

        config.pszWindowTitle = L"Network Tools - GeoLite Updater";
        config.pszMainInstruction = L"Unable to download GeoLite database updates.";
        config.pszContent =
            L"A license key and account number are required to download GeoLite database updates and either the key or number are not configured.\n\n"
            L"GeoLite license keys and accounts are free. If you're unsure how to create keys then please review the documentation here: <a href=\"https://support.maxmind.com/hc/en-us/articles/4407111582235-Generate-a-License-Key\">Generate-a-License-Key</a>\n\n"
            L"Once you've created the key you can copy/paste the text into the Options window > NetworkTools settings and System Informer can start downloading GeoLite database updates.\n\n"
            L"Special thanks to MaxMind (<a href=\"https://www.maxmind.com\">https://www.maxmind.com</a>) for continuing free GeoLite services <3";

        PhShowTaskDialog(&config, NULL, NULL, NULL);
    }
    else
    {
        PhClearReference(&key);
        PhClearReference(&id);

        if (!UpdateDialogThreadHandle)
        {
            if (!NT_SUCCESS(PhCreateThreadEx(&UpdateDialogThreadHandle, GeoLiteUpdateTaskDialogThread, ParentWindowHandle)))
            {
                PhShowError2(ParentWindowHandle, L"Unable to create the window.", L"%s", L"");
                return;
            }

            PhWaitForEvent(&InitializedEvent, NULL);
        }

        PostMessage(UpdateDialogHandle, PH_SHOWDIALOG, 0, 0);
    }
}

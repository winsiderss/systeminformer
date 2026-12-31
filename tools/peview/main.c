/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010
 *     dmex    2017-2026
 *
 */

#include <peview.h>
#include <shellapi.h>
#include <treehdr.h>

PPH_STRING PvFileName = NULL;
LARGE_INTEGER PvFileLastAccessTime;

_Function_class_(PH_ENUM_DIRECTORY_FILE)
static BOOLEAN NTAPI PvpCaptureFileLastAccessTimeCallback(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_opt_ PVOID Context
    )
{
    PFILE_DIRECTORY_INFORMATION directoryInfo = Information;
    PLARGE_INTEGER lastAccessTime = Context;

    *lastAccessTime = directoryInfo->LastAccessTime;
    return FALSE;
}

static VOID PvpCaptureFileLastAccessTime(
    _In_ PPH_STRING FileName
    )
{
    PPH_STRING fullPath;
    ULONG fileNameIndex;

    PvFileLastAccessTime.QuadPart = 0;

    if (!NT_SUCCESS(PhGetFullPath(PhGetString(FileName), &fullPath, &fileNameIndex)))
        return;

    if (fileNameIndex != ULONG_MAX)
    {
        PPH_STRING directoryPath = PhSubstring(fullPath, 0, fileNameIndex);
        PH_STRINGREF fileName;
        HANDLE directoryHandle;

        PhInitializeStringRef(&fileName, fullPath->Buffer + fileNameIndex);

        if (NT_SUCCESS(PhOpenFileWin32(
            &directoryHandle,
            PhGetString(directoryPath),
            FILE_LIST_DIRECTORY | SYNCHRONIZE,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            )))
        {
            PhEnumDirectoryFile(directoryHandle, &fileName, PvpCaptureFileLastAccessTimeCallback, &PvFileLastAccessTime);
            NtClose(directoryHandle);
        }

        PhDereferenceObject(directoryPath);
    }

    PhDereferenceObject(fullPath);
}

BOOLEAN PvInitializeExceptionPolicy(
    VOID
    );

_Function_class_(PH_COMMAND_LINE_CALLBACK)
BOOLEAN NTAPI PvpCommandLineCallback(
    _In_opt_ PCPH_COMMAND_LINE_OPTION Option,
    _In_opt_ PPH_STRING Value,
    _In_opt_ PVOID Context
    )
{
    if (!Option)
        PhSwapReference(&PvFileName, Value);

    return TRUE;
}

NTSTATUS PvpConnectKph(
    VOID
    )
{
    NTSTATUS status;
    PPH_STRING portName = NULL;

    KphInitialize();

    // TODO: get the current configured port name from the main binary, settings aren't shared.
    //if (PhIsNullOrEmptyString(portName = PhGetStringSetting(L"KsiPortName")))
    portName = PhCreateString(KPH_PORT_NAME);
    status = KphCommsStart(&portName->sr, NULL, 0);
    PhDereferenceObject(portName);

    return status;
}

NTSTATUS PvInitializeMutant(
    VOID
    )
{
    NTSTATUS status;
    HANDLE mutantHandle;
    PH_STRINGREF objectName;
    SIZE_T returnLength;
    WCHAR formatBuffer[PH_INT64_STR_LEN_1];
    PH_FORMAT format[2];

    // Create a mutant for the installer.
    PhInitFormatS(&format[0], L"SiViewerMutant_");
    PhInitFormatU(&format[1], HandleToUlong(NtCurrentProcessId()));

    if (!PhFormatToBuffer(
        format,
        RTL_NUMBER_OF(format),
        formatBuffer,
        sizeof(formatBuffer),
        &returnLength
        ))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    objectName.Length = returnLength - sizeof(UNICODE_NULL);
    objectName.Buffer = formatBuffer;

    status = PhCreateMutant(
        &mutantHandle,
        MUTANT_QUERY_STATE,
        PhGetNamespaceHandle2(),
        &objectName,
        TRUE
        );

    return status;
}

INT WINAPI wWinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ PWSTR lpCmdLine,
    _In_ INT nCmdShow
    )
{
    static PH_COMMAND_LINE_OPTION options[] =
    {
        { 0, L"h", NoArgumentType }
    };
    PH_STRINGREF commandLine;

    if (!NT_SUCCESS(PhInitializePhLib(L"PE Viewer")))
        return 1;
    if (!PvInitializeExceptionPolicy())
        return 1;

    PvInitializeMutant();

#ifndef DEBUG
    if (PhIsExecutingInWow64())
    {
        PhGuiSupportInitialization();
        PhSettingsInitialization();
        PvInitializeSettings();
        PvInitializeSuperclassControls();
        PhShowWarning2(
            NULL,
            L"Warning.",
            L"%s",
            L"You are attempting to run the 32-bit version of PE Viewer on 64-bit Windows. "
            L"Most features will not work correctly.\n\n"
            L"Please run the 64-bit version of PE Viewer instead."
            );
        PhExitApplication(STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT);
    }
#endif

    PhGuiSupportInitialization();
    PhSettingsInitialization();
    PvInitializeSettings();
    PvInitializeTheme();
    PvPropInitialization();
    PhScrollNewWindowInitialization();
    PhHeaderNewInitialization();
    PhTreeNewInitialization();
    PvInitializeSuperclassControls();
    PvpConnectKph();

    if (!NT_SUCCESS(PhGetProcessCommandLineStringRef(&commandLine)))
        return 1;

    PhParseCommandLine(
        &commandLine,
        options,
        RTL_NUMBER_OF(options),
        PH_COMMAND_LINE_IGNORE_FIRST_PART,
        PvpCommandLineCallback,
        NULL
        );

    if (!PvFileName)
    {
        if (!SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
            return 1;

        if (!PvShowStartPage(nCmdShow))
            return 1;
    }

    if (PhIsNullOrEmptyString(PvFileName))
    {
        PvStartPageFinishLoading();
        return 1;
    }

    // Note: Resolve the filename when we're passed a native device prefix (dmex)
    PhMoveReference(&PvFileName, PhGetFileName(PvFileName));

#ifdef DEBUG
    if (!PhDoesFileExistWin32(PhGetString(PvFileName)))
    {
        PPH_STRING fileName;

        fileName = PhGetBaseName(PvFileName);
        PhMoveReference(&fileName, PhSearchFilePath(PhGetString(fileName), NULL));

        if (!PhIsNullOrEmptyString(fileName))
        {
            PhMoveReference(&PvFileName, fileName);
        }
    }
#endif

    if (PhEndsWithString2(PvFileName, L".lnk", TRUE))
    {
        PPH_STRING targetFileName;

        targetFileName = PvResolveShortcutTarget(PvFileName);

        if (targetFileName)
            PhMoveReference(&PvFileName, targetFileName);
    }

    PvAddRecentFile(PvFileName);

    if (PhEndsWithString2(PvFileName, L".pdb", TRUE))
    {
        PvStartPageFinishLoading();
        PvPdbProperties();
    }
    else
    {
        NTSTATUS status;
        HANDLE fileHandle;

        PvpCaptureFileLastAccessTime(PvFileName);

        status = PhCreateFileWin32(
            &fileHandle,
            PhGetString(PvFileName),
            FILE_READ_ATTRIBUTES | FILE_READ_DATA | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
            );

        if (status == STATUS_IO_REPARSE_TAG_NOT_HANDLED)
        {
            PPH_STRING targetFileName;

            if (targetFileName = PvResolveReparsePointTarget(PvFileName))
            {
                PhMoveReference(&PvFileName, targetFileName);
                PvpCaptureFileLastAccessTime(PvFileName);
            }

            status = PhCreateFileWin32(
                &fileHandle,
                PhGetString(PvFileName),
                FILE_READ_ATTRIBUTES | FILE_READ_DATA | SYNCHRONIZE,
                FILE_ATTRIBUTE_NORMAL,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                FILE_OPEN,
                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
                );
        }

        if (NT_SUCCESS(status))
        {
            status = PhLoadMappedImageEx(
                NULL,
                fileHandle,
                &PvMappedImage
                );
            if (status == STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT)
            {
                status = PvLibProperties(fileHandle);
                NtClose(fileHandle);
            }
            else
            {
                NtClose(fileHandle);
                if (NT_SUCCESS(status))
                {
                    switch (PvMappedImage.Signature)
                    {
                    case IMAGE_DOS_SIGNATURE:
                        {
                            if (PhGetIntegerSetting(L"EnableLegacyPropertiesDialog"))
                            {
                                PvStartPageFinishLoading();
                                PvPeProperties();
                            }
                            else
                                PvShowPePropertiesWindow();
                        }
                        break;
                    case IMAGE_ELF_SIGNATURE:
                        PvStartPageFinishLoading();
                        PvExlfProperties();
                        break;
                    default:
                        status = STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT;
                        break;
                    }

                    PhUnloadMappedImage(&PvMappedImage);
                }
            }
        }

        if (!NT_SUCCESS(status))
        {
            PvStartPageFinishLoading();
            if (status == STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT)
                PhShowError2(NULL, L"Unable to load the file.", L"%s", L"PE Viewer does not support this image type.");
            else
                PhShowStatus(NULL, L"Unable to load the file.", status, 0);
        }
    }

    PvStartPageFinishLoading();
    PvSaveSettings();

    return 0;
}

#ifndef DEBUG
ULONG CALLBACK PvUnhandledExceptionCallback(
    _In_ PEXCEPTION_POINTERS ExceptionInfo
    )
{
    PPH_STRING errorMessage;
    PPH_STRING message;

    if (NT_NTWIN32(ExceptionInfo->ExceptionRecord->ExceptionCode))
        errorMessage = PhGetStatusMessage(0, PhNtStatusToDosError(ExceptionInfo->ExceptionRecord->ExceptionCode));
    else
        errorMessage = PhGetStatusMessage(ExceptionInfo->ExceptionRecord->ExceptionCode, 0);

    message = PhFormatString(
        L"0x%08X (%s)",
        ExceptionInfo->ExceptionRecord->ExceptionCode,
        PhGetStringOrEmpty(errorMessage)
        );

    PhShowMessage(
        NULL,
        MB_OK | MB_ICONWARNING,
        L"PE Viewer has crashed :(\r\n\r\n%s",
        PhGetStringOrEmpty(message)
        );

    PhExitApplication(ExceptionInfo->ExceptionRecord->ExceptionCode);

    PhDereferenceObject(message);
    PhDereferenceObject(errorMessage);

    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

BOOLEAN PvInitializeExceptionPolicy(
    VOID
    )
{
#ifndef DEBUG
    ULONG errorMode;

    if (NT_SUCCESS(PhGetProcessErrorMode(NtCurrentProcess(), &errorMode)))
    {
        ClearFlag(errorMode, SEM_NOOPENFILEERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        PhSetProcessErrorMode(NtCurrentProcess(), errorMode);
    }

    SetUnhandledExceptionFilter(PvUnhandledExceptionCallback);
#endif
    return TRUE;
}

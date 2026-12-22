/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex
 *
 */

#include "setup.h"

#if defined(_DEBUG) && !defined(PH_RELEASE_CHANNEL_ID)
#define PH_RELEASE_CHANNEL_ID 2
#endif

#ifdef PH_RELEASE_CHANNEL_ID
#if PH_RELEASE_CHANNEL_ID == 0
#define SETUP_APP_PARAMETERS L"-channel release"
#elif PH_RELEASE_CHANNEL_ID == 1
#define SETUP_APP_PARAMETERS L"-channel preview"
#elif PH_RELEASE_CHANNEL_ID == 2
#define SETUP_APP_PARAMETERS L"-channel canary"
#elif PH_RELEASE_CHANNEL_ID == 3
#define SETUP_APP_PARAMETERS L"-channel developer"
#endif
#endif

#ifndef SETUP_APP_PARAMETERS
#error PH_RELEASE_CHANNEL_ID undefined
#endif

CONST PH_STRINGREF UninstallKeyNames[] =
{
    PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SystemInformer"),
    PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SystemInformer-Preview"),
    PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SystemInformer-Canary"),
    PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SystemInformer-Developer"),
};
CONST PH_STRINGREF AppPathsKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\SystemInformer.exe");
CONST PH_STRINGREF TaskmgrIfeoKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\taskmgr.exe");
CONST PH_STRINGREF LaunchTMIfeoKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\LaunchTM.exe");
CONST PH_STRINGREF SystemInformerIfeoKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\SystemInformer.exe");
CONST PH_STRINGREF AppCompatFlagsLayersKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers");
CONST PH_STRINGREF CurrentUserRunKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\Run");
CONST PH_STRINGREF LocalDumpsKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\Windows Error Reporting\\LocalDumps");

/**
 * Joins an array of string references into a single registry path string.
 *
 * \param Strings An array of PH_STRINGREF structures to join.
 * \param Count The number of elements in the Strings array.
 *
 * \return A newly allocated PPH_STRING containing the joined path.
 * The caller is responsible for freeing it with PhDereferenceObject.
 */
PPH_STRING PhBuildRegistryPath(
    _In_reads_(Count) PPH_STRINGREF Strings,
    _In_ ULONG Count
    )
{
    CONST PH_STRINGREF baseKeyNames[] =
    {
        PH_STRINGREF_INIT(L"Software"),
        PH_STRINGREF_INIT(L"Microsoft"),
        PH_STRINGREF_INIT(L"Windows"),
        PH_STRINGREF_INIT(L"CurrentVersion")
    };
    CONST PH_STRINGREF separator = PH_STRINGREF_INIT(L"\\");
    PPH_STRING string;
    SIZE_T length;
    SIZE_T i;
    PCHAR buffer;

    if (Count == 0)
    {
        return PhReferenceEmptyString();
    }

    length = 0;

    // Calculate total buffer size required (in bytes)
    for (i = 0; i < Count; i++)
    {
        length += Strings[i].Length;
    }

    // Add size for the separators

    if (Count > 1)
    {
        length += separator.Length * (Count - 1);
    }

    // Allocate the string directly

    string = PhCreateStringEx(NULL, length);
    buffer = (PCHAR)string->Buffer;

    // Construct the final string

    for (i = 0; i < Count; i++)
    {
        memcpy(buffer, Strings[i].Buffer, Strings[i].Length);
        buffer += Strings[i].Length;

        // Append separator if not the last element

        if (i != Count - 1)
        {
            memcpy(buffer, separator.Buffer, separator.Length);
            buffer += separator.Length;
        }
    }

    return string;
}

PPH_STRING SetupGetRegisteredStartMenuFolder(
    _Out_ PBOOLEAN CreateShortcuts
    )
{
    PPH_STRING folderName = NULL;

    *CreateShortcuts = FALSE;

    for (ULONG i = 0; i < RTL_NUMBER_OF(UninstallKeyNames); i++)
    {
        HANDLE keyHandle;

        if (NT_SUCCESS(PhOpenKey(
            &keyHandle,
            KEY_READ | KEY_WOW64_64KEY,
            PH_KEY_LOCAL_MACHINE,
            &UninstallKeyNames[i],
            0
            )))
        {
            folderName = PhQueryRegistryStringZ(keyHandle, L"StartMenuFolder");

            if (folderName)
            {
                *CreateShortcuts = !!PhQueryRegistryUlongZ(keyHandle, L"CreateStartMenuShortcuts");
            }

            NtClose(keyHandle);
            break;
        }
    }

    return folderName;
}

VOID SetupInitializeShortcutOptions(
    _Inout_ PPH_SETUP_CONTEXT Context
    )
{
    PPH_STRING previousInstallPath;
    PPH_STRING currentInstallPath;
    PPH_STRING shortcutPath;
    PPH_STRING registeredFolderName;
    BOOLEAN registeredCreateShortcuts;

    if (Context->SetupShortcutOptionsInitialized)
        return;

    Context->SetupShortcutOptionsInitialized = TRUE;
    previousInstallPath = GetApplicationInstallPath();
    currentInstallPath = SetupCreateFullPath(Context->SetupInstallPath, L"");
    registeredFolderName = SetupGetRegisteredStartMenuFolder(&registeredCreateShortcuts);

    if (!PhIsNullOrEmptyString(previousInstallPath) &&
        !PhIsNullOrEmptyString(currentInstallPath) &&
        PhEqualStringRef(&previousInstallPath->sr, &currentInstallPath->sr, TRUE))
    {
        Context->SetupCreateStartMenuShortcuts = FALSE;
        Context->SetupCreateDesktopShortcut = FALSE;

        if (registeredFolderName)
        {
            PhSetReference(&Context->SetupStartMenuFolderName, registeredFolderName);
            PhSetReference(&Context->SetupPreviousStartMenuFolderName, registeredFolderName);
            Context->SetupCreateStartMenuShortcuts = registeredCreateShortcuts;
        }
        else if (shortcutPath = PhGetKnownFolderPathZ(&FOLDERID_CommonPrograms, L"\\System Informer.lnk"))
        {
            if (PhDoesFileExistWin32(PhGetString(shortcutPath)))
                Context->SetupCreateStartMenuShortcuts = TRUE;

            PhDereferenceObject(shortcutPath);
        }

        if (shortcutPath = PhGetKnownFolderPathZ(&FOLDERID_PublicDesktop, L"\\System Informer.lnk"))
        {
            Context->SetupCreateDesktopShortcut = PhDoesFileExistWin32(PhGetString(shortcutPath));
            PhDereferenceObject(shortcutPath);
        }
    }

    PhClearReference(&previousInstallPath);
    PhClearReference(&currentInstallPath);
    PhClearReference(&registeredFolderName);
}

/**
 * Deletes the uninstall keys for System Informer.
 */
VOID SetupDeleteUninstallKey(
    VOID
    )
{
    for (ULONG i = 0; i < RTL_NUMBER_OF(UninstallKeyNames); i++)
    {
        HANDLE keyHandle;

        if (i != PH_RELEASE_CHANNEL_ID && NT_SUCCESS(PhOpenKey(
            &keyHandle,
            DELETE | KEY_WOW64_64KEY,
            PH_KEY_LOCAL_MACHINE,
            &UninstallKeyNames[i],
            0
            )))
        {
            NtDeleteKey(keyHandle);
            NtClose(keyHandle);
        }
    }
}

/**
 * Creates the uninstall key for System Informer.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateUninstallKey(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    NTSTATUS status;
    HANDLE keyHandle;
    PH_IMAGE_VERSION_INFO versionInfo = { 0 };
    PPH_STRING applicationPath;
    PPH_STRING applicationNtPath;

    SetupDeleteUninstallKey();

    applicationPath = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe");

    if (!applicationPath)
        return STATUS_NO_MEMORY;

    applicationNtPath = PhDosPathNameToNtPathName(&applicationPath->sr);
    PhDereferenceObject(applicationPath);

    if (!applicationNtPath)
        return STATUS_OBJECT_PATH_NOT_FOUND;

    status = PhInitializeImageVersionInfoEx(&versionInfo, &applicationNtPath->sr, FALSE);
    PhDereferenceObject(applicationNtPath);

    if (!NT_SUCCESS(status))
        return status;

    if (!versionInfo.FileVersion)
    {
        PhDeleteImageVersionInfo(&versionInfo);
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }

    status = PhCreateKey(
        &keyHandle,
        KEY_ALL_ACCESS | KEY_WOW64_64KEY,
        PH_KEY_LOCAL_MACHINE,
        &UninstallKeyNames[PH_RELEASE_CHANNEL_ID],
        OBJ_OPENIF,
        0,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PPH_STRING string;

        PhSetValueKeyString2Z(keyHandle, L"DisplayName", L"System Informer");
        PhSetValueKeyString2Z(keyHandle, L"HelpLink", L"https://system-informer.com/"); // package manager (winget) consistency (jxy-s)
        PhSetValueKeyString2Z(keyHandle, L"Publisher", L"Winsider Seminars & Solutions, Inc.");

        string = SetupCreateFullPath(Context->SetupInstallPath, L"\\systeminformer.exe,0");
        PhSetValueKeyStringZ(keyHandle, L"DisplayIcon", &string->sr);
        PhSetValueKeyStringZ(keyHandle, L"DisplayVersion", &versionInfo.FileVersion->sr);
        PhClearReference(&string);

        string = SetupCreateFullPath(Context->SetupInstallPath, L"");
        PhSetValueKeyStringZ(keyHandle, L"InstallLocation", &string->sr);
        PhClearReference(&string);

        PhSetValueKeyStringZ(keyHandle, L"StartMenuFolder", &Context->SetupStartMenuFolderName->sr);
        PhSetValueKeyUlong(keyHandle, L"CreateStartMenuShortcuts", Context->SetupCreateStartMenuShortcuts);

        string = SetupCreateFullPath(Context->SetupInstallPath, L"\\systeminformer-setup.exe");
        PhMoveReference(&string, PhQuoteCommandLine(&string->sr, TRUE));
        PhMoveReference(&string, PhConcatStrings2(PhGetString(string), L" -uninstall"));
        PhSetValueKeyStringZ(keyHandle, L"UninstallString", &string->sr);
        PhClearReference(&string);

        PhSetValueKeyUlong(keyHandle, L"NoModify", TRUE);
        PhSetValueKeyUlong(keyHandle, L"NoRepair", TRUE);

        NtClose(keyHandle);
    }

    PhDeleteImageVersionInfo(&versionInfo);

    return status;
}

/**
 * Finds the installation directory for System Informer.
 *
 * \return A string containing the installation directory.
 */
PPH_STRING SetupFindInstallDirectory(
    VOID
    )
{
    PPH_STRING setupInstallPath = GetApplicationInstallPath();

    if (PhIsNullOrEmptyString(setupInstallPath))
    {
#if defined(_M_AMD64) || defined(_M_ARM64)
        setupInstallPath = PhGetKnownFolderPathZ(&FOLDERID_ProgramFiles, L"\\SystemInformer\\");
#elif defined(_M_IX86)
        if (PhIsExecutingInWow64())
        {
            // 32-bit process on 64-bit
            //setupInstallPath = PhExpandEnvironmentStringsZ(L"%ProgramW6432%\\SystemInformer\\");
            setupInstallPath = PhCreateString(L"C:\\Program Files\\SystemInformer\\");
        }
        else
        {
            // 32-bit only
            setupInstallPath = PhGetKnownFolderPathZ(&FOLDERID_ProgramFiles, L"\\SystemInformer\\");
        }
#else
#error Unsupported architecture
#endif
    }

    if (PhIsNullOrEmptyString(setupInstallPath))
    {
        setupInstallPath = PhCreateString(L"C:\\Program Files\\SystemInformer\\");
    }

    if (!PhIsNullOrEmptyString(setupInstallPath))
    {
        if (!PhEndsWithStringRef(&setupInstallPath->sr, &PhNtPathSeparatorString, TRUE))
        {
            PhSwapReference(&setupInstallPath, PhConcatStringRef2(&setupInstallPath->sr, &PhNtPathSeparatorString));
        }
    }

    return setupInstallPath;
}

/**
 * Deletes the application data directory for System Informer.
 *
 * \param Context The setup context.
 */
VOID SetupDeleteAppdataDirectory(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    PPH_STRING appdataDirectory;

    if (appdataDirectory = PhGetKnownFolderPathZ(&FOLDERID_RoamingAppData, L"\\SystemInformer\\"))
    {
        PhDeleteDirectoryWin32(&appdataDirectory->sr);

        PhDereferenceObject(appdataDirectory);
    }
}

/**
 * Deletes the System Informer Image File Execution Options key.
 */
VOID SetupDeleteSystemInformerIfeo(
    VOID
    )
{
    HANDLE keyHandle;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        DELETE,
        PH_KEY_LOCAL_MACHINE,
        &SystemInformerIfeoKeyName,
        0
        )))
    {
        NtDeleteKey(keyHandle);
        NtClose(keyHandle);
    }
}

/**
 * Callback for enumerating and deleting AppCompatFlags Layers entries.
 *
 * \param RootDirectory The root directory handle.
 * \param Information The key value full information.
 * \param Context Optional context.
 * \return TRUE to continue enumeration, FALSE to stop.
 */
_Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI SetupDeleteAppCompatFlagsLayersCallback(
    _In_ HANDLE RootDirectory,
    _In_ PKEY_VALUE_FULL_INFORMATION Information,
    _In_opt_ PVOID Context
    )
{
    if (Information->Type == REG_SZ)
    {
        static CONST PH_STRINGREF fileNameSuffix = PH_STRINGREF_INIT(L"SystemInformer.exe");
        PH_STRINGREF valueName;

        valueName.Length = Information->NameLength;
        valueName.Buffer = Information->Name;

        if (PhEndsWithStringRef(&valueName, &fileNameSuffix, TRUE))
        {
            PH_STRINGREF value;

            value.Length = Information->NameLength;
            value.Buffer = Information->Name;

            PhDeleteValueKey(RootDirectory, &value);
        }
    }
    return TRUE;
}

/**
 * Deletes System Informer AppCompatFlags Layers entries.
 */
VOID SetupDeleteAppCompatFlagsLayersEntry(
    VOID
    )
{
    HANDLE keyHandle;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ | KEY_WRITE | DELETE,
        PH_KEY_CURRENT_USER,
        &AppCompatFlagsLayersKeyName,
        0
        )))
    {
        PhEnumerateValueKey(keyHandle, KeyValueFullInformation, SetupDeleteAppCompatFlagsLayersCallback, NULL);
        NtClose(keyHandle);
    }

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ | KEY_WRITE | DELETE,
        PH_KEY_LOCAL_MACHINE,
        &AppCompatFlagsLayersKeyName,
        0
        )))
    {
        PhEnumerateValueKey(keyHandle, KeyValueFullInformation, SetupDeleteAppCompatFlagsLayersCallback, NULL);
        NtClose(keyHandle);
    }
}

/**
 * Creates the uninstall file (copies setup.exe) to the install directory.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateUninstallFile(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    NTSTATUS status;
    PPH_STRING currentFilePath;
    PPH_STRING uninstallFilePath;

    if (!NT_SUCCESS(status = PhGetProcessImageFileNameWin32(NtCurrentProcess(), &currentFilePath)))
        return status;

    // Check if the current image is running from the installation folder.

    if (PhStartsWithStringRef2(
        &currentFilePath->sr,
        PhGetString(Context->SetupInstallPath),
        TRUE
        ))
    {
        return STATUS_SUCCESS;
    }

    // Move the outdated setup.exe into the trash (temp) folder.

    uninstallFilePath = SetupCreateFullPath(Context->SetupInstallPath, L"\\systeminformer-setup.exe");

    if (PhIsNullOrEmptyString(uninstallFilePath))
        return STATUS_NO_MEMORY;

    if (PhDoesFileExistWin32(PhGetString(uninstallFilePath)))
    {
        PPH_STRING tempFileName = PhGetTemporaryDirectoryRandomAlphaFileName();

        if (!NT_SUCCESS(status = PhMoveFileWin32(
            PhGetString(uninstallFilePath),
            PhGetString(tempFileName),
            FALSE
            )))
        {
            PhDereferenceObject(tempFileName);
            return status;
        }

        PhDereferenceObject(tempFileName);
    }

    // Copy the latest setup.exe to the installation folder, so that:
    // 1. The setup program doesn't disappear for user.
    // 2. The correct ACL is applied to the file. Moving the file would retain the existing ACL.

    if (!NT_SUCCESS(status = PhCopyFileWin32(
        PhGetString(currentFilePath),
        PhGetString(uninstallFilePath),
        FALSE
        )))
    {
        return status;
    }

    return STATUS_SUCCESS;
}

/**
 * Deletes the uninstall file (setup.exe) from the install directory.
 *
 * \param Context The setup context.
 */
VOID SetupDeleteUninstallFile(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    PPH_STRING uninstallFilePath;

    uninstallFilePath = SetupCreateFullPath(Context->SetupInstallPath, L"\\systeminformer-setup.exe");

    if (PhDoesFileExistWin32(PhGetString(uninstallFilePath)))
    {
        PPH_STRING tempFileName = PhGetTemporaryDirectoryRandomAlphaFileName();

        PhMoveFileWin32(
            PhGetString(uninstallFilePath),
            PhGetString(tempFileName),
            FALSE
            );

        PhDereferenceObject(tempFileName);
    }

    PhDereferenceObject(uninstallFilePath);
}

/**
 * Uninstalls the System Informer driver.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupUninstallDriver(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    SC_HANDLE serviceHandle;

    if (NT_SUCCESS(PhOpenService(
        &serviceHandle,
        SERVICE_QUERY_STATUS | SERVICE_STOP,
        PhIsNullOrEmptyString(Context->SetupServiceName) ? L"KSystemInformer" : PhGetString(Context->SetupServiceName)
        )))
    {
        SERVICE_STATUS_PROCESS serviceStatus;

        if (NT_SUCCESS(PhQueryServiceStatus(serviceHandle, &serviceStatus)))
        {
            if (serviceStatus.dwCurrentState != SERVICE_STOPPED)
            {
                PhStopService(serviceHandle);

                PhWaitForServiceStatus(serviceHandle, SERVICE_STOPPED, 30 * 1000);
            }
        }

        PhCloseServiceHandle(serviceHandle);
    }

    if (NT_SUCCESS(PhOpenService(
        &serviceHandle,
        DELETE,
        PhIsNullOrEmptyString(Context->SetupServiceName) ? L"KSystemInformer" : PhGetString(Context->SetupServiceName)
        )))
    {
        status = PhDeleteService(serviceHandle);

        PhCloseServiceHandle(serviceHandle);
    }

    return status;
}

/**
 * Creates Windows options (e.g., App Paths, startup entries).
 *
 * \param Context The setup context.
 */
VOID SetupCreateWindowsOptions(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    // Create the app paths keys
    {
        NTSTATUS status;
        HANDLE keyHandle;
        PPH_STRING string;

        status = PhCreateKey(
            &keyHandle,
            KEY_ALL_ACCESS | KEY_WOW64_64KEY,
            PH_KEY_LOCAL_MACHINE,
            &AppPathsKeyName,
            OBJ_OPENIF,
            0,
            NULL
            );

        if (NT_SUCCESS(status))
        {
            //string = PhFormatString(L"\"%s\\SystemInformer.exe\"", PhGetString(Context->SetupInstallPath));

            if (string = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe"))
            {
                PhSetValueKey(keyHandle, NULL, REG_SZ, string->Buffer, (ULONG)string->Length + sizeof(UNICODE_NULL));
                PhDereferenceObject(string);
            }

            NtClose(keyHandle);
        }
    }

    // Reset the settings file.
    //if (Context->SetupResetSettings)
    //{
    //    static PH_STRINGREF settingsPath = PH_STRINGREF_INIT(L"%APPDATA%\\SystemInformer\\settings.xml");
    //    PPH_STRING settingsFilePath;
    //
    //    if (settingsFilePath = PhExpandEnvironmentStrings(&settingsPath))
    //    {
    //        if (PhDoesFileExistWin32(settingsFilePath->Buffer))
    //        {
    //            PhDeleteFileWin32(settingsFilePath->Buffer);
    //        }
    //
    //        PhDereferenceObject(settingsFilePath);
    //    }
    //}

    // Set the Windows default Task Manager.
    //if (Context->SetupCreateDefaultTaskManager)
    //{
    //    NTSTATUS status;
    //    HANDLE taskmgrKeyHandle;
    //
    //    status = PhCreateKey(
    //        &taskmgrKeyHandle,
    //        KEY_READ | KEY_WRITE,
    //        PH_KEY_LOCAL_MACHINE,
    //        &TmImageOptionsKeyName,
    //        OBJ_OPENIF,
    //        0,
    //        NULL
    //        );
    //
    //    if (NT_SUCCESS(status))
    //    {
    //        PPH_STRING value;
    //        UNICODE_STRING valueName;
    //
    //        RtlInitUnicodeString(&valueName, L"Debugger");
    //
    //        value = PhConcatStrings(3, L"\"", PhGetString(clientPathString), L"\"");
    //        status = NtSetValueKey(
    //            taskmgrKeyHandle,
    //            &valueName,
    //            0,
    //            REG_SZ,
    //            value->Buffer,
    //            (ULONG)value->Length + sizeof(UNICODE_NULL)
    //            );
    //
    //        PhDereferenceObject(value);
    //        NtClose(taskmgrKeyHandle);
    //    }
    //
    //    if (!NT_SUCCESS(status))
    //    {
    //        PhShowStatus(NULL, L"Unable to set the Windows default Task Manager.", status, 0);
    //    }
    //}

    // Create the run startup key.
    //if (Context->SetupCreateSystemStartup)
    //{
    //    NTSTATUS status;
    //    HANDLE runKeyHandle;
    //
    //    if (NT_SUCCESS(status = PhOpenKey(
    //        &runKeyHandle,
    //        KEY_WRITE,
    //        PH_KEY_CURRENT_USER,
    //        &CurrentUserRunKeyName,
    //        0
    //        )))
    //    {
    //        PPH_STRING value;
    //        UNICODE_STRING valueName;
    //
    //        RtlInitUnicodeString(&valueName, L"System Informer");
    //
    //        if (Context->SetupCreateMinimizedSystemStartup)
    //            value = PhConcatStrings(3, L"\"", PhGetString(clientPathString), L"\" -hide");
    //        else
    //            value = PhConcatStrings(3, L"\"", PhGetString(clientPathString), L"\"");
    //
    //        NtSetValueKey(runKeyHandle, &valueName, 0, REG_SZ, value->Buffer, (ULONG)value->Length + 2);
    //        NtClose(runKeyHandle);
    //    }
    //    else
    //    {
    //        PhShowStatus(NULL, L"Unable to create the startup entry.", status, 0);
    //    }
    //}
}

/**
 * Callback for enumerating and deleting auto-run keys.
 *
 * \param RootDirectory The root directory handle.
 * \param Information The key value full information.
 * \param Context Optional context.
 * \return TRUE to continue enumeration, FALSE to stop.
 */
_Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI SetupDeleteAutoRunKeyCallback(
    _In_ HANDLE RootDirectory,
    _In_ PKEY_VALUE_FULL_INFORMATION Information,
    _In_opt_ PVOID Context
    )
{
    if (Information->Type == REG_SZ)
    {
        static CONST PH_STRINGREF fileName = PH_STRINGREF_INIT(L"\\SystemInformer.exe");
        PH_STRINGREF value;

        value.Length = Information->DataLength;
        value.Buffer = PTR_ADD_OFFSET(Information, Information->DataOffset);

        if (PhFindStringInStringRef(&value, &fileName, TRUE) != SIZE_MAX)
        {
            PH_STRINGREF name;

            name.Length = Information->NameLength;
            name.Buffer = Information->Name;

            PhDeleteValueKey(RootDirectory, &name);
        }
    }

    return TRUE;
}

/**
 * Deletes Windows options (e.g., App Paths, startup entries).
 *
 * \param Context The setup context.
 */
VOID SetupDeleteWindowsOptions(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    HANDLE keyHandle;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        DELETE,
        PH_KEY_LOCAL_MACHINE,
        &AppPathsKeyName,
        0
        )))
    {
        NtDeleteKey(keyHandle);
        NtClose(keyHandle);
    }

    SetupDeleteSystemInformerIfeo();

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        DELETE,
        PH_KEY_LOCAL_MACHINE,
        &TaskmgrIfeoKeyName,
        0
        )))
    {
        NtDeleteKey(keyHandle);
        NtClose(keyHandle);
    }

    SetupDeleteLaunchTMDebuggerIfeo();
    SetupDeleteAppCompatFlagsLayersEntry();

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ | KEY_WRITE,
        PH_KEY_CURRENT_USER,
        &CurrentUserRunKeyName,
        0
        )))
    {
        PhEnumerateValueKey(keyHandle, KeyValueFullInformation, SetupDeleteAutoRunKeyCallback, NULL);
        NtClose(keyHandle);
    }
}

/**
 * Checks if an Image File Execution Options key has a System Informer debugger value.
 *
 * \param KeyName The IFEO key name.
 * \return TRUE if a System Informer debugger value exists, otherwise FALSE.
 */
BOOLEAN SetupHasDebuggerIfeo(
    _In_ PCPH_STRINGREF KeyName
    )
{
    BOOLEAN hasDebugger = FALSE;
    HANDLE keyHandle;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ | KEY_WOW64_64KEY,
        PH_KEY_LOCAL_MACHINE,
        KeyName,
        0
        )))
    {
        static CONST PH_STRINGREF fileName = PH_STRINGREF_INIT(L"\\SystemInformer.exe");
        PPH_STRING debuggerValue;

        debuggerValue = PhQueryRegistryStringZ(keyHandle, L"Debugger");

        // A debugger belonging to another application is not ours to report or re-create.

        if (!PhIsNullOrEmptyString(debuggerValue))
            hasDebugger = PhFindStringInStringRef(&debuggerValue->sr, &fileName, TRUE) != SIZE_MAX;

        PhClearReference(&debuggerValue);
        NtClose(keyHandle);
    }

    return hasDebugger;
}

/**
 * Creates an Image File Execution Options debugger value pointing to System Informer.
 *
 * \param Context The setup context.
 * \param KeyName The IFEO key name.
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateDebuggerIfeo(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PCPH_STRINGREF KeyName
    )
{
    NTSTATUS status;
    HANDLE keyHandle;

    status = PhCreateKey(
        &keyHandle,
        KEY_ALL_ACCESS | KEY_WOW64_64KEY,
        PH_KEY_LOCAL_MACHINE,
        KeyName,
        OBJ_OPENIF,
        0,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PPH_STRING clientPathString;
        PPH_STRING commandLineString;

        if (clientPathString = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe"))
        {
            if (commandLineString = PhQuoteCommandLine(&clientPathString->sr, TRUE))
            {
                status = PhSetValueKeyStringZ(keyHandle, L"Debugger", &commandLineString->sr);
                PhDereferenceObject(commandLineString);
            }
            else
            {
                status = STATUS_NO_MEMORY;
            }

            PhDereferenceObject(clientPathString);
        }
        else
        {
            status = STATUS_NO_MEMORY;
        }

        NtClose(keyHandle);
    }

    return status;
}

/**
 * Checks if the Task Manager Image File Execution Options key has a debugger value.
 *
 * \return TRUE if a debugger value exists, otherwise FALSE.
 */
BOOLEAN SetupHasTaskMgrDebuggerIfeo(
    VOID
    )
{
    return SetupHasDebuggerIfeo(&TaskmgrIfeoKeyName);
}

/**
 * Creates the Task Manager Image File Execution Options debugger value.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateTaskMgrDebuggerIfeo(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    return SetupCreateDebuggerIfeo(Context, &TaskmgrIfeoKeyName);
}

/**
 * Checks if the LaunchTM Image File Execution Options key has a debugger value.
 *
 * \remarks LaunchTM.exe is started by Ctrl+Shift+Esc and the secure attention
 * sequence menu and in turn launches taskmgr.exe.
 * \return TRUE if a debugger value exists, otherwise FALSE.
 */
BOOLEAN SetupHasLaunchTMDebuggerIfeo(
    VOID
    )
{
    return SetupHasDebuggerIfeo(&LaunchTMIfeoKeyName);
}

/**
 * Creates the LaunchTM Image File Execution Options debugger value.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateLaunchTMDebuggerIfeo(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    return SetupCreateDebuggerIfeo(Context, &LaunchTMIfeoKeyName);
}

/**
 * Deletes the LaunchTM Image File Execution Options debugger value.
 *
 * \remarks Only the System Informer debugger value is removed, the key itself
 * and any other options or third-party debuggers are left intact.
 */
VOID SetupDeleteLaunchTMDebuggerIfeo(
    VOID
    )
{
    HANDLE keyHandle;

    if (!SetupHasDebuggerIfeo(&LaunchTMIfeoKeyName))
        return;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_SET_VALUE | KEY_WOW64_64KEY,
        PH_KEY_LOCAL_MACHINE,
        &LaunchTMIfeoKeyName,
        0
        )))
    {
        PhDeleteValueKeyZ(keyHandle, L"Debugger");
        NtClose(keyHandle);
    }
}

typedef struct _SETUP_AUTORUN_QUERY_CONTEXT
{
    BOOLEAN Found;
    BOOLEAN Hidden;
} SETUP_AUTORUN_QUERY_CONTEXT, *PSETUP_AUTORUN_QUERY_CONTEXT;

/**
 * Callback for enumerating auto-run keys.
 *
 * \param RootDirectory The root directory handle.
 * \param Information The key value full information.
 * \param Context The query context.
 * \return TRUE to continue enumeration, FALSE to stop.
 */
_Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI SetupQueryAutoRunKeyCallback(
    _In_ HANDLE RootDirectory,
    _In_ PKEY_VALUE_FULL_INFORMATION Information,
    _In_opt_ PVOID Context
    )
{
    if (Context && Information->Type == REG_SZ)
    {
        static CONST PH_STRINGREF fileName = PH_STRINGREF_INIT(L"\\SystemInformer.exe");
        static CONST PH_STRINGREF hidden = PH_STRINGREF_INIT(L"-hide");
        PSETUP_AUTORUN_QUERY_CONTEXT context = Context;
        PH_STRINGREF value;

        value.Length = Information->DataLength;
        value.Buffer = PTR_ADD_OFFSET(Information, Information->DataOffset);

        if (PhFindStringInStringRef(&value, &fileName, TRUE) != SIZE_MAX)
        {
            context->Found = TRUE;
            context->Hidden = PhFindStringInStringRef(&value, &hidden, TRUE) != SIZE_MAX;

            return FALSE;
        }
    }

    return TRUE;
}

/**
 * Checks if the startup entry that starts System Informer when the user logs on exists.
 *
 * \param Hidden Set to TRUE when the entry starts the application hidden.
 * \return TRUE if a startup entry exists, otherwise FALSE.
 */
BOOLEAN SetupHasAutoRunEntry(
    _Out_ PBOOLEAN Hidden
    )
{
    SETUP_AUTORUN_QUERY_CONTEXT context = { 0 };
    HANDLE keyHandle;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_CURRENT_USER,
        &CurrentUserRunKeyName,
        0
        )))
    {
        PhEnumerateValueKey(keyHandle, KeyValueFullInformation, SetupQueryAutoRunKeyCallback, &context);
        NtClose(keyHandle);
    }

    *Hidden = context.Hidden;

    return context.Found;
}

/**
 * Creates the startup entry that starts System Informer when the user logs on.
 *
 * \param Context The setup context.
 * \param Hidden TRUE to start the application hidden.
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateAutoRunEntry(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ BOOLEAN Hidden
    )
{
    NTSTATUS status;
    HANDLE keyHandle;

    status = PhCreateKey(
        &keyHandle,
        KEY_WRITE,
        PH_KEY_CURRENT_USER,
        &CurrentUserRunKeyName,
        OBJ_OPENIF,
        0,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        static CONST PH_STRINGREF valueName = PH_STRINGREF_INIT(L"System Informer");
        PPH_STRING clientPathString;
        PPH_STRING value;

        clientPathString = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe");
        if (!clientPathString)
        {
            NtClose(keyHandle);
            return STATUS_NO_MEMORY;
        }

        value = PhQuoteCommandLine(&clientPathString->sr, TRUE);
        if (!value)
        {
            PhDereferenceObject(clientPathString);
            NtClose(keyHandle);
            return STATUS_NO_MEMORY;
        }

        if (Hidden)
        {
            PhMoveReference(&value, PhConcatStringRefZ(&value->sr, L" -hide"));
        }

        status = PhSetValueKey(
            keyHandle,
            &valueName,
            REG_SZ,
            value->Buffer,
            (ULONG)value->Length + sizeof(UNICODE_NULL)
            );

        PhDereferenceObject(value);
        PhDereferenceObject(clientPathString);
        NtClose(keyHandle);
    }

    return status;
}

typedef struct _SETUP_AUTORUN_REPAIR_CONTEXT
{
    PPH_STRING FileName;
} SETUP_AUTORUN_REPAIR_CONTEXT, *PSETUP_AUTORUN_REPAIR_CONTEXT;

/**
 * Callback for enumerating and re-pointing auto-run keys.
 *
 * \param RootDirectory The root directory handle.
 * \param Information The key value full information.
 * \param Context The repair context.
 * \return TRUE to continue enumeration, FALSE to stop.
 */
_Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI SetupRepairAutoRunKeyCallback(
    _In_ HANDLE RootDirectory,
    _In_ PKEY_VALUE_FULL_INFORMATION Information,
    _In_opt_ PVOID Context
    )
{
    static CONST PH_STRINGREF fileName = PH_STRINGREF_INIT(L"\\SystemInformer.exe");
    static CONST PH_STRINGREF space = PH_STRINGREF_INIT(L" ");
    PSETUP_AUTORUN_REPAIR_CONTEXT context = Context;
    PH_STRINGREF entryFileName;
    PH_STRINGREF entryArguments;
    PPH_STRING entryFullFileName;
    PPH_STRING entryValue;
    PH_STRINGREF name;
    PH_STRINGREF value;

    if (!Context || Information->Type != REG_SZ)
        return TRUE;

    value.Length = Information->DataLength;
    value.Buffer = PTR_ADD_OFFSET(Information, Information->DataOffset);

    if (value.Length >= sizeof(UNICODE_NULL) &&
        value.Buffer[value.Length / sizeof(WCHAR) - 1] == UNICODE_NULL)
    {
        value.Length -= sizeof(UNICODE_NULL);
    }

    if (PhFindStringInStringRef(&value, &fileName, TRUE) == SIZE_MAX)
        return TRUE;
    if (!PhParseCommandLineFuzzy(&value, &entryFileName, &entryArguments, &entryFullFileName))
        return TRUE;

    if (entryFullFileName)
    {
        BOOLEAN current;

        current = PhEqualString(entryFullFileName, context->FileName, TRUE);
        PhDereferenceObject(entryFullFileName);

        if (current)
            return FALSE;
    }

    // The entry starts an executable that is no longer the installed one. Re-point it at the
    // installation directory and keep the arguments the entry was created with.

    entryValue = PhQuoteCommandLine(&context->FileName->sr, TRUE);

    if (!entryValue)
        return FALSE;

    if (entryArguments.Length)
    {
        PhMoveReference(&entryValue, PhConcatStringRef3(&entryValue->sr, &space, &entryArguments));
    }

    name.Length = Information->NameLength;
    name.Buffer = Information->Name;

    PhSetValueKey(
        RootDirectory,
        &name,
        REG_SZ,
        entryValue->Buffer,
        (ULONG)entryValue->Length + sizeof(UNICODE_NULL)
        );

    PhDereferenceObject(entryValue);

    return FALSE;
}

/**
 * Re-points an existing startup entry at the current installation directory.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupRepairAutoRunEntry(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    NTSTATUS status;
    SETUP_AUTORUN_REPAIR_CONTEXT context;
    HANDLE keyHandle;

    context.FileName = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe");

    if (!context.FileName)
        return STATUS_NO_MEMORY;

    status = PhOpenKey(
        &keyHandle,
        KEY_READ | KEY_WRITE,
        PH_KEY_CURRENT_USER,
        &CurrentUserRunKeyName,
        0
        );

    if (NT_SUCCESS(status))
    {
        status = PhEnumerateValueKey(keyHandle, KeyValueFullInformation, SetupRepairAutoRunKeyCallback, &context);
        NtClose(keyHandle);
    }

    PhDereferenceObject(context.FileName);

    return status;
}

/**
 * Creates the Windows Error Reporting LocalDumps registry key for SystemInformer.exe.
 *
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateLocalDumpsKey(
    VOID
    )
{
    static CONST PH_STRINGREF fileName = PH_STRINGREF_INIT(L"SystemInformer.exe");
    NTSTATUS status;
    HANDLE keyParentHandle;
    HANDLE keyLocalHandle;

    status = PhCreateKey(
        &keyParentHandle,
        KEY_ALL_ACCESS | KEY_WOW64_64KEY,
        PH_KEY_LOCAL_MACHINE,
        &LocalDumpsKeyName,
        OBJ_OPENIF,
        0,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        status = PhCreateKey(
            &keyLocalHandle,
            KEY_ALL_ACCESS | KEY_WOW64_64KEY,
            keyParentHandle,
            &fileName,
            OBJ_OPENIF,
            0,
            NULL
            );

        if (NT_SUCCESS(status))
        {
            // Set DumpCount (REG_DWORD) = 10
            PhSetValueKeyUlong(keyLocalHandle, L"DumpCount", 10);
            // Set DumpFolder (REG_EXPAND_SZ) = %PROGRAMDATA%\SystemInformer\CrashDumps
            PhSetExpandKeyString(keyLocalHandle, L"DumpFolder", L"%PROGRAMDATA%\\SystemInformer\\CrashDumps");
            // Set DumpType (REG_DWORD) = 1 (mini dump)
            PhSetValueKeyUlong(keyLocalHandle, L"DumpType", 1);

            NtClose(keyLocalHandle);
        }

        NtClose(keyParentHandle);
    }

    return status;
}

/**
 * Deletes the Windows Error Reporting LocalDumps registry key for SystemInformer.exe.
 */
VOID SetupDeleteLocalDumpsKey(
    VOID
    )
{
    static CONST PH_STRINGREF fileName = PH_STRINGREF_INIT(L"SystemInformer.exe");
    HANDLE keyParentHandle;
    HANDLE keyLocalHandle;

    if (NT_SUCCESS(PhOpenKey(
        &keyParentHandle,
        KEY_READ | KEY_WOW64_64KEY,
        PH_KEY_LOCAL_MACHINE,
        &LocalDumpsKeyName,
        0
        )))
    {
        if (NT_SUCCESS(PhOpenKey(
            &keyLocalHandle,
            DELETE | KEY_WOW64_64KEY,
            keyParentHandle,
            &fileName,
            0
            )))
        {
            NtDeleteKey(keyLocalHandle);

            NtClose(keyLocalHandle);
        }

        NtClose(keyParentHandle);
    }
}

/**
 * Creates desktop and start menu shortcuts.
 *
 * \param Context The setup context.
 * \param UpdateDesktopShortcut Whether to create the desktop shortcut.
 */
VOID SetupCreateShortcuts(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ BOOLEAN UpdateDesktopShortcut
    )
{
    PPH_STRING string;
    PPH_STRING clientPathString;
    PPH_STRING folderSuffix;
    HRESULT status;

    if (Context->SetupCreateStartMenuShortcuts)
    {
        if (!PhIsNullOrEmptyString(Context->SetupStartMenuFolderName))
        {
            folderSuffix = PhFormatString(L"\\%s", PhGetString(Context->SetupStartMenuFolderName));

            if (string = PhGetKnownFolderPath(&FOLDERID_CommonPrograms, &folderSuffix->sr))
            {
                PhCreateDirectoryWin32(&string->sr);
                PhDereferenceObject(string);
            }

            PhMoveReference(
                &folderSuffix,
                PhFormatString(L"\\%s\\System Informer.lnk", PhGetString(Context->SetupStartMenuFolderName))
                );
        }
        else
        {
            folderSuffix = PhCreateString(L"\\System Informer.lnk");
        }

        if (string = PhGetKnownFolderPath(&FOLDERID_CommonPrograms, &folderSuffix->sr))
        {
            if (clientPathString = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe"))
            {
                status = SetupCreateLink(
                    PhGetString(string),
                    PhGetString(clientPathString),
                    PhGetString(Context->SetupInstallPath),
                    L"SystemInformer"
                    );

                PhDereferenceObject(clientPathString);
            }

            PhDereferenceObject(string);
        }

        if (!PhIsNullOrEmptyString(Context->SetupStartMenuFolderName))
        {
            PhMoveReference(
                &folderSuffix,
                PhFormatString(L"\\%s\\PE Viewer.lnk", PhGetString(Context->SetupStartMenuFolderName))
                );
        }
        else
        {
            PhMoveReference(&folderSuffix, PhCreateString(L"\\PE Viewer.lnk"));
        }

        if (string = PhGetKnownFolderPath(&FOLDERID_CommonPrograms, &folderSuffix->sr))
        {
            if (clientPathString = SetupCreateFullPath(Context->SetupInstallPath, L"\\peview.exe"))
            {
                status = SetupCreateLink(
                    PhGetString(string),
                    PhGetString(clientPathString),
                    PhGetString(Context->SetupInstallPath),
                    L"SystemInformer_PEViewer"
                    );

                PhDereferenceObject(clientPathString);
            }

            PhDereferenceObject(string);
        }

        PhDereferenceObject(folderSuffix);
    }

    if (UpdateDesktopShortcut && Context->SetupCreateDesktopShortcut &&
        (string = PhGetKnownFolderPathZ(&FOLDERID_PublicDesktop, L"\\System Informer.lnk")))
    {
        if (clientPathString = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe"))
        {
            status = SetupCreateLink(
                PhGetString(string),
                PhGetString(clientPathString),
                PhGetString(Context->SetupInstallPath),
                L"SystemInformer"
                );

            PhDereferenceObject(clientPathString);
        }

        PhDereferenceObject(string);
    }

    // PhGetKnownLocation(CSIDL_COMMON_PROGRAMS, L"\\System Informer.lnk"))
    // PhGetKnownLocation(CSIDL_COMMON_DESKTOPDIRECTORY, L"\\System Informer.lnk")
    // PhGetKnownLocation(CSIDL_COMMON_PROGRAMS, L"\\PE Viewer.lnk")
}

_Function_class_(PH_ENUM_DIRECTORY_FILE)
static BOOLEAN CALLBACK SetupCheckEmptyDirectoryCallback(
    _In_ HANDLE RootDirectory,
    _In_ PFILE_DIRECTORY_INFORMATION Information,
    _In_ PVOID Context
    )
{
    PH_STRINGREF fileName;

    fileName.Buffer = Information->FileName;
    fileName.Length = Information->FileNameLength;

    if (PhEqualStringRef2(&fileName, L".", FALSE) ||
        PhEqualStringRef2(&fileName, L"..", FALSE))
    {
        return TRUE;
    }

    *(PBOOLEAN)Context = FALSE;
    return FALSE;
}

VOID SetupDeleteDirectoryIfEmpty(
    _In_ PPH_STRING DirectoryPath
    )
{
    HANDLE directoryHandle;

    if (NT_SUCCESS(PhCreateFileWin32(
        &directoryHandle,
        PhGetString(DirectoryPath),
        FILE_LIST_DIRECTORY | DELETE | SYNCHRONIZE,
        FILE_ATTRIBUTE_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
        )))
    {
        BOOLEAN directoryEmpty = TRUE;

        if (NT_SUCCESS(PhEnumDirectoryFile(
            directoryHandle,
            NULL,
            SetupCheckEmptyDirectoryCallback,
            &directoryEmpty
            )) && directoryEmpty)
        {
            PhSetFileDelete(directoryHandle);
        }

        NtClose(directoryHandle);
    }
}

/**
 * Deletes desktop and start menu shortcuts.
 *
 * \param Context The setup context.
 * \param UpdateDesktopShortcut Whether to delete the desktop shortcut.
 * \param RemoveStartMenuFolder Whether to remove the previous folder when empty.
 */
VOID SetupDeleteShortcuts(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ BOOLEAN UpdateDesktopShortcut,
    _In_ BOOLEAN RemoveStartMenuFolder
    )
{
    PPH_STRING string;
    PPH_STRING folderSuffix;
    PPH_STRING folderNames[] =
    {
        Context->SetupPreviousStartMenuFolderName,
        Context->SetupStartMenuFolderName,
    };

    // Remove shortcuts created by older installers directly in Programs.
    if (string = PhGetKnownFolderPathZ(&FOLDERID_CommonPrograms, L"\\System Informer.lnk"))
    {
        PhDeleteFileWin32(string->Buffer);
        PhDereferenceObject(string);
    }

    if (string = PhGetKnownFolderPathZ(&FOLDERID_CommonPrograms, L"\\PE Viewer.lnk"))
    {
        PhDeleteFileWin32(string->Buffer);
        PhDereferenceObject(string);
    }

    for (ULONG i = 0; i < RTL_NUMBER_OF(folderNames); i++)
    {
        if (PhIsNullOrEmptyString(folderNames[i]))
            continue;

        folderSuffix = PhFormatString(L"\\%s\\System Informer.lnk", PhGetString(folderNames[i]));

        if (string = PhGetKnownFolderPath(&FOLDERID_CommonPrograms, &folderSuffix->sr))
        {
            PhDeleteFileWin32(string->Buffer);
            PhDereferenceObject(string);
        }

        PhMoveReference(&folderSuffix, PhFormatString(L"\\%s\\PE Viewer.lnk", PhGetString(folderNames[i])));

        if (string = PhGetKnownFolderPath(&FOLDERID_CommonPrograms, &folderSuffix->sr))
        {
            PhDeleteFileWin32(string->Buffer);
            PhDereferenceObject(string);
        }

        PhDereferenceObject(folderSuffix);
    }

    if (RemoveStartMenuFolder && !PhIsNullOrEmptyString(Context->SetupPreviousStartMenuFolderName))
    {
        folderSuffix = PhFormatString(L"\\%s", PhGetString(Context->SetupPreviousStartMenuFolderName));

        if (string = PhGetKnownFolderPath(&FOLDERID_CommonPrograms, &folderSuffix->sr))
        {
            SetupDeleteDirectoryIfEmpty(string);
            PhDereferenceObject(string);
        }

        PhDereferenceObject(folderSuffix);
    }

    if (UpdateDesktopShortcut &&
        (string = PhGetKnownFolderPathZ(&FOLDERID_PublicDesktop, L"\\System Informer.lnk")))
    {
        PhDeleteFileWin32(string->Buffer);
        PhDereferenceObject(string);
    }
}

/**
 * Executes the System Informer application.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupExecuteApplication(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    NTSTATUS status;
    PPH_STRING string;
    PPH_STRING parameters;

    if (PhIsNullOrEmptyString(Context->SetupInstallPath))
        return STATUS_NO_MEMORY;

    string = SetupCreateFullPath(Context->SetupInstallPath, L"\\SystemInformer.exe");
    parameters = PhCreateString(SETUP_APP_PARAMETERS);

    if (Context->Hide)
    {
        PhMoveReference(&parameters, PhConcatStringRefZ(&parameters->sr, L" -hide"));
    }

    if (PhDoesFileExistWin32(PhGetString(string)))
    {
        status = PhShellExecuteEx(
            Context->DialogHandle,
            PhGetString(string),
            PhGetString(parameters),
            NULL,
            SW_SHOW,
            PH_SHELL_EXECUTE_DEFAULT,
            0,
            NULL
            );
    }
    else
    {
        status = STATUS_OBJECT_PATH_NOT_FOUND;
    }

    PhDereferenceObject(parameters);
    PhDereferenceObject(string);
    return status;
}

/**
 * Upgrades the settings file from a legacy format (PH) to the new format (System Informer).
 *
 * \return Successful or errant status.
 */
NTSTATUS SetupUpgradeSettingsFile(
    VOID
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    BOOLEAN migratedNightly = FALSE;
    PPH_STRING settingsFilePath = NULL;
    PPH_STRING legacyNightlyFileName = NULL;
    PPH_STRING legacySettingsFileName = NULL;

    // Current SystemInformer settings.xml path
    settingsFilePath = PhGetKnownFolderPathZ(&FOLDERID_RoamingAppData, L"\\SystemInformer\\settings.xml");
    if (PhIsNullOrEmptyString(settingsFilePath))
    {
        status = STATUS_UNSUCCESSFUL;
        goto CleanupExit;
    }

    // If a SystemInformer settings.xml already exists, we assume it's up-to-date
    // and don't need to copy any legacy XML.
    if (PhDoesFileExistWin32(PhGetString(settingsFilePath)))
    {
        status = STATUS_SUCCESS; // Already upgraded or current, nothing to do.
        goto CleanupExit;
    }

    {
        PPH_STRING keyName = NULL;
        PPH_STRING processString = NULL;
        PPH_STRING hackerString = NULL;

        // Construct "Process"
        {
            PH_FORMAT format[7];
            ULONG i = 0;
            PhInitFormatC(&format[i++], L'P');
            PhInitFormatC(&format[i++], L'r');
            PhInitFormatC(&format[i++], L'o');
            PhInitFormatC(&format[i++], L'c');
            PhInitFormatC(&format[i++], L'e');
            PhInitFormatC(&format[i++], L's');
            PhInitFormatC(&format[i++], L's');
            processString = PhFormat(format, i, 0);
        }

        // Construct "Hacker"
        {
            PH_FORMAT format[6];
            ULONG i = 0;
            PhInitFormatC(&format[i++], L'H');
            PhInitFormatC(&format[i++], L'a');
            PhInitFormatC(&format[i++], L'c');
            PhInitFormatC(&format[i++], L'k');
            PhInitFormatC(&format[i++], L'e');
            PhInitFormatC(&format[i++], L'r');
            hackerString = PhFormat(format, i, 0);
        }

        // Construct legacy nightly build settings.xml path
        //legacyNightlyFileName = PhGetKnownFolderPathZ(&FOLDERID_RoamingAppData, L"\\Process Hacker\\settings.xml");
        legacyNightlyFileName = PhConcatStrings(5, L"\\", PhGetString(processString), L" ", PhGetString(hackerString), L"\\settings.xml");
        legacyNightlyFileName = PhGetKnownFolderPath(&FOLDERID_RoamingAppData, &legacyNightlyFileName->sr);

        // Construct legacy stable build settings.xml path
        //legacySettingsFileName = PhGetKnownFolderPathZ(&FOLDERID_RoamingAppData, L"\\Process Hacker 2\\settings.xml");
        legacySettingsFileName = PhConcatStrings(6, L"\\", PhGetString(processString), L" ", PhGetString(hackerString), L" 2", L"\\settings.xml");
        legacySettingsFileName = PhGetKnownFolderPath(&FOLDERID_RoamingAppData, &legacySettingsFileName->sr);
    }

    // Attempt to migrate nightly build settings if they exist
    if (legacyNightlyFileName && PhDoesFileExistWin32(PhGetString(legacyNightlyFileName)))
    {
        if (NT_SUCCESS(PhCopyFileWin32(PhGetString(legacyNightlyFileName), PhGetString(settingsFilePath), TRUE)))
        {
            migratedNightly = TRUE;
            // Successfully migrated from nightly, no need to check stable
            status = STATUS_SUCCESS;
            goto CleanupExit;
        }
        else
        {
            // Log copy failure, but proceed to try stable settings
        }
    }

    // Attempt to migrate stable build settings if nightly didn't migrate
    if (!migratedNightly && legacySettingsFileName && PhDoesFileExistWin32(PhGetString(legacySettingsFileName)))
    {
        if (NT_SUCCESS(PhCopyFileWin32(PhGetString(legacySettingsFileName), PhGetString(settingsFilePath), TRUE)))
        {
            status = STATUS_SUCCESS;
            goto CleanupExit;
        }
        else
        {
            // Log copy failure
        }
    }
    
    // If we reached here, either no legacy files were found, or copying failed.
    // If no legacy files existed, it's not an error from an upgrade perspective.
    // If copying failed, the status would already be set to an error.

CleanupExit:
    if (legacySettingsFileName) PhDereferenceObject(legacySettingsFileName);
    if (legacyNightlyFileName) PhDereferenceObject(legacyNightlyFileName);
    if (settingsFilePath) PhDereferenceObject(settingsFilePath);
    return status;
}

/**
 * Converts the settings file from XML to JSON format.
 *
 * \return Successful or errant status.
 */
NTSTATUS SetupConvertSettingsFile(
    VOID
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    PPH_STRING settingsFilePath = NULL;
    PPH_STRING convertFilePath = NULL;

    //
    // Get the path to the current settings.xml file
    //
    settingsFilePath = PhGetKnownFolderPathZ(&FOLDERID_RoamingAppData, L"\\SystemInformer\\settings.xml");

    if (PhIsNullOrEmptyString(settingsFilePath))
        goto CleanupExit;

    //
    // Check if the settings.xml file actually exists before attempting conversion
    //
    if (!PhDoesFileExistWin32(PhGetString(settingsFilePath)))
    {
        // No settings.xml file to convert, so consider it a success.
        status = STATUS_SUCCESS;
        goto CleanupExit;
    }

    //
    // Get the path for the new settings.json file
    //
    convertFilePath = PhGetKnownFolderPathZ(&FOLDERID_RoamingAppData, L"\\SystemInformer\\settings.json");

    if (PhIsNullOrEmptyString(convertFilePath))
        goto CleanupExit;

    //
    // Check if the settings.json file actually exists before attempting conversion
    //
    if (PhDoesFileExistWin32(PhGetString(convertFilePath)))
    {
        // The settings.json already exists, conversion is not needed.
        status = STATUS_SUCCESS;
        goto CleanupExit;
    }

    //
    // Perform the XML to JSON conversion with prefix normalization.
    //
    status = PhConvertSettingsXmlToJson(
        &settingsFilePath->sr,
        &convertFilePath->sr
        );

CleanupExit:
    if (settingsFilePath) PhDereferenceObject(settingsFilePath);
    if (convertFilePath) PhDereferenceObject(convertFilePath);
    return status;
}

/**
 * Extracts a resource from the DLL to a file.
 *
 * \param DllBase The base address of the DLL.
 * \param Name The name of the resource.
 * \param FileName The name of the file to create.
 * \return Successful or errant status.
 */
NTSTATUS ExtractResourceToFile(
    _In_ PVOID DllBase,
    _In_ PCWSTR Name,
    _In_ PCWSTR FileName
    )
{
    NTSTATUS status;
    HANDLE fileHandle = NULL;
    PVOID resourceBuffer;
    ULONG resourceLength;
    LARGE_INTEGER allocationSize;
    IO_STATUS_BLOCK isb;

    status = PhLoadResource(
        DllBase,
        Name,
        RT_RCDATA,
        &resourceLength,
        &resourceBuffer
        );

    if (!NT_SUCCESS(status))
        return status;

    allocationSize.QuadPart = resourceLength;

    status = PhCreateFileWin32Ex(
        &fileHandle,
        FileName,
        FILE_GENERIC_READ | FILE_GENERIC_WRITE | DELETE,
        &allocationSize,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OVERWRITE_IF,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    if (!NT_SUCCESS(status))
        return status;

    status = NtWriteFile(
        fileHandle,
        NULL,
        NULL,
        NULL,
        &isb,
        resourceBuffer,
        resourceLength,
        NULL,
        NULL
        );

    NtClose(fileHandle);

    if (NT_SUCCESS(status))
    {
        if (isb.Information != resourceLength)
        {
            return STATUS_FAIL_CHECK;
        }
    }

    return status;
}

/**
 * Checks if an internet connection is available.
 *
 * \return TRUE if an internet connection is available, otherwise FALSE.
 */
BOOLEAN ConnectionAvailable(VOID)
{
    INetworkListManager* networkListManager = NULL;

    if (SUCCEEDED(PhGetClassObject(
        L"netprofm.dll",
        &CLSID_NetworkListManager,
        &IID_INetworkListManager,
        (PVOID*)&networkListManager
        )))
    {
        VARIANT_BOOL isConnected = VARIANT_FALSE;
        VARIANT_BOOL isConnectedInternet = VARIANT_FALSE;

        // Query the relevant properties.
        INetworkListManager_get_IsConnected(networkListManager, &isConnected);
        INetworkListManager_get_IsConnectedToInternet(networkListManager, &isConnectedInternet);

        // Cleanup the INetworkListManger COM objects.
        INetworkListManager_Release(networkListManager);

        // Check if Windows is connected to a network and it's connected to the internet.
        if (isConnected == VARIANT_TRUE && isConnectedInternet == VARIANT_TRUE)
            return TRUE;

        // We're not connected to anything
    }

    return FALSE;
}

/**
 * Creates a shell link (shortcut) file.
 *
 * \param LinkFilePath The path to the link file to create.
 * \param FilePath The path to the target file.
 * \param FileParentDir The parent directory of the target file.
 * \param AppId The Application User Model ID (AppId) for the shortcut.
 */
HRESULT SetupCreateLink(
    _In_ PCWSTR LinkFilePath,
    _In_ PCWSTR FilePath,
    _In_ PCWSTR FileParentDir,
    _In_ PCWSTR AppId
    )
{
    HRESULT status = S_OK;
    IShellLink* shellLinkPtr = NULL;
    IPersistFile* persistFilePtr = NULL;
    IPropertyStore* propertyStorePtr = NULL; // Initialize to NULL for safety
    LPWSTR pwszVal = NULL; // Initialize to NULL for safety

    // CLSID_ShellLink is served by windows.storage.dll, not shell32.dll, so resolve it through COM.
    status = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (PVOID*)&shellLinkPtr);
    if (FAILED(status))
        goto CleanupExit;

    status = IShellLinkW_QueryInterface(shellLinkPtr, &IID_IPersistFile, &persistFilePtr);
    if (FAILED(status))
        goto CleanupExit;

    status = IShellLinkW_QueryInterface(shellLinkPtr, &IID_IPropertyStore, &propertyStorePtr);
    if (SUCCEEDED(status)) // Only proceed if QueryInterface for IPropertyStore succeeded
    {
        SIZE_T propValueLength;
        PROPVARIANT propValue;

        propValueLength = PhCountStringZ(AppId) * sizeof(WCHAR);

        PropVariantInit(&propValue);
        V_VT(&propValue) = VT_LPWSTR;
        pwszVal = (LPWSTR)CoTaskMemAlloc(propValueLength + sizeof(UNICODE_NULL));
        V_UNION(&propValue, pwszVal) = pwszVal;

        if (!pwszVal)
        {
            status = E_OUTOFMEMORY; // Set status for allocation failure
            goto CleanupExit; // Jump to cleanup immediately
        }

        memset(V_UNION(&propValue, pwszVal), 0, propValueLength + sizeof(UNICODE_NULL));
        memcpy(V_UNION(&propValue, pwszVal), AppId, propValueLength);

        status = IPropertyStore_SetValue(propertyStorePtr, &PKEY_AppUserModel_ID, &propValue);
        // If SetValue fails, we might still want to try to save the shortcut (without AppId)
        // or just let the CleanupExit handle it. For now, we continue and check overall save status.

        IPropertyStore_Commit(propertyStorePtr);
        IPropertyStore_Release(propertyStorePtr); // Release immediately if successful
        propertyStorePtr = NULL; // Clear pointer after release

        PropVariantClear(&propValue);
    }
    // If QueryInterface for IPropertyStore failed, status remains the error from that,
    // and we proceed without setting AppId.

    //IShellLinkW_SetDescription(shellLinkPtr, FileComment);
    //IShellLinkW_SetHotkey(shellLinkPtr, MAKEWORD(VK_END, HOTKEYF_CONTROL | HOTKEYF_ALT));
    IShellLinkW_SetWorkingDirectory(shellLinkPtr, FileParentDir);
    IShellLinkW_SetIconLocation(shellLinkPtr, FilePath, 0);

    status = IShellLinkW_SetPath(shellLinkPtr, FilePath);
    if (FAILED(status))
        goto CleanupExit;

    if (PhDoesFileExistWin32(LinkFilePath))
        PhDeleteFileWin32(LinkFilePath);

    status = IPersistFile_Save(persistFilePtr, LinkFilePath, TRUE);
    if (FAILED(status))
        goto CleanupExit;

CleanupExit:
    if (persistFilePtr)
        IPersistFile_Release(persistFilePtr);
    if (shellLinkPtr)
        IShellLinkW_Release(shellLinkPtr);
    if (propertyStorePtr) // Ensure propertyStorePtr is released if it was acquired and not yet released
        IPropertyStore_Release(propertyStorePtr);

    // Only notify if creation/update was successful
    if (SUCCEEDED(status))
        SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATH, LinkFilePath, NULL);

    return status;
}

/**
 * Checks if System Informer is installed.
 *
 * \return TRUE if System Informer is installed, otherwise FALSE.
 */
BOOLEAN CheckApplicationInstalled(
    VOID
    )
{
    BOOLEAN installed = FALSE;
    PPH_STRING installPath;
    PPH_STRING exePath;

    if (installPath = GetApplicationInstallPath())
    {
        if (exePath = SetupCreateFullPath(installPath, L"\\SystemInformer.exe"))
        {
            installed = PhDoesFileExistWin32(PhGetString(exePath));
            PhDereferenceObject(exePath);
        }

        PhDereferenceObject(installPath);
    }

    return installed;
}

/**
 * Creates the legacy application name (e.g., ProcessHacker.exe).
 *
 * \return A string containing the legacy application name.
 */
PPH_STRING CreateLegacyApplicationName(
    VOID
    )
{
    PH_FORMAT format[18];

    PhInitFormatC(&format[0], OBJ_NAME_PATH_SEPARATOR);
    PhInitFormatC(&format[1], L'P');
    PhInitFormatC(&format[2], L'r');
    PhInitFormatC(&format[3], L'o');
    PhInitFormatC(&format[4], L'c');
    PhInitFormatC(&format[5], L'e');
    PhInitFormatC(&format[6], L's');
    PhInitFormatC(&format[7], L's');
    PhInitFormatC(&format[8], L'H');
    PhInitFormatC(&format[9], L'a');
    PhInitFormatC(&format[10], L'c');
    PhInitFormatC(&format[11], L'k');
    PhInitFormatC(&format[12], L'e');
    PhInitFormatC(&format[13], L'r');
    PhInitFormatC(&format[14], L'.');
    PhInitFormatC(&format[15], L'e');
    PhInitFormatC(&format[16], L'x');
    PhInitFormatC(&format[17], L'e');

    return PhFormat(format, RTL_NUMBER_OF(format), 0);
}

/**
 * Checks if a legacy application is installed in the given directory.
 *
 * \param Directory The directory to check.
 * \return TRUE if a legacy application is found, otherwise FALSE.
 */
BOOLEAN CheckApplicationInstallPathLegacy(
    _In_ PPH_STRING Directory
    )
{
    BOOLEAN installed = FALSE;
    PPH_STRING fileName;
    PPH_STRING exePath;

    fileName = CreateLegacyApplicationName();

    // Check the directory for the legacy 'ProcessHacker.exe' executable.

    if (exePath = SetupCreateFullPath(Directory, PhGetString(fileName)))
    {
        installed = PhDoesFileExistWin32(PhGetString(exePath));
        PhDereferenceObject(exePath);
    }

    PhDereferenceObject(fileName);

    return installed;
}

/**
 * Retrieves the application's installation path from the registry.
 *
 * \return A string containing the installation path, or NULL if not found.
 */
PPH_STRING GetApplicationInstallPath(
    VOID
    )
{
    HANDLE keyHandle;
    PPH_STRING installPath = NULL;

    for (ULONG i = 0; i < RTL_NUMBER_OF(UninstallKeyNames); i++)
    {
        if (NT_SUCCESS(PhOpenKey(
            &keyHandle,
            KEY_READ | KEY_WOW64_64KEY,
            PH_KEY_LOCAL_MACHINE,
            &UninstallKeyNames[i],
            0
            )))
        {
            installPath = PhQueryRegistryStringZ(keyHandle, L"InstallLocation");
            NtClose(keyHandle);
            break;
        }
    }

#ifdef FORCE_TEST_UPDATE_LOCAL_INSTALL
    PH_STRINGREF debugpath = PH_STRINGREF_INIT(L"test_install\\");
    PhMoveReference(&installPath, PhGetApplicationDirectoryFileName(&debugpath, FALSE));
#endif

    return installPath;
}

/**
 * Checks if a legacy setup (Process Hacker 2) is installed.
 *
 * \return TRUE if a legacy setup is installed, otherwise FALSE.
 */
NTSTATUS SetupLegacySetupInstalled(
    VOID
    )
{
    HANDLE keyHandle = NULL;
    PPH_STRING keyName = NULL;
    PPH_STRING processString = NULL;
    PPH_STRING hackerString = NULL;
    NTSTATUS status = STATUS_UNSUCCESSFUL; // Initialize status

    // Construct "Process"
    {
        PH_FORMAT format[7];
        ULONG i = 0;
        PhInitFormatC(&format[i++], L'P');
        PhInitFormatC(&format[i++], L'r');
        PhInitFormatC(&format[i++], L'o');
        PhInitFormatC(&format[i++], L'c');
        PhInitFormatC(&format[i++], L'e');
        PhInitFormatC(&format[i++], L's');
        PhInitFormatC(&format[i++], L's');
        processString = PhFormat(format, i, 0);
        if (!processString)
            goto CleanupExit;
    }

    // Construct "Hacker"
    {
        PH_FORMAT format[6];
        ULONG i = 0;
        PhInitFormatC(&format[i++], L'H');
        PhInitFormatC(&format[i++], L'a');
        PhInitFormatC(&format[i++], L'c');
        PhInitFormatC(&format[i++], L'k');
        PhInitFormatC(&format[i++], L'e');
        PhInitFormatC(&format[i++], L'r');
        hackerString = PhFormat(format, i, 0);
        if (!hackerString)
            goto CleanupExit;
    }

    keyName = PhConcatStrings(
        7,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\",
        PhGetString(processString),
        L"_",
        PhGetString(hackerString),
        L"2",
        L"_",
        L"is1"
        );

    if (!keyName)
        goto CleanupExit;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_LOCAL_MACHINE,
        &keyName->sr,
        0
        )))
    {
        NtClose(keyHandle);
        status = STATUS_SUCCESS; // Set status to success
    }

CleanupExit:
    if (processString) PhDereferenceObject(processString);
    if (hackerString) PhDereferenceObject(hackerString);
    if (keyName) PhDereferenceObject(keyName);
    return status; // Return status
}

/**
 * Internal worker for enumerating previous instances.
 *
 * \param RootDirectory The root directory handle.
 * \param Name The name of the object.
 * \param TypeName The type name of the object.
 * \param Context Optional context.
 * \return Successful or errant status.
 */
_Function_class_(PH_ENUM_DIRECTORY_OBJECTS)
static NTSTATUS NTAPI PhpPreviousInstancesCallback(
    _In_ HANDLE RootDirectory,
    _In_ PPH_STRINGREF Name,
    _In_ PPH_STRINGREF TypeName,
    _In_opt_ PVOID Context
    )
{
    HANDLE objectHandle;
    BOOLEAN setupMutant = FALSE;
    MUTANT_OWNER_INFORMATION objectInfo;

    if (!PhStartsWithStringRef2(Name, L"SiMutant_", TRUE) &&
        !(setupMutant = PhStartsWithStringRef2(Name, L"SiSetupMutant_", TRUE)) &&
        !PhStartsWithStringRef2(Name, L"SiViewerMutant_", TRUE))
    {
        return STATUS_SUCCESS;
    }

    if (!NT_SUCCESS(PhOpenMutant(
        &objectHandle,
        MUTANT_QUERY_STATE,
        RootDirectory,
        Name
        )))
    {
        return STATUS_SUCCESS;
    }

    if (NT_SUCCESS(PhGetMutantOwnerInformation(
        objectHandle,
        &objectInfo
        )))
    {
        HWND hwnd;
        HANDLE processHandle = NULL;
        PROCESS_BASIC_INFORMATION processInfo;

        if (objectInfo.ClientId.UniqueProcess == NtCurrentProcessId())
            goto CleanupExit;

        // Do not terminate the setup process if it's the parent of this process. This scenario
        // happens when the setup process restarts itself for elevation. The parent process will
        // return the same exit code as this setup process instance, terminating breaks that.
        if (setupMutant &&
            NT_SUCCESS(PhGetProcessBasicInformation(NtCurrentProcess(), &processInfo)) &&
            processInfo.InheritedFromUniqueProcessId == objectInfo.ClientId.UniqueProcess)
            goto CleanupExit;

        PhOpenProcessClientId(
            &processHandle,
            PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE,
            &objectInfo.ClientId
            );

        hwnd = PhGetProcessMainWindowEx(
            objectInfo.ClientId.UniqueProcess,
            processHandle,
            FALSE
            );

        if (hwnd)
        {
            PhEndWindowSession(hwnd);
            //PhSendMessageTimeout(hwnd, WM_QUIT, 0, 0, 5000, NULL);
        }

        if (processHandle)
        {
            NTSTATUS status;

            status = NtTerminateProcess(processHandle, 1);

            if (status == STATUS_SUCCESS || status == STATUS_PROCESS_IS_TERMINATING)
            {
                NtTerminateProcess(processHandle, DBG_TERMINATE_PROCESS);
            }

            PhWaitForSingleObject(processHandle, 30 * 1000);
        }

    CleanupExit:
        if (processHandle) NtClose(processHandle);
    }

    NtClose(objectHandle);

    return STATUS_SUCCESS;
}

/**
 * Callback for checking a directory for running application instances.
 *
 * \param RootDirectory The root directory handle.
 * \param Information The file directory information.
 * \param Context The setup context.
 * \return TRUE to continue enumeration, FALSE to stop.
 */
_Function_class_(PH_ENUM_DIRECTORY_FILE)
static BOOLEAN CALLBACK SetupCheckDirectoryCallback(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_ PVOID Context
    )
{
    PFILE_DIRECTORY_INFORMATION information = (PFILE_DIRECTORY_INFORMATION)Information;
    PPH_SETUP_CONTEXT context = (PPH_SETUP_CONTEXT)Context;
    NTSTATUS status;
    PH_STRINGREF baseName;
    HANDLE fileHandle;

    baseName.Buffer = information->FileName;
    baseName.Length = information->FileNameLength;

    if (PhEqualStringRef2(&baseName, L".", TRUE) || PhEqualStringRef2(&baseName, L"..", TRUE))
        return TRUE;

    status = PhOpenFile(
        &fileHandle,
        &baseName,
        FILE_READ_ATTRIBUTES | DELETE | SYNCHRONIZE,
        RootDirectory,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PFILE_PROCESS_IDS_USING_FILE_INFORMATION processIds;

        status = PhGetProcessIdsUsingFile(
            fileHandle,
            &processIds
            );

        if (NT_SUCCESS(status))
        {
            for (ULONG i = 0; i < processIds->NumberOfProcessIdsInList; i++)
            {
                HANDLE processId = processIds->ProcessIdList[i];
                PPH_STRING fileName;

                if (processId == NtCurrentProcessId())
                    continue;

                status = PhGetProcessImageFileNameByProcessId(
                    processId,
                    &fileName
                    );

                if (NT_SUCCESS(status))
                {
                    PPH_STRING baseDirectory;

                    PhMoveReference(&fileName, PhGetFileName(fileName));

                    if (baseDirectory = PhGetBaseDirectory(fileName))
                    {
                        PPH_STRING installPath;

                        // PhGetBaseDirectory strips the trailing separator, so append one to
                        // both paths before the prefix test. Otherwise a process running from
                        // "...\SystemInformer" matches an install path of "...\SystemInformerOld".

                        if (!PhEndsWithString2(baseDirectory, L"\\", TRUE))
                        {
                            PhMoveReference(&baseDirectory, PhConcatStrings2(PhGetString(baseDirectory), L"\\"));
                        }

                        installPath = PhReferenceObject(context->SetupInstallPath);

                        if (!PhEndsWithString2(installPath, L"\\", TRUE))
                        {
                            PhMoveReference(&installPath, PhConcatStrings2(PhGetString(installPath), L"\\"));
                        }

                        if (PhStartsWithString(installPath, baseDirectory, TRUE))
                        {
                            HANDLE processHandle;

                            if (NT_SUCCESS(PhOpenProcess(
                                &processHandle,
                                PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE,
                                processId
                                )))
                            {
                                HWND windowHandle;

                                if (windowHandle = PhGetProcessMainWindowEx(
                                    processId,
                                    processHandle,
                                    FALSE
                                    ))
                                {
                                    PhEndWindowSession(windowHandle);
                                    //PhSendMessageTimeout(windowHandle, WM_QUIT, 0, 0, 5000, NULL);
                                }

                                status = NtTerminateProcess(processHandle, 1);

                                if (status == STATUS_SUCCESS || status == STATUS_PROCESS_IS_TERMINATING)
                                {
                                    NtTerminateProcess(processHandle, DBG_TERMINATE_PROCESS);
                                }

                                PhWaitForSingleObject(processHandle, 30 * 1000);
                                NtClose(processHandle);
                            }
                        }

                        PhDereferenceObject(installPath);
                        PhDereferenceObject(baseDirectory);
                    }

                    PhDereferenceObject(fileName);
                }
            }

            PhFree(processIds);
        }

        NtClose(fileHandle);
    }

    return TRUE;
}

/**
 * Shuts down all running instances of the application.
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupShutdownApplication(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    NTSTATUS status;
    HANDLE directoryHandle;

    PhEnumDirectoryObjects(
        PhGetNamespaceHandle(),
        PhpPreviousInstancesCallback,
        NULL
        );

    PhEnumDirectoryObjects(
        PhGetNamespaceHandle2(),
        PhpPreviousInstancesCallback,
        NULL
        );

    status = PhCreateFileWin32(
        &directoryHandle,
        PhGetString(Context->SetupInstallPath),
        FILE_LIST_DIRECTORY | SYNCHRONIZE,
        FILE_ATTRIBUTE_DIRECTORY,
        FILE_SHARE_READ,
        FILE_OPEN,
        FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
        );

    if (NT_SUCCESS(status))
    {
        status = PhEnumDirectoryFile(
            directoryHandle,
            NULL,
            SetupCheckDirectoryCallback,
            Context
            );

        NtClose(directoryHandle);
    }

    //
    // N.B. Let the setup try to continue regardless. If we really want to fail
    // the setup we need to:
    // 1. If we find a target that needs to be terminate, note it.
    // 2. If that target fails to stop, return an error code.
    //
    // Currently the logic only fails if the mechanics of looking up files and
    // or mutants fails, not actually failing to shut down processes.
    //
    return STATUS_SUCCESS;
}

/**
 * Creates a full path by concatenating a path and a file name.
 *
 * \param Path The base path.
 * \param FileName The file name to append.
 * \return A string containing the full path.
 */
PPH_STRING SetupCreateFullPath(
    _In_ PPH_STRING Path,
    _In_ PCWSTR FileName
    )
{
    PPH_STRING pathString;
    PPH_STRING tempString;

    pathString = PhConcatStringRefZ(&Path->sr, FileName);

    if (NT_SUCCESS(PhGetFullPath(pathString->Buffer, &tempString, NULL)))
    {
        PhMoveReference(&pathString, tempString);
        return pathString;
    }

    return pathString;
}

/**
 * Overwrites a file with the given buffer content.
 *
 * \param FileName The name of the file to overwrite.
 * \param Buffer The buffer containing the data to write.
 * \param BufferLength The length of the buffer.
 * \return Successful or errant status.
 */
NTSTATUS SetupOverwriteFile(
    _In_ PPH_STRING FileName,
    _In_ PVOID Buffer,
    _In_ ULONG BufferLength
    )
{
    NTSTATUS status;
    HANDLE fileHandle = NULL;
    LARGE_INTEGER allocationSize;
    IO_STATUS_BLOCK isb;

    allocationSize.QuadPart = BufferLength;

    status = PhCreateFileWin32Ex(
        &fileHandle,
        PhGetString(FileName),
        FILE_GENERIC_WRITE | DELETE,
        &allocationSize,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OVERWRITE_IF,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    if (!NT_SUCCESS(status))
        return status;

    status = NtWriteFile(
        fileHandle,
        NULL,
        NULL,
        NULL,
        &isb,
        Buffer,
        BufferLength,
        NULL,
        NULL
        );

    NtClose(fileHandle);

    if (isb.Information != BufferLength)
    {
        status = STATUS_UNSUCCESSFUL;
    }

     return status;
 }
 
/**
 * Gets the setup session identifier used for staged file names.
 *
 * \param Context The setup context.
 * \return A string containing the setup session identifier.
 */
PPH_STRING SetupGetSessionId(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    if (!Context->SessionId)
    {
        LARGE_INTEGER time;
        ULONG seed;

        NtQuerySystemTime(&time);
        seed = time.LowPart;
        Context->SessionId = PhFormatString(L"%08x", RtlRandomEx(&seed));
    }

    return Context->SessionId;
}

/**
 * Writes a file to the setup staging path.
 *
 * \param Context The setup context.
 * \param FinalName The final file name.
 * \param Buffer The buffer containing the data to write.
 * \param BufferLength The length of the buffer.
 * \return Successful or errant status.
 */
NTSTATUS SetupWriteFileAtomic(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName,
    _In_ PVOID Buffer,
    _In_ ULONG BufferLength
    )
{
    NTSTATUS status;
    PPH_STRING sessionId;
    PPH_STRING stagingName = NULL;
    PCWSTR writeName;
    BOOLEAN finalExists;
    HANDLE fileHandle = NULL;
    LARGE_INTEGER allocationSize;
    IO_STATUS_BLOCK isb;

    if (!(sessionId = SetupGetSessionId(Context)))
        return STATUS_NO_MEMORY;

    finalExists = PhDoesFileExistWin32(PhGetString(FinalName));

    if (finalExists)
    {
        stagingName = PhConcatStrings(4, PhGetString(FinalName), L".", PhGetString(sessionId), L".new");

        if (!stagingName)
        {
            status = STATUS_NO_MEMORY;
            goto CleanupExit;
        }
    }

    writeName = finalExists ? PhGetString(stagingName) : PhGetString(FinalName);
    allocationSize.QuadPart = BufferLength;

    status = PhCreateFileWin32Ex(
        &fileHandle,
        writeName,
        FILE_GENERIC_WRITE | DELETE,
        &allocationSize,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OVERWRITE_IF,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = NtWriteFile(
        fileHandle,
        NULL,
        NULL,
        NULL,
        &isb,
        Buffer,
        BufferLength,
        NULL,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        if (isb.Information != BufferLength)
            status = STATUS_UNSUCCESSFUL;
        else
            PhFlushBuffersFile(fileHandle);
    }

CleanupExit:

    if (fileHandle)
    {
        NtClose(fileHandle);
    }

    if (stagingName)
    {
        PhDereferenceObject(stagingName);
    }

    return status;
}

/**
 * Commits a staged setup file to the final file name.
 *
 * \param Context The setup context.
 * \param FinalName The final file name.
 * \return Successful or errant status.
 */
NTSTATUS SetupCommitFile(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName
    )
{
    NTSTATUS status;
    PPH_STRING sessionId;
    PPH_STRING stagingName;
    PPH_STRING backupName;
    HANDLE fileHandle = NULL;

    if (!(sessionId = SetupGetSessionId(Context)))
        return STATUS_NO_MEMORY;

    stagingName = PhConcatStrings(4, PhGetString(FinalName), L".", PhGetString(sessionId), L".new");
    backupName = PhConcatStrings(4, PhGetString(FinalName), L".", PhGetString(sessionId), L".bak");

    if (!PhDoesFileExistWin32(PhGetString(stagingName)))
    {
        if (PhDoesFileExistWin32(PhGetString(FinalName)) &&
            !PhDoesFileExistWin32(PhGetString(backupName)))
        {
            status = STATUS_SUCCESS;
            goto CleanupExit;
        }
    }

    // Remove any stale .bak left by a previous failed install. An explicit delete
    // is more reliable than relying solely on ReplaceIfExists: it clears read-only
    // attributes and avoids STATUS_INVALID_PARAMETER on some filesystem configurations.
    //
    // Guard: only delete .bak when FinalName still exists (step 1 has not yet run).
    // If FinalName is already gone the .bak holds the original file that was renamed
    // there by step 1 of a prior retry attempt - deleting it would destroy the only
    // copy available for rollback.
    if (PhDoesFileExistWin32(PhGetString(FinalName)) &&
        PhDoesFileExistWin32(PhGetString(backupName)))
    {
        PhDeleteFileWin32(PhGetString(backupName));
    }

    //
    // If target exists, rename it to .bak
    //

    if (PhDoesFileExistWin32(PhGetString(FinalName)))
    {
        HANDLE targetHandle;

        status = PhCreateFileWin32Ex(
            &targetHandle,
            PhGetString(FinalName),
            DELETE | SYNCHRONIZE,
            NULL,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
            NULL
            );

        if (NT_SUCCESS(status))
        {
            PPH_STRING baseName;

            if (baseName = PhGetBaseName(backupName))
            {
                status = PhSetFileRename(
                    targetHandle,
                    NULL,
                    TRUE,
                    &baseName->sr
                    );

                PhDereferenceObject(baseName);
            }

            NtClose(targetHandle);
        }

        if (!NT_SUCCESS(status))
            goto CleanupExit;
    }

    //
    // Rename .new to FinalName
    //

    status = PhCreateFileWin32Ex(
        &fileHandle,
        PhGetString(stagingName),
        DELETE | SYNCHRONIZE,
        NULL,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PPH_STRING baseName = PhGetBaseName(FinalName);

        status = PhSetFileRename(fileHandle, NULL, TRUE, &baseName->sr);

        PhDereferenceObject(baseName);
        NtClose(fileHandle);
    }

CleanupExit:

    if (backupName)
    {
        PhDereferenceObject(backupName);
    }

    if (stagingName)
    {
        PhDereferenceObject(stagingName);
    }

    return status;
}

/**
 * Rolls back a staged setup file update.
 *
 * \param Context The setup context.
 * \param FinalName The final file name.
 * \return Successful or errant status.
 */
NTSTATUS SetupRollbackFile(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName
    )
{
    PPH_STRING sessionId;
    PPH_STRING stagingName;
    PPH_STRING backupName;
    BOOLEAN stagingExisted;

    if (!(sessionId = SetupGetSessionId(Context)))
        return STATUS_NO_MEMORY;

    stagingName = PhConcatStrings(4, PhGetString(FinalName), L".", PhGetString(sessionId), L".new");
    backupName = PhConcatStrings(4, PhGetString(FinalName), L".", PhGetString(sessionId), L".bak");

    // A file whose .new still exists was never committed: its final name is still the original
    // and must not be touched. (Checked before the delete below.)
    stagingExisted = PhDoesFileExistWin32(PhGetString(stagingName));

    // Delete .new
    PhDeleteFileWin32(PhGetString(stagingName));

    // If .bak exists, rename it back to FinalName
    if (PhDoesFileExistWin32(PhGetString(backupName)))
    {
        HANDLE backupHandle;

        if (NT_SUCCESS(PhCreateFileWin32Ex(
            &backupHandle,
            PhGetString(backupName),
            DELETE | SYNCHRONIZE,
            NULL,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
            NULL
            )))
        {
            PPH_STRING baseName;

            if (baseName = PhGetBaseName(FinalName))
            {
                PhSetFileRename(backupHandle, NULL, TRUE, &baseName->sr);
                PhDereferenceObject(baseName);
            }

            NtClose(backupHandle);
        }
    }
    else if (!stagingExisted && PhDoesFileExistWin32(PhGetString(FinalName)))
    {
        // Committed without a backup means this file was newly created by the update.
        PhDeleteFileWin32(PhGetString(FinalName));
    }

    if (backupName)
    {
        PhDereferenceObject(backupName);
    }

    if (stagingName)
    {
        PhDereferenceObject(stagingName);
    }

    return STATUS_SUCCESS;
}

/**
 * Finalizes a committed setup file update.
 *
 * \param Context The setup context.
 * \param FinalName The final file name.
 * \return Successful or errant status.
 */
NTSTATUS SetupFinalizeFile(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName
    )
{
    PPH_STRING sessionId;
    PPH_STRING backupName;

    if (!(sessionId = SetupGetSessionId(Context)))
        return STATUS_NO_MEMORY;

    backupName = PhConcatStrings(4, PhGetString(FinalName), L".", PhGetString(sessionId), L".bak");

    // Delete .bak (best effort)
    if (PhDoesFileExistWin32(PhGetString(backupName)) &&
        !NT_SUCCESS(PhDeleteFileWin32(PhGetString(backupName))))
    {
        // The old file is still in use (e.g. a loaded ksi.dll).
        MoveFileEx(PhGetString(backupName), NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
        Context->NeedsReboot = TRUE;
    }

    PhDereferenceObject(backupName);

    return STATUS_SUCCESS;
}

/**
 * Determines whether a file is ksi.dll, with or without the nine digits of its version
 * in the name.
 *
 * \param FileName The file name, without a path.
 * \return TRUE if the file is ksi.dll, otherwise FALSE.
 */
BOOLEAN SetupIsDriverLibrary(
    _In_ PCPH_STRINGREF FileName
    )
{
    static CONST PH_STRINGREF prefix = PH_STRINGREF_INIT(L"ksi");
    static CONST PH_STRINGREF suffix = PH_STRINGREF_INIT(L".dll");
    SIZE_T length = FileName->Length / sizeof(WCHAR);

    if (length != 7 && length != 16)
        return FALSE;

    if (!PhStartsWithStringRef(FileName, &prefix, TRUE) || !PhEndsWithStringRef(FileName, &suffix, TRUE))
        return FALSE;

    for (SIZE_T i = 3; i < length - 4; i++)
    {
        if (!PhIsDigitCharacter(FileName->Buffer[i]))
            return FALSE;
    }

    return TRUE;
}

_Function_class_(PH_ENUM_DIRECTORY_FILE)
static BOOLEAN SetupFindDriverLibrariesCallback(
    _In_ HANDLE RootDirectory,
    _In_ PFILE_DIRECTORY_INFORMATION Information,
    _In_ PVOID Context
    )
{
    PH_STRINGREF fileName;

    fileName.Buffer = Information->FileName;
    fileName.Length = Information->FileNameLength;

    if (!FlagOn(Information->FileAttributes, FILE_ATTRIBUTE_DIRECTORY) && SetupIsDriverLibrary(&fileName))
        PhAddItemList(Context, PhCreateString2(&fileName));

    return TRUE;
}

/**
 * Removes each ksi.dll that is not part of the installed build.
 *
 * \param Context The setup context.
 */
VOID SetupRemoveStaleDriverLibraries(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    HANDLE directoryHandle;
    PPH_LIST libraries;
    PPH_STRING sessionId;

    if (!Context->SetupDriverLibraryName || !(sessionId = SetupGetSessionId(Context)))
        return;

    libraries = PhCreateList(4);

    if (NT_SUCCESS(PhCreateFileWin32(
        &directoryHandle,
        PhGetString(Context->SetupInstallPath),
        FILE_LIST_DIRECTORY | SYNCHRONIZE,
        FILE_ATTRIBUTE_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
        )))
    {
        PhEnumDirectoryFile(directoryHandle, NULL, SetupFindDriverLibrariesCallback, libraries);
        NtClose(directoryHandle);
    }

    for (ULONG i = 0; i < libraries->Count; i++)
    {
        PPH_STRING libraryName = libraries->Items[i];

        if (!PhEqualString(libraryName, Context->SetupDriverLibraryName, TRUE))
        {
            PPH_STRING separatorName = PhConcatStringRef2(&PhNtPathSeparatorString, &libraryName->sr);
            PPH_STRING fileName = SetupCreateFullPath(Context->SetupInstallPath, PhGetString(separatorName));
            PPH_STRING backupName = PhConcatStrings(4, PhGetString(fileName), L".", PhGetString(sessionId), L".bak");

            //
            // The library can be loaded until the next reboot. Rename it first, a delete that is
            // pending on the original name would remove the file of a later reinstall of that version.
            //

            if (NT_SUCCESS(PhMoveFileWin32(PhGetString(fileName), PhGetString(backupName), FALSE)))
                SetupFinalizeFile(Context, fileName);

            PhDereferenceObject(backupName);
            PhDereferenceObject(fileName);
            PhDereferenceObject(separatorName);
        }

        PhDereferenceObject(libraryName);
    }

    PhDereferenceObject(libraries);
}

#define SETUP_UPDATE_LOCK_FILE L"\\update.lock"

/**
 * Creates the update lock file in the installation directory.
 *
 * The lock contains the setup session identifier so that an interrupted update
 * can be detected and its .new/.bak files found again (see SetupRecoverIncompleteUpdate).
 *
 * \param Context The setup context.
 * \return Successful or errant status.
 */
NTSTATUS SetupCreateUpdateLock(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    NTSTATUS status;
    PPH_STRING sessionId;
    PPH_STRING lockFileName;

    if (!(sessionId = SetupGetSessionId(Context)))
        return STATUS_NO_MEMORY;

    lockFileName = SetupCreateFullPath(Context->SetupInstallPath, SETUP_UPDATE_LOCK_FILE);
    status = SetupOverwriteFile(lockFileName, sessionId->Buffer, (ULONG)sessionId->Length);
    PhDereferenceObject(lockFileName);

    return status;
}

/**
 * Removes the update lock file from the installation directory.
 *
 * \param Context The setup context.
 */
VOID SetupDeleteUpdateLock(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    PPH_STRING lockFileName;

    lockFileName = SetupCreateFullPath(Context->SetupInstallPath, SETUP_UPDATE_LOCK_FILE);

    if (PhDoesFileExistWin32(PhGetString(lockFileName)) &&
        !NT_SUCCESS(PhDeleteFileWin32(PhGetString(lockFileName))))
    {
        MoveFileEx(PhGetString(lockFileName), NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    }

    PhDereferenceObject(lockFileName);
}

typedef struct _SETUP_RECOVER_CONTEXT
{
    PPH_STRING Directory; // with a trailing separator
    PPH_STRING BackupSuffix; // ".<sid>.bak"
    PPH_STRING StagingSuffix; // ".<sid>.new"
} SETUP_RECOVER_CONTEXT, *PSETUP_RECOVER_CONTEXT;

_Function_class_(PH_ENUM_DIRECTORY_FILE)
static BOOLEAN SetupRecoverDirectoryCallback(
    _In_ HANDLE RootDirectory,
    _In_ PFILE_DIRECTORY_INFORMATION Information,
    _In_ PVOID Context
    )
{
    PSETUP_RECOVER_CONTEXT context = Context;
    PH_STRINGREF fileName;
    PPH_STRING fullPath;

    fileName.Buffer = Information->FileName;
    fileName.Length = Information->FileNameLength;

    if (PATH_IS_WIN32_RELATIVE_PREFIX(&fileName))
        return TRUE;

    fullPath = PhConcatStringRef2(&context->Directory->sr, &fileName);

    if (FlagOn(Information->FileAttributes, FILE_ATTRIBUTE_DIRECTORY))
    {
        if (!FlagOn(Information->FileAttributes, FILE_ATTRIBUTE_REPARSE_POINT))
        {
            SETUP_RECOVER_CONTEXT child = *context;
            HANDLE directoryHandle;

            child.Directory = PhConcatStringRef2(&fullPath->sr, &PhNtPathSeparatorString);

            if (NT_SUCCESS(PhCreateFileWin32(
                &directoryHandle,
                PhGetString(fullPath),
                FILE_LIST_DIRECTORY | SYNCHRONIZE,
                FILE_ATTRIBUTE_DIRECTORY,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                FILE_OPEN,
                FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
                )))
            {
                PhEnumDirectoryFile(directoryHandle, NULL, SetupRecoverDirectoryCallback, &child);
                NtClose(directoryHandle);
            }

            PhDereferenceObject(child.Directory);
        }
    }
    else if (PhEndsWithString(fullPath, context->BackupSuffix, TRUE))
    {
        // file.<sid>.bak -> file (replaces the partially committed new file, if any)
        PPH_STRING finalName = PhSubstring(fullPath, 0, fullPath->Length / sizeof(WCHAR) - context->BackupSuffix->Length / sizeof(WCHAR));

        PhMoveFileWin32(PhGetString(fullPath), PhGetString(finalName), FALSE);
        PhDereferenceObject(finalName);
    }
    else if (PhEndsWithString(fullPath, context->StagingSuffix, TRUE))
    {
        PhDeleteFileWin32(PhGetString(fullPath));
    }

    PhDereferenceObject(fullPath);

    return TRUE;
}

/**
 * Detects a half-updated installation (update.lock present) and rolls it back.
 *
 * Restores every file.<sid>.bak and removes every file.<sid>.new and the staging directory
 * left by an interrupted update, then removes the lock. Files that were newly created by the
 * interrupted update (no backup exists) can't be identified and are left in place.
 *
 * \param Context The setup context.
 */
VOID SetupRecoverIncompleteUpdate(
    _In_ PPH_SETUP_CONTEXT Context
    )
{
    PPH_STRING lockFileName;
    HANDLE lockHandle;
    WCHAR buffer[64];
    ULONG bytesRead = 0;
    SETUP_RECOVER_CONTEXT recover;
    HANDLE directoryHandle;
    PPH_STRING sessionId;
    PPH_STRING stagingDirectory;

    if (PhIsNullOrEmptyString(Context->SetupInstallPath))
        return;

    lockFileName = SetupCreateFullPath(Context->SetupInstallPath, SETUP_UPDATE_LOCK_FILE);

    if (!PhDoesFileExistWin32(PhGetString(lockFileName)))
    {
        PhDereferenceObject(lockFileName);
        return;
    }

    if (NT_SUCCESS(PhCreateFileWin32(
        &lockHandle,
        PhGetString(lockFileName),
        FILE_GENERIC_READ,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
        )))
    {
        PhReadFile(lockHandle, buffer, sizeof(buffer) - sizeof(UNICODE_NULL), NULL, &bytesRead);
        NtClose(lockHandle);
    }

    PhDereferenceObject(lockFileName);

    // The session id is 8 hex characters; ignore anything else (never build a name from junk).
    if (bytesRead != 8 * sizeof(WCHAR))
    {
        SetupDeleteUpdateLock(Context);
        return;
    }

    sessionId = PhCreateStringEx(buffer, bytesRead);
    recover.Directory = SetupCreateFullPath(Context->SetupInstallPath, L"");

    if (!PhEndsWithStringRef(&recover.Directory->sr, &PhNtPathSeparatorString, FALSE))
        PhMoveReference(&recover.Directory, PhConcatStringRef2(&recover.Directory->sr, &PhNtPathSeparatorString));

    recover.BackupSuffix = PhFormatString(L".%s.bak", PhGetString(sessionId));
    recover.StagingSuffix = PhFormatString(L".%s.new", PhGetString(sessionId));

    if (NT_SUCCESS(PhCreateFileWin32(
        &directoryHandle,
        PhGetString(recover.Directory),
        FILE_LIST_DIRECTORY | SYNCHRONIZE,
        FILE_ATTRIBUTE_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
        )))
    {
        PhEnumDirectoryFile(directoryHandle, NULL, SetupRecoverDirectoryCallback, &recover);
        NtClose(directoryHandle);
    }

    stagingDirectory = PhFormatString(L"%supdate.%s.staging", PhGetString(recover.Directory), PhGetString(sessionId));
    PhDeleteDirectoryWin32(&stagingDirectory->sr);
    PhDereferenceObject(stagingDirectory);

    SetupDeleteUpdateLock(Context);

    PhDereferenceObject(recover.StagingSuffix);
    PhDereferenceObject(recover.BackupSuffix);
    PhDereferenceObject(recover.Directory);
    PhDereferenceObject(sessionId);
}

/**
 * Computes the SHA-256 hash for a file.
 *
 * \param FileName The file name.
 * \param Buffer The buffer that receives the SHA-256 hash.
 * \return Successful or errant status.
 */
NTSTATUS SetupHashFile(
    _In_ PPH_STRING FileName,
    _Out_writes_all_(256 / 8) PBYTE Buffer
    )
{
    NTSTATUS status;
    HANDLE fileHandle = NULL;
    IO_STATUS_BLOCK iosb;
    PH_HASH_CONTEXT hashContext;
    LARGE_INTEGER fileSize;
    ULONG64 bytesRemaining;
    BYTE buffer[PAGE_SIZE];

    status = PhCreateFileWin32(
        &fileHandle,
        PhGetString(FileName),
        FILE_GENERIC_READ,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = PhGetFileSize(fileHandle, &fileSize);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    PhInitializeHash(&hashContext, Sha256HashAlgorithm);

    bytesRemaining = fileSize.QuadPart;

    while (bytesRemaining)
    {
        status = NtReadFile(
            fileHandle,
            NULL,
            NULL,
            NULL,
            &iosb,
            buffer,
            sizeof(buffer),
            NULL,
            NULL
            );

        if (!NT_SUCCESS(status))
            goto CleanupExit;

        PhUpdateHash(&hashContext, buffer, iosb.Information);
        bytesRemaining -= (ULONG)iosb.Information;
    }

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = PhFinalHash(&hashContext, Buffer, 256 / 8, NULL);

CleanupExit:

    if (fileHandle)
        NtClose(fileHandle);

    return status;
}

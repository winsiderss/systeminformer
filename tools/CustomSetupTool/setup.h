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

#ifndef _SETUP_H
#define _SETUP_H

#pragma comment(lib, "winhttp.lib")

#include <ph.h>
#include <mapimg.h>
#include <base64.h>
#include <guisup.h>
#include <prsht.h>
#include <settings.h>
#include <svcsup.h>
#include <json.h>
#include <mapldr.h>
#include <phnet.h>
#include <thirdparty.h>
#include <phconsole.h>

#include <aclapi.h>
#include <io.h>
#include <netlistmgr.h>
#include <propvarutil.h>
#include <propkey.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <sddl.h>
#include <winhttp.h>
#include <uxtheme.h>

#include "resource.h"
#include "..\..\SystemInformer\include\phappres.h"

#define SETUP_SHOWDIALOG (WM_APP + 1)
#define SETUP_SHOWINSTALL (WM_APP + 2)
#define SETUP_SHOWFINAL (WM_APP + 3)
#define SETUP_SHOWERROR (WM_APP + 4)
#define SETUP_SHOWUNINSTALL (WM_APP + 5)
#define SETUP_SHOWUNINSTALLFINAL (WM_APP + 6)
#define SETUP_SHOWUNINSTALLERROR (WM_APP + 7)
#define SETUP_SHOWUPDATE (WM_APP + 8)
#define SETUP_SHOWUPDATEFINAL (WM_APP + 9)
#define SETUP_SHOWUPDATEERROR (WM_APP + 10)
#define SETUP_MAX_DOWNLOAD_SIZE (2ULL * 1024 * 1024 * 1024)

#ifdef DEBUG
#define FORCE_TEST_UPDATE_LOCAL_INSTALL 1
#endif

DECLSPEC_SELECTANY GUID FOLDERID_PublicDesktop = { 0xC4AA340D, 0xF20F, 0x4863, { 0xAF, 0xEF, 0xF8, 0x7E, 0xF2, 0xE6, 0xBA, 0x25 } };
DECLSPEC_SELECTANY GUID FOLDERID_CommonPrograms = { 0x0139D44E, 0x6AFE, 0x49F2, { 0x86, 0x90, 0x3D, 0xAF, 0xCA, 0xE6, 0xFF, 0xB8 } };

typedef enum _SETUP_COMMAND_TYPE
{
    SetupCommandInstall,
    SetupCommandUninstall,
    SetupCommandUpdate,
} SETUP_COMMAND_TYPE;

typedef struct _PH_SETUP_CONTEXT
{
    HWND DialogHandle;
    HWND ParentWindowHandle;
    HICON IconSmallHandle;
    HICON IconLargeHandle;
    WNDPROC TaskDialogWndProc;

    union
    {
        ULONG Flags;
        struct
        {
            ULONG SetupRemoveAppData : 1;
            ULONG SetupIsLegacyUpdate : 1;
            ULONG Silent : 1;
            ULONG NoStart : 1;
            ULONG Hide : 1;
            ULONG NeedsReboot : 1;
            ULONG SetupProgressActive : 1;
            ULONG SetupCompleted : 1;
            ULONG SetupCreateStartMenuShortcuts : 1;
            ULONG SetupCreateDesktopShortcut : 1;
            ULONG SetupShortcutOptionsInitialized : 1;
            ULONG SetupDeferFinalize : 1; // keep the staged files' .bak backups until the caller finalizes/rolls back
            ULONG Spare : 20;
        };
    };

    SETUP_COMMAND_TYPE SetupMode;
    PPH_STRING SetupInstallPath;
    PPH_STRING SetupServiceName;
    PPH_STRING SetupStartMenuFolderName;
    PPH_STRING SetupPreviousStartMenuFolderName;

    NTSTATUS LastStatus;

    ULONG CurrentMajorVersion;
    ULONG CurrentMinorVersion;
    ULONG CurrentRevisionVersion;

    HANDLE SubProcessHandle;

    PPH_STRING SessionId;
    PPH_STRING SetupBuildZipPath;
    PPH_LIST SetupStagedFiles; // files committed by SetupExtractBuild (see SetupDeferFinalize)
    PPH_STRING SetupDriverLibraryName; // the ksi.dll in the extracted build
} PH_SETUP_CONTEXT, *PPH_SETUP_CONTEXT;

VOID SetupParseCommandLine(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID SetupApplyDarkModeToPage(
    _In_ HWND WindowHandle
    );

LRESULT SetupHandleControlCustomDraw(
    _In_ PVOID CustomDraw
    );

VOID SetupShowWizard(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowWelcomePageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowConfigPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowConfigDirectoryNonEmptyDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowDownloadPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowCompletedPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowErrorPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowInstallPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowUninstallPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowUninstallingPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowUninstallCompletedPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowUninstallErrorPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowUpdatePageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowUpdateCompletedPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID ShowUpdateErrorPageDialog(
    _In_ PPH_SETUP_CONTEXT Context
    );

LONG SetupShowMessagePromptForLegacyVersion(
    VOID
    );

// util.c

PPH_STRING SetupFindInstallDirectory(
    VOID
    );

PPH_STRING SetupGetSessionId(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID SetupDeleteAppdataDirectory(
    _In_ PPH_SETUP_CONTEXT Context
    );

PPH_STRING SetupResolveInstallPath(
    _In_ PPH_STRING DirectoryPath
    );

NTSTATUS SetupUninstallDriver(
    _In_ PPH_SETUP_CONTEXT Context
    );

NTSTATUS SetupCreateUninstallKey(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID SetupDeleteUninstallKey(
    VOID
    );

VOID SetupCreateWindowsOptions(
    _In_ PPH_SETUP_CONTEXT Context
    );
VOID SetupDeleteWindowsOptions(
    _In_ PPH_SETUP_CONTEXT Context
    );
VOID SetupDeleteAppCompatFlagsLayersEntry(
    VOID
    );
BOOLEAN SetupHasTaskMgrDebuggerIfeo(
    VOID
    );
NTSTATUS SetupCreateTaskMgrDebuggerIfeo(
    _In_ PPH_SETUP_CONTEXT Context
    );
BOOLEAN SetupHasLaunchTMDebuggerIfeo(
    VOID
    );
NTSTATUS SetupCreateLaunchTMDebuggerIfeo(
    _In_ PPH_SETUP_CONTEXT Context
    );
VOID SetupDeleteLaunchTMDebuggerIfeo(
    VOID
    );
BOOLEAN SetupHasAutoRunEntry(
    _Out_ PBOOLEAN Hidden
    );
NTSTATUS SetupCreateAutoRunEntry(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ BOOLEAN Hidden
    );
NTSTATUS SetupRepairAutoRunEntry(
    _In_ PPH_SETUP_CONTEXT Context
    );

NTSTATUS SetupCreateLocalDumpsKey(
    VOID
    );
VOID SetupDeleteLocalDumpsKey(
    VOID
    );

VOID SetupCreateShortcuts(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ BOOLEAN UpdateDesktopShortcut
    );
VOID SetupInitializeShortcutOptions(
    _Inout_ PPH_SETUP_CONTEXT Context
    );
VOID SetupDeleteShortcuts(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ BOOLEAN UpdateDesktopShortcut,
    _In_ BOOLEAN RemoveStartMenuFolder
    );

NTSTATUS SetupCreateUninstallFile(
    _In_ PPH_SETUP_CONTEXT Context
    );
VOID SetupDeleteUninstallFile(
    _In_ PPH_SETUP_CONTEXT Context
    );

NTSTATUS SetupExecuteApplication(
    _In_ PPH_SETUP_CONTEXT Context
    );

NTSTATUS SetupUpgradeSettingsFile(
    VOID
    );

NTSTATUS SetupConvertSettingsFile(
    VOID
    );

typedef struct _SETUP_EXTRACT_FILE
{
    PSTR FileName;
    PWSTR ExtractFileName;
} SETUP_EXTRACT_FILE, *PSETUP_EXTRACT_FILE;

typedef struct _SETUP_REMOVE_FILE
{
    PWSTR FileName;
} SETUP_REMOVE_FILE, *PSETUP_REMOVE_FILE;

HRESULT SetupCreateLink(
    _In_ PCWSTR LinkFilePath,
    _In_ PCWSTR FilePath,
    _In_ PCWSTR FileParentDir,
    _In_ PCWSTR AppId
    );

BOOLEAN CheckApplicationInstalled(
    VOID
    );

BOOLEAN CheckApplicationInstallPathLegacy(
    _In_ PPH_STRING Directory
    );

PPH_STRING GetApplicationInstallPath(
    VOID
    );

NTSTATUS SetupLegacySetupInstalled(
    VOID
    );

NTSTATUS SetupShutdownApplication(
    _In_ PPH_SETUP_CONTEXT Context
    );

NTSTATUS QueryProcessesUsingVolumeOrFile(
    _In_ HANDLE VolumeOrFileHandle,
    _Out_ PFILE_PROCESS_IDS_USING_FILE_INFORMATION *Information
    );

PPH_STRING SetupCreateFullPath(
    _In_ PPH_STRING Path,
    _In_ PCWSTR FileName
    );

NTSTATUS SetupOverwriteFile(
    _In_ PPH_STRING FileName,
    _In_ PVOID Buffer,
    _In_ ULONG BufferLength
    );

NTSTATUS SetupWriteFileAtomic(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName,
    _In_ PVOID Buffer,
    _In_ ULONG BufferLength
    );

NTSTATUS SetupCommitFile(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName
    );

NTSTATUS SetupRollbackFile(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName
    );

BOOLEAN SetupIsDriverLibrary(
    _In_ PCPH_STRINGREF FileName
    );

VOID SetupRemoveStaleDriverLibraries(
    _In_ PPH_SETUP_CONTEXT Context
    );

NTSTATUS SetupFinalizeFile(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ PPH_STRING FinalName
    );

NTSTATUS SetupHashFile(
    _In_ PPH_STRING FileName,
    _Out_writes_all_(256 / 8) PBYTE Buffer
    );

NTSTATUS SetupCreateUpdateLock(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID SetupDeleteUpdateLock(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID SetupRecoverIncompleteUpdate(
    _In_ PPH_SETUP_CONTEXT Context
    );

// download.c

#define MAKE_VERSION_ULONGLONG(major, minor, build, revision) \
    (((ULONGLONG)(major) << 48) | \
    ((ULONGLONG)(minor) << 32) | \
    ((ULONGLONG)(build) << 16) | \
    ((ULONGLONG)(revision) <<  0))

ULONG64 ParseVersionString(
    _In_ PPH_STRING VersionString
    );

NTSTATUS SetupDownloadBuildZip(
    _Inout_ PPH_SETUP_CONTEXT Context
    );

VOID SetupDeleteBuildZip(
    _Inout_ PPH_SETUP_CONTEXT Context
    );

// extract.c

VOID SetupSetProgressMarquee(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ BOOLEAN Enable
    );

VOID SetupSetProgressText(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_opt_ PCWSTR MainInstruction,
    _In_opt_ PCWSTR Content
    );

VOID SetupSetProgressValue(
    _In_ PPH_SETUP_CONTEXT Context,
    _In_ ULONG Value
    );

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS CALLBACK SetupExtractBuild(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID SetupFinalizeStagedFiles(
    _In_ PPH_SETUP_CONTEXT Context
    );

VOID SetupRollbackStagedFiles(
    _In_ PPH_SETUP_CONTEXT Context
    );

// install.c

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS CALLBACK SetupProgressThread(
    _In_ PVOID Context
    );

// update.c

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS CALLBACK SetupUpdateBuild(
    _In_ PVOID Context
    );

// uninstall.c

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS CALLBACK SetupUninstallBuild(
    _In_ PPH_SETUP_CONTEXT Context
    );

#endif

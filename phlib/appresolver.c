/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2017-2026
 *
 */

#include <ph.h>
#include <lsasup.h>
#include <mapldr.h>
#include <guisup.h>

#include <shobjidl.h>
#include <shlobj_core.h>

#include <appresolverp.h>
#include <appresolver.h>

static typeof(&AppContainerDeriveSidFromMoniker) AppContainerDeriveSidFromMoniker_I = NULL;
static typeof(&AppContainerLookupMoniker) AppContainerLookupMoniker_I = NULL;
static typeof(&AppContainerFreeMemory) AppContainerFreeMemory_I = NULL;

/**
 * Queries the AppResolver interface.
 *
 * \return A pointer to the AppResolver interface, or NULL if the interface could not be queried.
 */
static PVOID PhpQueryAppResolverInterface(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PVOID resolverInterface = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        if (WindowsVersion < WINDOWS_8)
            PhGetClassObject(L"appresolver.dll", &CLSID_StartMenuCacheAndAppResolver_I, &IID_IApplicationResolver_I, &resolverInterface);
        else
            PhGetClassObject(L"appresolver.dll", &CLSID_StartMenuCacheAndAppResolver_I, &IID_IApplicationResolver2_I, &resolverInterface);

        PhEndInitOnce(&initOnce);
    }

    return resolverInterface;
}

/**
 * Queries the StartMenuCache interface.
 *
 * \return A pointer to the StartMenuCache interface, or NULL if the interface could not be queried.
 */
static PVOID PhpQueryStartMenuCacheInterface(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PVOID startMenuInterface = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        if (WindowsVersion < WINDOWS_8)
            PhGetClassObject(L"appresolver.dll", &CLSID_StartMenuCacheAndAppResolver_I, &IID_IStartMenuAppItems_I, &startMenuInterface);
        else
            PhGetClassObject(L"appresolver.dll", &CLSID_StartMenuCacheAndAppResolver_I, &IID_IStartMenuAppItems2_I, &startMenuInterface);

        PhEndInitOnce(&initOnce);
    }

    return startMenuInterface;
}

/**
 * Checks if the AppContainer functions are initialized.
 *
 * \return TRUE if initialized, FALSE otherwise.
 */
static BOOLEAN PhpKernelAppCoreInitialized(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOLEAN kernelAppCoreInitialized = FALSE;

    if (PhBeginInitOnce(&initOnce))
    {
        if (WindowsVersion >= WINDOWS_8)
        {
            PVOID baseAddress;

            if(baseAddress = PhLoadLibrary(L"kernelbase.dll"))
            {
                AppContainerDeriveSidFromMoniker_I = PhGetDllBaseProcedureAddress(baseAddress, "AppContainerDeriveSidFromMoniker", 0);
                AppContainerLookupMoniker_I = PhGetDllBaseProcedureAddress(baseAddress, "AppContainerLookupMoniker", 0);
                AppContainerFreeMemory_I = PhGetDllBaseProcedureAddress(baseAddress, "AppContainerFreeMemory", 0);
            }

            if (
                AppContainerDeriveSidFromMoniker_I &&
                AppContainerLookupMoniker_I &&
                AppContainerFreeMemory_I
                )
            {
                kernelAppCoreInitialized = TRUE;
            }
        }

        PhEndInitOnce(&initOnce);
    }

    return kernelAppCoreInitialized;
}

/**
 * Retrieves the Application User Model ID (AppUserModelId) for a specified process.
 *
 * \param ProcessId The handle to the process.
 * \param ApplicationUserModelId A pointer to a string that receives the Application User Model ID.
 * \return HRESULT indicating success or failure.
 */
HRESULT PhAppResolverGetAppIdForProcess(
    _In_ HANDLE ProcessId,
    _Out_ PPH_STRING *ApplicationUserModelId
    )
{
    HRESULT status;
    PVOID resolverInterface;
    PWSTR appIdText;

    if (!(resolverInterface = PhpQueryAppResolverInterface()))
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    if (WindowsVersion < WINDOWS_8)
    {
        status = IApplicationResolver_GetAppIDForProcess(
            (IApplicationResolver*)resolverInterface,
            HandleToUlong(ProcessId),
            &appIdText,
            NULL,
            NULL,
            NULL
            );
    }
    else
    {
        status = IApplicationResolver2_GetAppIDForProcess(
            (IApplicationResolver2*)resolverInterface,
            HandleToUlong(ProcessId),
            &appIdText,
            NULL,
            NULL,
            NULL
            );
    }

    if (HR_SUCCESS(status))
    {
        SIZE_T appIdTextLength;

        appIdTextLength = RtlSizeHeap(
            RtlProcessHeap(),
            0,
            appIdText
            );

        if ((appIdTextLength % sizeof(WCHAR)) == 0 && appIdTextLength > sizeof(UNICODE_NULL))
        {
            *ApplicationUserModelId = PhCreateStringEx(
                appIdText,
                appIdTextLength - sizeof(UNICODE_NULL)
                );
        }
        else
        {
            *ApplicationUserModelId = NULL;
            status = E_UNEXPECTED;
        }

        CoTaskMemFree(appIdText);
    }
    else
    {
        *ApplicationUserModelId = NULL;
    }

    return status;
}

/**
 * Retrieves the Application User Model ID (AppUserModelId) for a specified window.
 *
 * \param WindowHandle The handle to the window.
 * \param ApplicationUserModelId A pointer to a string that receives the Application User Model ID.
 * \return HRESULT indicating success or failure.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-iapplicationactivationmanager-activateapplication
 */
HRESULT PhAppResolverGetAppIdForWindow(
    _In_ HWND WindowHandle,
    _Out_ PPH_STRING *ApplicationUserModelId
    )
{
    HRESULT status;
    PVOID resolverInterface;
    PWSTR appIdText;

    if (!(resolverInterface = PhpQueryAppResolverInterface()))
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    if (WindowsVersion < WINDOWS_8)
    {
        status = IApplicationResolver_GetAppIDForWindow(
            (IApplicationResolver*)resolverInterface,
            WindowHandle,
            &appIdText,
            NULL,
            NULL,
            NULL
            );
    }
    else
    {
        status = IApplicationResolver_GetAppIDForWindow(
            (IApplicationResolver2*)resolverInterface,
            WindowHandle,
            &appIdText,
            NULL,
            NULL,
            NULL
            );
    }

    if (SUCCEEDED(status))
    {
        SIZE_T appIdTextLength;

        appIdTextLength = RtlSizeHeap(
            RtlProcessHeap(),
            0,
            appIdText
            );

        if ((appIdTextLength % sizeof(WCHAR)) == 0 && appIdTextLength > sizeof(UNICODE_NULL))
        {
            *ApplicationUserModelId = PhCreateStringEx(
                appIdText,
                appIdTextLength - sizeof(UNICODE_NULL)
                );
        }
        else
        {
            status = E_UNEXPECTED;
        }

        CoTaskMemFree(appIdText);
    }

    return status;
}

/**
 * Activates the specified Windows Store app for the generic launch contract (Windows.Launch) in the current session.
 *
 * \param[in] ApplicationUserModelId The application user model ID of the Windows Store app.
 * \param[in] CommandLine A pointer to an optional, app-specific, argument string.
 * \param[out] ProcessId The process ID of the new instance.
 * \return HRESULT Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-iapplicationactivationmanager-activateapplication
 */
HRESULT PhAppResolverActivateAppId(
    _In_ PPH_STRING ApplicationUserModelId,
    _In_opt_ PCWSTR CommandLine,
    _Out_opt_ HANDLE *ProcessId
    )
{
    HRESULT status;
    ULONG processId = ULONG_MAX;
    IApplicationActivationManager* applicationActivationManager;

    status = PhGetClassObject(
        L"twinui.appcore.dll",
        &CLSID_ApplicationActivationManager,
        &IID_IApplicationActivationManager,
        &applicationActivationManager
        );

    if (SUCCEEDED(status))
    {
        CoAllowSetForegroundWindow((IUnknown*)applicationActivationManager, NULL);

        status = IApplicationActivationManager_ActivateApplication(
            applicationActivationManager,
            PhGetString(ApplicationUserModelId),
            CommandLine,
            AO_NONE,
            &processId
            );

        IApplicationActivationManager_Release(applicationActivationManager);
    }

    if (SUCCEEDED(status))
    {
        if (ProcessId) *ProcessId = UlongToHandle(processId);
    }

    return status;
}

/**
 * Terminates all processes for the specified package.
 *
 * \param PackageFullName The package full name.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverPackageTerminateProcess(
    _In_ PCWSTR PackageFullName
    )
{
    HRESULT status;
    IPackageDebugSettings* packageDebugSettings;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_PackageDebugSettings,
        &IID_IPackageDebugSettings,
        &packageDebugSettings
        );

    if (SUCCEEDED(status))
    {
        status = IPackageDebugSettings_TerminateAllProcesses(
            packageDebugSettings,
            PackageFullName
            );

        IPackageDebugSettings_Release(packageDebugSettings);
    }

    return status;
}

/**
 * Enables debug mode for the processes of the specified package.
 *
 * \param PackageFullName The package full name.
 * \return HRESULT Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ipackagedebugsettings-enabledebugging
 */
HRESULT PhAppResolverEnablePackageDebug(
    _In_ PCWSTR PackageFullName
    )
{
    HRESULT status;
    IPackageDebugSettings* packageDebugSettings;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_PackageDebugSettings,
        &IID_IPackageDebugSettings,
        &packageDebugSettings
        );

    if (SUCCEEDED(status))
    {
        status = IPackageDebugSettings_EnableDebugging(
            packageDebugSettings,
            PackageFullName,
            NULL,
            NULL
            );

        IPackageDebugSettings_Release(packageDebugSettings);
    }

    return status;
}

/**
 * Disables debug mode for the processes of the specified package.
 *
 * \param PackageFullName The package full name.
 * \return HRESULT Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ipackagedebugsettings-disabledebugging
 */
HRESULT PhAppResolverDisablePackageDebug(
    _In_ PCWSTR PackageFullName
    )
{
    HRESULT status;
    IPackageDebugSettings* packageDebugSettings;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_PackageDebugSettings,
        &IID_IPackageDebugSettings,
        &packageDebugSettings
        );

    if (SUCCEEDED(status))
    {
        status = IPackageDebugSettings_DisableDebugging(
            packageDebugSettings,
            PackageFullName
            );

        IPackageDebugSettings_Release(packageDebugSettings);
    }

    return status;
}

/**
 * Suspends the processes of the package if they are currently running.
 *
 * \param PackageFullName The package full name.
 * \return HRESULT Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ipackagedebugsettings-suspend
 */
HRESULT PhAppResolverPackageSuspend(
    _In_ PCWSTR PackageFullName
    )
{
    HRESULT status;
    IPackageDebugSettings* packageDebugSettings;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_PackageDebugSettings,
        &IID_IPackageDebugSettings,
        &packageDebugSettings
        );

    if (SUCCEEDED(status))
    {
        status = IPackageDebugSettings_Suspend(
            packageDebugSettings,
            PackageFullName
            );

        IPackageDebugSettings_Release(packageDebugSettings);
    }

    return status;
}

/**
 * Resumes the processes of the package if they are currently suspended.
 *
 * \param PackageFullName The package full name.
 * \return HRESULT Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ipackagedebugsettings-resume
 */
HRESULT PhAppResolverPackageResume(
    _In_ PCWSTR PackageFullName
    )
{
    HRESULT status;
    IPackageDebugSettings* packageDebugSettings;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_PackageDebugSettings,
        &IID_IPackageDebugSettings,
        &packageDebugSettings
        );

    if (SUCCEEDED(status))
    {
        status = IPackageDebugSettings_Resume(
            packageDebugSettings,
            PackageFullName
            );

        IPackageDebugSettings_Release(packageDebugSettings);
    }

    return status;
}

/**
 * Gets the background tasks that are provided by the specified package.
 *
 * \param[in] PackageFullName The package full name.
 * \param[in,out] BackgroundTasks A list of task names.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverEnumeratePackageBackgroundTasks(
    _In_ PCWSTR PackageFullName,
    _Inout_ PPH_LIST BackgroundTasks
    )
{
    HRESULT status;
    IPackageDebugSettings* packageDebugSettings;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_PackageDebugSettings,
        &IID_IPackageDebugSettings,
        &packageDebugSettings
        );

    if (SUCCEEDED(status))
    {
        ULONG taskCount = 0;
        PCGUID taskIds = NULL;
        PCWSTR* taskNames = NULL;

        status = IPackageDebugSettings_EnumerateBackgroundTasks(
            packageDebugSettings,
            PackageFullName,
            &taskCount,
            &taskIds,
            &taskNames
            );

        if (SUCCEEDED(status))
        {
            for (ULONG i = 0; i < taskCount; i++)
            {
                PPH_PACKAGE_TASK_ENTRY entry;

                entry = PhAllocateZero(sizeof(PH_PACKAGE_TASK_ENTRY));
                entry->TaskGuid = taskIds[i];
                entry->TaskName = PhCreateString(taskNames[i]);

                PhAddItemList(BackgroundTasks, entry);
            }
        }

        IPackageDebugSettings_Release(packageDebugSettings);
    }

    return status;
}

/**
 * Stops redirection of background tasks for the specified package.
 *
 * \param PackageFullName The package full name.
 * \return HRESULT Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ipackagedebugsettings-stopsessionredirection
 */
HRESULT PhAppResolverPackageStopSessionRedirection(
    _In_ PCWSTR PackageFullName
    )
{
    HRESULT status;
    IPackageDebugSettings* packageDebugSettings;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_PackageDebugSettings,
        &IID_IPackageDebugSettings,
        &packageDebugSettings
        );

    if (SUCCEEDED(status))
    {
        status = IPackageDebugSettings_StopSessionRedirection(
            packageDebugSettings,
            PackageFullName
            );

        IPackageDebugSettings_Release(packageDebugSettings);
    }

    return status;
}

/**
 * Retrieves the AppContainer moniker (name) for the specified AppContainer SID.
 *
 * \param[in] AppContainerSid The AppContainer SID.
 * \return A string containing the AppContainer name, or NULL if the name could not be found.
 * \remarks If the moniker lookup fails, the local system account AppContainer mappings are checked.
 */
PPH_STRING PhGetAppContainerName(
    _In_ PSID AppContainerSid
    )
{
    HRESULT result;
    PPH_STRING appContainerName = NULL;
    PWSTR packageMonikerName;

    if (!PhpKernelAppCoreInitialized())
        return NULL;

    result = AppContainerLookupMoniker_I(
        AppContainerSid,
        &packageMonikerName
        );

    if (HR_SUCCESS(result))
    {
        appContainerName = PhCreateString(packageMonikerName);
        AppContainerFreeMemory_I(packageMonikerName);
    }
    else // Check the local system account appcontainer mappings. (dmex)
    {
        static CONST PH_STRINGREF appcontainerMappings = PH_STRINGREF_INIT(L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppContainer\\Mappings\\");
        static CONST PH_STRINGREF appcontainerDefaultMappings = PH_STRINGREF_INIT(L".DEFAULT\\");

        HANDLE keyHandle;
        PPH_STRING keyPath;
        USHORT sidStringLength = 0;
        WCHAR sidString[SECURITY_MAX_SID_STRING_CHARACTERS];

        if (NT_SUCCESS(PhSidToBuffer(
            AppContainerSid,
            sidString,
            sizeof(sidString),
            &sidStringLength
            )))
        {
            PH_STRINGREF string;

            string.Length = sidStringLength;
            string.Buffer = sidString;

            keyPath = PhConcatStringRef3(&appcontainerDefaultMappings, &appcontainerMappings, &string);

            if (NT_SUCCESS(PhOpenKey(
                &keyHandle,
                KEY_READ,
                PH_KEY_USERS,
                &keyPath->sr,
                0
                )))
            {
                PhMoveReference(&appContainerName, PhQueryRegistryStringZ(keyHandle, L"Moniker"));
                NtClose(keyHandle);
            }

            PhDereferenceObject(keyPath);
        }
    }

    return appContainerName;
}

/**
 * Derives the AppContainer SID from the specified AppContainer name.
 *
 * \param[in] AppContainerName The AppContainer name (moniker).
 * \return A string containing the SID in string format, or NULL on failure.
 */
PPH_STRING PhGetAppContainerSidFromName(
    _In_ PCWSTR AppContainerName
    )
{
    PSID appContainerSid;
    PPH_STRING packageSidString = NULL;

    if (!PhpKernelAppCoreInitialized())
        return NULL;

    if (HR_SUCCESS(AppContainerDeriveSidFromMoniker_I(
        AppContainerName,
        &appContainerSid
        )))
    {
        packageSidString = PhSidToStringSid(appContainerSid);

        RtlFreeSid(appContainerSid);
    }

    return packageSidString;
}

/**
 * Retrieves the package name associated with the specified AppContainer SID.
 *
 * \param[in] Sid The AppContainer SID.
 * \return A string containing the package name, or NULL if the name could not be found.
 * \remarks The current user AppContainer mappings are checked first, followed by the
 * local system account AppContainer mappings.
 */
PPH_STRING PhGetAppContainerPackageName(
    _In_ PSID Sid
    )
{
    static CONST PH_STRINGREF appcontainerMappings = PH_STRINGREF_INIT(L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppContainer\\Mappings\\");
    static CONST PH_STRINGREF appcontainerDefaultMappings = PH_STRINGREF_INIT(L".DEFAULT\\");
    HANDLE keyHandle;
    PPH_STRING sidString;
    PPH_STRING keyPath;
    PPH_STRING packageName = NULL;

    if (PhEqualSid(Sid, PhSeInternetExplorerSid())) // S-1-15-3-4096 (dmex)
    {
        return PhCreateString(L"InternetExplorer");
    }

    if (!(sidString = PhSidToStringSid(Sid)))
        return NULL;

    keyPath = PhConcatStringRef2(&appcontainerMappings, &sidString->sr);

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_CURRENT_USER,
        &keyPath->sr,
        0
        )))
    {
        PhMoveReference(&packageName, PhQueryRegistryStringZ(keyHandle, L"Moniker"));
        NtClose(keyHandle);
    }

    PhDereferenceObject(keyPath);

    // Check the local system account appcontainer mappings. (dmex)
    if (PhIsNullOrEmptyString(packageName))
    {
        keyPath = PhConcatStringRef3(&appcontainerDefaultMappings, &appcontainerMappings, &sidString->sr);

        if (NT_SUCCESS(PhOpenKey(
            &keyHandle,
            KEY_READ,
            PH_KEY_USERS,
            &keyPath->sr,
            0
            )))
        {
            PhMoveReference(&packageName, PhQueryRegistryStringZ(keyHandle, L"Moniker"));
            NtClose(keyHandle);
        }

        PhDereferenceObject(keyPath);
    }

    PhDereferenceObject(sidString);

    return packageName;
}

// rev from GetPackagePath (dmex)
/**
 * Retrieves the root folder of the specified package.
 *
 * \param[in] PackageFullName The package full name.
 * \return A string containing the package root folder, or NULL if the path could not be found.
 */
PPH_STRING PhGetPackagePath(
    _In_ PPH_STRING PackageFullName
    )
{
    static CONST PH_STRINGREF storeAppPackages = PH_STRINGREF_INIT(L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppModel\\Repository\\Packages\\");
    HANDLE keyHandle;
    PPH_STRING keyPath;
    PPH_STRING packagePath = NULL;

    keyPath = PhConcatStringRef2(&storeAppPackages, &PackageFullName->sr);

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_CURRENT_USER,
        &keyPath->sr,
        0
        )))
    {
        packagePath = PhQueryRegistryStringZ(keyHandle, L"PackageRootFolder");
        NtClose(keyHandle);
    }

    PhDereferenceObject(keyPath);

    return packagePath;
}

/**
 * Retrieves the local application data path of the package for the specified process.
 *
 * \param[in] ProcessHandle A handle to the process. The handle must have
 * PROCESS_QUERY_LIMITED_INFORMATION access.
 * \return A string containing the package local application data path, or NULL on failure.
 */
PPH_STRING PhGetPackageAppDataPath(
    _In_ HANDLE ProcessHandle
    )
{
    static CONST PH_STRINGREF attributeName = PH_STRINGREF_INIT(L"WIN://SYSAPPID");
    PPH_STRING packageAppDataPath = NULL;
    PPH_STRING localAppDataPath;
    PTOKEN_SECURITY_ATTRIBUTES_INFORMATION info;
    HANDLE tokenHandle;

    localAppDataPath = PhGetKnownLocationZ(PH_FOLDERID_LocalAppData, L"\\Packages\\", FALSE);

    if (PhIsNullOrEmptyString(localAppDataPath))
        return NULL;

    if (NT_SUCCESS(PhOpenProcessToken(ProcessHandle, TOKEN_QUERY, &tokenHandle)))
    {
        if (NT_SUCCESS(PhGetTokenSecurityAttribute(tokenHandle, &attributeName, &info)))
        {
            for (ULONG i = 0; i < info->AttributeCount; i++)
            {
                PTOKEN_SECURITY_ATTRIBUTE_V1 attribute = &info->AttributeV1[i];

                if (attribute->ValueType == TOKEN_SECURITY_ATTRIBUTE_TYPE_STRING)
                {
                    PH_STRINGREF valueAttributeName;

                    PhUnicodeStringToStringRef(&attribute->Name, &valueAttributeName);

                    if (PhEqualStringRef(&valueAttributeName, &attributeName, FALSE))
                    {
                        PH_STRINGREF attributeValue;

                        PhUnicodeStringToStringRef(&attribute->Values.String[2], &attributeValue);
                        packageAppDataPath = PhConcatStringRef2(&localAppDataPath->sr, &attributeValue);

                        break;
                    }
                }
            }

            PhFree(info);
        }

        NtClose(tokenHandle);
    }

    PhDereferenceObject(localAppDataPath);

    return packageAppDataPath;
}

/**
 * Determines whether the specified SID is a capability SID of the specified package.
 *
 * \param[in] AppContainerSid The AppContainer SID of the package.
 * \param[in] Sid The SID to check.
 * \return TRUE if the SID belongs to the package, otherwise FALSE.
 */
BOOLEAN PhIsPackageCapabilitySid(
    _In_ PSID AppContainerSid,
    _In_ PSID Sid
    )
{
    BOOLEAN isPackageCapability = TRUE;

    for (ULONG i = 1; i < SECURITY_APP_PACKAGE_RID_COUNT - 1; i++)
    {
        if (
            *PhSubAuthoritySid(AppContainerSid, i) !=
            *PhSubAuthoritySid(Sid, i)
            )
        {
            isPackageCapability = FALSE;
            break;
        }
    }

    return isPackageCapability;
}

/**
 * Retrieves the named resource URIs from the specified package resource (PRI) file.
 *
 * \param[in] FilePath The file name of the package resource file.
 * \return A list of strings containing the resource names, or NULL on failure.
 */
PPH_LIST PhGetPackageAssetsFromResourceFile(
    _In_ PCWSTR FilePath
    )
{
    IMrtResourceManager* resourceManager = NULL;
    IResourceMap* resourceMap = NULL;
    PPH_LIST resourceList = NULL;
    ULONG resourceCount = 0;

    if (FAILED(PhGetClassObject(
        L"mrmcorer.dll",
        &CLSID_MrtResourceManager_I,
        &IID_IMrtResourceManager_I,
        &resourceManager
        )))
    {
        return FALSE;
    }

    if (FAILED(IMrtResourceManager_InitializeForFile(resourceManager, FilePath)))
        goto CleanupExit;

    if (FAILED(IMrtResourceManager_GetMainResourceMap(resourceManager, &IID_IResourceMap_I, &resourceMap)))
        goto CleanupExit;

    if (FAILED(IResourceMap_GetNamedResourceCount(resourceMap, &resourceCount)))
        goto CleanupExit;

    resourceList = PhCreateList(10);

    for (ULONG i = 0; i < resourceCount; i++)
    {
        PWSTR resourceName;

        if (SUCCEEDED(IResourceMap_GetNamedResourceUri(resourceMap, i, &resourceName)))
        {
            PhAddItemList(resourceList, PhCreateString(resourceName));
        }
    }

CleanupExit:

    if (resourceMap)
        IResourceMap_Release(resourceMap);

    if (resourceManager)
        IMrtResourceManager_Release(resourceManager);

    return resourceList;
}

/**
 * Begins a crash dump task for the specified process, preventing the process
 * from being suspended or terminated by the Process Lifetime Manager.
 *
 * \param[in] ProcessId The ID of the process.
 * \param[out] TaskHandle A variable which receives a handle to the task.
 * Call PhAppResolverEndCrashDumpTask() to end the task.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverBeginCrashDumpTask(
    _In_ HANDLE ProcessId,
    _Out_ HANDLE *TaskHandle
    )
{
    HRESULT status;
    IOSTaskCompletion* taskCompletion = NULL;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_OSTaskCompletion_I,
        &IID_IOSTaskCompletion_I,
        &taskCompletion
        );

    if (FAILED(status))
        return status;

    status = IOSTaskCompletion_BeginTask(
        taskCompletion,
        HandleToUlong(ProcessId),
        PT_TC_CRASHDUMP
        );

    if (FAILED(status))
    {
        IOSTaskCompletion_Release(taskCompletion);
        return status;
    }

    *TaskHandle = taskCompletion;

    return status;
}

/**
 * Begins a crash dump task for the specified process, preventing the process
 * from being suspended or terminated by the Process Lifetime Manager.
 *
 * \param[in] ProcessHandle A handle to the process.
 * \param[out] TaskHandle A variable which receives a handle to the task.
 * Call PhAppResolverEndCrashDumpTask() to end the task.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverBeginCrashDumpTaskByHandle(
    _In_ HANDLE ProcessHandle,
    _Out_ HANDLE *TaskHandle
    )
{
    HRESULT status;
    IOSTaskCompletion* taskCompletion = NULL;

    status = PhGetClassObject(
        L"twinapi.appcore.dll",
        &CLSID_OSTaskCompletion_I,
        &IID_IOSTaskCompletion_I,
        &taskCompletion
        );

    if (FAILED(status))
        return status;

    status = IOSTaskCompletion_BeginTaskByHandle(
        taskCompletion,
        ProcessHandle,
        PT_TC_CRASHDUMP
        );

    if (FAILED(status))
    {
        IOSTaskCompletion_Release(taskCompletion);
        return status;
    }

    *TaskHandle = taskCompletion;

    return status;
}

/**
 * Ends a crash dump task and releases the task handle.
 *
 * \param[in] TaskHandle A handle to the task, obtained from PhAppResolverBeginCrashDumpTask()
 * or PhAppResolverBeginCrashDumpTaskByHandle().
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverEndCrashDumpTask(
    _In_ HANDLE TaskHandle
    )
{
    IOSTaskCompletion* taskCompletionManager = TaskHandle;
    HRESULT status;

    status = IOSTaskCompletion_EndTask(taskCompletionManager);
    IOSTaskCompletion_Release(taskCompletionManager);

    return status;
}

/**
 * Retrieves the Enterprise Data Protection (EDP) context state for the specified window.
 *
 * \param[in] WindowHandle A handle to the window.
 * \param[out] State A variable which receives the EDP context state.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverGetEdpContextForWindow(
    _In_ HWND WindowHandle,
    _Out_ EDP_CONTEXT_STATES* State
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    HRESULT status;
    PEDP_CONTEXT context;

    if (PhBeginInitOnce(&initOnce))
    {
        if (WindowsVersion >= WINDOWS_10)
        {
            PVOID baseAddress;

            if (baseAddress = PhLoadLibrary(L"edputil.dll"))
            {
                EdpGetContextForWindow_I = PhGetDllBaseProcedureAddress(baseAddress, "EdpGetContextForWindow", 0);
                EdpFreeContext_I = PhGetDllBaseProcedureAddress(baseAddress, "EdpFreeContext", 0);
            }
        }

        PhEndInitOnce(&initOnce);
    }

    if (!(EdpGetContextForWindow_I && EdpFreeContext_I))
        return E_FAIL;

    status = EdpGetContextForWindow_I(
        WindowHandle,
        &context
        );

    if (SUCCEEDED(status))
    {
        *State = context->contextStates;
        EdpFreeContext_I(context);
    }

    return status;
}

/**
 * Retrieves the Enterprise Data Protection (EDP) context state for the specified process.
 *
 * \param[in] ProcessId The ID of the process.
 * \param[out] State A variable which receives the EDP context state.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverGetEdpContextForProcess(
    _In_ HANDLE ProcessId,
    _Out_ EDP_CONTEXT_STATES* State
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    HRESULT status;
    PEDP_CONTEXT context;

    if (PhBeginInitOnce(&initOnce))
    {
        if (WindowsVersion >= WINDOWS_10)
        {
            PVOID baseAddress;

            if (baseAddress = PhLoadLibrary(L"edputil.dll"))
            {
                EdpGetContextForProcess_I = PhGetDllBaseProcedureAddress(baseAddress, "EdpGetContextForProcess", 0);
                EdpFreeContext_I = PhGetDllBaseProcedureAddress(baseAddress, "EdpFreeContext", 0);
            }
        }

        PhEndInitOnce(&initOnce);
    }

    if (!(EdpGetContextForWindow_I && EdpFreeContext_I))
        return E_FAIL;

    status = EdpGetContextForProcess_I(
        HandleToUlong(ProcessId),
        &context
        );

    if (SUCCEEDED(status))
    {
        *State = context->contextStates;
        EdpFreeContext_I(context);
    }

    return status;
}

// Note: IStartMenuAppItems_EnumItems doesn't return immersive items on Win11 (dmex)
//VOID PhEnumerateStartMenuAppUserModelIds(VOID)
//{
//    PVOID startMenuInterface;
//    IEnumObjects* startMenuEnumObjects;
//    ULONG count = 0;
//
//    if (!(startMenuInterface = PhpQueryStartMenuCacheInterface()))
//        return;
//
//    if (WindowsVersion < WINDOWS_8)
//    {
//        IStartMenuAppItems_EnumItems(
//            (IStartMenuAppItems61*)startMenuInterface,
//            SMAIF_DEFAULT,
//            &IID_IEnumObjects,
//            &startMenuEnumObjects
//            );
//    }
//    else
//    {
//        IStartMenuAppItems_EnumItems(
//            (IStartMenuAppItems62*)startMenuInterface,
//            SMAIF_DEFAULT,
//            &IID_IEnumObjects,
//            &startMenuEnumObjects
//            );
//    }
//
//    while (TRUE)
//    {
//        IPropertyStore* propStoreInterface[10];
//
//        if (IEnumObjects_Next(startMenuEnumObjects, 10, &IID_IPropertyStore, propStoreInterface, &count) != S_OK)
//            break;
//        if (count == 0)
//            break;
//
//        for (ULONG i = 0; i < count; i++)
//        {
//            PROPVARIANT propValue;
//
//            if (SUCCEEDED(IPropertyStore_GetValue(propStoreInterface[i], &PKEY_AppUserModel_ID, &propValue)))
//            {
//                PropVariantClear(&propValue);
//            }
//
//            IPropertyStore_Release(propStoreInterface[i]);
//        }
//    }
//
//    IStartMenuAppItems_Release(startMenuEnumObjects);
//}

DEFINE_GUID(FOLDERID_AppsFolder, 0x1e87508d, 0x89c2, 0x42f0, 0x8a, 0x7e, 0x64, 0x5a, 0x0f, 0x50, 0xca, 0x58);
DEFINE_GUID(BHID_EnumItems, 0x94f60519, 0x2850, 0x4924, 0xaa, 0x5a, 0xd1, 0x5e, 0x84, 0x86, 0x80, 0x39);
DEFINE_GUID(BHID_PropertyStore, 0x0384e1a4, 0x1523, 0x439c, 0xa4, 0xc8, 0xab, 0x91, 0x10, 0x52, 0xf5, 0x86);

/**
 * Parses a shell item from the Apps folder and adds a packaged application entry to the list.
 *
 * \param[in] ShellItem The shell item.
 * \param[in] List The list which receives a PH_APPUSERMODELID_ENUM_ENTRY entry.
 * \return TRUE if an entry was added to the list, otherwise FALSE.
 */
static BOOLEAN PhParseStartMenuAppShellItem(
    _In_ IShellItem2* ShellItem,
    _In_ PPH_LIST List
    )
{
    BOOLEAN result;
    PROPVARIANT packageHostEnvironment;
    PWSTR packageAppUserModelID = NULL;
    PWSTR packageInstallPath = NULL;
    PWSTR packageFullName = NULL;
    PWSTR packageSmallLogoPath = NULL;
    PWSTR packageLongDisplayName = NULL;

    result = FALSE;
    PropVariantInit(&packageHostEnvironment);

    if (HR_FAILED(IShellItem2_GetProperty(ShellItem, &PKEY_AppUserModel_HostEnvironment, &packageHostEnvironment)))
        goto CleanupExit;
    if (packageHostEnvironment.vt != VT_UI4 && packageHostEnvironment.ulVal)
        goto CleanupExit;

    IShellItem2_GetString(ShellItem, &PKEY_AppUserModel_ID, &packageAppUserModelID);
    IShellItem2_GetString(ShellItem, &PKEY_AppUserModel_PackageInstallPath, &packageInstallPath);
    IShellItem2_GetString(ShellItem, &PKEY_AppUserModel_PackageFullName, &packageFullName);
    IShellItem2_GetString(ShellItem, &PKEY_Tile_SmallLogoPath, &packageSmallLogoPath);
    IShellItem2_GetString(ShellItem, &PKEY_Tile_LongDisplayName, &packageLongDisplayName);

    if (packageAppUserModelID &&
        packageInstallPath &&
        packageFullName &&
        packageSmallLogoPath &&
        packageLongDisplayName)
    {
        PPH_APPUSERMODELID_ENUM_ENTRY entry;
        PWSTR imagePath = NULL;

        entry = PhAllocateZero(sizeof(PH_APPUSERMODELID_ENUM_ENTRY));
        entry->AppUserModelId = PhCreateString(packageAppUserModelID);
        entry->PackageDisplayName = PhCreateString(packageLongDisplayName);
        entry->PackageInstallPath = PhCreateString(packageInstallPath);
        entry->PackageFullName = PhCreateString(packageFullName);

        if (HR_SUCCESS(PhAppResolverGetPackageResourceFilePath(packageFullName, packageSmallLogoPath, &imagePath)))
        {
            entry->SmallLogoPath = PhCreateString(imagePath);
            CoTaskMemFree(imagePath);
        }

        PhAddItemList(List, entry);
        result = TRUE;
    }

CleanupExit:
    if (packageAppUserModelID)
        CoTaskMemFree(packageAppUserModelID);
    if (packageInstallPath)
        CoTaskMemFree(packageInstallPath);
    if (packageFullName)
        CoTaskMemFree(packageFullName);
    if (packageSmallLogoPath)
        CoTaskMemFree(packageSmallLogoPath);
    if (packageLongDisplayName)
        CoTaskMemFree(packageLongDisplayName);
    PropVariantClear(&packageHostEnvironment);

    return result;
}

/**
 * Enumerates the packaged applications in the Apps folder.
 *
 * \return A list of PH_APPUSERMODELID_ENUM_ENTRY entries, or NULL on failure.
 */
PPH_LIST PhEnumApplicationUserModelIds(
    VOID
    )
{
    HRESULT status;
    PPH_LIST list = NULL;
    IShellItem2* shellKnownFolderItem = NULL;
    IEnumShellItems* shellEnumFolderItem = NULL;

    status = PhShellGetKnownFolderItem(
        &FOLDERID_AppsFolder,
        KF_FLAG_DONT_VERIFY,
        NULL,
        &IID_IShellItem2,
        &shellKnownFolderItem
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = IShellItem2_BindToHandler(
        shellKnownFolderItem,
        NULL,
        &BHID_EnumItems,
        &IID_IEnumShellItems,
        &shellEnumFolderItem
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    list = PhCreateList(10);

    while (TRUE)
    {
        ULONG count = 0;
        IShellItem* itemlist[10];

        if (HR_FAILED(IEnumShellItems_Next(shellEnumFolderItem, 10, itemlist, &count)))
            break;
        if (count == 0)
            break;

        for (ULONG i = 0; i < count; i++)
        {
            IShellItem2* item;

            if (HR_SUCCESS(IShellItem_QueryInterface(itemlist[i], &IID_IShellItem2, &item)))
            {
                PhParseStartMenuAppShellItem(item, list);

                IShellItem2_Release(item);
            }

            IShellItem_Release(itemlist[i]);
        }
    }

CleanupExit:
    if (shellEnumFolderItem)
    {
        IEnumShellItems_Release(shellEnumFolderItem);
    }
    if (shellKnownFolderItem)
    {
        IShellItem2_Release(shellKnownFolderItem);
    }

    return list;
}

/**
 * Resolves the file path of a resource in the specified package.
 *
 * \param[in] PackageFullName The package full name.
 * \param[in] Key The resource key.
 * \param[out] FilePath A variable which receives the file path of the resource.
 * Free the string with CoTaskMemFree() when you no longer need it.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverGetPackageResourceFilePath(
    _In_ PCWSTR PackageFullName,
    _In_ PCWSTR Key,
    _Out_ PWSTR* FilePath
    )
{
    HRESULT status;
    IMrtResourceManager* resourceManager = NULL;
    IResourceMap* resourceMap = NULL;

    status = PhGetClassObject(
        L"mrmcorer.dll",
        &CLSID_MrtResourceManager_I,
        &IID_IMrtResourceManager_I,
        &resourceManager
        );

    if (FAILED(status))
        goto CleanupExit;

    status = IMrtResourceManager_InitializeForPackage(resourceManager, PackageFullName);

    if (FAILED(status))
        goto CleanupExit;

    status = IMrtResourceManager_GetMainResourceMap(resourceManager, &IID_IResourceMap_I, &resourceMap);

    if (FAILED(status))
        goto CleanupExit;

    status = IResourceMap_GetFilePath(resourceMap, Key, FilePath);

CleanupExit:
    if (resourceMap)
        IResourceMap_Release(resourceMap);
    if (resourceManager)
        IMrtResourceManager_Release(resourceManager);

    return status;
}

/**
 * Retrieves the start menu property store of the package for the specified process.
 *
 * \param[in] ProcessId The ID of the process.
 * \param[out] PropertyStore A variable which receives the property store.
 * Call IPropertyStore_Release() when you no longer need it.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhAppResolverGetPackageStartMenuPropertyStore(
    _In_ HANDLE ProcessId,
    _Out_ IPropertyStore** PropertyStore
    )
{
    HRESULT status;
    PVOID startMenuInterface;
    PPH_STRING applicationUserModelId;

    if (!(startMenuInterface = PhpQueryStartMenuCacheInterface()))
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    status = PhAppResolverGetAppIdForProcess(ProcessId, &applicationUserModelId);

    if (FAILED(status))
        return status;

    if (WindowsVersion < WINDOWS_8)
    {
        status = IStartMenuAppItems_GetItem(
            (IStartMenuAppItems*)startMenuInterface,
            SMAIF_DEFAULT,
            PhGetString(applicationUserModelId),
            &IID_IPropertyStore,
            PropertyStore
            );
    }
    else
    {
        status = IStartMenuAppItems2_GetItem(
            (IStartMenuAppItems2*)startMenuInterface,
            SMAIF_DEFAULT,
            PhGetString(applicationUserModelId),
            &IID_IPropertyStore,
            PropertyStore
            );
        
    }

    PhDereferenceObject(applicationUserModelId);

    return status;
}

/**
 * Retrieves the package icons for the specified process.
 *
 * \param[in] ProcessId The ID of the process.
 * \param[in] PackageFullName The package full name.
 * \param[out] IconLarge A variable which receives the large icon.
 * \param[out] IconSmall A variable which receives the small icon.
 * \param[in] SystemDpi The DPI used to determine the icon sizes.
 * \return TRUE if the requested icons were retrieved, otherwise FALSE.
 * \remarks If both IconLarge and IconSmall are specified, both icons must be retrieved for the function to succeed.
 */
_Success_(return)
BOOLEAN PhAppResolverGetPackageIcon(
    _In_ HANDLE ProcessId,
    _In_ PPH_STRING PackageFullName,
    _Out_opt_ HICON* IconLarge,
    _Out_opt_ HICON* IconSmall,
    _In_ LONG SystemDpi
    )
{
    IPropertyStore* propertyStore = NULL;
    PROPVARIANT propertyPathValue;
    PROPVARIANT propertyColorValue;
    PWSTR imagePath = NULL;
    HICON iconLarge = NULL;
    HICON iconSmall = NULL;

    PropVariantInit(&propertyPathValue);
    PropVariantInit(&propertyColorValue);

    if (HR_FAILED(PhAppResolverGetPackageStartMenuPropertyStore(ProcessId, &propertyStore)))
        goto CleanupExit;
    if (HR_FAILED(IPropertyStore_GetValue(propertyStore, &PKEY_Tile_SmallLogoPath, &propertyPathValue)))
        goto CleanupExit;
    if (HR_FAILED(IPropertyStore_GetValue(propertyStore, &PKEY_Tile_Background, &propertyColorValue)))
        goto CleanupExit;
    if (HR_FAILED(PhAppResolverGetPackageResourceFilePath(PhGetString(PackageFullName), propertyPathValue.bstrVal, &imagePath)))
        goto CleanupExit;

    if (IconLarge)
    {
        HBITMAP bitmap;
        LONG width;
        LONG height;

        width = PhGetSystemMetrics(SM_CXICON, SystemDpi);
        height = PhGetSystemMetrics(SM_CYICON, SystemDpi);

        if (bitmap = PhLoadImageFromFile(imagePath, width, height))
        {
            iconLarge = PhConvertBitmapToIcon(bitmap, width, height, propertyColorValue.ulVal);
            DeleteBitmap(bitmap);
        }
    }

    if (IconSmall)
    {
        HBITMAP bitmap;
        LONG width;
        LONG height;

        width = PhGetSystemMetrics(SM_CXSMICON, SystemDpi);
        height = PhGetSystemMetrics(SM_CYSMICON, SystemDpi);

        if (bitmap = PhLoadImageFromFile(imagePath, width, height))
        {
            iconSmall = PhConvertBitmapToIcon(bitmap, width, height, propertyColorValue.ulVal);
            DeleteBitmap(bitmap);
        }
    }

CleanupExit:
    if (imagePath)
        CoTaskMemFree(imagePath);
    PropVariantClear(&propertyColorValue);
    PropVariantClear(&propertyPathValue);
    if (propertyStore)
        IPropertyStore_Release(propertyStore);

    if (IconLarge && IconSmall)
    {
        if (iconLarge && iconSmall)
        {
            *IconLarge = iconLarge;
            *IconSmall = iconSmall;
            return TRUE;
        }

        if (iconLarge)
            DestroyIcon(iconLarge);
        if (iconSmall)
            DestroyIcon(iconSmall);

        return FALSE;
    }

    if (IconLarge && iconLarge)
    {
        *IconLarge = iconLarge;
        return TRUE;
    }

    if (IconSmall && iconSmall)
    {
        *IconSmall = iconSmall;
        return TRUE;
    }

    if (iconLarge)
        DestroyIcon(iconLarge);
    if (iconSmall)
        DestroyIcon(iconSmall);

    return FALSE;
}

// rev from Invoke-CommandInDesktopPackage (dmex)
/**
 * Creates a new process in the context of the supplied PackageFamilyName and AppId.
 * 
 * \li \c The created process will have the identity of the provided AppId and will have access to its virtualized file system and registry (if any).
 * \li \c The new process will have a token that's similar to, but not identical to, a real AppId process.
 * \li \c The primary use-case of this command is to invoke debugging or troubleshooting tools in the context of the packaged app to access its virtualized resources.
 * \li \c For example, you can run the Registry Editor to see virtualized registry keys, or Notepad to read virtualized files.
 * \li \c See the important note that follows on using tools such as the Registry Editor that require elevation.
 * \li \c No guarantees are made about the behavior of the created process, other than it having the package identity and access to the package's virtualized resources.
 * \li \c In particular, the new process will not be created in an AppContainer even if an AppId process would normally be created in an AppContainer.
 * \li \c Features such as Privacy Controls or other App Settings may or may not apply to the new process.
 * \li \c You shouldn't rely on any specific side-effects of using this command, as they're undefined and subject to change.

 * \param ApplicationUserModelId The Application ID from the target package's manifest.
 * \param Executable An executable to invoke.
 * \param Arguments Optional arguments to be passed to the new process.
 * \param Directory Optional 
 * \param PreventBreakaway Causes all child processes of the invoked process to also be created in the context of the AppId. By default, child processes are created without any context. This switch is useful for running cmd.exe so that you can launch multiple other tools in the package context.
 * \param ParentProcessId A process to use instead of the calling process as the parent for the process being created.
 * \param ProcessHandle A handle to a process.
 * \return Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/powershell/module/appx/invoke-commandindesktoppackage
 */
HRESULT PhCreateProcessDesktopPackage(
    _In_ PCWSTR ApplicationUserModelId,
    _In_ PCWSTR Executable,
    _In_ PCWSTR Arguments,
    _In_opt_ PCWSTR Directory,
    _In_ BOOLEAN PreventBreakaway,
    _In_opt_ HANDLE ParentProcessId,
    _Out_opt_ PHANDLE ProcessHandle
    )
{
    HRESULT status;
    IDesktopAppXActivator* desktopAppXActivator;

    if (WindowsVersion < WINDOWS_11)
    {
        status = PhGetClassObject(
            L"twinui.dll",
            &CLSID_IDesktopAppXActivator_I,
            &IID_IDesktopAppXActivator1_I,
            &desktopAppXActivator
            );
    }
    else
    {
        status = PhGetClassObject(
            L"twinui.appcore.dll",
            &CLSID_IDesktopAppXActivator_I,
            &IID_IDesktopAppXActivator2_I,
            &desktopAppXActivator
            );
    }

    if (SUCCEEDED(status))
    {
        ULONG options = DAXAO_CHECK_FOR_APPINSTALLER_UPDATES | DAXAO_CENTENNIAL_PROCESS;
        SetFlag(options, PreventBreakaway ? DAXAO_NONPACKAGED_EXE_PROCESS_TREE : DAXAO_NONPACKAGED_EXE);

        status = IDesktopAppXActivator_ActivateWithOptionsArgsWorkingDirectoryShowWindow(
            desktopAppXActivator,
            ApplicationUserModelId,
            Executable,
            Arguments,
            options,
            HandleToUlong(ParentProcessId),
            NULL,
            Directory,
            SW_SHOW,
            ProcessHandle
            );

        if (HR_FAILED(status))
        {
            status = IDesktopAppXActivator_ActivateWithOptions(
                desktopAppXActivator,
                ApplicationUserModelId,
                Executable,
                Arguments,
                options,
                HandleToUlong(ParentProcessId),
                ProcessHandle
                );
        }

        IDesktopAppXActivator_Release(desktopAppXActivator);
    }

    return status;
}

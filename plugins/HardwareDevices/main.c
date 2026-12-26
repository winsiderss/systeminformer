/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2016
 *     dmex    2015-2026
 *
 */

#include "devices.h"
#include <hndlinfo.h>
#include <secedit.h>

#include <trace.h>

PPH_PLUGIN PluginInstance = NULL;
BOOLEAN NetAdapterEnableNdis = FALSE;
ULONG NetWindowsVersion = WINDOWS_ANCIENT;
ULONG NetUpdateInterval = 0;
ULONG NetRateIntervalMs = 1000;

PPH_OBJECT_TYPE NetworkDeviceEntryType = NULL;
PPH_LIST NetworkDevicesList = NULL;
PH_QUEUED_LOCK NetworkDevicesListLock = PH_QUEUED_LOCK_INIT;

PPH_OBJECT_TYPE DiskDeviceEntryType = NULL;
PPH_LIST DiskDevicesList = NULL;
PH_QUEUED_LOCK DiskDevicesListLock = PH_QUEUED_LOCK_INIT;

PPH_OBJECT_TYPE RaplDeviceEntryType = NULL;
PPH_LIST RaplDevicesList = NULL;
PH_QUEUED_LOCK RaplDevicesListLock = PH_QUEUED_LOCK_INIT;

PPH_OBJECT_TYPE GraphicsDeviceEntryType = NULL;
PPH_LIST GraphicsDevicesList = NULL;
PH_QUEUED_LOCK GraphicsDevicesListLock = PH_QUEUED_LOCK_INIT;

PH_CALLBACK_REGISTRATION PluginLoadCallbackRegistration;
PH_CALLBACK_REGISTRATION PluginUnloadCallbackRegistration;
PH_CALLBACK_REGISTRATION PluginShowOptionsCallbackRegistration;
PH_CALLBACK_REGISTRATION MainWindowShowingCallbackRegistration;
PH_CALLBACK_REGISTRATION ProcessesUpdatedCallbackRegistration;
PH_CALLBACK_REGISTRATION SystemInformationInitializingCallbackRegistration;
PH_CALLBACK_REGISTRATION SettingsUpdatedCallbackRegistration;

/**
 * Retrieves the time the machine has spent asleep, which moves only when it wakes.
 *
 * \return The time in 100 ns units.
 */
ULONG64 HardwareDeviceSleepBias(
    VOID
    )
{
    return ReadULong64Acquire(&USER_SHARED_DATA->InterruptTimeBias);
}

VOID NTAPI LoadSettings(
    VOID
    )
{
    NetWindowsVersion = PhWindowsVersion;
    NetAdapterEnableNdis = !!PhGetIntegerSetting(SETTING_NAME_ENABLE_NDIS);
    NetUpdateInterval = PhGetIntegerSetting(SETTING_UPDATE_INTERVAL);
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI LoadCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    LoadSettings();

    GraphicsDeviceInitialize();
    DiskDevicesInitialize();
    NetworkDevicesInitialize();
    RaplDeviceInitialize();

    GraphicsDevicesLoadList();
    DiskDrivesLoadList();
    NetAdaptersLoadList();
    RaplDevicesLoadList();

    MotherboardInitialize();
    DiskTemperatureInitialize();
    BatteryInitialize();
    GpuSensorInitialize();
    GpdFanInitialize();
    LenovoWsInitialize();
    LenovoShmInitialize();
    DellSmmInitialize();
    AsusWmiInitialize();
    AmdNpuInitialize();
    UsbDiskInitialize();
    HidDevicesInitialize();
    MsiHidInitialize();
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI UnloadCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    MsiHidUninitialize();
    HidDevicesUninitialize();
    UsbDiskUninitialize();
    AmdNpuUninitialize();
    AsusWmiUninitialize();
    DellSmmUninitialize();
    LenovoShmUninitialize();
    LenovoWsUninitialize();
    GpdFanUninitialize();
    GpuSensorUninitialize();
    BatteryUninitialize();
    DiskTemperatureUninitialize();
    MotherboardUninitialize();
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI ShowOptionsCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPH_PLUGIN_OPTIONS_POINTERS optionsEntry = (PPH_PLUGIN_OPTIONS_POINTERS)Parameter;

    optionsEntry->CreateSection(
        L"Disk Devices",
        PluginInstance->DllBase,
        MAKEINTRESOURCE(IDD_DISKDRIVE_OPTIONS),
        DiskDriveOptionsDlgProc,
        NULL
        );

    optionsEntry->CreateSection(
        L"Graphics Devices",
        PluginInstance->DllBase,
        MAKEINTRESOURCE(IDD_GPUDEVICE_OPTIONS),
        GraphicsDeviceOptionsDlgProc,
        NULL
        );

    optionsEntry->CreateSection(
        L"Network Devices",
        PluginInstance->DllBase,
        MAKEINTRESOURCE(IDD_NETADAPTER_OPTIONS),
        NetworkAdapterOptionsDlgProc,
        NULL
        );

    optionsEntry->CreateSection(
        L"RAPL Devices",
        PluginInstance->DllBase,
        MAKEINTRESOURCE(IDD_RAPLDEVICE_OPTIONS),
        RaplDeviceOptionsDlgProc,
        NULL
        );

    optionsEntry->CreateSection(
        L"Motherboard",
        PluginInstance->DllBase,
        MAKEINTRESOURCE(IDD_MOTHERBOARD_OPTIONS),
        MotherboardOptionsDlgProc,
        NULL
        );
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI MainWindowShowingCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    AddRemoveDeviceChangeCallback();

    if (PhDeviceProviderInitialization())
        InitializeDevicesTab();
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI ProcessesUpdatedCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPH_PROVIDER_UPDATED_EVENT updateEvent = Parameter;
    ULONG runCount = updateEvent->RunCount;

    // Use the time actually spanned by the provider run for rate calculations, falling back to the
    // nominal interval. Reading the event also keeps us in sync with the View -> Update Interval
    // menu, which does not raise the settings-updated callback. (dmex)

    if (updateEvent->ElapsedMilliseconds != 0)
        NetRateIntervalMs = updateEvent->ElapsedMilliseconds;
    else if (updateEvent->UpdateInterval != 0)
        NetRateIntervalMs = updateEvent->UpdateInterval;

    GraphicsDevicesUpdate(runCount);
    DiskDevicesUpdate(runCount);
    NetworkDevicesUpdate(runCount);
    RaplDevicesUpdate(runCount);
    MotherboardUpdate();
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI SystemInformationInitializingCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPH_PLUGIN_SYSINFO_POINTERS pluginEntry = (PPH_PLUGIN_SYSINFO_POINTERS)Parameter;

    // GPU Devices

    PhAcquireQueuedLockShared(&GraphicsDevicesListLock);

    for (ULONG i = 0; i < GraphicsDevicesList->Count; i++)
    {
        PDV_GPU_ENTRY entry = PhReferenceObjectUnsafe(GraphicsDevicesList->Items[i]);

        if (!entry)
            continue;

        if (entry->DevicePresent)
        {
            GraphicsDeviceSysInfoInitializing(pluginEntry, entry);
        }

        PhDereferenceObjectDeferDelete(entry);
    }

    PhReleaseQueuedLockShared(&GraphicsDevicesListLock);

    // Disk Devices

    PhAcquireQueuedLockShared(&DiskDevicesListLock);

    for (ULONG i = 0; i < DiskDevicesList->Count; i++)
    {
        PDV_DISK_ENTRY entry = PhReferenceObjectUnsafe(DiskDevicesList->Items[i]);

        if (!entry)
            continue;

        if (entry->DevicePresent)
        {
            DiskDeviceSysInfoInitializing(pluginEntry, entry);
        }

        PhDereferenceObjectDeferDelete(entry);
    }

    PhReleaseQueuedLockShared(&DiskDevicesListLock);

    // Network Devices

    PhAcquireQueuedLockShared(&NetworkDevicesListLock);

    for (ULONG i = 0; i < NetworkDevicesList->Count; i++)
    {
        PDV_NETADAPTER_ENTRY entry = PhReferenceObjectUnsafe(NetworkDevicesList->Items[i]);

        if (!entry)
            continue;

        if (entry->DevicePresent)
        {
            NetworkDeviceSysInfoInitializing(pluginEntry, entry);
        }

        PhDereferenceObjectDeferDelete(entry);
    }

    PhReleaseQueuedLockShared(&NetworkDevicesListLock);

    // RAPL Devices

    PhAcquireQueuedLockShared(&RaplDevicesListLock);

    for (ULONG i = 0; i < RaplDevicesList->Count; i++)
    {
        PDV_RAPL_ENTRY entry = PhReferenceObjectUnsafe(RaplDevicesList->Items[i]);

        if (!entry)
            continue;

        if (entry->DevicePresent)
        {
            RaplDeviceSysInfoInitializing(pluginEntry, entry);
        }

        PhDereferenceObjectDeferDelete(entry);
    }

    PhReleaseQueuedLockShared(&RaplDevicesListLock);
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI SettingsUpdatedCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    LoadSettings();
}

BOOLEAN HardwareDeviceEnableDisable(
    _In_ HWND ParentWindow,
    _In_ PPH_STRING DeviceInstance,
    _In_ BOOLEAN Enable
    )
{
    CONFIGRET result;
    DEVINST deviceInstanceHandle;

    result = CM_Locate_DevNode(
        &deviceInstanceHandle,
        DeviceInstance->Buffer,
        CM_LOCATE_DEVNODE_PHANTOM
        );

    if (result != CR_SUCCESS)
    {
        PhShowStatus(ParentWindow, L"Failed to change the device state.", 0, CM_MapCrToWin32Err(result, ERROR_INVALID_HANDLE_STATE));
        return FALSE;
    }

    if (Enable)
        result = CM_Enable_DevInst(deviceInstanceHandle, 0); // CM_DISABLE_PERSIST
    else
        result = CM_Disable_DevInst(deviceInstanceHandle, 0); // CM_DISABLE_PERSIST

    if (result != CR_SUCCESS)
    {
        PhShowStatus(ParentWindow, L"Failed to change the device state.", 0, CM_MapCrToWin32Err(result, ERROR_INVALID_HANDLE_STATE));
        return FALSE;
    }

    return TRUE;
}

BOOLEAN HardwareDeviceRestart(
    _In_ HWND ParentWindow,
    _In_ PPH_STRING DeviceInstance
    )
{
    CONFIGRET result;
    DEVINST deviceInstanceHandle;

    result = CM_Locate_DevNode(
        &deviceInstanceHandle,
        DeviceInstance->Buffer,
        CM_LOCATE_DEVNODE_PHANTOM
        );

    if (result != CR_SUCCESS)
    {
        PhShowStatus(ParentWindow, L"Failed to restart the device.", 0, CM_MapCrToWin32Err(result, ERROR_UNKNOWN_PROPERTY));
        return FALSE;
    }

    result = CM_Query_And_Remove_SubTree(
        deviceInstanceHandle,
        NULL,
        NULL,
        0,
        CM_REMOVE_NO_RESTART
        );

    if (result != CR_SUCCESS)
    {
        PhShowStatus(ParentWindow, L"Failed to restart the device.", 0, CM_MapCrToWin32Err(result, ERROR_UNKNOWN_PROPERTY));
        return FALSE;
    }

    result = CM_Setup_DevInst(
        deviceInstanceHandle,
        CM_SETUP_DEVNODE_READY
        );

    if (result != CR_SUCCESS)
    {
        PhShowStatus(ParentWindow, L"Failed to restart the device.", 0, CM_MapCrToWin32Err(result, ERROR_UNKNOWN_PROPERTY));
        return FALSE;
    }

    return TRUE;
}

BOOLEAN HardwareDeviceUninstall(
    _In_ HWND ParentWindow,
    _In_ PPH_STRING DeviceInstance
    )
{
    CONFIGRET result;
    DEVINST deviceInstanceHandle;

    result = CM_Locate_DevNode(
        &deviceInstanceHandle,
        DeviceInstance->Buffer,
        CM_LOCATE_DEVNODE_PHANTOM
        );

    if (result != CR_SUCCESS)
    {
        PhShowStatus(ParentWindow, L"Failed to uninstall the device.", 0, CM_MapCrToWin32Err(result, ERROR_UNKNOWN_PROPERTY));
        return FALSE;
    }

    result = CM_Uninstall_DevInst(deviceInstanceHandle, 0);

    if (result != CR_SUCCESS)
    {
        PhShowStatus(ParentWindow, L"Failed to uninstall the device.", 0, CM_MapCrToWin32Err(result, ERROR_UNKNOWN_PROPERTY));
        return FALSE;
    }

    return TRUE;
}

static NTSTATUS HardwareDeviceGetSecurityDescriptor(
    _In_ PPH_STRING DeviceInstance,
    _Out_ PSECURITY_DESCRIPTOR *SecurityDescriptor
    )
{
    DEVPROPCOMPKEY requestedProperties[] =
    {
        { DEVPKEY_Device_Security, DEVPROP_STORE_SYSTEM, NULL },
    };
    ULONG propertyCount = 0;
    const DEVPROPERTY* properties = NULL;
    const DEVPROPERTY* prop;
    PSECURITY_DESCRIPTOR buffer;

    if (HR_FAILED(PhDevGetObjectProperties(
        DevObjectTypeDevice,
        PhGetString(DeviceInstance),
        DevQueryFlagNone,
        RTL_NUMBER_OF(requestedProperties),
        requestedProperties,
        &propertyCount,
        &properties
        )))
    {
        return STATUS_UNSUCCESSFUL;
    }

    prop = PhDevFindProperty(&DEVPKEY_Device_Security, DEVPROP_STORE_SYSTEM, propertyCount, properties);

    if (!prop || prop->Type != DEVPROP_TYPE_SECURITY_DESCRIPTOR || !prop->Buffer || prop->BufferSize == 0)
    {
        PhDevFreeObjectProperties(propertyCount, properties);
        return STATUS_UNSUCCESSFUL;
    }

    // Copy out so the caller owns a PhAllocate-d buffer (matches the prior contract
    // where the SD lived on the process heap and was later freed via PhFree /
    // RtlSetSecurityObject's free-and-replace).
    buffer = PhAllocateCopy(prop->Buffer, prop->BufferSize);

    PhDevFreeObjectProperties(propertyCount, properties);

    *SecurityDescriptor = buffer;
    return STATUS_SUCCESS;
}

_Function_class_(PH_GET_OBJECT_SECURITY)
static NTSTATUS HardwareDeviceGetObjectSecurity(
    _Out_ PSECURITY_DESCRIPTOR *SecurityDescriptor,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _In_opt_ PVOID Context
    )
{
    PPH_STD_OBJECT_SECURITY objectSecurity = Context;
    PPH_STRING deviceInstance = objectSecurity->Context;

    return HardwareDeviceGetSecurityDescriptor(deviceInstance, SecurityDescriptor);
}

_Function_class_(PH_SET_OBJECT_SECURITY)
static NTSTATUS HardwareDeviceSetObjectSecurity(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _In_opt_ PVOID Context
    )
{
    PPH_STD_OBJECT_SECURITY objectSecurity = Context;
    PPH_STRING deviceInstance = objectSecurity->Context;
    DEVINST deviceInstanceHandle;
    PSECURITY_DESCRIPTOR existingSd;
    NTSTATUS status;
    GENERIC_MAPPING genericMapping = { 0 };

    if (CM_Locate_DevNode(
        &deviceInstanceHandle,
        deviceInstance->Buffer,
        CM_LOCATE_DEVNODE_NORMAL
        ) != CR_SUCCESS)
    {
        return STATUS_UNSUCCESSFUL;
    }

    status = HardwareDeviceGetSecurityDescriptor(deviceInstance, &existingSd);

    if (!NT_SUCCESS(status))
        return status;

    // Merge the modified parts into the existing SD. RtlSetSecurityObject frees
    // the old buffer (allocated via PhAllocate = RtlAllocateHeap on ProcessHeap)
    // and replaces *existingSd with a new heap-allocated self-relative SD.
    status = RtlSetSecurityObject(
        SecurityInformation,
        SecurityDescriptor,
        &existingSd,
        &genericMapping,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        CONFIGRET result;

        result = CM_Set_DevNode_Property(
            deviceInstanceHandle,
            &DEVPKEY_Device_Security,
            DEVPROP_TYPE_BINARY,
            (PBYTE)existingSd,
            RtlLengthSecurityDescriptor(existingSd),
            0
            );

        RtlFreeHeap(RtlProcessHeap(), 0, existingSd);

        if (result != CR_SUCCESS)
            status = STATUS_UNSUCCESSFUL;
    }
    else
    {
        PhFree(existingSd);
    }

    return status;
}

_Function_class_(PH_CLOSE_OBJECT)
static NTSTATUS HardwareDeviceCloseObjectSecurity(
    _In_opt_ HANDLE Handle,
    _In_ BOOLEAN Release,
    _In_opt_ PVOID Context
    )
{
    if (Release && Context)
        PhDereferenceObject(Context);

    return STATUS_SUCCESS;
}

_Success_(return)
BOOLEAN HardwareDeviceShowSecurity(
    _In_ HWND ParentWindow,
    _In_ PPH_STRING DeviceInstance
    )
{
    PhReferenceObject(DeviceInstance);

    PhEditSecurityEx(
        ParentWindow,
        PhGetString(DeviceInstance),
        L"Device",
        NULL,
        HardwareDeviceCloseObjectSecurity,
        HardwareDeviceGetObjectSecurity,
        HardwareDeviceSetObjectSecurity,
        DeviceInstance
        );

    return TRUE;
}

BOOLEAN HardwareDeviceShowProperties(
    _In_ HWND WindowHandle,
    _In_ PPH_STRING DeviceInstance
    )
{
    PVOID devMgrHandle;

    // https://msdn.microsoft.com/en-us/library/ff548181.aspx
    //VOID (WINAPI* DeviceProperties_RunDLL_I)( // No resources tab (dmex)
    //    _In_ HWND hwndStub,
    //    _In_ HINSTANCE hAppInstance,
    //    _In_ PWSTR lpCmdLine,
    //    _In_ INT nCmdShow
    //    );

    INT_PTR (WINAPI* DevicePropertiesW)( // Includes resources tab (dmex)
        _In_opt_ HWND ParentWindow,
        _In_opt_ PCWSTR MachineName,
        _In_opt_ PCWSTR DeviceID,
        _In_ BOOL ShowDeviceManager
        );

    //PhShellExecuteEx(
    //    GetParent(WindowHandle),
    //    L"DeviceProperties.exe", // auto-elevated (dmex)
    //    PhGetString(DeviceInstance),
    //    NULL,
    //    SW_SHOWDEFAULT,
    //    0,
    //    0,
    //    NULL
    //    );

    if (devMgrHandle = PhLoadLibrary(L"devmgr.dll"))
    {
        if (DevicePropertiesW = PhGetProcedureAddress(devMgrHandle, "DevicePropertiesW", 0))
        {
            DevicePropertiesW(GetParent(WindowHandle), NULL, PhGetString(DeviceInstance), FALSE);
        }

        //if (DeviceProperties_RunDLL_I = PhGetProcedureAddress(devMgrHandle, "DeviceProperties_RunDLLW", 0))
        //{
        //    PH_FORMAT format[2];
        //    WCHAR formatBuffer[512];
        //
        //    // /DeviceID %s
        //    PhInitFormatS(&format[0], L"/DeviceID ");
        //    PhInitFormatSR(&format[1], DeviceInstance->sr);
        //
        //    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        //    {
        //        // This will sometimes re-throw an RPC error while debugging and can safely be ignored. (dmex)
        //        DeviceProperties_RunDLL_I(
        //            GetParent(WindowHandle),
        //            NULL,
        //            formatBuffer,
        //            0
        //            );
        //    }
        //    else
        //    {
        //        // This will sometimes re-throw an RPC error while debugging and can safely be ignored. (dmex)
        //        DeviceProperties_RunDLL_I(
        //            GetParent(WindowHandle),
        //            NULL,
        //            PhaFormatString(L"/DeviceID %s", DeviceInstance->Buffer)->Buffer,
        //            0
        //            );
        //    }
        //}

        PhFreeLibrary(devMgrHandle);
    }

    return FALSE;
}

BOOLEAN HardwareDeviceOpenKey(
    _In_ HWND ParentWindow,
    _In_ PPH_STRING DeviceInstance,
    _In_ ULONG KeyIndex
    )
{
    ULONG keyFlags;
    HANDLE keyHandle;

    switch (KeyIndex)
    {
    case 4:
    default:
        keyFlags = PH_DEVKEY_HARDWARE;
        break;
    case 5:
        keyFlags = PH_DEVKEY_SOFTWARE;
        break;
    case 6:
        keyFlags = PH_DEVKEY_USER;
        break;
    case 7:
        keyFlags = PH_DEVKEY_CONFIG;
        break;
    }

    if (NT_SUCCESS(PhDevOpenObjectKey(
        DeviceInstance,
        KEY_READ,
        keyFlags,
        &keyHandle
        )))
    {
        PPH_STRING bestObjectName = NULL;

        PhGetHandleInformation(
            NtCurrentProcess(),
            keyHandle,
            ULONG_MAX,
            NULL,
            NULL,
            NULL,
            &bestObjectName
            );

        if (bestObjectName)
        {
            PhMoveReference(&bestObjectName, PhFormatNativeKeyName(bestObjectName));
            PhShellOpenKey2(ParentWindow, bestObjectName);
            PhDereferenceObject(bestObjectName);
        }

        NtClose(keyHandle);
    }

    return TRUE;
}

VOID ShowDeviceMenu(
    _In_ HWND ParentWindow,
    _In_ PPH_STRING DeviceInstance
    )
{
    POINT cursorPos;
    PPH_EMENU menu;
    PPH_EMENU subMenu;
    PPH_EMENU_ITEM selectedItem;

    if (!PhGetMessagePos(&cursorPos))
        return;

    menu = PhCreateEMenu();
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 0, L"Enable", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 1, L"Disable", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 2, L"Restart", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 3, L"Uninstall", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, ID_DEVICE_SEARCH_ONLINE, L"Search &online\bCtrl+M", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, ID_DEVICE_SEARCH_DRIVER_UPDATE, L"Search driver update", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    subMenu = PhCreateEMenuItem(0, 0, L"Open key", NULL, NULL);
    PhInsertEMenuItem(subMenu, PhCreateEMenuItem(0, HW_KEY_INDEX_HARDWARE, L"Hardware", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(subMenu, PhCreateEMenuItem(0, HW_KEY_INDEX_SOFTWARE, L"Software", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(subMenu, PhCreateEMenuItem(0, HW_KEY_INDEX_USER, L"User", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(subMenu, PhCreateEMenuItem(0, HW_KEY_INDEX_CONFIG, L"Config", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, subMenu, ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, ID_DEVICE_SECURITY, L"Secu&rity", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 10, L"Properties", NULL, NULL), ULONG_MAX);

    selectedItem = PhShowEMenu(
        menu,
        ParentWindow,
        PH_EMENU_SHOW_LEFTRIGHT,
        PH_ALIGN_LEFT | PH_ALIGN_TOP,
        cursorPos.x,
        cursorPos.y
        );

    if (selectedItem && selectedItem->Id != ULONG_MAX)
    {
        switch (selectedItem->Id)
        {
        case 0:
        case 1:
            HardwareDeviceEnableDisable(ParentWindow, DeviceInstance, selectedItem->Id == 0);
            break;
        case 2:
            HardwareDeviceRestart(ParentWindow, DeviceInstance);
            break;
        case 3:
            {
                if (HardwareDeviceUninstall(ParentWindow, DeviceInstance))
                {
                    NOTHING;
                }
            }
            break;
        case ID_DEVICE_SEARCH_ONLINE:
        case ID_DEVICE_SEARCH_DRIVER_UPDATE:
            {
                PPH_DEVICE_TREE deviceTree;
                PPH_DEVICE_ITEM deviceItem;

                if (deviceTree = PhReferenceDeviceTree())
                {
                    if (deviceItem = PhLookupDeviceItem(deviceTree, &DeviceInstance->sr))
                    {
                        PPH_DEVICE_PROPERTY hardwareIds = PhGetDeviceProperty(deviceItem, PhDevicePropertyHardwareIds);
                        PPH_STRING searchId = NULL;

                        if (hardwareIds->Valid && hardwareIds->StringList && hardwareIds->StringList->Count > 0)
                            searchId = hardwareIds->StringList->Items[0];
                        else
                            searchId = deviceItem->InstanceId;

                        if (searchId)
                        {
                            if (selectedItem->Id == ID_DEVICE_SEARCH_ONLINE)
                            {
                                PhSearchOnlineString(ParentWindow, searchId->Buffer);
                            }
                            else
                            {
                                PPH_STRING encodedId = PhpEncodeDeviceQuery(searchId);
                                PPH_STRING url = PhFormatString(L"https://www.catalog.update.microsoft.com/search.aspx?q=%s", encodedId->Buffer);
                                PhShellExecute(ParentWindow, url->Buffer, NULL);
                                PhDereferenceObject(url);
                                PhDereferenceObject(encodedId);
                            }
                        }
                    }
                    PhDereferenceObject(deviceTree);
                }
            }
            break;
        case HW_KEY_INDEX_HARDWARE:
        case HW_KEY_INDEX_SOFTWARE:
        case HW_KEY_INDEX_USER:
        case HW_KEY_INDEX_CONFIG:
            HardwareDeviceOpenKey(ParentWindow, DeviceInstance, selectedItem->Id);
            break;
        case ID_DEVICE_SECURITY:
            HardwareDeviceShowSecurity(ParentWindow, DeviceInstance);
            break;
        case 10:
            HardwareDeviceShowProperties(ParentWindow, DeviceInstance);
            break;
        }
    }

    PhDestroyEMenu(menu);
}

PPH_STRING PhpEncodeDeviceQuery(
    _In_ PPH_STRING String
    )
{
    PH_STRING_BUILDER sb;

    PhInitializeStringBuilder(&sb, String->Length / sizeof(WCHAR) + 16);

    for (SIZE_T i = 0; i < String->Length / sizeof(WCHAR); i++)
    {
        WCHAR c = String->Buffer[i];

        if (c == L'&')
            PhAppendStringBuilder2(&sb, L"%26");
        else if (c == L'\\')
            PhAppendStringBuilder2(&sb, L"%5C");
        else
            PhAppendCharStringBuilder(&sb, c);
    }

    return PhFinalStringBuilderString(&sb);
}

LOGICAL DllMain(
    _In_ HINSTANCE Instance,
    _In_ ULONG Reason,
    _Reserved_ PVOID Reserved
    )
{
    switch (Reason)
    {
    case DLL_PROCESS_ATTACH:
        {
            PPH_PLUGIN_INFORMATION info;
            PH_SETTING_CREATE settings[] =
            {
                { IntegerSettingType, SETTING_NAME_ENABLE_NDIS, L"1" },
                { StringSettingType, SETTING_NAME_INTERFACE_LIST, L"" },
                { IntegerPairSettingType, SETTING_NAME_NETWORK_POSITION, L"0,0" },
                { ScalableIntegerPairSettingType, SETTING_NAME_NETWORK_SIZE, L"@96|309,265" },
                { StringSettingType, SETTING_NAME_NETWORK_COLUMNS, L"" },
                { StringSettingType, SETTING_NAME_NETWORK_SORTCOLUMN, L"" },
                { StringSettingType, SETTING_NAME_DISK_LIST, L"" },
                { IntegerPairSettingType, SETTING_NAME_DISK_POSITION, L"0,0" },
                { ScalableIntegerPairSettingType, SETTING_NAME_DISK_SIZE, L"@96|309,265" },
                { StringSettingType, SETTING_NAME_DISK_COUNTERS_COLUMNS, L"" },
                { StringSettingType, SETTING_NAME_SMART_COUNTERS_COLUMNS, L"" },
                { StringSettingType, SETTING_NAME_RAPL_LIST, L"" },
                { StringSettingType, SETTING_NAME_GRAPHICS_LIST, L"" },
                { IntegerPairSettingType, SETTING_NAME_GRAPHICS_DETAILS_WINDOW_POSITION, L"0,0" },
                { ScalableIntegerPairSettingType, SETTING_NAME_GRAPHICS_DETAILS_WINDOW_SIZE, L"@96|850,490" },
                { IntegerPairSettingType, SETTING_NAME_GRAPHICS_NODES_WINDOW_POSITION, L"0,0" },
                { ScalableIntegerPairSettingType, SETTING_NAME_GRAPHICS_NODES_WINDOW_SIZE, L"@96|850,490" },
                { IntegerSettingType, SETTING_NAME_GRAPHICS_UNIQUE_INDICES, L"1" },
                { IntegerSettingType, SETTING_NAME_DEVICE_TREE_AUTO_REFRESH, L"1" },
                { IntegerSettingType, SETTING_NAME_DEVICE_TREE_SHOW_DISCONNECTED, L"0" },
                { IntegerSettingType, SETTING_NAME_DEVICE_TREE_HIGHLIGHT_UPPER_FILTERED, L"0" },
                { IntegerSettingType, SETTING_NAME_DEVICE_TREE_HIGHLIGHT_LOWER_FILTERED, L"0" },
                { IntegerPairSettingType, SETTING_NAME_DEVICE_TREE_SORT, L"0,0" },
                { StringSettingType, SETTING_NAME_DEVICE_TREE_COLUMNS, L"" },
                { IntegerSettingType, SETTING_NAME_DEVICE_PROBLEM_COLOR, L"283cff" },
                { IntegerSettingType, SETTING_NAME_DEVICE_DISABLED_COLOR, L"000000" },
                { IntegerSettingType, SETTING_NAME_DEVICE_DISCONNECTED_COLOR, L"6d6d6d" },
                { IntegerSettingType, SETTING_NAME_DEVICE_HIGHLIGHT_COLOR, L"00aaff" },
                { IntegerSettingType, SETTING_NAME_DEVICE_PHYSICAL_COLOR, L"aaddff" },
                { IntegerSettingType, SETTING_NAME_DEVICE_INTERFACE_COLOR, L"ffccaa" },
                { IntegerSettingType, SETTING_NAME_DEVICE_DISABLED_INTERFACE_COLOR, L"886644" },
                { IntegerSettingType, SETTING_NAME_DEVICE_SORT_CHILDREN_BY_NAME, L"1" },
                { IntegerSettingType, SETTING_NAME_DEVICE_SHOW_ROOT, L"0" },
                { IntegerSettingType, SETTING_NAME_DEVICE_SHOW_SOFTWARE_COMPONENTS, L"1" },
                { IntegerSettingType, SETTING_NAME_DEVICE_SHOW_DEVICE_INTERFACES, L"0" },
                { IntegerSettingType, SETTING_NAME_DEVICE_SHOW_DISABLED_DEVICE_INTERFACES, L"0" },
                { IntegerPairSettingType, SETTING_NAME_DEVICE_PROPERTIES_POSITION, L"0,0" },
                { ScalableIntegerPairSettingType, SETTING_NAME_DEVICE_PROPERTIES_SIZE, L"@96|300,200" },
                { StringSettingType, SETTING_NAME_DEVICE_GENERAL_COLUMNS, L"" },
                { StringSettingType, SETTING_NAME_DEVICE_PROPERTIES_COLUMNS, L"" },
                { StringSettingType, SETTING_NAME_DEVICE_INTERFACES_COLUMNS, L"" },
                { IntegerSettingType, SETTING_NAME_DEVICE_ARRIVED_COLOR, L"00ff7f" },
                { IntegerSettingType, SETTING_NAME_DEVICE_HIGHLIGHTING_DURATION, L"bb8" }, // 3000ms
                { IntegerSettingType, SETTING_NAME_DEVICE_SORT_CHILD_DEVICES, L"0" },
                { IntegerSettingType, SETTING_NAME_DEVICE_SORT_ROOT_DEVICES, L"0" },
                { IntegerSettingType, SETTING_NAME_MOTHERBOARD_ENABLED, L"1" },
            };

            WPP_INIT_TRACING(PLUGIN_NAME);

            PluginInstance = PhRegisterPlugin(PLUGIN_NAME, Instance, &info);

            if (!PluginInstance)
                return FALSE;

            info->DisplayName = L"Hardware Devices";
            info->Description = L"Plugin for monitoring hardware devices like Disk drives and Network adapters via the System Information window.";

            PhRegisterCallback(
                PhGetPluginCallback(PluginInstance, PluginCallbackLoad),
                LoadCallback,
                NULL,
                &PluginLoadCallbackRegistration
                );
            PhRegisterCallback(
                PhGetPluginCallback(PluginInstance, PluginCallbackUnload),
                UnloadCallback,
                NULL,
                &PluginUnloadCallbackRegistration
                );
            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackOptionsWindowInitializing),
                ShowOptionsCallback,
                NULL,
                &PluginShowOptionsCallbackRegistration
                );
            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackMainWindowShowing),
                MainWindowShowingCallback,
                NULL,
                &MainWindowShowingCallbackRegistration
                );

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
                ProcessesUpdatedCallback,
                NULL,
                &ProcessesUpdatedCallbackRegistration
                );

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackSystemInformationInitializing),
                SystemInformationInitializingCallback,
                NULL,
                &SystemInformationInitializingCallbackRegistration
                );

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackSettingsUpdated),
                SettingsUpdatedCallback,
                NULL,
                &SettingsUpdatedCallbackRegistration
                );

            PhAddSettings(settings, RTL_NUMBER_OF(settings));
        }
        break;
    }

    return TRUE;
}

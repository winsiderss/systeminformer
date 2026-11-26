/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2011-2016
 *     dmex    2017-2026
 *
 */

#include <phapp.h>
#include <sysinfo.h>
#include <graphstyles.h>
#include <phsettings.h>

#include <shellapi.h>

#include <mainwnd.h>
#include <phplug.h>
#include <procprv.h>
#include <settings.h>
#include <appresolver.h>
#include <hwprv.h>

#include <mainwndp.h>
#include <notifico.h>
#include <notificop.h>
#include <notiftoast.h>
#include <ntstrsafe.h>

BOOLEAN PhNfMiniInfoEnabled = FALSE;
BOOLEAN PhNfMiniInfoPinned = FALSE;
BOOLEAN PhNfTransparencyEnabled = FALSE;
BOOLEAN PhNfPersistTrayIconPositionEnabled = FALSE;
PPH_LIST PhTrayIconItemList = NULL;

PH_NF_POINTERS PhNfpPointers;
PH_CALLBACK_REGISTRATION PhNfpProcessesUpdatedRegistration;
PH_NF_BITMAP PhNfpDefaultBitmapContext = { 0 };
PH_NF_BITMAP PhNfpBlackBitmapContext = { 0 };
HBITMAP PhNfpBlackBitmap = NULL;
HICON PhNfpBlackIcon = NULL;
HICON PhNfAppTrayIcon = NULL;
HFONT PhNfTrayIconFont = NULL;
GUID PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_MAXIMUM];

static POINT IconClickLocation;
static PH_NF_MSG_SHOWMINIINFOSECTION_DATA IconClickShowMiniInfoSectionData;
static BOOLEAN IconClickUpDueToDown = FALSE;
static BOOLEAN IconDisableHover = FALSE;
static HANDLE PhpTrayIconThreadHandle = NULL;
static HANDLE PhpTrayIconEventHandle = NULL;
#ifdef PH_NF_ENABLE_WORKQUEUE
static SLIST_HEADER PhpTrayIconWorkQueueListHead;
#endif
static PPH_NF_ICON PopupRegisteredIcon = NULL; // Win11 workaround (dmex)

VOID PhNfLoadStage1(
    VOID
    )
{
    PhTrayIconItemList = PhCreateList(20);

    PhNfpPointers.BeginBitmap = PhNfpBeginBitmap;
#ifdef PH_NF_ENABLE_WORKQUEUE
    PhInitializeSListHead(&PhpTrayIconWorkQueueListHead);
#endif
}

VOID PhNfLoadSettings(
    VOID
    )
{
    PPH_STRING settingsString;
    PH_STRINGREF remaining;

    settingsString = PhGetStringSetting(SETTING_ICON_SETTINGS);

    if (PhIsNullOrEmptyString(settingsString))
        return;

    remaining = PhGetStringRef(settingsString);

    while (remaining.Length != 0)
    {
        PH_STRINGREF idPart;
        PH_STRINGREF flagsPart;
        PH_STRINGREF pluginNamePart;
        ULONG64 idInteger;
        ULONG64 flagsInteger;

        PhSplitStringRefAtChar(&remaining, L'|', &idPart, &remaining);
        PhSplitStringRefAtChar(&remaining, L'|', &flagsPart, &remaining);
        PhSplitStringRefAtChar(&remaining, L'|', &pluginNamePart, &remaining);

        if (!PhStringToUInt64(&idPart, 10, &idInteger))
            break;
        if (!PhStringToUInt64(&flagsPart, 10, &flagsInteger))
            break;

        if (flagsInteger)
        {
            PPH_NF_ICON icon;

            if (pluginNamePart.Length)
            {
                if (icon = PhNfFindIcon(&pluginNamePart, (ULONG)idInteger))
                {
                    RtlInterlockedSetBits(&icon->Flags, PH_NF_ICON_ENABLED);
                }
            }
            else
            {
                if (icon = PhNfGetIconById((ULONG)idInteger))
                {
                    RtlInterlockedSetBits(&icon->Flags, PH_NF_ICON_ENABLED);
                }
            }
        }
    }

    PhDereferenceObject(settingsString);
}

VOID PhNfSaveSettings(
    VOID
    )
{
    PPH_STRING settingsString;
    PH_STRING_BUILDER iconListBuilder;

    PhInitializeStringBuilder(&iconListBuilder, 200);

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
        {
            PH_FORMAT format[6];
            SIZE_T returnLength;
            WCHAR buffer[PH_INT64_STR_LEN_1];

            // %lu|%lu|%s|
            PhInitFormatU(&format[0], icon->SubId);
            PhInitFormatC(&format[1], L'|');
            PhInitFormatU(&format[2], TRUE);
            PhInitFormatC(&format[3], L'|');
            if (icon->Plugin)
                PhInitFormatSR(&format[4], icon->Plugin->Name);
            else
                PhInitFormatS(&format[4], L"");
            PhInitFormatC(&format[5], L'|');

            if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), buffer, sizeof(buffer), &returnLength))
            {
                PhAppendStringBuilderEx(&iconListBuilder, buffer, returnLength - sizeof(UNICODE_NULL));
            }
            else
            {
                PhAppendFormatStringBuilder(
                    &iconListBuilder,
                    L"%lu|%lu|%s|",
                    icon->SubId,
                    TRUE,
                    icon->Plugin ? PhGetStringRefZ(&icon->Plugin->Name) : L""
                    );
            }
        }
    }

    if (iconListBuilder.String->Length != 0)
        PhRemoveEndStringBuilder(&iconListBuilder, 1);

    settingsString = PhFinalStringBuilderString(&iconListBuilder);
    PhSetStringSetting2(SETTING_ICON_SETTINGS, &settingsString->sr);
    PhDereferenceObject(settingsString);
}

static VOID PhNfpSaveGuids(
    VOID
    )
{
    PH_STRING_BUILDER iconListBuilder;
    PPH_STRING iconGuid;
    PPH_STRING settingsString;

    PhInitializeStringBuilder(&iconListBuilder, 100);

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhNfpTrayIconItemGuids); i++)
    {
        if (iconGuid = PhFormatGuid(&PhNfpTrayIconItemGuids[i]))
        {
            PhAppendFormatStringBuilder(
                &iconListBuilder,
                L"%s|",
                iconGuid->Buffer
                );
            PhDereferenceObject(iconGuid);
        }
    }

    if (iconListBuilder.String->Length != 0)
        PhRemoveEndStringBuilder(&iconListBuilder, 1);

    settingsString = PhFinalStringBuilderString(&iconListBuilder);
    PhSetStringSetting2(SETTING_ICON_TRAY_GUIDS, &settingsString->sr);
    PhDereferenceObject(settingsString);
}

VOID PhNfLoadGuids(
    VOID
    )
{
    PPH_STRING settingsString;
    PH_STRINGREF remaining;
    BOOLEAN save = FALSE;

    settingsString = PhGetStringSetting(SETTING_ICON_TRAY_GUIDS);
    remaining = PhGetStringRef(settingsString);

    // Slots that are missing, empty or malformed get a new GUID and the setting is saved again.
    for (ULONG i = 0; i < RTL_NUMBER_OF(PhNfpTrayIconItemGuids); i++)
    {
        PH_STRINGREF guidPart;
        GUID guid;

        PhSplitStringRefAtChar(&remaining, L'|', &guidPart, &remaining);

        if (guidPart.Length != 0 && NT_SUCCESS(PhStringToGuid(&guidPart, &guid)))
        {
            PhNfpTrayIconItemGuids[i] = guid;
        }
        else
        {
            PhGenerateGuid(&PhNfpTrayIconItemGuids[i]);
            save = TRUE;
        }
    }

    if (save)
    {
        PhNfpSaveGuids();
    }

    PhClearReference(&settingsString);
}

VOID PhNfCreateIconThreadDelayed(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    PPH_NF_ICON staticIcon = NULL;
    ULONG iconCount = 0;

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (!BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
            continue;

        if (icon->SubId == PH_TRAY_ICON_ID_PLAIN_ICON)
            staticIcon = icon;

        iconCount++;
    }

    if (iconCount && PhBeginInitOnce(&initOnce))
    {
        if (NT_SUCCESS(PhCreateEvent(
            &PhpTrayIconEventHandle,
            EVENT_ALL_ACCESS,
            SynchronizationEvent,
            !PhGetIntegerSetting(SETTING_ICON_TRAY_LAZY_START_DELAY)
            )))
        {
            // Set the event when the only icon is the static icon. (dmex)
            if (iconCount == 1 && staticIcon)
            {
                NtSetEvent(PhpTrayIconEventHandle, NULL);
            }

            // Use a separate thread so we don't block the main GUI or
            // the provider threads when explorer is not responding. (dmex)
            if (NT_SUCCESS(PhCreateThreadEx(&PhpTrayIconThreadHandle, PhNfpTrayIconUpdateThread, NULL)))
            {
                NtClose(PhpTrayIconThreadHandle);
                PhpTrayIconThreadHandle = NULL;
            }
        }

        PhEndInitOnce(&initOnce);
    }
}

PPH_NF_ICON PhNfRegisterIcon(
    _In_opt_ PPH_PLUGIN Plugin,
    _In_ ULONG Id,
    _In_ PCGUID Guid,
    _In_opt_ PVOID Context,
    _In_ PCWSTR Text,
    _In_ ULONG Flags,
    _In_opt_ PPH_NF_ICON_UPDATE_CALLBACK UpdateCallback,
    _In_opt_ PPH_NF_ICON_MESSAGE_CALLBACK MessageCallback
    )
{
    PPH_NF_ICON icon;

    icon = PhAllocateZero(sizeof(PH_NF_ICON));
    icon->Plugin = Plugin;
    icon->SubId = Id;
    icon->Context = Context;
    icon->Pointers = &PhNfpPointers;
    icon->Text = Text;
    icon->Flags = Flags;
    icon->UpdateCallback = UpdateCallback;
    icon->MessageCallback = MessageCallback;
    icon->TextCache = PhReferenceEmptyString();
    icon->IconId = PhTrayIconItemList->Count + 1; // HACK
    icon->IconGuid = *Guid;

    PhAddItemList(PhTrayIconItemList, icon);

    return icon;
}

_Function_class_(PH_REGISTER_TRAY_ICON)
PPH_NF_ICON PhNfPluginRegisterIcon(
    _In_ PPH_PLUGIN Plugin,
    _In_ ULONG SubId,
    _In_ PCGUID Guid,
    _In_opt_ PVOID Context,
    _In_ PCWSTR Text,
    _In_ ULONG Flags,
    _In_ PPH_NF_ICON_REGISTRATION_DATA RegistrationData
    )
{
    return PhNfRegisterIcon(
        Plugin,
        SubId,
        Guid,
        Context,
        Text,
        Flags,
        RegistrationData->UpdateCallback,
        RegistrationData->MessageCallback
        );
}

VOID PhNfLoadStage2(
    VOID
    )
{
    PPH_NF_ICON icon;
    BOOLEAN hwAvailable;
    ULONG hwIconFlags;

    PhNfMiniInfoEnabled = !!PhGetIntegerSetting(SETTING_MINI_INFO_WINDOW_ENABLED);
    PhNfTransparencyEnabled = !!PhGetIntegerSetting(SETTING_ICON_TRANSPARENCY_ENABLED);
    PhNfPersistTrayIconPositionEnabled = !!PhGetIntegerSetting(SETTING_ICON_TRAY_PERSIST_GUID_ENABLED);

    if (PhNfPersistTrayIconPositionEnabled)
    {
        PhNfLoadGuids();
    }

    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_CPU_USAGE, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_CPU_USAGE], NULL, L"CPU &usage", 0, PhNfpCpuUsageIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_CPU_HISTORY, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_CPU_HISTORY], NULL, L"CPU &history", 0, PhNfpCpuHistoryIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_IO_HISTORY, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_IO_HISTORY], NULL, L"&I/O history", 0, PhNfpIoHistoryIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_COMMIT_HISTORY, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_COMMIT_HISTORY], NULL, L"&Commit charge history", 0, PhNfpCommitHistoryIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_PHYSICAL_HISTORY, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_PHYSICAL_HISTORY], NULL, L"&Physical memory history", 0, PhNfpPhysicalHistoryIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_CPU_TEXT, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_CPU_TEXT], NULL, L"CPU usage (text)", 0, PhNfpCpuUsageTextIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_IO_TEXT, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_IO_TEXT], NULL, L"IO usage (text)", 0, PhNfpIoUsageTextIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_COMMIT_TEXT, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_COMMIT_TEXT], NULL, L"Commit usage (text)", 0, PhNfpCommitTextIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_PHYSICAL_TEXT, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_PHYSICAL_TEXT], NULL, L"Physical usage (text)", 0, PhNfpPhysicalUsageTextIconUpdateCallback, NULL);
    PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_PLAIN_ICON, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_PLAIN_ICON], NULL, L"System Informer icon (static)", 0, PhNfpPlainIconUpdateCallback, NULL);

    if (PhPluginsEnabled)
    {
        PH_TRAY_ICON_POINTERS pointers;

        pointers.RegisterTrayIcon = (PPH_REGISTER_TRAY_ICON)PhNfPluginRegisterIcon;

        PhInvokeCallback(PhGetGeneralCallback(GeneralCallbackTrayIconsInitializing), &pointers);
    }

    // Registered after the plugin icons, which take their IconId from the registration count.
    hwAvailable = PhHwSensorsEnabled() || PhHwSensorsAvailable();
    hwIconFlags = hwAvailable ? 0 : PH_NF_ICON_UNAVAILABLE;
    icon = PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_CPU_TEMPERATURE_HISTORY, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_CPU_TEMPERATURE_HISTORY], NULL, L"CPU &temperature history", hwIconFlags, PhNfpCpuTemperatureHistoryIconUpdateCallback, NULL);
    icon->IconId = PH_TRAY_ICON_UID_FIXED_BASE + PH_TRAY_ICON_ID_CPU_TEMPERATURE_HISTORY;
    icon = PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_CPU_TEMPERATURE_TEXT, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_CPU_TEMPERATURE_TEXT], NULL, L"CPU temperature (text)", hwIconFlags, PhNfpCpuTemperatureTextIconUpdateCallback, NULL);
    icon->IconId = PH_TRAY_ICON_UID_FIXED_BASE + PH_TRAY_ICON_ID_CPU_TEMPERATURE_TEXT;
    icon = PhNfRegisterIcon(NULL, PH_TRAY_ICON_ID_CPU_POWER_TEXT, &PhNfpTrayIconItemGuids[PH_TRAY_ICON_GUID_CPU_POWER_TEXT], NULL, L"CPU power (text)", hwIconFlags, PhNfpCpuPowerTextIconUpdateCallback, NULL);
    icon->IconId = PH_TRAY_ICON_UID_FIXED_BASE + PH_TRAY_ICON_ID_CPU_POWER_TEXT;

    // Load tray icon settings.
    PhNfLoadSettings();

    //for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    //{
    //    PPH_NF_ICON icon = PhTrayIconItemList->Items[i];
    //
    //    if (!BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
    //        continue;
    //
    //    PhNfpAddNotifyIcon(icon);
    //}

    PhNfCreateIconThreadDelayed();

    PhRegisterCallback(
        PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
        PhNfpProcessesUpdatedHandler,
        NULL,
        &PhNfpProcessesUpdatedRegistration
        );
}

VOID PhNfUninitialization(
    VOID
    )
{
#ifdef PH_NF_ENABLE_WORKQUEUE
    //LARGE_INTEGER timeout;

    if (PhpTrayIconEventHandle)
        NtSetEvent(PhpTrayIconEventHandle, NULL);
#endif

    // Remove all icons to prevent them hanging around after we exit.

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (RtlInterlockedClearBits(&icon->Flags, PH_NF_ICON_ENABLED) == PH_NF_ICON_ENABLED)
        {
            PhNfpRemoveNotifyIcon(icon);
        }
    }

//#ifdef PH_NF_ENABLE_WORKQUEUE
//    if (PhpTrayIconThreadHandle)
//    {
//        NtWaitForSingleObject(PhpTrayIconThreadHandle, FALSE, PhTimeoutFromMilliseconds(&timeout, 1000));
//    }
//#endif
}

ULONG PhNfpCountEnabledTrayIcons(
    VOID
    )
{
    ULONG count = 0;

    if (!PhTrayIconItemList)
        return 0;

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (icon && BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
        {
            count++;

            if (count > 1)
                break;
        }
    }

    return count;
}

PCWSTR PhNfpGetMiniInfoInitialSectionName(
    _In_ PPH_NF_ICON Icon,
    _In_opt_ PCWSTR SectionName
    )
{
    if (!SectionName)
        return NULL;

    if (!PhGetIntegerSetting(SETTING_MINI_INFO_SHOW_GRAPHS_DEFAULT))
        return SectionName;

    if (PhNfpCountEnabledTrayIcons() != 1)
        return SectionName;

    if (Icon->Plugin)
        return SectionName;

    switch (Icon->SubId)
    {
    case PH_TRAY_ICON_ID_CPU_HISTORY:
    case PH_TRAY_ICON_ID_CPU_USAGE:
    case PH_TRAY_ICON_ID_CPU_TEXT:
    case PH_TRAY_ICON_ID_PLAIN_ICON:
    case PH_TRAY_ICON_ID_IO_HISTORY:
    case PH_TRAY_ICON_ID_IO_TEXT:
    case PH_TRAY_ICON_ID_COMMIT_HISTORY:
    case PH_TRAY_ICON_ID_COMMIT_TEXT:
    case PH_TRAY_ICON_ID_PHYSICAL_HISTORY:
    case PH_TRAY_ICON_ID_PHYSICAL_TEXT:
    case PH_TRAY_ICON_ID_CPU_TEMPERATURE_HISTORY:
    case PH_TRAY_ICON_ID_CPU_TEMPERATURE_TEXT:
    case PH_TRAY_ICON_ID_CPU_POWER_TEXT:
        return L"Graphs";
    }

    return SectionName;
}

VOID PhNfForwardMessage(
    _In_ HWND WindowHandle,
    _In_ ULONG_PTR WParam,
    _In_ ULONG_PTR LParam
    )
{
    ULONG iconIndex = HIWORD(LParam);
    PPH_NF_ICON registeredIcon = NULL;

    if (iconIndex == 0)
        return;

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (icon->IconId == iconIndex)
        {
            registeredIcon = icon;
            break;
        }
    }

    if (!registeredIcon)
        return;

    if (registeredIcon->MessageCallback)
    {
        if (registeredIcon->MessageCallback(
            registeredIcon,
            WParam,
            LParam,
            registeredIcon->Context
            ))
        {
            return;
        }
    }

    switch (LOWORD(LParam))
    {
    case WM_LBUTTONDOWN:
        {
            if (PhGetIntegerSetting(SETTING_ICON_SINGLE_CLICK))
            {
                SystemInformer_IconClick();
                PhNfpDisableHover();
            }
            else
            {
                IconClickUpDueToDown = TRUE;
            }
        }
        break;
    case WM_LBUTTONUP:
        {
            if (!PhGetIntegerSetting(SETTING_ICON_SINGLE_CLICK) && PhNfMiniInfoEnabled && IconClickUpDueToDown)
            {
                PH_NF_MSG_SHOWMINIINFOSECTION_DATA showMiniInfoSectionData;

                if (PhNfpGetShowMiniInfoSectionData(registeredIcon, &showMiniInfoSectionData))
                {
                    PhGetCursorPos(&IconClickLocation);

                    if (IconClickShowMiniInfoSectionData.SectionName)
                    {
                        PhFree(IconClickShowMiniInfoSectionData.SectionName);
                        IconClickShowMiniInfoSectionData.SectionName = NULL;
                    }

                    if (showMiniInfoSectionData.SectionName)
                    {
                        IconClickShowMiniInfoSectionData.SectionName = PhDuplicateStringZ(
                            PhNfpGetMiniInfoInitialSectionName(registeredIcon, showMiniInfoSectionData.SectionName)
                            );
                    }

                    PhSetTimer(WindowHandle, TIMER_ICON_CLICK_ACTIVATE, GetDoubleClickTime() + NFP_ICON_CLICK_ACTIVATE_DELAY, PhNfpIconClickActivateTimerProc);
                }
                else
                {
                    PhKillTimer(WindowHandle, TIMER_ICON_CLICK_ACTIVATE);
                }
            }
        }
        break;
    case WM_LBUTTONDBLCLK:
        {
            if (!PhGetIntegerSetting(SETTING_ICON_SINGLE_CLICK))
            {
                if (PhNfMiniInfoEnabled)
                {
                    // We will get another WM_LBUTTONUP message corresponding to the double-click,
                    // and we need to make sure that it doesn't start the activation timer again.
                    PhKillTimer(WindowHandle, TIMER_ICON_CLICK_ACTIVATE);
                    IconClickUpDueToDown = FALSE;
                    PhNfpDisableHover();
                }

                SystemInformer_IconClick();
            }
        }
        break;
    case WM_RBUTTONUP:
    case WM_CONTEXTMENU:
        {
            POINT location;

            if (!PhGetIntegerSetting(SETTING_ICON_SINGLE_CLICK) && PhNfMiniInfoEnabled)
                PhKillTimer(WindowHandle, TIMER_ICON_CLICK_ACTIVATE);

            PhNfpIconDisablePopupHoverWin11Workaround();

            PhPinMiniInformation(MiniInfoIconPinType, -1, 0, 0, NULL, NULL);
            PhGetCursorPos(&location);
            PhShowIconContextMenu(WindowHandle, &location);
        }
        break;
    case NIN_KEYSELECT:
        {
            // HACK: explorer seems to send two NIN_KEYSELECT messages when the user selects the icon and presses ENTER.
            if (GetForegroundWindow() != WindowHandle)
                SystemInformer_IconClick();
        }
        break;
    case NIN_BALLOONUSERCLICK:
        {
            if (!PhGetIntegerSetting(SETTING_ICON_IGNORE_BALLOON_CLICK))
                PhShowDetailsForIconNotification();
        }
        break;
    case NIN_POPUPOPEN:
        {
            if (WindowsVersion >= WINDOWS_11_22H2)
            {
                // NIN_POPUPOPEN is sent when the user hovers the cursor over an icon BUT Windows 11 either blocks the notification
                // or ignores the hover time and displays the popup instantly. We try and workaround the missing hover time by using
                // a timer to delay the popup for 1 second. If we get a NIN_POPUPCLOSE then cancel the timer and the popup.
                // Note: We only workaround the missing hover time not the blocked/missing NIN_POPUPOPEN notifications. If we want to workaround
                // the broken NIN_POPUPOPEN notifications on Win11 the tray icons also send WM_MOUSEMOSE and before NIN_POPUPOPEN existed
                // XP applications would compare the cursor position in a timer callback to show or hide the popup. (dmex)

                PopupRegisteredIcon = registeredIcon;

                PhSetTimer(PhMainWndHandle, TIMER_ICON_POPUPOPEN, NFP_ICON_RESTORE_HOVER_DELAY, PhNfpIconShowPopupHoverTimerProc);
            }
            else
            {
                PH_NF_MSG_SHOWMINIINFOSECTION_DATA showMiniInfoSectionData;
                POINT location;

                if (PhNfMiniInfoEnabled && !IconDisableHover && PhNfpGetShowMiniInfoSectionData(registeredIcon, &showMiniInfoSectionData))
                {
                    PhGetCursorPos(&location);
                    PhPinMiniInformation(MiniInfoIconPinType, 1, 0, PH_MINIINFO_DONT_CHANGE_SECTION_IF_PINNED,
                        PhNfpGetMiniInfoInitialSectionName(registeredIcon, showMiniInfoSectionData.SectionName), &location);
                }
            }
        }
        break;
    case NIN_POPUPCLOSE:
        {
            PhNfpIconDisablePopupHoverWin11Workaround();

            PhPinMiniInformation(MiniInfoIconPinType, -1, 350, 0, NULL, NULL);
        }
        break;
    }
}

VOID PhNfSetVisibleIcon(
    _In_ PPH_NF_ICON Icon,
    _In_ BOOLEAN Visible
    )
{
    if (Visible)
    {
        RtlInterlockedSetBits(&Icon->Flags, PH_NF_ICON_ENABLED);

#ifndef PH_NF_ENABLE_WORKQUEUE
        PhNfpAddNotifyIcon(Icon);
#else
        PPH_NF_WORKQUEUE_DATA data;

        data = PhAllocateZero(sizeof(PH_NF_WORKQUEUE_DATA));
        data->Add = TRUE;
        data->Icon = Icon;

        RtlInterlockedPushEntrySList(&PhpTrayIconWorkQueueListHead, &data->ListEntry);
#endif
    }
    else
    {
        RtlInterlockedClearBits(&Icon->Flags, PH_NF_ICON_ENABLED);

#ifndef PH_NF_ENABLE_WORKQUEUE
        PhNfpRemoveNotifyIcon(Icon);
#else
        PPH_NF_WORKQUEUE_DATA data;

        data = PhAllocateZero(sizeof(PH_NF_WORKQUEUE_DATA));
        data->Delete = TRUE;
        data->Icon = Icon;

        RtlInterlockedPushEntrySList(&PhpTrayIconWorkQueueListHead, &data->ListEntry);
#endif
    }
#ifdef PH_NF_ENABLE_WORKQUEUE
    PhNfCreateIconThreadDelayed();

    if (PhpTrayIconEventHandle)
        NtSetEvent(PhpTrayIconEventHandle, NULL);
#endif
}

_Function_class_(PH_TOAST_CALLBACK)
VOID NTAPI PhpToastCallback(
    _In_ HRESULT Result,
    _In_ PH_TOAST_REASON Reason,
    _In_ PVOID Context
    )
{
    if (Reason == PhToastReasonActivated)
        PhShowDetailsForIconNotification();
}

HRESULT PhpShowToastNotification(
    _In_ PPH_STRING Title,
    _In_ PPH_STRING Text,
    _In_ ULONG Timeout,
    _In_opt_ PPH_TOAST_CALLBACK ToastCallback,
    _In_opt_ PVOID Context,
    _In_opt_ BOOLEAN Force
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PPH_STRING iconFileName = NULL;
    PH_STRINGREF iconAppId = PH_STRINGREF_INIT(L"");
    PPH_STRING processAppId = NULL;
    HRESULT result;
    PPH_STRING toastXml;
    PH_FORMAT format[7];

    if (!Force && !PhGetIntegerSetting(SETTING_TOAST_NOTIFY_ENABLED))
        return E_FAIL;

    if (PhBeginInitOnce(&initOnce))
    {
        iconFileName = PhGetApplicationDirectoryFileNameZ(L"Resources\\icon.png", FALSE);

        if (!PhDoesFileExistWin32(PhGetString(iconFileName)))
            PhClearReference(&iconFileName);


        PhEndInitOnce(&initOnce);
    }

    if (!iconFileName)
        return E_FAIL;

    if (HR_SUCCESS(PhAppResolverGetAppIdForProcess(NtCurrentProcessId(), &processAppId)))
        iconAppId = processAppId->sr;
    else
    {
        if (HR_SUCCESS(PhAppResolverGetAppIdForWindow(PhMainWndHandle, &processAppId)))
            iconAppId = processAppId->sr;
        else
        {
            PhInitializeStringRefLongHint(&iconAppId, PhApplicationName);
        }
    }

    result = PhInitializeToastRuntime();
    if (HR_FAILED(result))
        return result;

    //toastXml = PhFormatString(
    //    L"<toast>\r\n"
    //    L"    <visual>\r\n"
    //    L"       <binding template=\"ToastImageAndText02\">\r\n"
    //    L"            <image id=\"1\" src=\"%s\" alt=\"red graphic\"/>\r\n"
    //    L"            <text id=\"1\">%ls</text>\r\n"
    //    L"            <text id=\"2\">%ls</text>\r\n"
    //    L"        </binding>\r\n"
    //    L"    </visual>\r\n"
    //    L"</toast>",
    //    PhGetString(iconFileName),
    //    Title,
    //    Text
    //    );

    PhInitFormatS(&format[0], L"<toast><visual><binding template=\"ToastImageAndText02\"><image id=\"1\" src=\"");
    PhInitFormatSR(&format[1], iconFileName->sr);
    PhInitFormatS(&format[2], L"\" alt=\"red graphic\"/><text id=\"1\">");
    PhInitFormatSR(&format[3], Title->sr);
    PhInitFormatS(&format[4], L"</text><text id=\"2\">");
    PhInitFormatSR(&format[5], Text->sr);
    PhInitFormatS(&format[6], L"</text></binding></visual></toast>");
    toastXml = PhFormat(format, RTL_NUMBER_OF(format), 0);

    result = PhShowToastStringRef(
        &iconAppId,
        &toastXml->sr,
        Timeout * 1000,
        ToastCallback,
        Context
        );

    PhClearReference(&toastXml);
    PhClearReference(&processAppId);

    return result;
}

BOOLEAN PhNfpShowBalloonTip(
    _In_ PCWSTR Title,
    _In_ PCWSTR Text,
    _In_ ULONG Timeout
    )
{
    NOTIFYICONDATA notifyIcon;
    PPH_NF_ICON registeredIcon = NULL;

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (!BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
            continue;

        registeredIcon = icon;
        break;
    }

    if (!registeredIcon)
        return FALSE;

    memset(&notifyIcon, 0, sizeof(NOTIFYICONDATA));
    notifyIcon.cbSize = sizeof(NOTIFYICONDATA);
    notifyIcon.uFlags = NIF_INFO;
    notifyIcon.hWnd = PhMainWndHandle;
    notifyIcon.uID = registeredIcon->IconId;

    if (PhNfPersistTrayIconPositionEnabled)
    {
        SetFlag(notifyIcon.uFlags, NIF_GUID);
        notifyIcon.guidItem = registeredIcon->IconGuid;
    }

    RtlStringCchCopy(notifyIcon.szInfoTitle, RTL_NUMBER_OF(notifyIcon.szInfoTitle), Title);
    RtlStringCchCopy(notifyIcon.szInfo, RTL_NUMBER_OF(notifyIcon.szInfo), Text);
    notifyIcon.uTimeout = Timeout;

    if (PhGetIntegerSetting(SETTING_ICON_BALLOON_SHOW_ICON) || WindowsVersion < WINDOWS_11)
        SetFlag(notifyIcon.dwInfoFlags, NIIF_INFO);
    if (PhGetIntegerSetting(SETTING_ICON_BALLOON_MUTE_SOUND))
        SetFlag(notifyIcon.dwInfoFlags, NIIF_NOSOUND);

    PhShellNotifyIcon(NIM_MODIFY, &notifyIcon);

    return TRUE;
}

BOOLEAN PhNfShowBalloonTip(
    _In_ PCWSTR Title,
    _In_ PCWSTR Text,
    _In_ ULONG Timeout
    )
{
    if (!PhNfIconsEnabled())
    {
        return FALSE;
    }

#ifndef PH_NF_ENABLE_WORKQUEUE
    return PhNfpShowBalloonTip(Title, Text, Timeout);
#else
    PPH_NF_WORKQUEUE_DATA data;

    data = PhAllocateZero(sizeof(PH_NF_WORKQUEUE_DATA));
    data->ShowBalloon = TRUE;
    data->BalloonTitle = Title ? PhCreateString(Title) : NULL;
    data->BalloonText = Text ? PhCreateString(Text) : NULL;
    data->BalloonTimeout = Timeout;

    RtlInterlockedPushEntrySList(&PhpTrayIconWorkQueueListHead, &data->ListEntry);
#endif
    return TRUE;
}

HRESULT PhNfShowBalloonTipEx(
    _In_ PCWSTR Title,
    _In_ PCWSTR Text,
    _In_ ULONG Timeout,
    _In_opt_ PPH_TOAST_CALLBACK ToastCallback,
    _In_opt_ PVOID Context
    )
{
    PPH_STRING BalloonTitle;
    PPH_STRING BalloonText;

    BalloonTitle = Title ? PhCreateString(Title) : NULL;
    BalloonText = Text ? PhCreateString(Text) : NULL;

    return PhpShowToastNotification(
        BalloonTitle,
        BalloonText,
        Timeout,
        ToastCallback,
        Context,
        TRUE
        );
}

HICON PhNfBitmapToIcon(
    _In_ HBITMAP Bitmap
    )
{
    HICON iconHandle;
    HBITMAP mask;
    ICONINFO iconInfo;

    // Create a monochrome mask bitmap for the icon.
    {
        BITMAP bitmapInfo;

        memset(&bitmapInfo, 0, sizeof(BITMAP));

        if (GetObject(Bitmap, sizeof(BITMAP), &bitmapInfo) == 0)
            return NULL;

        if (!(mask = CreateBitmap(bitmapInfo.bmWidth, bitmapInfo.bmHeight, 1, 1, NULL)))
            return NULL;
    }

    memset(&iconInfo, 0, sizeof(ICONINFO));
    iconInfo.fIcon = TRUE;
    iconInfo.xHotspot = 0;
    iconInfo.yHotspot = 0;
    iconInfo.hbmMask = mask;
    iconInfo.hbmColor = Bitmap;

    iconHandle = CreateIconIndirect(&iconInfo);
    DeleteBitmap(mask);

    return iconHandle;
}

PPH_NF_ICON PhNfGetIconById(
    _In_ ULONG SubId
    )
{
    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (!icon->Plugin && icon->SubId == SubId)
            return icon;
    }

    return NULL;
}

PPH_NF_ICON PhNfFindIcon(
    _In_ PPH_STRINGREF PluginName,
    _In_ ULONG SubId
    )
{
    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (icon->Plugin)
        {
            if (icon->SubId == SubId &&
                PhEqualStringRef(PluginName, &icon->Plugin->Name, TRUE))
            {
                return icon;
            }
        }
    }

    return NULL;
}

BOOLEAN PhNfIconsEnabled(
    VOID
    )
{
    // Note: We can't check the list because delayed initialization (dmex)
    //BOOLEAN enabled = FALSE;
    //
    //for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    //{
    //    PPH_NF_ICON icon = PhTrayIconItemList->Items[i];
    //
    //    if (BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
    //    {
    //        enabled = TRUE;
    //        break;
    //    }
    //}
    //
    //return enabled;

    PPH_STRING settingsString;

    settingsString = PhGetStringSetting(SETTING_ICON_SETTINGS);

    if (PhIsNullOrEmptyString(settingsString))
    {
        PhClearReference(&settingsString);
        return FALSE;
    }

    PhClearReference(&settingsString);
    return TRUE;
}

VOID PhNfNotifyMiniInfoPinned(
    _In_ BOOLEAN Pinned
    )
{
    if (PhNfMiniInfoPinned != Pinned)
    {
        PhNfMiniInfoPinned = Pinned;

        // Go through every icon and set/clear the NIF_SHOWTIP flag depending on whether the mini info window is
        // pinned. If it's pinned then we want to show normal tooltips, because the section doesn't change
        // automatically when the cursor hovers over an icon.

        for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
        {
            PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

            if (!BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
                continue;

            PhNfpModifyNotifyIcon(icon, NIF_TIP, icon->TextCache, NULL);
        }
    }
}

HICON PhNfGetApplicationIcon(
    _In_opt_ LONG DpiValue
    )
{
    if (DpiValue != 0 && PhNfAppTrayIcon)
    {
        DestroyIcon(PhNfAppTrayIcon);
        PhNfAppTrayIcon = NULL;
    }

    if (!PhNfAppTrayIcon)
    {
        if (DpiValue == 0)
        {
            DpiValue = PhGetTaskbarDpi();
        }

        PhNfAppTrayIcon = PhGetApplicationIcon(FALSE, DpiValue);
    }

    return PhNfAppTrayIcon;
}

HICON PhNfpGetBlackIcon(
    VOID
    )
{
    if (!PhNfpBlackIcon)
    {
        ULONG width;
        ULONG height;
        SIZE_T bitsSize;
        PVOID bits;
        HDC hdc;
        HBITMAP mask;
        HBITMAP oldBitmap;
        ICONINFO iconInfo;

        PhNfpBeginBitmap2(&PhNfpBlackBitmapContext, &width, &height, &PhNfpBlackBitmap, &bits, &hdc, &oldBitmap);

        if (!NT_SUCCESS(RtlSIZETMult(width, height, &bitsSize)))
        {
            SelectBitmap(hdc, oldBitmap);
            return NULL;
        }

        if (!NT_SUCCESS(RtlSIZETMult(bitsSize, sizeof(RGBQUAD), &bitsSize)))
        {
            SelectBitmap(hdc, oldBitmap);
            return NULL;
        }

        memset(bits, PhNfTransparencyEnabled ? 1 : 0, bitsSize);

        // Create a monochrome mask bitmap for the icon.
        if (!(mask = CreateBitmap(width, height, 1, 1, NULL)))
            return NULL;

        iconInfo.fIcon = TRUE;
        iconInfo.xHotspot = 0;
        iconInfo.yHotspot = 0;
        iconInfo.hbmMask = mask;
        iconInfo.hbmColor = PhNfpBlackBitmap;
        PhNfpBlackIcon = CreateIconIndirect(&iconInfo);

        SelectBitmap(hdc, oldBitmap);
        DeleteBitmap(mask);
    }

    return PhNfpBlackIcon;
}

#define COLORREF_TO_BITS(Color) (_byteswap_ulong(Color) >> 8)

VOID PhDrawTrayIconText(
    _In_ HDC hdc,
    _In_ PVOID Bits,
    _Inout_ PPH_GRAPH_DRAW_INFO DrawInfo,
    _In_ PPH_STRINGREF Text
    )
{
    PULONG bits = Bits;
    LONG width = DrawInfo->Width;
    LONG height = DrawInfo->Height;
    LONG numberOfPixels = width * height;
    ULONG flags = DrawInfo->Flags;
    HFONT oldFont = NULL;
    SIZE textSize;
    PH_RECTANGLE boxRectangle;
    PH_RECTANGLE textRectangle;
    PH_GRAPH_STYLE_COLORS colors;
    COLORREF textColor;

    PhGsGetStyleColors(PhGraphSurfaceIcon, &colors);
    textColor = PhGsDeriveIconColor(DrawInfo->TextColor, colors.BackColor, colors.TransparentBack);

    if (colors.BackColor == 0)
    {
        memset(bits, 0, numberOfPixels * sizeof(RGBQUAD));
    }
    else
    {
        PhFillMemoryUlong(bits, COLORREF_TO_BITS(colors.BackColor), numberOfPixels);
    }

    if (DrawInfo->TextFont)
        oldFont = SelectFont(hdc, DrawInfo->TextFont);

    DrawInfo->Text = *Text;
    GetTextExtentPoint32(hdc, Text->Buffer, (ULONG)Text->Length / sizeof(WCHAR), &textSize);

    // Calculate the box rectangle.

    boxRectangle.Width = textSize.cx;
    boxRectangle.Height = textSize.cy;
    boxRectangle.Left = (DrawInfo->Width - boxRectangle.Width) / (LONG)sizeof(WCHAR);
    boxRectangle.Top = (DrawInfo->Height - boxRectangle.Height) / (LONG)sizeof(WCHAR);

    // Calculate the text rectangle.

    textRectangle.Left = boxRectangle.Left;
    textRectangle.Top = boxRectangle.Top;
    textRectangle.Width = textSize.cx;
    textRectangle.Height = textSize.cy;

    // Save the rectangles.
    PhRectangleToRect(&DrawInfo->TextRect, &textRectangle);
    PhRectangleToRect(&DrawInfo->TextBoxRect, &boxRectangle);

    SetBkMode(hdc, TRANSPARENT);

    // Fill in the text box.
    //SetDCBrushColor(hdc, DrawInfo->TextBoxColor);
    //FillRect(hdc, &DrawInfo->TextBoxRect, GetStockBrush(DC_BRUSH));

    // Draw the text.
    SetTextColor(hdc, textColor);

    DrawText(hdc, DrawInfo->Text.Buffer, (ULONG)DrawInfo->Text.Length / sizeof(WCHAR), &DrawInfo->TextRect, DT_NOCLIP | DT_SINGLELINE);

    if (oldFont)
        SelectFont(hdc, oldFont);
}

HFONT PhNfGetTrayIconFont(
    _In_opt_ LONG DpiValue
    )
{
    if (DpiValue != 0 && PhNfTrayIconFont)
    {
        DeleteFont(PhNfTrayIconFont);
        PhNfTrayIconFont = NULL;
    }

    if (!PhNfTrayIconFont)
    {
        if (DpiValue == 0)
        {
            DpiValue = PhGetTaskbarDpi();
        }

        PhNfTrayIconFont = CreateFont(
            PhScaleToDisplay(-11, DpiValue),
            0,
            0,
            0,
            FW_NORMAL,
            FALSE,
            FALSE,
            FALSE,
            DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY,
            DEFAULT_PITCH,
            L"Tahoma"
            );
    }

    return PhNfTrayIconFont;
}

BOOLEAN PhNfpAddNotifyIcon(
    _In_ PPH_NF_ICON Icon
    )
{
    NOTIFYICONDATA notifyIcon;

    if (PhMainWndExiting)
        return FALSE;

    memset(&notifyIcon, 0, sizeof(NOTIFYICONDATA));
    notifyIcon.cbSize = sizeof(NOTIFYICONDATA);
    notifyIcon.hWnd = PhMainWndHandle;
    notifyIcon.uID = Icon->IconId;
    notifyIcon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    notifyIcon.uCallbackMessage = WM_PH_NOTIFY_ICON_MESSAGE;

    if (PhNfPersistTrayIconPositionEnabled)
    {
        SetFlag(notifyIcon.uFlags, NIF_GUID);
        notifyIcon.guidItem = Icon->IconGuid;
    }

    RtlStringCchCopy(notifyIcon.szTip, RTL_NUMBER_OF(notifyIcon.szTip), PhGetStringOrDefault(Icon->TextCache, PhApplicationName));
    //notifyIcon.hIcon = PhNfpGetBlackIcon();
    notifyIcon.hIcon = PhNfGetApplicationIcon(0); // Fixes GH#1845 (dmex)

    if (!PhNfMiniInfoEnabled || PhNfMiniInfoPinned || FlagOn(Icon->Flags, PH_NF_ICON_NOSHOW_MINIINFO))
        SetFlag(notifyIcon.uFlags, NIF_SHOWTIP);

    PhShellNotifyIcon(NIM_ADD, &notifyIcon);
    notifyIcon.uVersion = NOTIFYICON_VERSION_4;
    PhShellNotifyIcon(NIM_SETVERSION, &notifyIcon);

    return TRUE;
}

BOOLEAN PhNfpRemoveNotifyIcon(
    _In_ PPH_NF_ICON Icon
    )
{
    NOTIFYICONDATA notifyIcon;

    memset(&notifyIcon, 0, sizeof(NOTIFYICONDATA));
    notifyIcon.cbSize = sizeof(NOTIFYICONDATA);
    notifyIcon.hWnd = PhMainWndHandle;
    notifyIcon.uID = Icon->IconId;

    if (PhNfPersistTrayIconPositionEnabled)
    {
        SetFlag(notifyIcon.uFlags, NIF_GUID);
        notifyIcon.guidItem = Icon->IconGuid;
    }

    PhShellNotifyIcon(NIM_DELETE, &notifyIcon);

    return TRUE;
}

BOOLEAN PhNfpModifyNotifyIcon(
    _In_ PPH_NF_ICON Icon,
    _In_ ULONG Flags,
    _In_opt_ PPH_STRING Text,
    _In_opt_ HICON IconHandle
    )
{
    NOTIFYICONDATA notifyIcon;

    if (PhMainWndExiting)
        return FALSE;
    if (BooleanFlagOn(Icon->Flags, PH_NF_ICON_UNAVAILABLE))
        return FALSE;

    memset(&notifyIcon, 0, sizeof(NOTIFYICONDATA));
    notifyIcon.cbSize = sizeof(NOTIFYICONDATA);
    notifyIcon.uFlags = Flags;
    notifyIcon.hWnd = PhMainWndHandle;
    notifyIcon.uID = Icon->IconId;
    notifyIcon.hIcon = IconHandle;

    if (PhNfPersistTrayIconPositionEnabled)
    {
        SetFlag(notifyIcon.uFlags, NIF_GUID);
        notifyIcon.guidItem = Icon->IconGuid;
    }

    if (!PhNfMiniInfoEnabled || PhNfMiniInfoPinned || FlagOn(Icon->Flags, PH_NF_ICON_NOSHOW_MINIINFO))
        SetFlag(notifyIcon.uFlags, NIF_SHOWTIP);

    if (FlagOn(Flags, NIF_TIP))
    {
        PhSwapReference(&Icon->TextCache, Text);
        RtlStringCchCopy(notifyIcon.szTip, RTL_NUMBER_OF(notifyIcon.szTip), PhGetStringOrDefault(Text, PhApplicationName));
    }

    if (!PhShellNotifyIcon(NIM_MODIFY, &notifyIcon))
    {
        // Explorer probably died and we lost our icon. Try to add the icon, and try again.
        PhNfpAddNotifyIcon(Icon);
        PhShellNotifyIcon(NIM_MODIFY, &notifyIcon);
    }

    return TRUE;
}

//BOOLEAN PhNfpGetNotifyIconRect(
//    _In_ ULONG Id,
//    _In_opt_ PPH_RECTANGLE IconRectangle
//    )
//{
//    NOTIFYICONIDENTIFIER notifyIconId = { sizeof(NOTIFYICONIDENTIFIER) };
//    PPH_NF_ICON icon;
//    RECT notifyRect;
//
//    if (PhMainWndExiting)
//        return FALSE;
//    if ((icon = PhNfGetIconById(Id)) && (icon->Flags & PH_NF_ICON_UNAVAILABLE))
//        return FALSE;
//
//    notifyIconId.hWnd = PhMainWndHandle;
//    notifyIconId.uID = Id;
//
//    if (SUCCEEDED(Shell_NotifyIconGetRect(&notifyIconId, &notifyRect)))
//    {
//        *IconRectangle = PhRectToRectangle(notifyRect);
//        return TRUE;
//    }
//
//    return FALSE;
//}

#ifdef PH_NF_ENABLE_WORKQUEUE
VOID PhNfTrayIconFlushWorkQueueData(
    VOID
    )
{
    PSLIST_ENTRY entry;
    PPH_NF_WORKQUEUE_DATA data;

    entry = RtlInterlockedFlushSList(&PhpTrayIconWorkQueueListHead);

    while (entry)
    {
        data = CONTAINING_RECORD(entry, PH_NF_WORKQUEUE_DATA, ListEntry);
        entry = entry->Next;

        if (PhMainWndExiting)
            break;

        if (data->Add)
        {
            PhNfpAddNotifyIcon(data->Icon);
        }

        if (data->Delete)
        {
            PhNfpRemoveNotifyIcon(data->Icon);
        }

        if (data->ShowBalloon)
        {
            if (!HR_SUCCESS(PhpShowToastNotification(
                data->BalloonTitle,
                data->BalloonText,
                data->BalloonTimeout,
                PhpToastCallback,
                NULL,
                FALSE
                )))
            {
                PhNfpShowBalloonTip(
                    PhGetString(data->BalloonTitle),
                    PhGetString(data->BalloonText),
                    data->BalloonTimeout
                    );
            }

            PhClearReference(&data->BalloonTitle);
            PhClearReference(&data->BalloonText);
        }

        PhFree(data);
    }
}
#endif

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PhNfpTrayIconUpdateThread(
    _In_opt_ PVOID Context
    )
{
    PhSetThreadName(NtCurrentThread(), L"TrayIconUpdateThread");

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (!BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
            continue;

        PhNfpAddNotifyIcon(icon);
    }

    while (TRUE)
    {
        if (PhMainWndExiting)
            break;

        if (!(PhpTrayIconEventHandle && PhNfIconsEnabled()))
        {
            PhDelayExecution(1000);
            continue;
        }

        if (NT_SUCCESS(NtWaitForSingleObject(PhpTrayIconEventHandle, FALSE, NULL)))
        {
#ifdef PH_NF_ENABLE_WORKQUEUE
            PhNfTrayIconFlushWorkQueueData();
#endif
            for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
            {
                PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

                if (!BooleanFlagOn(icon->Flags, PH_NF_ICON_ENABLED))
                    continue;

                if (PhMainWndExiting)
                    break;

                PhNfpUpdateRegisteredIcon(icon);
            }
        }
    }

#ifdef PH_NF_ENABLE_WORKQUEUE
    // Remove all icons to prevent them hanging around after we exit.

    for (ULONG i = 0; i < PhTrayIconItemList->Count; i++)
    {
        PPH_NF_ICON icon = PhTrayIconItemList->Items[i];

        if (RtlInterlockedClearBits(&icon->Flags, PH_NF_ICON_ENABLED) == PH_NF_ICON_ENABLED)
        {
            PhNfpRemoveNotifyIcon(icon);
        }
    }
#endif

    return STATUS_SUCCESS;
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID PhNfpProcessesUpdatedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPH_PROVIDER_UPDATED_EVENT updateEvent = Parameter;
    ULONG runCount = updateEvent->RunCount;

    // Update the icons on a separate thread so we don't block the main window
    // or provider threads when explorer is not responding. (dmex)

    if (runCount < 3)
        return;

    if (PhpTrayIconEventHandle)// && PhNfIconsEnabled())
    {
        NtSetEvent(PhpTrayIconEventHandle, NULL);
    }
}

VOID PhNfpUpdateRegisteredIcon(
    _In_ PPH_NF_ICON Icon
    )
{
    PVOID newIconOrBitmap;
    ULONG updateFlags;
    PPH_STRING newText;
    HICON newIcon;
    ULONG flags;

    if (!Icon->UpdateCallback)
        return;

    newIconOrBitmap = NULL;
    newText = NULL;
    newIcon = NULL;
    flags = 0;

    Icon->UpdateCallback(
        Icon,
        &newIconOrBitmap,
        &updateFlags,
        &newText,
        Icon->Context
        );

    if (newIconOrBitmap)
    {
        if (FlagOn(updateFlags, PH_NF_UPDATE_IS_BITMAP))
            newIcon = PhNfBitmapToIcon(newIconOrBitmap);
        else
            newIcon = newIconOrBitmap;

        SetFlag(flags, NIF_ICON);
    }

    if (newText)
        SetFlag(flags, NIF_TIP);

    if (flags != 0)
        PhNfpModifyNotifyIcon(Icon, flags, newText, newIcon);

    if (newIcon && FlagOn(updateFlags, PH_NF_UPDATE_IS_BITMAP))
        DestroyIcon(newIcon);

    if (newIconOrBitmap && FlagOn(updateFlags, PH_NF_UPDATE_DESTROY_RESOURCE))
    {
        if (FlagOn(updateFlags, PH_NF_UPDATE_IS_BITMAP))
            DeleteBitmap(newIconOrBitmap);
        else
            DestroyIcon(newIconOrBitmap);
    }

    if (newText)
        PhDereferenceObject(newText);
}

_Function_class_(PH_NF_BEGIN_BITMAP)
VOID PhNfpBeginBitmap(
    _Out_ PULONG Width,
    _Out_ PULONG Height,
    _Out_ HBITMAP *Bitmap,
    _Out_opt_ PVOID *Bits,
    _Out_ HDC *Hdc,
    _Out_ HBITMAP *OldBitmap
    )
{
    PhNfpBeginBitmap2(&PhNfpDefaultBitmapContext, Width, Height, Bitmap, Bits, Hdc, OldBitmap);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpBeginBitmap2(
    _Inout_ PPH_NF_BITMAP Context,
    _Out_ PULONG Width,
    _Out_ PULONG Height,
    _Out_ HBITMAP *Bitmap,
    _Out_opt_ PVOID *Bits,
    _Out_ HDC *Hdc,
    _Out_ HBITMAP *OldBitmap
    )
{
    LONG dpiValue = PhGetTaskbarDpi();

    *Width = 0;
    *Height = 0;
    *Bitmap = NULL;
    if (Bits) *Bits = NULL;
    *Hdc = NULL;
    *OldBitmap = NULL;

    // Initialize and cache the current system metrics. (dmex)

    if (Context->TaskbarDpi == 0 || Context->TaskbarDpi != dpiValue)
    {
        Context->Width = PhGetSystemMetrics(SM_CXSMICON, dpiValue);
        Context->Height = PhGetSystemMetrics(SM_CYSMICON, dpiValue);

        // Re-initialize fonts with updated DPI (only when there's an existing handle). (dmex)
        //PhNfGetTrayIconFont(dpiValue);
        //PhNfGetApplicationIcon(dpiValue);
    }

    // Cleanup existing resources when the DPI changes so we're able to re-initialize with updated DPI. (dmex)

    if (Context->TaskbarDpi != 0 && Context->TaskbarDpi != dpiValue)
    {
        if (PhNfpBlackIcon)
        {
            DestroyIcon(PhNfpBlackIcon);
            PhNfpBlackIcon = NULL;
        }

        if (Context->Hdc)
        {
            DeleteDC(Context->Hdc);
            Context->Hdc = NULL;
        }

        if (Context->Bitmap)
        {
            DeleteBitmap(Context->Bitmap);
            Context->Bitmap = NULL;
        }

        Context->Initialized = FALSE;
    }

    if (!Context->Initialized)
    {
        BITMAPINFO bitmapInfo;

        memset(&bitmapInfo, 0, sizeof(BITMAPINFO));
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;
        bitmapInfo.bmiHeader.biWidth = Context->Width;
        bitmapInfo.bmiHeader.biHeight = Context->Height;
        bitmapInfo.bmiHeader.biBitCount = 32;

        Context->Hdc = CreateCompatibleDC(NULL);
        Context->Bitmap = CreateDIBSection(Context->Hdc, &bitmapInfo, DIB_RGB_COLORS, &Context->Bits, NULL, 0);

        Context->TaskbarDpi = dpiValue;
        Context->Initialized = TRUE;
    }

    *Width = Context->Width;
    *Height = Context->Height;
    *Bitmap = Context->Bitmap;
    if (Bits) *Bits = Context->Bits;
    *Hdc = Context->Hdc;
    if (Context->Bitmap) *OldBitmap = SelectBitmap(Context->Hdc, Context->Bitmap);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCpuHistoryIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    *NewIconOrBitmap = NULL;
    *Flags = 0;
    *NewText = NULL;

    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        PH_GRAPH_USE_LINE_2,
        2,
        RGB(0x00, 0x00, 0x00),
        16,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    ULONG maxDataCount;
    ULONG lineDataCount;
    PFLOAT lineData1;
    PFLOAT lineData2;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    BOOLEAN transparent;
    HANDLE maxCpuProcessId;
    PPH_PROCESS_ITEM maxCpuProcessItem;
    PH_FORMAT format[8];

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    maxDataCount = drawInfo.Width / 2 + 1;
    lineData1 = _malloca(maxDataCount * sizeof(FLOAT));
    lineData2 = _malloca(maxDataCount * sizeof(FLOAT));

    if (!(lineData1 && lineData2))
    {
        _freea(lineData2);
        _freea(lineData1);
        SelectBitmap(hdc, oldBitmap);
        return;
    }

    lineDataCount = min(maxDataCount, PhCpuKernelHistory.Count);
    PhCopyCircularBuffer_FLOAT(&PhCpuKernelHistory, lineData1, lineDataCount);
    PhCopyCircularBuffer_FLOAT(&PhCpuUserHistory, lineData2, lineDataCount);

    drawInfo.LineDataCount = lineDataCount;
    drawInfo.LineData1 = lineData1;
    drawInfo.LineData2 = lineData2;
    transparent = PhSiSetGraphStyleColors(&drawInfo, PhCsColorCpuKernel, PhCsColorCpuUser, PhGraphSurfaceIcon);
    PhDrawGraphDirect(hdc, bits, &drawInfo);

    if (transparent)
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    if (PhMaxCpuHistory.Count != 0)
        maxCpuProcessId = UlongToHandle(PhGetItemCircularBuffer_ULONG(&PhMaxCpuHistory, 0));
    else
        maxCpuProcessId = NULL;

    if (maxCpuProcessId)
        maxCpuProcessItem = PhReferenceProcessItem(maxCpuProcessId);
    else
        maxCpuProcessItem = NULL;

    PhInitFormatS(&format[0], L"CPU history: ");
    PhInitFormatF(&format[1], (PhCpuKernelUsage + PhCpuUserUsage) * 100, PhMaxPrecisionUnit);
    PhInitFormatC(&format[2], '%');

    if (maxCpuProcessItem)
    {
        PhInitFormatC(&format[3], '\n');
        PhInitFormatSR(&format[4], maxCpuProcessItem->ProcessName->sr);
        PhInitFormatS(&format[5], L": ");
        PhInitFormatF(&format[6], maxCpuProcessItem->CpuUsage * 100, PhMaxPrecisionUnit);
        PhInitFormatC(&format[7], '%');
    }

    *NewText = PhFormat(format, maxCpuProcessItem ? 8 : 3, 0);
    if (maxCpuProcessItem) PhDereferenceObject(maxCpuProcessItem);

    _freea(lineData2);
    _freea(lineData1);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpIoHistoryIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    *NewIconOrBitmap = NULL;
    *Flags = 0;
    *NewText = NULL;

    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        PH_GRAPH_USE_LINE_2,
        2,
        RGB(0x00, 0x00, 0x00),
        16,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    ULONG maxDataCount;
    ULONG lineDataCount;
    PFLOAT lineData1;
    PFLOAT lineData2;
    FLOAT max;
    ULONG i;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    BOOLEAN transparent;
    HANDLE maxIoProcessId;
    PPH_PROCESS_ITEM maxIoProcessItem;
    PH_FORMAT format[8];

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    maxDataCount = drawInfo.Width / 2 + 1;
    lineData1 = _malloca(maxDataCount * sizeof(FLOAT));
    lineData2 = _malloca(maxDataCount * sizeof(FLOAT));

    if (!(lineData1 && lineData2))
    {
        _freea(lineData2);
        _freea(lineData1);
        SelectBitmap(hdc, oldBitmap);
        return;
    }

    lineDataCount = min(maxDataCount, PhIoReadHistory.Count);
    max = 1024 * 1024; // minimum scaling of 1 MB.

    for (i = 0; i < lineDataCount; i++)
    {
        lineData1[i] =
            (FLOAT)PhGetItemCircularBuffer_ULONG64(&PhIoReadHistory, i) +
            (FLOAT)PhGetItemCircularBuffer_ULONG64(&PhIoOtherHistory, i);
        lineData2[i] =
            (FLOAT)PhGetItemCircularBuffer_ULONG64(&PhIoWriteHistory, i);

        if (max < lineData1[i] + lineData2[i])
            max = lineData1[i] + lineData2[i];
    }

    PhDivideSinglesBySingle(lineData1, max, lineDataCount);
    PhDivideSinglesBySingle(lineData2, max, lineDataCount);

    drawInfo.LineDataCount = lineDataCount;
    drawInfo.LineData1 = lineData1;
    drawInfo.LineData2 = lineData2;
    transparent = PhSiSetGraphStyleColors(&drawInfo, PhCsColorIoReadOther, PhCsColorIoWrite, PhGraphSurfaceIcon);
    PhDrawGraphDirect(hdc, bits, &drawInfo);

    if (transparent)
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    if (PhMaxIoHistory.Count != 0)
        maxIoProcessId = UlongToHandle(PhGetItemCircularBuffer_ULONG(&PhMaxIoHistory, 0));
    else
        maxIoProcessId = NULL;

    if (maxIoProcessId)
        maxIoProcessItem = PhReferenceProcessItem(maxIoProcessId);
    else
        maxIoProcessItem = NULL;

    PhInitFormatS(&format[0], L"I/O\nR: ");
    PhInitFormatSize(&format[1], PhIoReadDelta.Delta);
    PhInitFormatS(&format[2], L"\nW: ");
    PhInitFormatSize(&format[3], PhIoWriteDelta.Delta);
    PhInitFormatS(&format[4], L"\nO: ");
    PhInitFormatSize(&format[5], PhIoOtherDelta.Delta);

    if (maxIoProcessItem)
    {
        PhInitFormatC(&format[6], '\n');
        PhInitFormatSR(&format[7], maxIoProcessItem->ProcessName->sr);
    }

    *NewText = PhFormat(format, maxIoProcessItem ? 8 : 6, 0);
    if (maxIoProcessItem) PhDereferenceObject(maxIoProcessItem);

    _freea(lineData2);
    _freea(lineData1);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCommitHistoryIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    *NewIconOrBitmap = NULL;
    *Flags = 0;
    *NewText = NULL;

    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        2,
        RGB(0x00, 0x00, 0x00),
        16,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    ULONG maxDataCount;
    ULONG lineDataCount;
    PFLOAT lineData1;
    ULONG i;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    BOOLEAN transparent;
    FLOAT commitFraction;
    PH_FORMAT format[5];

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    maxDataCount = drawInfo.Width / 2 + 1;
    lineData1 = _malloca(maxDataCount * sizeof(FLOAT));

    if (!lineData1)
    {
        SelectBitmap(hdc, oldBitmap);
        return;
    }

    lineDataCount = min(maxDataCount, PhCommitHistory.Count);

    for (i = 0; i < lineDataCount; i++)
        lineData1[i] = (FLOAT)PhGetItemCircularBuffer_ULONG(&PhCommitHistory, i);

    PhDivideSinglesBySingle(lineData1, (FLOAT)PhPerfInformation.CommitLimit, lineDataCount);

    drawInfo.LineDataCount = lineDataCount;
    drawInfo.LineData1 = lineData1;
    transparent = PhSiSetGraphStyleColors(&drawInfo, PhCsColorPrivate, 0, PhGraphSurfaceIcon);
    PhDrawGraphDirect(hdc, bits, &drawInfo);

    if (transparent)
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    commitFraction = (FLOAT)PhPerfInformation.CommittedPages / (FLOAT)PhPerfInformation.CommitLimit;

    PhInitFormatS(&format[0], L"Commit: ");
    PhInitFormatSize(&format[1], UInt32x32To64(PhPerfInformation.CommittedPages, PAGE_SIZE));
    PhInitFormatS(&format[2], L" (");
    PhInitFormatF(&format[3], commitFraction * 100, PhMaxPrecisionUnit);
    PhInitFormatS(&format[4], L"%)");

    *NewText = PhFormat(format, 5, 0);

    _freea(lineData1);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpPhysicalHistoryIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    *NewIconOrBitmap = NULL;
    *Flags = 0;
    *NewText = NULL;

    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        2,
        RGB(0x00, 0x00, 0x00),
        16,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    ULONG maxDataCount;
    ULONG lineDataCount;
    PFLOAT lineData1;
    ULONG i;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    BOOLEAN transparent;
    ULONG_PTR physicalUsage;
    FLOAT physicalFraction;
    PH_FORMAT format[5];

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    maxDataCount = drawInfo.Width / 2 + 1;
    lineData1 = _malloca(maxDataCount * sizeof(FLOAT));

    if (!lineData1)
    {
        SelectBitmap(hdc, oldBitmap);
        return;
    }

    lineDataCount = min(maxDataCount, PhPhysicalHistory.Count);

    for (i = 0; i < lineDataCount; i++)
        lineData1[i] = (FLOAT)PhGetItemCircularBuffer_ULONG(&PhPhysicalHistory, i);

    PhDivideSinglesBySingle(lineData1, (FLOAT)PhSystemBasicInformation.NumberOfPhysicalPages, lineDataCount);

    drawInfo.LineDataCount = lineDataCount;
    drawInfo.LineData1 = lineData1;
    transparent = PhSiSetGraphStyleColors(&drawInfo, PhCsColorPhysical, 0, PhGraphSurfaceIcon);
    PhDrawGraphDirect(hdc, bits, &drawInfo);

    if (transparent)
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    physicalUsage = PhSystemBasicInformation.NumberOfPhysicalPages - PhPerfInformation.AvailablePages;
    physicalFraction = (FLOAT)physicalUsage / (FLOAT)PhSystemBasicInformation.NumberOfPhysicalPages;

    PhInitFormatS(&format[0], L"Physical memory: ");
    PhInitFormatSize(&format[1], UInt32x32To64(physicalUsage, PAGE_SIZE));
    PhInitFormatS(&format[2], L" (");
    PhInitFormatF(&format[3], physicalFraction * 100, PhMaxPrecisionUnit);
    PhInitFormatS(&format[4], L"%)");

    *NewText = PhFormat(format, 5, 0);

    _freea(lineData1);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCpuUsageIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    LONG width;
    LONG height;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    PH_FORMAT format[5];
    HANDLE maxCpuProcessId;
    PPH_PROCESS_ITEM maxCpuProcessItem;
    PPH_STRING maxCpuText = NULL;

    // Icon

    Icon->Pointers->BeginBitmap(&width, &height, &bitmap, &bits, &hdc, &oldBitmap);

    // This stuff is copied from CpuUsageIcon.cs (PH 1.x).
    {
        PH_GRAPH_STYLE_COLORS colors;
        COLORREF kColor;
        COLORREF uColor;
        COLORREF kbColor;
        COLORREF ubColor;
        FLOAT k = PhCpuKernelUsage;
        FLOAT u = PhCpuUserUsage;
        LONG kl = (LONG)(k * height);
        LONG ul = (LONG)(u * height);
        RECT rect;
        HBRUSH dcBrush;
        HPEN dcPen;
        POINT points[2];

        PhGsGetStyleColors(PhGraphSurfaceIcon, &colors);
        kColor = PhGsDeriveIconColor(PhCsColorCpuKernel, colors.BackColor, colors.TransparentBack);
        uColor = PhGsDeriveIconColor(PhCsColorCpuUser, colors.BackColor, colors.TransparentBack);
        kbColor = PhGsDeriveFillColor(kColor, colors.BackColor, colors.TransparentBack);
        ubColor = PhGsDeriveFillColor(uColor, colors.BackColor, colors.TransparentBack);

        dcBrush = PhStockDcBrush;
        dcPen = PhGetStockPen(DC_PEN);
        rect.left = 0;
        rect.top = 0;
        rect.right = width;
        rect.bottom = height;
        SetDCBrushColor(hdc, colors.BackColor);
        FillRect(hdc, &rect, dcBrush);

        // Draw the base line.
        if (kl + ul == 0)
        {
            SelectPen(hdc, dcPen);
            SetDCPenColor(hdc, uColor);
            points[0].x = 0;
            points[0].y = height - 1;
            points[1].x = width;
            points[1].y = height - 1;
            Polyline(hdc, points, 2);
        }
        else
        {
            rect.left = 0;
            rect.top = height - ul - kl;
            rect.right = width;
            rect.bottom = height - kl;
            SetDCBrushColor(hdc, ubColor);
            FillRect(hdc, &rect, dcBrush);

            points[0].x = 0;
            points[0].y = height - 1 - ul - kl;
            if (points[0].y < 0) points[0].y = 0;
            points[1].x = width;
            points[1].y = points[0].y;
            SelectPen(hdc, dcPen);
            SetDCPenColor(hdc, uColor);
            Polyline(hdc, points, 2);

            if (kl != 0)
            {
                rect.left = 0;
                rect.top = height - kl;
                rect.right = width;
                rect.bottom = height;
                SetDCBrushColor(hdc, kbColor);
                FillRect(hdc, &rect, dcBrush);

                points[0].x = 0;
                points[0].y = height - 1 - kl;
                if (points[0].y < 0) points[0].y = 0;
                points[1].x = width;
                points[1].y = points[0].y;
                SelectPen(hdc, dcPen);
                SetDCPenColor(hdc, kColor);
                Polyline(hdc, points, 2);
            }
        }
        if (colors.TransparentBack)
        {
            PhBitmapSetAlpha(bits, width, height);
        }
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    if (PhMaxCpuHistory.Count != 0)
        maxCpuProcessId = UlongToHandle(PhGetItemCircularBuffer_ULONG(&PhMaxCpuHistory, 0));
    else
        maxCpuProcessId = NULL;

    if (maxCpuProcessId)
    {
        if (maxCpuProcessItem = PhReferenceProcessItem(maxCpuProcessId))
        {
            // \n%s: %.2f%%
            PhInitFormatC(&format[0], L'\n');
            PhInitFormatSR(&format[1], maxCpuProcessItem->ProcessName->sr);
            PhInitFormatS(&format[2], L": ");
            PhInitFormatF(&format[3], maxCpuProcessItem->CpuUsage * 100.f, PhMaxPrecisionUnit);
            PhInitFormatC(&format[4], L'%');

            maxCpuText = PhFormat(format, 5, 0);
            //maxCpuText = PhFormatString(
            //    L"\n%s: %.2f%%",
            //    maxCpuProcessItem->ProcessName->Buffer,
            //    maxCpuProcessItem->CpuUsage * 100
            //    );
            PhDereferenceObject(maxCpuProcessItem);
        }
    }

    PhInitFormatS(&format[0], L"CPU usage: ");
    PhInitFormatF(&format[1], (PhCpuKernelUsage + PhCpuUserUsage) * 100, PhMaxPrecisionUnit);
    PhInitFormatC(&format[2], L'%');
    if (maxCpuText) PhInitFormatSR(&format[3], maxCpuText->sr);
    else PhInitFormatC(&format[3], L' ');

    *NewText = PhFormat(format, 4, 0);
    //*NewText = PhFormatString(L"CPU usage: %.2f%%%s", (PhCpuKernelUsage + PhCpuUserUsage) * 100, PhGetStringOrEmpty(maxCpuText));
    if (maxCpuText) PhDereferenceObject(maxCpuText);
}

// Text icons

static BOOLEAN PhNfpIsTrayIconTransparent(
    VOID
    )
{
    PH_GRAPH_STYLE_COLORS colors;

    PhGsGetStyleColors(PhGraphSurfaceIcon, &colors);
    return colors.TransparentBack;
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCpuUsageTextIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        2,
        RGB(0x00, 0x00, 0x00),
        16,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    PH_FORMAT format[5];
    HANDLE maxCpuProcessId;
    PPH_PROCESS_ITEM maxCpuProcessItem;
    PPH_STRING maxCpuText = NULL;
    PPH_STRING text;

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);

    PhInitFormatF(&format[0], (PhCpuKernelUsage + PhCpuUserUsage) * 100.f, 0);
    text = PhFormat(format, 1, 0);

    drawInfo.TextFont = PhNfGetTrayIconFont(0);
    drawInfo.TextColor = PhCsColorCpuKernel;
    PhDrawTrayIconText(hdc, bits, &drawInfo, &text->sr);
    PhDereferenceObject(text);

    if (PhNfpIsTrayIconTransparent())
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    if (PhMaxCpuHistory.Count != 0)
        maxCpuProcessId = UlongToHandle(PhGetItemCircularBuffer_ULONG(&PhMaxCpuHistory, 0));
    else
        maxCpuProcessId = NULL;

    if (maxCpuProcessId)
    {
        if (maxCpuProcessItem = PhReferenceProcessItem(maxCpuProcessId))
        {
            PhInitFormatC(&format[0], L'\n');
            PhInitFormatSR(&format[1], maxCpuProcessItem->ProcessName->sr);
            PhInitFormatS(&format[2], L": ");
            PhInitFormatF(&format[3], maxCpuProcessItem->CpuUsage * 100.f, PhMaxPrecisionUnit);
            PhInitFormatC(&format[4], L'%');

            maxCpuText = PhFormat(format, 5, 0);
            //maxCpuText = PhFormatString(
            //    L"\n%s: %.2f%%",
            //    maxCpuProcessItem->ProcessName->Buffer,
            //    maxCpuProcessItem->CpuUsage * 100
            //    );
            PhDereferenceObject(maxCpuProcessItem);
        }
    }

    PhInitFormatS(&format[0], L"CPU usage: ");
    PhInitFormatF(&format[1], (PhCpuKernelUsage + PhCpuUserUsage) * 100.f, PhMaxPrecisionUnit);
    PhInitFormatC(&format[2], L'%');
    if (maxCpuText) PhInitFormatSR(&format[3], maxCpuText->sr);
    else PhInitFormatC(&format[3], L' ');

    *NewText = PhFormat(format, 4, 0);
    //*NewText = PhFormatString(L"CPU usage: %.2f%%%s", (PhCpuKernelUsage + PhCpuUserUsage) * 100, PhGetStringOrEmpty(maxCpuText));
    if (maxCpuText) PhDereferenceObject(maxCpuText);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpIoUsageTextIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        0,
        RGB(0x00, 0x00, 0x00),
        0,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    HANDLE maxIoProcessId;
    PPH_PROCESS_ITEM maxIoProcessItem;
    PH_FORMAT format[8];
    PPH_STRING text;
    SIZE_T returnLength;
    WCHAR buffer[PH_INT64_STR_LEN_1];
    static ULONG64 maxValue = UInt32x32To64(100000, 1024); // minimum scaling of 100 MB.

    // TODO: Reset maxValue every X amount of time.

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    drawInfo.TextFont = PhNfGetTrayIconFont(0);
    drawInfo.TextColor = PhCsColorIoReadOther;

    if (maxValue < (PhIoReadDelta.Delta + PhIoWriteDelta.Delta + PhIoOtherDelta.Delta))
        maxValue = (PhIoReadDelta.Delta + PhIoWriteDelta.Delta + PhIoOtherDelta.Delta);

    PhInitFormatF(&format[0], (PhIoReadDelta.Delta + PhIoWriteDelta.Delta + PhIoOtherDelta.Delta) / maxValue * 100.f, 0);

    if (PhFormatToBuffer(format, 1, buffer, sizeof(buffer), &returnLength))
    {
        PH_STRINGREF string;

        string.Buffer = buffer;
        string.Length = returnLength - sizeof(UNICODE_NULL);

        PhDrawTrayIconText(hdc, bits, &drawInfo, &string);
    }
    else
    {
        text = PhFormat(format, 1, 0);
        PhDrawTrayIconText(hdc, bits, &drawInfo, &text->sr);
        PhDereferenceObject(text);
    }

    if (PhNfpIsTrayIconTransparent())
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    if (PhMaxIoHistory.Count != 0)
        maxIoProcessId = UlongToHandle(PhGetItemCircularBuffer_ULONG(&PhMaxIoHistory, 0));
    else
        maxIoProcessId = NULL;

    if (maxIoProcessId)
        maxIoProcessItem = PhReferenceProcessItem(maxIoProcessId);
    else
        maxIoProcessItem = NULL;

    PhInitFormatS(&format[0], L"I/O\nR: ");
    PhInitFormatSize(&format[1], PhIoReadDelta.Delta);
    PhInitFormatS(&format[2], L"\nW: ");
    PhInitFormatSize(&format[3], PhIoWriteDelta.Delta);
    PhInitFormatS(&format[4], L"\nO: ");
    PhInitFormatSize(&format[5], PhIoOtherDelta.Delta);

    if (maxIoProcessItem)
    {
        PhInitFormatC(&format[6], '\n');
        PhInitFormatSR(&format[7], maxIoProcessItem->ProcessName->sr);
    }

    *NewText = PhFormat(format, maxIoProcessItem ? 8 : 6, 128);
    if (maxIoProcessItem) PhDereferenceObject(maxIoProcessItem);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCommitTextIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        0,
        RGB(0x00, 0x00, 0x00),
        0,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    FLOAT commitFraction;
    PH_FORMAT format[5];
    PPH_STRING text;
    SIZE_T returnLength;
    WCHAR buffer[PH_INT64_STR_LEN_1];

    commitFraction = (FLOAT)PhPerfInformation.CommittedPages / PhPerfInformation.CommitLimit * 100.f;

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    drawInfo.TextFont = PhNfGetTrayIconFont(0);
    drawInfo.TextColor = PhCsColorPrivate;

    PhInitFormatF(&format[0], commitFraction, 0);

    if (PhFormatToBuffer(format, 1, buffer, sizeof(buffer), &returnLength))
    {
        PH_STRINGREF string;

        string.Buffer = buffer;
        string.Length = returnLength - sizeof(UNICODE_NULL);

        PhDrawTrayIconText(hdc, bits, &drawInfo, &string);
    }
    else
    {
        text = PhFormat(format, 1, 0);
        PhDrawTrayIconText(hdc, bits, &drawInfo, &text->sr);
        PhDereferenceObject(text);
    }

    if (PhNfpIsTrayIconTransparent())
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    PhInitFormatS(&format[0], L"Commit: ");
    PhInitFormatSize(&format[1], UInt32x32To64(PhPerfInformation.CommittedPages, PAGE_SIZE));
    PhInitFormatS(&format[2], L" (");
    PhInitFormatF(&format[3], commitFraction, PhMaxPrecisionUnit);
    PhInitFormatS(&format[4], L"%)");

    *NewText = PhFormat(format, 5, 0);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpPhysicalUsageTextIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        0,
        RGB(0x00, 0x00, 0x00),
        0,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    ULONG_PTR physicalUsage;
    FLOAT physicalFraction;
    PH_FORMAT format[5];
    PPH_STRING text;
    SIZE_T returnLength;
    WCHAR buffer[PH_INT64_STR_LEN_1];

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    drawInfo.TextFont = PhNfGetTrayIconFont(0);
    drawInfo.TextColor = PhCsColorPhysical;

    physicalUsage = PhSystemBasicInformation.NumberOfPhysicalPages - PhPerfInformation.AvailablePages;
    physicalFraction = (FLOAT)physicalUsage / PhSystemBasicInformation.NumberOfPhysicalPages;

    PhInitFormatF(&format[0], physicalFraction * 100.f, 0);

    if (PhFormatToBuffer(format, 1, buffer, sizeof(buffer), &returnLength))
    {
        PH_STRINGREF string;

        string.Buffer = buffer;
        string.Length = returnLength - sizeof(UNICODE_NULL);

        PhDrawTrayIconText(hdc, bits, &drawInfo, &string);
    }
    else
    {
        text = PhFormat(format, 1, 0);
        PhDrawTrayIconText(hdc, bits, &drawInfo, &text->sr);
        PhDereferenceObject(text);
    }

    if (PhNfpIsTrayIconTransparent())
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    PhInitFormatS(&format[0], L"Physical memory: ");
    PhInitFormatSize(&format[1], UInt32x32To64(physicalUsage, PAGE_SIZE));
    PhInitFormatS(&format[2], L" (");
    PhInitFormatF(&format[3], physicalFraction * 100.f, PhMaxPrecisionUnit);
    PhInitFormatS(&format[4], L"%)");

    *NewText = PhFormat(format, 5, 96);
    *NewText = PhFormat(format, 5, 0);
}

// Hardware sensor icons

// After the gate closes the icon shows one update without a value, then stops until it opens.
static VOID PhNfpHwUpdateIconAvailability(
    _In_ PPH_NF_ICON Icon
    )
{
    static ULONG closedShown = 0; // bit per hardware icon: an update without a value was shown
    ULONG bit = 1UL << (Icon->SubId - PH_TRAY_ICON_ID_CPU_TEMPERATURE_HISTORY);
    BOOLEAN available = PhHwSensorsEnabled() || PhHwSensorsAvailable();

    C_ASSERT(PH_TRAY_ICON_ID_CPU_POWER_TEXT - PH_TRAY_ICON_ID_CPU_TEMPERATURE_HISTORY < 32);

    if (available)
    {
        closedShown &= ~bit;

        if (BooleanFlagOn(Icon->Flags, PH_NF_ICON_UNAVAILABLE))
            RtlInterlockedClearBits(&Icon->Flags, PH_NF_ICON_UNAVAILABLE);
    }
    else if (!(closedShown & bit))
    {
        closedShown |= bit;
    }
    else if (!BooleanFlagOn(Icon->Flags, PH_NF_ICON_UNAVAILABLE))
    {
        RtlInterlockedSetBits(&Icon->Flags, PH_NF_ICON_UNAVAILABLE);
    }
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCpuTemperatureHistoryIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    *NewIconOrBitmap = NULL;
    *Flags = 0;
    *NewText = NULL;

    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        2,
        RGB(0x00, 0x00, 0x00),
        16,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    ULONG maxDataCount;
    ULONG lineDataCount;
    PFLOAT lineData1;
    FLOAT temperature;
    FLOAT power;
    BOOLEAN available;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    BOOLEAN transparent;
    PH_FORMAT format[3];

    PhNfpHwUpdateIconAvailability(Icon);
    available = BooleanFlagOn(PhHwGetCpuValues(&temperature, &power), PH_HW_CAP_PACKAGE_TEMP);

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    maxDataCount = drawInfo.Width / 2 + 1;
    lineData1 = _malloca(maxDataCount * sizeof(FLOAT));

    if (!lineData1)
    {
        SelectBitmap(hdc, oldBitmap);
        return;
    }

    // The history is empty until the first provider update.
    lineDataCount = min(maxDataCount, PhHwCpuTemperatureHistory.Count);
    PhCopyCircularBuffer_FLOAT(&PhHwCpuTemperatureHistory, lineData1, lineDataCount);
    PhDivideSinglesBySingle(lineData1, PhHwGetCpuTemperatureLimit(), lineDataCount);

    for (ULONG i = 0; i < lineDataCount; i++)
    {
        if (lineData1[i] > 1.0f)
            lineData1[i] = 1.0f;
    }

    drawInfo.LineDataCount = lineDataCount;
    drawInfo.LineData1 = lineData1;
    transparent = PhSiSetGraphStyleColors(&drawInfo, PhCsColorTemperature, 0, PhGraphSurfaceIcon);
    PhDrawGraphDirect(hdc, bits, &drawInfo);

    if (transparent)
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    PhInitFormatS(&format[0], L"CPU temperature: ");

    if (available)
    {
        PhHwFormatTemperature(temperature, 1, &format[1]);
        *NewText = PhFormat(format, 3, 0);
    }
    else
    {
        PhInitFormatS(&format[1], L"Unavailable");
        *NewText = PhFormat(format, 2, 0);
    }

    _freea(lineData1);
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCpuTemperatureTextIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        0,
        RGB(0x00, 0x00, 0x00),
        0,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    FLOAT temperature;
    FLOAT power;
    BOOLEAN available;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    PH_FORMAT format[3];
    PPH_STRING text;
    SIZE_T returnLength;
    WCHAR buffer[PH_INT64_STR_LEN_1];

    PhNfpHwUpdateIconAvailability(Icon);
    available = BooleanFlagOn(PhHwGetCpuValues(&temperature, &power), PH_HW_CAP_PACKAGE_TEMP);

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    drawInfo.TextFont = PhNfGetTrayIconFont(0);
    drawInfo.TextColor = PhCsColorTemperature;

    // The icon shows the value only; the unit is in the tooltip.
    if (available)
        PhHwFormatTemperature(temperature, 0, format);
    else
        PhInitFormatC(&format[0], L'-');

    if (PhFormatToBuffer(format, 1, buffer, sizeof(buffer), &returnLength))
    {
        PH_STRINGREF string;

        string.Buffer = buffer;
        string.Length = returnLength - sizeof(UNICODE_NULL);

        PhDrawTrayIconText(hdc, bits, &drawInfo, &string);
    }
    else
    {
        text = PhFormat(format, 1, 0);
        PhDrawTrayIconText(hdc, bits, &drawInfo, &text->sr);
        PhDereferenceObject(text);
    }

    if (PhNfTransparencyEnabled)
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    PhInitFormatS(&format[0], L"CPU temperature: ");

    if (available)
    {
        PhHwFormatTemperature(temperature, 1, &format[1]);
        *NewText = PhFormat(format, 3, 0);
    }
    else
    {
        PhInitFormatS(&format[1], L"Unavailable");
        *NewText = PhFormat(format, 2, 0);
    }
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpCpuPowerTextIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    static PH_GRAPH_DRAW_INFO drawInfo =
    {
        16,
        16,
        0,
        0,
        RGB(0x00, 0x00, 0x00),
        0,
        NULL,
        NULL,
        0,
        0,
        0,
        0
    };
    FLOAT temperature;
    FLOAT power;
    BOOLEAN available;
    HBITMAP bitmap;
    PVOID bits;
    HDC hdc;
    HBITMAP oldBitmap;
    PH_FORMAT format[3];
    PPH_STRING text;
    SIZE_T returnLength;
    WCHAR buffer[PH_INT64_STR_LEN_1];

    PhNfpHwUpdateIconAvailability(Icon);
    available = BooleanFlagOn(PhHwGetCpuValues(&temperature, &power), PH_HW_CAP_RAPL_PACKAGE);

    // Icon

    Icon->Pointers->BeginBitmap(&drawInfo.Width, &drawInfo.Height, &bitmap, &bits, &hdc, &oldBitmap);
    drawInfo.TextFont = PhNfGetTrayIconFont(0);
    drawInfo.TextColor = PhCsColorPowerUsage;

    if (available)
        PhInitFormatF(&format[0], power, 0);
    else
        PhInitFormatC(&format[0], L'-');

    if (PhFormatToBuffer(format, 1, buffer, sizeof(buffer), &returnLength))
    {
        PH_STRINGREF string;

        string.Buffer = buffer;
        string.Length = returnLength - sizeof(UNICODE_NULL);

        PhDrawTrayIconText(hdc, bits, &drawInfo, &string);
    }
    else
    {
        text = PhFormat(format, 1, 0);
        PhDrawTrayIconText(hdc, bits, &drawInfo, &text->sr);
        PhDereferenceObject(text);
    }

    if (PhNfTransparencyEnabled)
    {
        PhBitmapSetAlpha(bits, drawInfo.Width, drawInfo.Height);
    }

    SelectBitmap(hdc, oldBitmap);
    *NewIconOrBitmap = bitmap;
    *Flags = PH_NF_UPDATE_IS_BITMAP;

    // Text

    PhInitFormatS(&format[0], L"CPU power: ");

    if (available)
    {
        PhInitFormatF(&format[1], power, 1);
        PhInitFormatS(&format[2], L" W");
        *NewText = PhFormat(format, 3, 0);
    }
    else
    {
        PhInitFormatS(&format[1], L"Unavailable");
        *NewText = PhFormat(format, 2, 0);
    }
}

_Function_class_(PH_NF_ICON_UPDATE_CALLBACK)
VOID PhNfpPlainIconUpdateCallback(
    _In_ PPH_NF_ICON Icon,
    _Out_ PVOID *NewIconOrBitmap,
    _Out_ PULONG Flags,
    _Out_ PPH_STRING *NewText,
    _In_opt_ PVOID Context
    )
{
    static PPH_STRING string = NULL;

    if (!string)
    {
        PH_STRINGREF text = PH_STRINGREF_INIT(L"System Informer");
        string = PhCreateString2(&text);
    }

    *NewIconOrBitmap = PhNfGetApplicationIcon(0);
    *NewText = PhReferenceObject(string);
    *Flags = 0;
}

_Success_(return)
BOOLEAN PhNfpGetShowMiniInfoSectionData(
    _In_ PPH_NF_ICON RegisteredIcon,
    _Out_ PPH_NF_MSG_SHOWMINIINFOSECTION_DATA Data
    )
{
    BOOLEAN showMiniInfo = FALSE;

    if (RegisteredIcon->MessageCallback)
    {
        Data->SectionName = NULL;

        if (!FlagOn(RegisteredIcon->Flags, PH_NF_ICON_NOSHOW_MINIINFO))
        {
            if (RegisteredIcon->MessageCallback)
            {
                RegisteredIcon->MessageCallback(
                    RegisteredIcon,
                    (ULONG_PTR)Data,
                    MAKELPARAM(PH_NF_MSG_SHOWMINIINFOSECTION, 0),
                    RegisteredIcon->Context
                    );
            }

            showMiniInfo = TRUE;
        }
    }
    else if (!RegisteredIcon->Plugin)
    {
        showMiniInfo = TRUE;

        switch (RegisteredIcon->SubId)
        {
        case PH_TRAY_ICON_ID_CPU_HISTORY:
        case PH_TRAY_ICON_ID_CPU_USAGE:
        case PH_TRAY_ICON_ID_CPU_TEXT:
        case PH_TRAY_ICON_ID_PLAIN_ICON:
        case PH_TRAY_ICON_ID_CPU_TEMPERATURE_HISTORY:
        case PH_TRAY_ICON_ID_CPU_TEMPERATURE_TEXT:
        case PH_TRAY_ICON_ID_CPU_POWER_TEXT:
            Data->SectionName = L"CPU";
            break;
        case PH_TRAY_ICON_ID_IO_HISTORY:
        case PH_TRAY_ICON_ID_IO_TEXT:
            Data->SectionName = L"I/O";
            break;
        case PH_TRAY_ICON_ID_COMMIT_HISTORY:
        case PH_TRAY_ICON_ID_COMMIT_TEXT:
            Data->SectionName = L"Commit charge";
            break;
        case PH_TRAY_ICON_ID_PHYSICAL_HISTORY:
        case PH_TRAY_ICON_ID_PHYSICAL_TEXT:
            Data->SectionName = L"Physical memory";
            break;
        default:
            showMiniInfo = FALSE;
            break;
        }
    }

    return showMiniInfo;
}

VOID PhNfpIconClickActivateTimerProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ UINT_PTR idEvent,
    _In_ ULONG dwTime
    )
{
    PhPinMiniInformation(MiniInfoActivePinType, 1, 0,
        PH_MINIINFO_ACTIVATE_WINDOW | PH_MINIINFO_DONT_CHANGE_SECTION_IF_PINNED,
        IconClickShowMiniInfoSectionData.SectionName, &IconClickLocation);
    PhKillTimer(PhMainWndHandle, TIMER_ICON_CLICK_ACTIVATE);
}

VOID PhNfpDisableHover(
    VOID
    )
{
    IconDisableHover = TRUE;
    PhSetTimer(PhMainWndHandle, TIMER_ICON_RESTORE_HOVER, NFP_ICON_RESTORE_HOVER_DELAY, PhNfpIconRestoreHoverTimerProc);
}

VOID PhNfpIconRestoreHoverTimerProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ UINT_PTR idEvent,
    _In_ ULONG dwTime
    )
{
    IconDisableHover = FALSE;
    PhKillTimer(PhMainWndHandle, TIMER_ICON_RESTORE_HOVER);
}

VOID PhNfpIconDisablePopupHoverWin11Workaround(
    VOID
    )
{
    if (WindowsVersion >= WINDOWS_11_22H2)
    {
        PopupRegisteredIcon = NULL;

        PhKillTimer(PhMainWndHandle, TIMER_ICON_POPUPOPEN);
    }
}

VOID PhNfpIconShowPopupHoverTimerProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ UINT_PTR idEvent,
    _In_ ULONG dwTime
    )
{
    PH_NF_MSG_SHOWMINIINFOSECTION_DATA showMiniInfoSectionData;
    POINT location;

    if (
        PhNfMiniInfoEnabled && !IconDisableHover &&
        PopupRegisteredIcon &&
        PhNfpGetShowMiniInfoSectionData(PopupRegisteredIcon, &showMiniInfoSectionData)
        )
    {
        PhGetCursorPos(&location);
        PhPinMiniInformation(MiniInfoIconPinType, 1, 0, PH_MINIINFO_DONT_CHANGE_SECTION_IF_PINNED,
            PhNfpGetMiniInfoInitialSectionName(PopupRegisteredIcon, showMiniInfoSectionData.SectionName), &location);
    }
}

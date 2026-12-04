/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2015
 *     dmex    2017-2026
 *
 */

#ifndef PH_PHPLUG_H
#define PH_PHPLUG_H

#include <extmgr.h>
#include <sysinfo.h>
#include <miniinfo.h>

// begin_phapppub
// Callbacks

typedef enum _PH_GENERAL_CALLBACK
{
    GeneralCallbackMainWindowShowing = 0, // INT ShowCommand [main thread]
    GeneralCallbackProcessesUpdated = 1, // ULONG RunId [main thread]
    GeneralCallbackGetProcessHighlightingColor = 2, // PPH_PLUGIN_GET_HIGHLIGHTING_COLOR Data [main thread]
    GeneralCallbackGetProcessTooltipText = 3, // PPH_PLUGIN_GET_TOOLTIP_TEXT Data [main thread]
    GeneralCallbackProcessPropertiesInitializing = 4, // PPH_PLUGIN_PROCESS_PROPCONTEXT Data [properties thread]
    GeneralCallbackMainMenuInitializing = 5, // PPH_PLUGIN_MENU_INFORMATION Data [main thread]
    GeneralCallbackNotifyEvent = 6, // PPH_PLUGIN_NOTIFY_EVENT Data [main thread]
    GeneralCallbackServicePropertiesInitializing = 7, // PPH_PLUGIN_SERVICE_PROPCONTEXT Data [properties thread]
    GeneralCallbackHandlePropertiesInitializing = 8, // PPH_PLUGIN_OBJECT_PROPERTIES Data [properties thread]
    GeneralCallbackProcessMenuInitializing = 9, // PPH_PLUGIN_MENU_INFORMATION Data [main thread]
    GeneralCallbackServiceMenuInitializing = 10, // PPH_PLUGIN_MENU_INFORMATION Data [main thread]
    GeneralCallbackNetworkMenuInitializing = 11, // PPH_PLUGIN_MENU_INFORMATION Data [main thread]
    GeneralCallbackIconMenuInitializing = 12, // PPH_PLUGIN_MENU_INFORMATION Data [main thread]
    GeneralCallbackThreadMenuInitializing = 13, // PPH_PLUGIN_MENU_INFORMATION Data [properties thread]
    GeneralCallbackModuleMenuInitializing = 14, // PPH_PLUGIN_MENU_INFORMATION Data [properties thread]
    GeneralCallbackMemoryMenuInitializing = 15, // PPH_PLUGIN_MENU_INFORMATION Data [properties thread]
    GeneralCallbackHandleMenuInitializing = 16, // PPH_PLUGIN_MENU_INFORMATION Data [properties thread]
    GeneralCallbackProcessTreeNewInitializing = 17, // PPH_PLUGIN_TREENEW_INFORMATION Data [main thread]
    GeneralCallbackServiceTreeNewInitializing = 18, // PPH_PLUGIN_TREENEW_INFORMATION Data [main thread]
    GeneralCallbackNetworkTreeNewInitializing = 19, // PPH_PLUGIN_TREENEW_INFORMATION Data [main thread]
    GeneralCallbackModuleTreeNewInitializing = 20, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackModuleTreeNewUninitializing = 21, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackThreadTreeNewInitializing = 22, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackThreadTreeNewUninitializing = 23, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackHandleTreeNewInitializing = 24, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackHandleTreeNewUninitializing = 25, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackThreadStackControl = 26, // PPH_PLUGIN_THREAD_STACK_CONTROL Data [properties thread]
    GeneralCallbackSystemInformationInitializing = 27, // PPH_PLUGIN_SYSINFO_POINTERS Data [system information thread]
    GeneralCallbackMainWindowTabChanged = 28, // INT NewIndex [main thread]
    GeneralCallbackMemoryTreeNewInitializing = 29, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackMemoryTreeNewUninitializing = 30, // PPH_PLUGIN_TREENEW_INFORMATION Data [properties thread]
    GeneralCallbackMemoryItemListControl = 31, // PPH_PLUGIN_MEMORY_ITEM_LIST_CONTROL Data [properties thread]
    GeneralCallbackMiniInformationInitializing = 32, // PPH_PLUGIN_MINIINFO_POINTERS Data [main thread]
    GeneralCallbackMiListSectionMenuInitializing = 33, // PPH_PLUGIN_MENU_INFORMATION Data [main thread]
    GeneralCallbackOptionsWindowInitializing = 34, // PH_PLUGIN_OPTIONS_POINTERS Data [main thread]
    GeneralCallbackHandlePropertiesWindowInitialized = 35, // PPH_PLUGIN_HANDLE_PROPERTIES_WINDOW_CONTEXT Data [properties thread]
    GeneralCallbackHandlePropertiesWindowUninitializing = 36, // PPH_PLUGIN_HANDLE_PROPERTIES_WINDOW_CONTEXT Data [properties thread]

    GeneralCallbackProcessProviderAddedEvent, // [process provider thread]
    GeneralCallbackProcessProviderModifiedEvent, // [process provider thread]
    GeneralCallbackProcessProviderRemovedEvent, // [process provider thread]
    GeneralCallbackProcessProviderUpdatedEvent, // PPH_PROVIDER_UPDATED_EVENT [process provider thread]
    GeneralCallbackServiceProviderAddedEvent, // [service provider thread]
    GeneralCallbackServiceProviderModifiedEvent, // [service provider thread]
    GeneralCallbackServiceProviderRemovedEvent, // [service provider thread]
    GeneralCallbackServiceProviderUpdatedEvent, // PPH_PROVIDER_UPDATED_EVENT [service provider thread]
    GeneralCallbackNetworkProviderAddedEvent, // [network provider thread]
    GeneralCallbackNetworkProviderModifiedEvent, // [network provider thread]
    GeneralCallbackNetworkProviderRemovedEvent, // [network provider thread]
    GeneralCallbackNetworkProviderUpdatedEvent, // PPH_PROVIDER_UPDATED_EVENT [network provider thread]

    GeneralCallbackLoggedEvent, // [multiple provider threads]

    GeneralCallbackDeviceNotificationEvent, // [device provider thread]

    GeneralCallbackTrayIconsInitializing, // [work queue thread]
    GeneralCallbackTrayIconsUpdatedEvent,

    GeneralCallbackWindowNotifyEvent,
    GeneralCallbackProcessStatsNotifyEvent,
    GeneralCallbackSettingsUpdated,
    GeneralCallbackDangerousProcess,
    GeneralCallbackUpdateAutomatically,
    GeneralCallbackHardwareProviderUpdatedEvent, // PPH_PROVIDER_UPDATED_EVENT [hardware provider thread]

    GeneralCallbackMaximum
} PH_GENERAL_CALLBACK, *PPH_GENERAL_CALLBACK;

typedef enum _PH_PLUGIN_CALLBACK
{
    PluginCallbackLoad = 0, // PPH_LIST Parameters [main thread] // list of strings, might be NULL
    PluginCallbackUnload = 1, // BOOLEAN SessionEnding [main thread]
    PluginCallbackShowOptions = 2, // HWND ParentWindowHandle [main thread]
    PluginCallbackMenuItem = 3, // PPH_PLUGIN_MENU_ITEM MenuItem [main/properties thread]
    PluginCallbackTreeNewMessage = 4, // PPH_PLUGIN_TREENEW_MESSAGE Message [main/properties thread]
    PluginCallbackPhSvcRequest = 5, // PPH_PLUGIN_PHSVC_REQUEST Message [phsvc thread]
    PluginCallbackMenuHook = 6, // PH_PLUGIN_MENU_HOOK_INFORMATION MenuHookInfo [menu thread]
    PluginCallbackMaximum
} PH_PLUGIN_CALLBACK, *PPH_PLUGIN_CALLBACK;

// Provider events

typedef struct _PH_PROVIDER_UPDATED_EVENT
{
    ULONG RunCount;
    ULONG UpdateInterval; // nominal interval (setting), in milliseconds
    ULONG ElapsedMilliseconds; // time actually spanned by this run, in milliseconds
    PH_PROVIDER_ELAPSED Elapsed; // time actually spanned by this run, in performance counter ticks (zero on first run)
} PH_PROVIDER_UPDATED_EVENT, *PPH_PROVIDER_UPDATED_EVENT;

typedef PH_PROVIDER_UPDATED_EVENT PH_PROCESS_PROVIDER_UPDATED_EVENT;
typedef PPH_PROVIDER_UPDATED_EVENT PPH_PROCESS_PROVIDER_UPDATED_EVENT;

// Plugin events

typedef struct _PH_PLUGIN_GET_HIGHLIGHTING_COLOR
{
    // Parameter is:
    // PPH_PROCESS_ITEM for GeneralCallbackGetProcessHighlightingColor

    PVOID Parameter;
    COLORREF BackColor;
    COLORREF ForeColor;
    BOOLEAN Handled;
    BOOLEAN Cache;
} PH_PLUGIN_GET_HIGHLIGHTING_COLOR, *PPH_PLUGIN_GET_HIGHLIGHTING_COLOR;

typedef struct _PH_PLUGIN_GET_TOOLTIP_TEXT
{
    // Parameter is:
    // PPH_PROCESS_ITEM for GeneralCallbackGetProcessTooltipText

    PVOID Parameter;
    PPH_STRING_BUILDER StringBuilder;
    ULONG ValidForMs;
} PH_PLUGIN_GET_TOOLTIP_TEXT, *PPH_PLUGIN_GET_TOOLTIP_TEXT;

typedef struct _PH_PLUGIN_PROCESS_PROPCONTEXT
{
    PPH_PROCESS_PROPCONTEXT PropContext;
    PPH_PROCESS_ITEM ProcessItem;
} PH_PLUGIN_PROCESS_PROPCONTEXT, *PPH_PLUGIN_PROCESS_PROPCONTEXT;

typedef struct _PH_PLUGIN_SERVICE_PROPCONTEXT
{
    PPH_SERVICE_PROPCONTEXT PropContext;
    PPH_SERVICE_ITEM ServiceItem;
} PH_PLUGIN_SERVICE_PROPCONTEXT, *PPH_PLUGIN_SERVICE_PROPCONTEXT;

typedef struct _PH_PLUGIN_NOTIFY_EVENT
{
    // Parameter is:
    // PPH_PROCESS_ITEM for Type = PH_NOTIFY_PROCESS_*
    // PPH_SERVICE_ITEM for Type = PH_NOTIFY_SERVICE_*
    // PPH_DEVICE_ITEM for type = PH_NOTIFY_DEVICE_*

    ULONG Type;
    BOOLEAN Handled;
    PVOID Parameter;
} PH_PLUGIN_NOTIFY_EVENT, *PPH_PLUGIN_NOTIFY_EVENT;

typedef struct _PH_PLUGIN_OBJECT_PROPERTIES
{
    // Parameter is:
    // PPH_SERVICE_ITEM for GeneralCallbackServicePropertiesInitializing
    // PPH_PLUGIN_HANDLE_PROPERTIES_CONTEXT for GeneralCallbackHandlePropertiesInitializing

    PVOID Parameter;
    ULONG NumberOfPages;
    ULONG MaximumNumberOfPages;
    HPROPSHEETPAGE *Pages;
} PH_PLUGIN_OBJECT_PROPERTIES, *PPH_PLUGIN_OBJECT_PROPERTIES;

typedef struct _PH_PLUGIN_IS_DANGEROUS_PROCESS
{
    HANDLE ProcessId;
    BOOLEAN DangerousProcess;
} PH_PLUGIN_IS_DANGEROUS_PROCESS, *PPH_PLUGIN_IS_DANGEROUS_PROCESS;

typedef enum _PH_PLUGIN_HANDLE_GENERAL_CATEGORY
{
    // common
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_BASICINFO,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_REFERENCES,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_QUOTA,
    // extra
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_ALPC,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_FILE,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_SECTION,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_MUTANT,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_PROCESSTHREAD,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_ETW,
    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_SYMBOLICLINK,

    PH_PLUGIN_HANDLE_GENERAL_CATEGORY_MAXIMUM
} PH_PLUGIN_HANDLE_GENERAL_CATEGORY;

typedef enum _PH_PLUGIN_HANDLE_GENERAL_INDEX
{
    PH_PLUGIN_HANDLE_GENERAL_INDEX_NAME,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_TYPE,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_OBJECT,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_ACCESSMASK,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_REFERENCES,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_HANDLES,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_PAGED,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_NONPAGED,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_FLAGS,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_SEQUENCENUMBER,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_PORTCONTEXT,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_FILETYPE,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_FILEMODE,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_FILEPOSITION,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_FILESIZE,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_FILEPRIORITY,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_FILEDRIVER,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_FILEDRIVERIMAGE,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_SECTIONTYPE,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_SECTIONFILE,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_SECTIONSIZE,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_MUTANTCOUNT,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_MUTANTABANDONED,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_MUTANTOWNER,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_ALPCCONNECTION,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_ALPCSERVER,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_ALPCCLIENT,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_PROCESSTHREADNAME,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_PROCESSTHREADCREATETIME,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_PROCESSTHREADEXITTIME,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_PROCESSTHREADEXITCODE,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_ETWORIGINALNAME,
    PH_PLUGIN_HANDLE_GENERAL_INDEX_ETWGROUPNAME,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_SYMBOLICLINKLINK,

    PH_PLUGIN_HANDLE_GENERAL_INDEX_MAXIMUM
} PH_PLUGIN_HANDLE_GENERAL_INDEX;

typedef struct _PH_PLUGIN PH_PLUGIN, *PPH_PLUGIN;

typedef struct _PH_PLUGIN_HANDLE_PROPERTIES_WINDOW_CONTEXT
{
    HWND ListViewHandle;
    HWND ParentWindow;
    HANDLE ProcessId;
    PVOID ListViewClass;
    PPH_HANDLE_ITEM HandleItem;
    PH_LAYOUT_MANAGER LayoutManager;
} PH_PLUGIN_HANDLE_PROPERTIES_WINDOW_CONTEXT, *PPH_PLUGIN_HANDLE_PROPERTIES_WINDOW_CONTEXT;

typedef struct _PH_PLUGIN_PROCESS_STATS_EVENT
{
    ULONG Version;
    ULONG Type;
    PPH_PROCESS_ITEM ProcessItem;
    PVOID Parameter;
} PH_PLUGIN_PROCESS_STATS_EVENT, *PPH_PLUGIN_PROCESS_STATS_EVENT;

typedef struct _PH_PLUGIN_HANDLE_PROPERTIES_CONTEXT
{
    HWND ParentWindowHandle;
    HANDLE ProcessId;
    PPH_HANDLE_ITEM HandleItem;
} PH_PLUGIN_HANDLE_PROPERTIES_CONTEXT, *PPH_PLUGIN_HANDLE_PROPERTIES_CONTEXT;

typedef struct _PH_EMENU_ITEM *PPH_EMENU_ITEM, *PPH_EMENU;

#define PH_PLUGIN_MENU_DISALLOW_HOOKS 0x1

typedef struct _PH_PLUGIN_MENU_INFORMATION
{
    PPH_EMENU Menu;
    HWND OwnerWindow;

    union
    {
        struct
        {
            PVOID Reserved[8]; // Reserve space for future expansion of this union
        } DoNotUse;
        struct
        {
            ULONG SubMenuIndex;
        } MainMenu;
        struct
        {
            PPH_PROCESS_ITEM *Processes;
            ULONG NumberOfProcesses;
        } Process;
        struct
        {
            PPH_SERVICE_ITEM *Services;
            ULONG NumberOfServices;
        } Service;
        struct
        {
            PPH_NETWORK_ITEM *NetworkItems;
            ULONG NumberOfNetworkItems;
        } Network;
        struct
        {
            HANDLE ProcessId;
            PPH_THREAD_ITEM *Threads;
            ULONG NumberOfThreads;
        } Thread;
        struct
        {
            HANDLE ProcessId;
            PPH_MODULE_ITEM *Modules;
            ULONG NumberOfModules;
        } Module;
        struct
        {
            HANDLE ProcessId;
            PPH_MEMORY_NODE *MemoryNodes;
            ULONG NumberOfMemoryNodes;
        } Memory;
        struct
        {
            HANDLE ProcessId;
            PPH_HANDLE_ITEM *Handles;
            ULONG NumberOfHandles;
        } Handle;
        struct
        {
            PPH_STRINGREF SectionName;
            PPH_PROCESS_GROUP ProcessGroup;
        } MiListSection;
    } u;

    ULONG Flags;
    PPH_LIST PluginHookList;
} PH_PLUGIN_MENU_INFORMATION, *PPH_PLUGIN_MENU_INFORMATION;

C_ASSERT(RTL_FIELD_SIZE(PH_PLUGIN_MENU_INFORMATION, u) == RTL_FIELD_SIZE(PH_PLUGIN_MENU_INFORMATION, u.DoNotUse));

typedef struct _PH_PLUGIN_MENU_HOOK_INFORMATION
{
    PPH_PLUGIN_MENU_INFORMATION MenuInfo;
    PPH_EMENU SelectedItem;
    PVOID Context;
    BOOLEAN Handled;
} PH_PLUGIN_MENU_HOOK_INFORMATION, *PPH_PLUGIN_MENU_HOOK_INFORMATION;

typedef struct _PH_PLUGIN_TREENEW_INFORMATION
{
    HWND TreeNewHandle;
    PVOID CmData;
    PVOID SystemContext; // e.g. PPH_THREADS_CONTEXT
} PH_PLUGIN_TREENEW_INFORMATION, *PPH_PLUGIN_TREENEW_INFORMATION;

typedef enum _PH_PLUGIN_THREAD_STACK_CONTROL_TYPE
{
    PluginThreadStackInitializing,
    PluginThreadStackUninitializing,
    PluginThreadStackResolveSymbol,
    PluginThreadStackGetTooltip,
    PluginThreadStackWalkStack,
    PluginThreadStackBeginDefaultWalkStack,
    PluginThreadStackEndDefaultWalkStack,
    PluginThreadStackMaximum
} PH_PLUGIN_THREAD_STACK_CONTROL_TYPE;

typedef struct _PH_SYMBOL_PROVIDER *PPH_SYMBOL_PROVIDER;
typedef struct _PH_THREAD_STACK_FRAME *PPH_THREAD_STACK_FRAME;

typedef _Function_class_(PH_PLUGIN_WALK_THREAD_STACK_CALLBACK)
BOOLEAN NTAPI PH_PLUGIN_WALK_THREAD_STACK_CALLBACK(
    _In_ PPH_THREAD_STACK_FRAME StackFrame,
    _In_opt_ PVOID Context
    );
typedef PH_PLUGIN_WALK_THREAD_STACK_CALLBACK *PPH_PLUGIN_WALK_THREAD_STACK_CALLBACK;

typedef struct _PH_PLUGIN_THREAD_STACK_CONTROL
{
    PH_PLUGIN_THREAD_STACK_CONTROL_TYPE Type;
    PVOID UniqueKey;

    union
    {
        struct
        {
            HANDLE ProcessId;
            HANDLE ThreadId;
            HANDLE ThreadHandle;
            HANDLE ProcessHandle;
            PPH_SYMBOL_PROVIDER SymbolProvider;
            BOOLEAN CustomWalk;
        } Initializing;
        struct
        {
            PPH_THREAD_STACK_FRAME StackFrame;
            PPH_STRING Symbol;
            PPH_STRING FileName;
        } ResolveSymbol;
        struct
        {
            PPH_THREAD_STACK_FRAME StackFrame;
            PPH_STRING_BUILDER StringBuilder;
        } GetTooltip;
        struct
        {
            NTSTATUS Status;
            HANDLE ThreadHandle;
            HANDLE ProcessHandle;
            PCLIENT_ID ClientId;
            ULONG Flags;
            PPH_PLUGIN_WALK_THREAD_STACK_CALLBACK Callback;
            PVOID CallbackContext;
        } WalkStack;
    } u;
} PH_PLUGIN_THREAD_STACK_CONTROL, *PPH_PLUGIN_THREAD_STACK_CONTROL;

typedef enum _PH_PLUGIN_MEMORY_ITEM_LIST_CONTROL_TYPE
{
    PluginMemoryItemListInitialized,
    PluginMemoryItemListMaximum
} PH_PLUGIN_MEMORY_ITEM_LIST_CONTROL_TYPE;

typedef struct _PH_PLUGIN_MEMORY_ITEM_LIST_CONTROL
{
    PH_PLUGIN_MEMORY_ITEM_LIST_CONTROL_TYPE Type;

    union
    {
        struct
        {
            PPH_MEMORY_ITEM_LIST List;
        } Initialized;
    } u;
} PH_PLUGIN_MEMORY_ITEM_LIST_CONTROL, *PPH_PLUGIN_MEMORY_ITEM_LIST_CONTROL;

typedef _Function_class_(PH_SYSINFO_CREATE_SECTION)
PPH_SYSINFO_SECTION NTAPI PH_SYSINFO_CREATE_SECTION(
    _In_ PPH_SYSINFO_SECTION Template
    );
typedef PH_SYSINFO_CREATE_SECTION *PPH_SYSINFO_CREATE_SECTION;

typedef _Function_class_(PH_SYSINFO_FIND_SECTION)
PPH_SYSINFO_SECTION NTAPI PH_SYSINFO_FIND_SECTION(
    _In_ PPH_STRINGREF Name
    );
typedef PH_SYSINFO_FIND_SECTION *PPH_SYSINFO_FIND_SECTION;

typedef _Function_class_(PH_SYSINFO_ENTER_SECTION_VIEW)
VOID NTAPI PH_SYSINFO_ENTER_SECTION_VIEW(
    _In_ PPH_SYSINFO_SECTION NewSection
    );
typedef PH_SYSINFO_ENTER_SECTION_VIEW *PPH_SYSINFO_ENTER_SECTION_VIEW;

typedef _Function_class_(PH_SYSINFO_RESTORE_SUMMARY_VIEW)
VOID NTAPI PH_SYSINFO_RESTORE_SUMMARY_VIEW(
    VOID
    );
typedef PH_SYSINFO_RESTORE_SUMMARY_VIEW *PPH_SYSINFO_RESTORE_SUMMARY_VIEW;

typedef struct _PH_PLUGIN_SYSINFO_POINTERS
{
    HWND WindowHandle;
    PPH_SYSINFO_CREATE_SECTION CreateSection;
    PPH_SYSINFO_FIND_SECTION FindSection;
    PPH_SYSINFO_ENTER_SECTION_VIEW EnterSectionView;
    PPH_SYSINFO_RESTORE_SUMMARY_VIEW RestoreSummaryView;
} PH_PLUGIN_SYSINFO_POINTERS, *PPH_PLUGIN_SYSINFO_POINTERS;

typedef _Function_class_(PH_MINIINFO_CREATE_SECTION)
PPH_MINIINFO_SECTION NTAPI PH_MINIINFO_CREATE_SECTION(
    _In_ PPH_MINIINFO_SECTION Template
    );
typedef PH_MINIINFO_CREATE_SECTION *PPH_MINIINFO_CREATE_SECTION;

typedef _Function_class_(PH_MINIINFO_FIND_SECTION)
PPH_MINIINFO_SECTION NTAPI PH_MINIINFO_FIND_SECTION(
    _In_ PPH_STRINGREF Name
    );
typedef PH_MINIINFO_FIND_SECTION *PPH_MINIINFO_FIND_SECTION;

typedef struct _PH_MINIINFO_LIST_SECTION PH_MINIINFO_LIST_SECTION, *PPH_MINIINFO_LIST_SECTION;

typedef _Function_class_(PH_MINIINFO_CREATE_LIST_SECTION)
PPH_MINIINFO_LIST_SECTION NTAPI PH_MINIINFO_CREATE_LIST_SECTION(
    _In_ PCWSTR Name,
    _In_ ULONG Flags,
    _In_ PPH_MINIINFO_LIST_SECTION Template
    );
typedef PH_MINIINFO_CREATE_LIST_SECTION* PPH_MINIINFO_CREATE_LIST_SECTION;

typedef struct _PH_PLUGIN_MINIINFO_POINTERS
{
    HWND WindowHandle;
    PPH_MINIINFO_CREATE_SECTION CreateSection;
    PPH_MINIINFO_FIND_SECTION FindSection;
    PPH_MINIINFO_CREATE_LIST_SECTION CreateListSection;
} PH_PLUGIN_MINIINFO_POINTERS, *PPH_PLUGIN_MINIINFO_POINTERS;
// end_phapppub

// begin_phapppub
typedef struct _PH_NF_ICON_REGISTRATION_DATA *PPH_NF_ICON_REGISTRATION_DATA;

/**
 * Creates a notification icon.
 *
 * \param Plugin A plugin instance structure.
 * \param SubId An identifier for the column. This should be unique within the
 * plugin.
 * \param Guid A unique guid for this icon.
 * \param Context A user-defined value.
 * \param Text A string describing the notification icon.
 * \param Flags A combination of flags.
 * \li \c PH_NF_ICON_UNAVAILABLE The notification icon is currently unavailable.
 * \param RegistrationData A \ref PH_NF_ICON_REGISTRATION_DATA structure that
 * contains registration information.
 */
typedef _Function_class_(PH_REGISTER_TRAY_ICON)
PPH_PLUGIN NTAPI PH_REGISTER_TRAY_ICON(
    _In_ PPH_PLUGIN Plugin,
    _In_ ULONG SubId,
    _In_ PCGUID Guid,
    _In_opt_ PVOID Context,
    _In_ PCWSTR Text,
    _In_ ULONG Flags,
    _In_ PPH_NF_ICON_REGISTRATION_DATA RegistrationData
    );
typedef PH_REGISTER_TRAY_ICON *PPH_REGISTER_TRAY_ICON;

typedef struct _PH_TRAY_ICON_POINTERS
{
    PPH_REGISTER_TRAY_ICON RegisterTrayIcon;
} PH_TRAY_ICON_POINTERS, *PPH_TRAY_ICON_POINTERS;
// end_phapppub

// begin_phapppub
typedef struct _PH_OPTIONS_SECTION
{
    PH_STRINGREF Name;
    // end_phapppub

    PVOID Instance;
    PCWSTR Template;
    DLGPROC DialogProc;
    PVOID Parameter;

    HWND DialogHandle;
    HTREEITEM TreeItemHandle;
    // begin_phapppub
} PH_OPTIONS_SECTION, *PPH_OPTIONS_SECTION;
// end_phapppub

// begin_phapppub
typedef _Function_class_(PH_OPTIONS_CREATE_SECTION)
PPH_OPTIONS_SECTION NTAPI PH_OPTIONS_CREATE_SECTION(
    _In_ PCWSTR Name,
    _In_ PVOID Instance,
    _In_ PCWSTR Template,
    _In_ DLGPROC DialogProc,
    _In_opt_ PVOID Parameter
    );
typedef PH_OPTIONS_CREATE_SECTION *PPH_OPTIONS_CREATE_SECTION;

typedef _Function_class_(PH_OPTIONS_FIND_SECTION)
PPH_OPTIONS_SECTION NTAPI PH_OPTIONS_FIND_SECTION(
    _In_ PPH_STRINGREF Name
    );
typedef PH_OPTIONS_FIND_SECTION *PPH_OPTIONS_FIND_SECTION;

typedef _Function_class_(PH_OPTIONS_ENTER_SECTION_VIEW)
VOID NTAPI PH_OPTIONS_ENTER_SECTION_VIEW(
    _In_ PPH_OPTIONS_SECTION NewSection
    );
typedef PH_OPTIONS_ENTER_SECTION_VIEW *PPH_OPTIONS_ENTER_SECTION_VIEW;

typedef struct _PH_PLUGIN_OPTIONS_POINTERS
{
    HWND WindowHandle;
    PPH_OPTIONS_CREATE_SECTION CreateSection;
    PPH_OPTIONS_FIND_SECTION FindSection;
    PPH_OPTIONS_ENTER_SECTION_VIEW EnterSectionView;
} PH_PLUGIN_OPTIONS_POINTERS, *PPH_PLUGIN_OPTIONS_POINTERS;
// end_phapppub

// begin_phapppub
typedef struct _PH_PLUGIN_TREENEW_MESSAGE
{
    HWND TreeNewHandle;
    PH_TREENEW_MESSAGE Message;
    PVOID Parameter1;
    PVOID Parameter2;
    ULONG SubId;
    PVOID Context;
} PH_PLUGIN_TREENEW_MESSAGE, *PPH_PLUGIN_TREENEW_MESSAGE;

typedef _Function_class_(PH_PLUGIN_TREENEW_SORT_FUNCTION)
LONG NTAPI PH_PLUGIN_TREENEW_SORT_FUNCTION(
    _In_ PVOID Node1,
    _In_ PVOID Node2,
    _In_ ULONG SubId,
    _In_ PH_SORT_ORDER SortOrder,
    _In_ PVOID Context
    );
typedef PH_PLUGIN_TREENEW_SORT_FUNCTION *PPH_PLUGIN_TREENEW_SORT_FUNCTION;

typedef _Function_class_(PHSVC_SERVER_PROBE_BUFFER)
NTSTATUS NTAPI PHSVC_SERVER_PROBE_BUFFER(
    _In_ PPH_RELATIVE_STRINGREF String,
    _In_ ULONG Alignment,
    _In_ BOOLEAN AllowNull,
    _Out_ PVOID *Pointer
    );
typedef PHSVC_SERVER_PROBE_BUFFER *PPHSVC_SERVER_PROBE_BUFFER;

typedef _Function_class_(PHSVC_SERVER_CAPTURE_BUFFER)
NTSTATUS NTAPI PHSVC_SERVER_CAPTURE_BUFFER(
    _In_ PPH_RELATIVE_STRINGREF String,
    _In_ BOOLEAN AllowNull,
    _Out_ PVOID *CapturedBuffer
    );
typedef PHSVC_SERVER_CAPTURE_BUFFER *PPHSVC_SERVER_CAPTURE_BUFFER;

typedef _Function_class_(PHSVC_SERVER_CAPTURE_STRING)
NTSTATUS NTAPI PHSVC_SERVER_CAPTURE_STRING(
    _In_ PPH_RELATIVE_STRINGREF String,
    _In_ BOOLEAN AllowNull,
    _Out_ PPH_STRING *CapturedString
    );
typedef PHSVC_SERVER_CAPTURE_STRING *PPHSVC_SERVER_CAPTURE_STRING;

typedef struct _PH_PLUGIN_PHSVC_REQUEST
{
    ULONG SubId;
    NTSTATUS ReturnStatus;
    PVOID InBuffer;
    ULONG InLength;
    PVOID OutBuffer;
    ULONG OutLength;

    PPHSVC_SERVER_PROBE_BUFFER ProbeBuffer;
    PPHSVC_SERVER_CAPTURE_BUFFER CaptureBuffer;
    PPHSVC_SERVER_CAPTURE_STRING CaptureString;
} PH_PLUGIN_PHSVC_REQUEST, *PPH_PLUGIN_PHSVC_REQUEST;

typedef _Function_class_(PHSVC_CLIENT_FREE_HEAP)
VOID NTAPI PHSVC_CLIENT_FREE_HEAP(
    _In_ PVOID Memory
    );
typedef PHSVC_CLIENT_FREE_HEAP *PPHSVC_CLIENT_FREE_HEAP;

typedef _Function_class_(PHSVC_CLIENT_CREATE_STRING)
PVOID NTAPI PHSVC_CLIENT_CREATE_STRING(
    _In_opt_ PVOID String,
    _In_ SIZE_T Length,
    _Out_ PPH_RELATIVE_STRINGREF StringRef
    );
typedef PHSVC_CLIENT_CREATE_STRING *PPHSVC_CLIENT_CREATE_STRING;

typedef struct _PH_PLUGIN_PHSVC_CLIENT
{
    HANDLE ServerProcessId;
    PPHSVC_CLIENT_FREE_HEAP FreeHeap;
    PPHSVC_CLIENT_CREATE_STRING CreateString;
} PH_PLUGIN_PHSVC_CLIENT, *PPH_PLUGIN_PHSVC_CLIENT;

// Plugin structures

typedef struct _PH_PLUGIN_INFORMATION
{
    PCWSTR DisplayName;
    PCWSTR Author;
    PCWSTR Description;
    PCWSTR Url;
    BOOLEAN HasOptions;
    BOOLEAN Reserved1[3];
    PVOID Interface;
} PH_PLUGIN_INFORMATION, *PPH_PLUGIN_INFORMATION;

#define PH_PLUGIN_FLAG_RESERVED 0x1
// end_phapppub

// begin_phapppub
typedef struct _PH_PLUGIN
{
    // Public

    PH_AVL_LINKS Links;

    PVOID DllBase;
// end_phapppub

    // Private

    PH_STRINGREF Name;
    ULONG Flags;
    PH_PLUGIN_INFORMATION Information;

    PH_CALLBACK Callbacks[PluginCallbackMaximum];
    PH_EM_APP_CONTEXT AppContext;
// begin_phapppub
} PH_PLUGIN, *PPH_PLUGIN;
// end_phapppub

// begin_phapppub
// Plugin API

_Success_(return != NULL)
PHAPPAPI
PPH_PLUGIN
NTAPI
PhRegisterPluginByName(
    _In_ PCPH_STRINGREF Name,
    _In_ PVOID DllBase,
    _Out_opt_ PPH_PLUGIN_INFORMATION *Information
    );

FORCEINLINE
PPH_PLUGIN
NTAPI
PhRegisterPlugin(
    _In_ PCWSTR Name,
    _In_ PVOID DllBase,
    _Out_opt_ PPH_PLUGIN_INFORMATION* Information
    )
{
    PH_STRINGREF name;

    PhInitializeStringRef(&name, Name);

    return PhRegisterPluginByName(&name, DllBase, Information);
}

PHAPPAPI
PPH_PLUGIN
NTAPI
PhFindPlugin2(
    _In_ PCPH_STRINGREF Name
    );

/**
 * Locates a plugin instance structure.
 *
 * \param Name The name of the plugin.
 *
 * \return A plugin instance structure, or NULL if the plugin was not found.
 */
FORCEINLINE
PPH_PLUGIN
NTAPI
PhFindPlugin(
    _In_ PCWSTR Name
    )
{
    PH_STRINGREF name;

    PhInitializeStringRef(&name, Name);

    return PhFindPlugin2(&name);
}

PHAPPAPI
PVOID
NTAPI
PhGetPluginInterface(
    _In_ PCPH_STRINGREF Name,
    _In_opt_ ULONG Version
    );

FORCEINLINE
PVOID
NTAPI
PhGetPluginInterfaceZ(
    _In_ PCWSTR Name,
    _In_opt_ ULONG Version
    )
{
    PH_STRINGREF name;

    PhInitializeStringRef(&name, Name);

    return PhGetPluginInterface(&name, Version);
}

PHAPPAPI
PPH_PLUGIN_INFORMATION
NTAPI
PhGetPluginInformation(
    _In_ PPH_PLUGIN Plugin
    );

PHAPPAPI
PPH_CALLBACK
NTAPI
PhGetPluginCallback(
    _In_ PPH_PLUGIN Plugin,
    _In_ PH_PLUGIN_CALLBACK Callback
    );

PHAPPAPI
PPH_CALLBACK
NTAPI
PhGetGeneralCallback(
    _In_ PH_GENERAL_CALLBACK Callback
    );

PHAPPAPI
ULONG
NTAPI
PhPluginReserveIds(
    _In_ ULONG Count
    );

typedef struct _PH_PLUGIN_MENU_ITEM *PPH_PLUGIN_MENU_ITEM;

_Function_class_(PH_PLUGIN_MENU_ITEM_DELETE_FUNCTION)
typedef VOID (NTAPI PH_PLUGIN_MENU_ITEM_DELETE_FUNCTION)(
    _In_ PPH_PLUGIN_MENU_ITEM MenuItem
    );
typedef PH_PLUGIN_MENU_ITEM_DELETE_FUNCTION *PPH_PLUGIN_MENU_ITEM_DELETE_FUNCTION;

typedef struct _PH_PLUGIN_MENU_ITEM
{
    PPH_PLUGIN Plugin;
    ULONG Id;
    ULONG Reserved1;
    PVOID Context;

    HWND OwnerWindow; // valid only when the menu item is chosen
    PVOID Reserved2;
    PVOID Reserved3;
    PPH_PLUGIN_MENU_ITEM_DELETE_FUNCTION DeleteFunction; // valid only for EMENU-based menu items
} PH_PLUGIN_MENU_ITEM, *PPH_PLUGIN_MENU_ITEM;

// Location
#define PH_MENU_ITEM_LOCATION_SYSTEM 0
#define PH_MENU_ITEM_LOCATION_VIEW 1
#define PH_MENU_ITEM_LOCATION_TOOLS 2
#define PH_MENU_ITEM_LOCATION_USERS 3
#define PH_MENU_ITEM_LOCATION_HELP 4

typedef struct _PH_PLUGIN_SYSTEM_STATISTICS
{
    PSYSTEM_PERFORMANCE_INFORMATION Performance;

    ULONG NumberOfProcesses;
    ULONG NumberOfThreads;
    ULONG NumberOfHandles;

    FLOAT CpuKernelUsage;
    FLOAT CpuUserUsage;

    PH_UINT64_DELTA IoReadDelta;
    PH_UINT64_DELTA IoWriteDelta;
    PH_UINT64_DELTA IoOtherDelta;

    ULONG CommitPages;
    ULONG PhysicalPages;

    HANDLE MaxCpuProcessId;
    HANDLE MaxIoProcessId;

    PPH_CIRCULAR_BUFFER_FLOAT CpuKernelHistory;
    PPH_CIRCULAR_BUFFER_FLOAT CpuUserHistory;
    PPH_CIRCULAR_BUFFER_FLOAT *CpusKernelHistory;
    PPH_CIRCULAR_BUFFER_FLOAT *CpusUserHistory;
    PPH_CIRCULAR_BUFFER_ULONG64 IoReadHistory;
    PPH_CIRCULAR_BUFFER_ULONG64 IoWriteHistory;
    PPH_CIRCULAR_BUFFER_ULONG64 IoOtherHistory;
    PPH_CIRCULAR_BUFFER_ULONG CommitHistory;
    PPH_CIRCULAR_BUFFER_ULONG PhysicalHistory;
    PPH_CIRCULAR_BUFFER_ULONG MaxCpuHistory; // ID of max. CPU process
    PPH_CIRCULAR_BUFFER_ULONG MaxIoHistory; // ID of max. I/O process
    PPH_CIRCULAR_BUFFER_FLOAT MaxCpuUsageHistory;
    PPH_CIRCULAR_BUFFER_ULONG64 MaxIoReadOtherHistory;
    PPH_CIRCULAR_BUFFER_ULONG64 MaxIoWriteHistory;
} PH_PLUGIN_SYSTEM_STATISTICS, *PPH_PLUGIN_SYSTEM_STATISTICS;

PHAPPAPI
VOID
NTAPI
PhPluginGetSystemStatistics(
    _Out_ PPH_PLUGIN_SYSTEM_STATISTICS Statistics
    );

PHAPPAPI
PPH_EMENU_ITEM
NTAPI
PhPluginCreateEMenuItem(
    _In_ PPH_PLUGIN Plugin,
    _In_ ULONG Flags,
    _In_ ULONG Id,
    _In_ PCWSTR Text,
    _In_opt_ PVOID Context
    );

PHAPPAPI
BOOLEAN
NTAPI
PhPluginAddMenuHook(
    _Inout_ PPH_PLUGIN_MENU_INFORMATION MenuInfo,
    _In_ PPH_PLUGIN Plugin,
    _In_opt_ PVOID Context
    );
// end_phapppub

VOID
NTAPI
PhPluginInitializeMenuInfo(
    _Out_ PPH_PLUGIN_MENU_INFORMATION MenuInfo,
    _In_opt_ PPH_EMENU Menu,
    _In_ HWND OwnerWindow,
    _In_ ULONG Flags
    );

BOOLEAN
NTAPI
PhPluginTriggerEMenuItem(
    _In_ PPH_PLUGIN_MENU_INFORMATION MenuInfo,
    _In_ PPH_EMENU_ITEM Item
    );

// begin_phapppub
PHAPPAPI
BOOLEAN
NTAPI
PhPluginAddTreeNewColumn(
    _In_ PPH_PLUGIN Plugin,
    _In_ PVOID CmData,
    _In_ PPH_TREENEW_COLUMN Column,
    _In_ ULONG SubId,
    _In_opt_ PVOID Context,
    _In_opt_ PPH_PLUGIN_TREENEW_SORT_FUNCTION SortFunction
    );

PHAPPAPI
VOID
NTAPI
PhPluginSetObjectExtension(
    _In_ PPH_PLUGIN Plugin,
    _In_ PH_EM_OBJECT_TYPE ObjectType,
    _In_ ULONG ExtensionSize,
    _In_opt_ PPH_EM_OBJECT_CALLBACK CreateCallback,
    _In_opt_ PPH_EM_OBJECT_CALLBACK DeleteCallback
    );

PHAPPAPI
PVOID
NTAPI
PhPluginGetObjectExtension(
    _In_ PPH_PLUGIN Plugin,
    _In_ PVOID Object,
    _In_ PH_EM_OBJECT_TYPE ObjectType
    );

PHAPPAPI
VOID
NTAPI
PhPluginEnableTreeNewNotify(
    _In_ PPH_PLUGIN Plugin,
    _In_ PVOID CmData
    );

PHAPPAPI
NTSTATUS
NTAPI
PhPluginQueryPhSvc(
    _Out_ PPH_PLUGIN_PHSVC_CLIENT Client
    );

PHAPPAPI
NTSTATUS
NTAPI
PhPluginCallPhSvc(
    _In_ PPH_PLUGIN Plugin,
    _In_ ULONG SubId,
    _In_reads_bytes_opt_(InLength) PVOID InBuffer,
    _In_ ULONG InLength,
    _Out_writes_bytes_opt_(OutLength) PVOID OutBuffer,
    _In_ ULONG OutLength
    );

PHAPPAPI
PPH_STRING
NTAPI
PhGetPluginName(
    _In_ PPH_PLUGIN Plugin
    );

PHAPPAPI
PPH_STRING
NTAPI
PhGetPluginFileName(
    _In_ PPH_PLUGIN Plugin
    );

_Function_class_(PH_PLUGIN_ENUMERATE)
typedef NTSTATUS (NTAPI PH_PLUGIN_ENUMERATE)(
    _In_ PPH_PLUGIN Information,
    _In_opt_ PVOID Context
    );
typedef PH_PLUGIN_ENUMERATE *PPH_PLUGIN_ENUMERATE;

PHAPPAPI
VOID
NTAPI
PhEnumeratePlugins(
    _In_ PPH_PLUGIN_ENUMERATE Callback,
    _In_opt_ PVOID Context
    );
// end_phapppub

// begin_phapppub
// Hardware sensor sources

typedef enum _PH_HW_SENSOR_TYPE
{
    PhHwSensorTypeTemperature, // degrees Celsius
    PhHwSensorTypePower, // watts
    PhHwSensorTypeClock, // MHz
    PhHwSensorTypeVoltage, // volts
    PhHwSensorTypeCurrent, // amperes
    PhHwSensorTypeFan, // RPM
    PhHwSensorTypeControl, // percent (fan duty, load)
    PhHwSensorTypeBandwidth, // MB/s (10^6 bytes)
    PhHwSensorTypeSoundLevel, // dB
    PhHwSensorTypeState, // 0 no, 1 yes
    PhHwSensorTypeDuration, // hours
    PhHwSensorTypeEnergy, // watt-hours
    PhHwSensorTypeFlow, // litres per hour
    PhHwSensorTypePressure, // bar
    PhHwSensorTypeConductivity, // microsiemens per centimetre
    PhHwSensorTypeMaximum
} PH_HW_SENSOR_TYPE;

#define PH_HW_SENSOR_REPORT_HISTORY 0x1 // keep a history graph; read on the first report

/**
 * \brief One sensor value. Names are copied on the first report (at most 128 characters).
 *
 * \details Ignored when Size is too small, Type or a Flags bit is unknown, a name is NULL or Value
 * is not finite. ComponentClass is read only when Size covers it.
 */
typedef struct _PH_HW_SENSOR_REPORT
{
    ULONG Size; // sizeof(PH_HW_SENSOR_REPORT)
    ULONG Flags; // PH_HW_SENSOR_REPORT_*
    ULONG ComponentId; // chosen by the source; sensors with the same ID share a component
    ULONG Type; // PH_HW_SENSOR_TYPE
    PCWSTR ComponentName;
    PCWSTR SensorName;
    ULONG SensorId; // chosen by the source; unique within the component and type
    FLOAT Value; // in the unit of Type
    const GUID* ComponentClass; // optional: the device setup class whose icon marks the component (GUID_DEVCLASS_*)
} PH_HW_SENSOR_REPORT, *PPH_HW_SENSOR_REPORT;
typedef const PH_HW_SENSOR_REPORT* PCPH_HW_SENSOR_REPORT;

_Function_class_(PH_HW_SENSOR_REPORT_FUNCTION)
typedef VOID (NTAPI PH_HW_SENSOR_REPORT_FUNCTION)(
    _In_ PVOID ReportContext,
    _In_ PCPH_HW_SENSOR_REPORT Report
    );
typedef PH_HW_SENSOR_REPORT_FUNCTION *PPH_HW_SENSOR_REPORT_FUNCTION;

/**
 * \brief Reports the current sensor values of a source.
 *
 * \details Called once per update on the hardware provider thread while hardware sensors are enabled,
 * never concurrently. It may read the hardware; it must not register or unregister a source or wait
 * for the main thread. Report and ReportContext are valid only during the call; an unreported sensor
 * shows no current value.
 */
_Function_class_(PH_HW_SENSOR_SOURCE_CALLBACK)
typedef VOID (NTAPI PH_HW_SENSOR_SOURCE_CALLBACK)(
    _In_ PPH_HW_SENSOR_REPORT_FUNCTION Report,
    _In_ PVOID ReportContext,
    _In_opt_ PVOID Context
    );
typedef PH_HW_SENSOR_SOURCE_CALLBACK *PPH_HW_SENSOR_SOURCE_CALLBACK;

/**
 * \brief Appends the state of a source to the hardware report, as plain text lines.
 *
 * \details Called while a report is created, never concurrently with the source callback. The same
 * restrictions apply.
 */
_Function_class_(PH_HW_SENSOR_SOURCE_DIAGNOSTICS_CALLBACK)
typedef VOID (NTAPI PH_HW_SENSOR_SOURCE_DIAGNOSTICS_CALLBACK)(
    _Inout_ PPH_STRING_BUILDER Builder,
    _In_opt_ PVOID Context
    );
typedef PH_HW_SENSOR_SOURCE_DIAGNOSTICS_CALLBACK *PPH_HW_SENSOR_SOURCE_DIAGNOSTICS_CALLBACK;

// Rejected when Size does not reach Context; fields past Size are zero, extra fields of a larger Size are ignored.
typedef struct _PH_HW_SENSOR_SOURCE
{
    ULONG Size; // sizeof(PH_HW_SENSOR_SOURCE)
    ULONG Flags; // reserved, zero
    PPH_HW_SENSOR_SOURCE_CALLBACK Callback;
    PVOID Context;
    PPH_HW_SENSOR_SOURCE_DIAGNOSTICS_CALLBACK Diagnostics; // optional
} PH_HW_SENSOR_SOURCE, *PPH_HW_SENSOR_SOURCE;
typedef const PH_HW_SENSOR_SOURCE* PCPH_HW_SENSOR_SOURCE;

// Owned by the plugin; unregister at the latest from PluginCallbackUnload.
typedef struct _PH_HW_SENSOR_SOURCE_REGISTRATION *PPH_HW_SENSOR_SOURCE_REGISTRATION;

PHAPPAPI
NTSTATUS
NTAPI
PhRegisterHardwareSensorSource(
    _In_ PPH_PLUGIN Plugin,
    _In_ PCPH_HW_SENSOR_SOURCE Source,
    _Out_ PPH_HW_SENSOR_SOURCE_REGISTRATION* Registration
    );

PHAPPAPI
VOID
NTAPI
PhUnregisterHardwareSensorSource(
    _In_ _Post_invalid_ PPH_HW_SENSOR_SOURCE_REGISTRATION Registration
    );
// end_phapppub

#endif

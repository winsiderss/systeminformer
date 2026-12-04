/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2015
 *     dmex    2018-2026
 *
 */

#ifndef EXTTOOLS_H
#define EXTTOOLS_H

#include <phdk.h>
#include <extendedtoolsintf.h>
#include <phappresource.h>
#include <settings.h>
#include <mapldr.h>
#include <workqueue.h>
#include <searchbox.h>
#include <mapldr.h>

#include "resource.h"

#include "framemon.h"
#include "tpm.h"

// d3dkmddi requires the WDK (dmex)
#if defined(NTDDI_WIN10_CO) && (NTDDI_VERSION >= NTDDI_WIN10_CO)
#ifdef __has_include
#if __has_include (<dxmini.h>) && \
__has_include (<d3dkmddi.h>) && \
__has_include (<d3dkmthk.h>)
#include <dxmini.h>
#include <d3dkmddi.h>
#include <d3dkmthk.h>
#else
#include "d3dkmt/d3dkmthk.h"
#endif
#else
#include "d3dkmt/d3dkmthk.h"
#endif
#else
#include "d3dkmt/d3dkmthk.h"
#endif

#include <cfgmgr32.h>
#include <tbs.h>

typedef D3DKMT_HANDLE* PD3DKMT_HANDLE;

#define PH_RECORD_MAX_USAGE 1

EXTERN_C PPH_PLUGIN PluginInstance;
EXTERN_C LIST_ENTRY EtProcessBlockListHead;
EXTERN_C LIST_ENTRY EtNetworkBlockListHead;
EXTERN_C HWND ProcessTreeNewHandle;
EXTERN_C HWND NetworkTreeNewHandle;

EXTERN_C ULONG EtWindowsVersion;
EXTERN_C BOOLEAN EtIsExecutingInWow64;
EXTERN_C BOOLEAN EtGpuFahrenheitEnabled;
EXTERN_C BOOLEAN EtNpuFahrenheitEnabled;
EXTERN_C ULONG EtSampleCount;
EXTERN_C ULONG ProcessesUpdatedCount;

// The time actually spanned by the last process provider run, in milliseconds. Updated every tick
// from the provider updated event, so it tracks the View -> Update Interval menu (which does not
// raise the settings-updated callback) and out-of-band (boosted) provider runs. (dmex)
EXTERN_C ULONG EtRateIntervalMs;
EXTERN_C USHORT EtMaxPrecisionUnit;
EXTERN_C BOOLEAN EtGraphShowText;
EXTERN_C BOOLEAN EtEnableScaleGraph;
EXTERN_C BOOLEAN EtEnableScaleText;
EXTERN_C BOOLEAN EtPropagateCpuUsage;
EXTERN_C BOOLEAN EtEnableAvxSupport;

#define PLUGIN_NAME L"ExtendedTools"
#define SETTING_NAME_DISK_TREE_LIST_COLUMNS (PLUGIN_NAME L".DiskTreeListColumns")
#define SETTING_NAME_DISK_TREE_LIST_SORT (PLUGIN_NAME L".DiskTreeListSort")
#define SETTING_NAME_ENABLE_GPUPERFCOUNTERS (PLUGIN_NAME L".EnableGpuPerformanceCounters")
#define SETTING_NAME_ENABLE_GPU_ADAPTER_STATS (PLUGIN_NAME L".EnableGpuAdapterStats")
#define SETTING_NAME_ENABLE_NPUPERFCOUNTERS (PLUGIN_NAME L".EnableNpuPerformanceCounters")
#define SETTING_NAME_ENABLE_DISKPERFCOUNTERS (PLUGIN_NAME L".EnableDiskPerformanceCounters")
#define SETTING_NAME_ENABLE_ETW_MONITOR (PLUGIN_NAME L".EnableEtwMonitor")
#define SETTING_NAME_ENABLE_GPU_MONITOR (PLUGIN_NAME L".EnableGpuMonitor")
#define SETTING_NAME_ENABLE_NPU_MONITOR (PLUGIN_NAME L".EnableNpuMonitor")
#define SETTING_NAME_ENABLE_FPS_MONITOR (PLUGIN_NAME L".EnableFpsMonitor")
#define SETTING_NAME_ENABLE_SYSINFO_GRAPHS (PLUGIN_NAME L".EnableSysInfoGraphs")
#define SETTING_NAME_UNLOADED_WINDOW_POSITION (PLUGIN_NAME L".UnloadedWindowPosition")
#define SETTING_NAME_UNLOADED_WINDOW_SIZE (PLUGIN_NAME L".UnloadedWindowSize")
#define SETTING_NAME_UNLOADED_COLUMNS (PLUGIN_NAME L".UnloadedListColumns")
#define SETTING_NAME_MODULE_SERVICES_WINDOW_POSITION (PLUGIN_NAME L".ModuleServiceWindowPosition")
#define SETTING_NAME_MODULE_SERVICES_WINDOW_SIZE (PLUGIN_NAME L".ModuleServiceWindowSize")
#define SETTING_NAME_MODULE_SERVICES_COLUMNS (PLUGIN_NAME L".ModuleServiceListColumns")
#define SETTING_NAME_GPU_DETAILS_WINDOW_POSITION (PLUGIN_NAME L".GpuDetailsWindowPosition")
#define SETTING_NAME_GPU_DETAILS_WINDOW_SIZE (PLUGIN_NAME L".GpuDetailsWindowSize")
#define SETTING_NAME_GPU_NODES_WINDOW_POSITION (PLUGIN_NAME L".GpuNodesWindowPosition")
#define SETTING_NAME_GPU_NODES_WINDOW_SIZE (PLUGIN_NAME L".GpuNodesWindowSize")
#define SETTING_NAME_NPU_NODES_WINDOW_POSITION (PLUGIN_NAME L".NpuNodesWindowPosition")
#define SETTING_NAME_NPU_NODES_WINDOW_SIZE (PLUGIN_NAME L".NpuNodesWindowSize")
#define SETTING_NAME_WSWATCH_WINDOW_POSITION (PLUGIN_NAME L".WsWatchWindowPosition")
#define SETTING_NAME_WSWATCH_WINDOW_SIZE (PLUGIN_NAME L".WsWatchWindowSize")
#define SETTING_NAME_WSWATCH_COLUMNS (PLUGIN_NAME L".WsWatchListColumns")
#define SETTING_NAME_TRAYICON_GUIDS (PLUGIN_NAME L".TrayIconGuids")
#define SETTING_NAME_TEMPERATURE_UNIT (PLUGIN_NAME L".TemperatureUnit")
#define SETTING_NAME_FW_TREE_LIST_COLUMNS (PLUGIN_NAME L".FwTreeColumns")
#define SETTING_NAME_FW_TREE_LIST_SORT (PLUGIN_NAME L".FwTreeSort")
#define SETTING_NAME_FW_IGNORE_PORTSCAN (PLUGIN_NAME L".FwIgnorePortScan")
#define SETTING_NAME_FW_IGNORE_LOOPBACK (PLUGIN_NAME L".FwIgnoreLoopback")
#define SETTING_NAME_FW_IGNORE_ALLOW (PLUGIN_NAME L".FwIgnoreAllow")
#define SETTING_NAME_FW_SESSION_GUID (PLUGIN_NAME L".FwSessionGuid")
#define SETTING_NAME_SHOWSYSINFOGRAPH (PLUGIN_NAME L".ToolbarShowSystemInfoGraph")
#define SETTING_NAME_WCT_TREE_LIST_COLUMNS (PLUGIN_NAME L".WaitChainTreeListColumns")
#define SETTING_NAME_WCT_WINDOW_POSITION (PLUGIN_NAME L".WaitChainWindowPosition")
#define SETTING_NAME_WCT_WINDOW_SIZE (PLUGIN_NAME L".WaitChainWindowSize")
#define SETTING_NAME_REPARSE_WINDOW_POSITION (PLUGIN_NAME L".ReparseWindowPosition")
#define SETTING_NAME_REPARSE_WINDOW_SIZE (PLUGIN_NAME L".ReparseWindowSize")
#define SETTING_NAME_REPARSE_LISTVIEW_COLUMNS (PLUGIN_NAME L".ReparseListViewColumns")
#define SETTING_NAME_REPARSE_OBJECTID_LISTVIEW_COLUMNS (PLUGIN_NAME L".ReparseObjidListViewColumns")
#define SETTING_NAME_REPARSE_SD_LISTVIEW_COLUMNS (PLUGIN_NAME L".ReparseSdListViewColumns")
#define SETTING_NAME_PIPE_ENUM_WINDOW_POSITION (PLUGIN_NAME L".PipeEnumWindowPosition")
#define SETTING_NAME_PIPE_ENUM_WINDOW_SIZE (PLUGIN_NAME L".PipeEnumWindowSize")
#define SETTING_NAME_PIPE_ENUM_LISTVIEW_COLUMNS (PLUGIN_NAME L".PipeEnumListViewColumns")
#define SETTING_NAME_PIPE_ENUM_LISTVIEW_COLUMNS_WITH_KSI (PLUGIN_NAME L".PipeEnumListViewColumnsWithKsi")
#define SETTING_NAME_PIPE_ENUM_WATCH_CHANGES (PLUGIN_NAME L".PipeEnumWatchChanges")
#define SETTING_NAME_OBJTYPES_WINDOW_POSITION (PLUGIN_NAME L".ObjectTypesWindowPosition")
#define SETTING_NAME_OBJTYPES_WINDOW_SIZE (PLUGIN_NAME L".ObjectTypesWindowSize")
#define SETTING_NAME_OBJTYPES_LISTVIEW_COLUMNS (PLUGIN_NAME L".ObjectTypesListViewColumns")
#define SETTING_NAME_FIRMWARE_WINDOW_POSITION (PLUGIN_NAME L".FirmwareWindowPosition")
#define SETTING_NAME_FIRMWARE_WINDOW_SIZE (PLUGIN_NAME L".FirmwareWindowSize")
#define SETTING_NAME_FIRMWARE_LISTVIEW_COLUMNS (PLUGIN_NAME L".FirmwareListViewColumns")
#define SETTING_NAME_OBJMGR_WINDOW_POSITION (PLUGIN_NAME L".ObjectManagerWindowPosition")
#define SETTING_NAME_OBJMGR_WINDOW_SIZE (PLUGIN_NAME L".ObjectManagerWindowSize")
#define SETTING_NAME_OBJMGR_COLUMNS (PLUGIN_NAME L".ObjectManagerWindowColumns")
#define SETTING_NAME_OBJMGR_LIST_SORT (PLUGIN_NAME L".ObjectManagerWindowListSort")
#define SETTING_NAME_OBJMGR_PROPERTIES_WINDOW_POSITION (PLUGIN_NAME L".ObjectManagerPropertiesWindowPosition")
#define SETTING_NAME_OBJMGR_LAST_PATH (PLUGIN_NAME L".ObjectManagerLastPath")
#define SETTING_NAME_OBJMGR_HISTORY (PLUGIN_NAME L".ObjectManagerHistory")
#define SETTING_NAME_ETW_DETAILS_COLUMNS (PLUGIN_NAME L".EtwDetailsColumns")
#define SETTING_NAME_ETW_PROPERTIES_POSITION (PLUGIN_NAME L".EtwPropertiesPosition")
#define SETTING_NAME_ETW_PROPERTIES_SIZE (PLUGIN_NAME L".EtwPropertiesSize")
#define SETTING_NAME_ETW_WINDOW_POSITION (PLUGIN_NAME L".EtwSessionsPosition")
#define SETTING_NAME_ETW_WINDOW_SIZE (PLUGIN_NAME L".EtwSessionsSize")
#define SETTING_NAME_ETW_SESSION_COLUMNS (PLUGIN_NAME L".EtwSessionColumns")
#define SETTING_NAME_ETW_PROVIDER_COLUMNS (PLUGIN_NAME L".EtwProviderColumns")
#define SETTING_NAME_ETW_SESSION_SORT (PLUGIN_NAME L".EtwSessionSort")
#define SETTING_NAME_ETW_PROVIDER_SORT (PLUGIN_NAME L".EtwProviderSort")

#define SETTING_NAME_POOL_WINDOW_POSITION (PLUGIN_NAME L".PoolWindowPosition")
#define SETTING_NAME_POOL_WINDOW_SIZE (PLUGIN_NAME L".PoolWindowSize")
#define SETTING_NAME_POOL_TREE_LIST_COLUMNS (PLUGIN_NAME L".PoolTreeViewColumns")
#define SETTING_NAME_POOL_TREE_LIST_SORT (PLUGIN_NAME L".PoolTreeViewSort")
#define SETTING_NAME_BIGPOOL_WINDOW_POSITION (PLUGIN_NAME L".BigPoolWindowPosition")
#define SETTING_NAME_BIGPOOL_WINDOW_SIZE (PLUGIN_NAME L".BigPoolWindowSize")
#define SETTING_NAME_TPM_WINDOW_POSITION (PLUGIN_NAME L".TpmWindowPosition")
#define SETTING_NAME_TPM_WINDOW_SIZE (PLUGIN_NAME L".TpmWindowSize")
#define SETTING_NAME_TPM_LISTVIEW_COLUMNS (PLUGIN_NAME L".TpmListViewColumns")
#define SETTING_NAME_WBCL_WINDOW_POSITION (PLUGIN_NAME L".WbclWindowPosition")
#define SETTING_NAME_WBCL_WINDOW_SIZE (PLUGIN_NAME L".WbclWindowSize")
#define SETTING_NAME_WBCL_LISTVIEW_COLUMNS (PLUGIN_NAME L".WbclListViewColumns")
#define SETTING_NAME_PROCTRACE_WINDOW_POSITION (PLUGIN_NAME L".ProcessTraceWindowPosition")
#define SETTING_NAME_PROCTRACE_WINDOW_SIZE (PLUGIN_NAME L".ProcessTraceWindowSize")
#define SETTING_NAME_PROCTRACE_COLUMNS (PLUGIN_NAME L".ProcessTraceListColumns")
#define SETTING_NAME_FIRMWARE_CERT_WINDOW_POSITION (PLUGIN_NAME L".FirmwareCertWindowPosition")
#define SETTING_NAME_FIRMWARE_CERT_WINDOW_SIZE (PLUGIN_NAME L".FirmwareCertWindowSize")
#define SETTING_NAME_FIRMWARE_CERT_LISTVIEW_COLUMNS (PLUGIN_NAME L".FirmwareCertListViewColumns")
#define SETTING_NAME_FIRMWARE_CERT_LISTVIEW_GROUPS (PLUGIN_NAME L".FirmwareCertListViewGroups")
#define SETTING_NAME_ATTESTATION_WINDOW_POSITION (PLUGIN_NAME L".AttestationWindowPosition")
#define SETTING_NAME_ATTESTATION_WINDOW_SIZE (PLUGIN_NAME L".AttestationWindowSize")
#define SETTING_NAME_ATTESTATION_LISTVIEW_COLUMNS (PLUGIN_NAME L".AttestationListViewColumns")
#define SETTING_NAME_SMBIOS_WINDOW_POSITION (PLUGIN_NAME L".SMBIOSWindowPosition")
#define SETTING_NAME_SMBIOS_WINDOW_SIZE (PLUGIN_NAME L".SMBIOSWindowSize")
#define SETTING_NAME_SMBIOS_INFO_COLUMNS (PLUGIN_NAME L".SMBIOSListViewColumns")
#define SETTING_NAME_SMBIOS_SHOW_UNDEFINED_TYPES (PLUGIN_NAME L".SMBIOSShowUndefinedTypes")
#define SETTING_NAME_ACPI_WINDOW_POSITION (PLUGIN_NAME L".ACPIWindowPosition")
#define SETTING_NAME_ACPI_WINDOW_SIZE (PLUGIN_NAME L".ACPIWindowSize")
#define SETTING_NAME_ACPI_INFO_COLUMNS (PLUGIN_NAME L".ACPIListViewColumns")
#define SETTING_NAME_POWER_POLICIES_WINDOW_POSITION (PLUGIN_NAME L".PowerPoliciesWindowPosition")
#define SETTING_NAME_POWER_POLICIES_WINDOW_SIZE (PLUGIN_NAME L".PowerPoliciesWindowSize")
#define SETTING_NAME_POWER_POLICIES_LISTVIEW_COLUMNS (PLUGIN_NAME L".PowerPoliciesListViewColumns")
#define SETTING_NAME_POWER_GRID_WINDOW_POSITION (PLUGIN_NAME L".PowerGridWindowPosition")
#define SETTING_NAME_POWER_GRID_WINDOW_SIZE (PLUGIN_NAME L".PowerGridWindowSize")
#define SETTING_NAME_POWER_GRID_LISTVIEW_COLUMNS (PLUGIN_NAME L".PowerGridListViewColumns")
#define SETTING_NAME_SRUM_WINDOW_POSITION (PLUGIN_NAME L".SrumWindowPosition")
#define SETTING_NAME_SRUM_WINDOW_SIZE (PLUGIN_NAME L".SrumWindowSize")
#define SETTING_NAME_SRUM_LISTVIEW_COLUMNS (PLUGIN_NAME L".SrumListViewColumns")
#define SETTING_NAME_CACHE_LATENCY_WINDOW_POSITION (PLUGIN_NAME L".CacheLatencyWindowPosition")
#define SETTING_NAME_CACHE_LATENCY_WINDOW_SIZE (PLUGIN_NAME L".CacheLatencyWindowSize")
#define SETTING_NAME_CACHE_LATENCY_LISTVIEW_COLUMNS (PLUGIN_NAME L".CacheLatencyTableListViewColumns")
#define SETTING_NAME_CACHE_LATENCY_WINDOW_TAB (PLUGIN_NAME L".CacheLatencyWindowTab")
#define SETTING_NAME_CACHE_LATENCY_GRAPH_COLUMNS (PLUGIN_NAME L".CacheLatencyGraphColumns")
#define SETTING_NAME_EXPLORER_WINDOW_POSITION (PLUGIN_NAME L".ExplorerWindowPosition")
#define SETTING_NAME_EXPLORER_WINDOW_SIZE (PLUGIN_NAME L".ExplorerWindowSize")
#define SETTING_NAME_STARTUP_TASKS_WINDOW_POSITION (PLUGIN_NAME L".StartupTasksWindowPosition")
#define SETTING_NAME_STARTUP_TASKS_WINDOW_SIZE (PLUGIN_NAME L".StartupTasksWindowSize")
#define SETTING_NAME_STARTUP_TASKS_LISTVIEW_COLUMNS (PLUGIN_NAME L".StartupTasksListViewColumns")
#define SETTING_NAME_ENVIRONMENT_VARIABLES_WINDOW_POSITION (PLUGIN_NAME L".EnvironmentVariablesWindowPosition")
#define SETTING_NAME_ENVIRONMENT_VARIABLES_WINDOW_SIZE (PLUGIN_NAME L".EnvironmentVariablesWindowSize")
#define SETTING_NAME_ENVIRONMENT_VARIABLES_LIST_VIEW_COLUMNS (PLUGIN_NAME L".EnvironmentVariablesListViewColumns")
VOID EtLoadSettings(
    VOID
    );

// phsvc extensions

typedef enum _ET_PHSVC_API_NUMBER
{
    EtPhSvcGetProcessUnloadedDllsApiNumber = 1
} ET_PHSVC_API_NUMBER;

typedef union _ET_PHSVC_API_GETWOW64THREADAPPDOMAIN
{
    struct
    {
        ULONG ProcessId;
        PH_RELATIVE_STRINGREF Data; // out
    } i;
    struct
    {
        ULONG DataLength;
    } o;
} ET_PHSVC_API_GETWOW64THREADAPPDOMAIN, *PET_PHSVC_API_GETWOW64THREADAPPDOMAIN;

VOID DispatchPhSvcRequest(
    _In_ PVOID Parameter
    );

NTSTATUS CallGetProcessUnloadedDlls(
    _In_ HANDLE ProcessId,
    _Out_ PPH_BYTES *UnloadedDlls
    );

#define ET_UPDATE_PROCESS_STATISTICS_MINMAX(Minimum, Maximum, Difference, Value) \
    if ((Value) != 0 && ((Minimum) == 0 || (Value) < (Minimum))) \
        (Minimum) = (Value); \
    if ((Value) != 0 && ((Maximum) == 0 || (Value) > (Maximum))) \
        (Maximum) = (Value); \
    (Difference) = (Maximum) - (Minimum);

// Disk item

#define HISTORY_SIZE 60

typedef struct _ET_DISK_ITEM
{
    LIST_ENTRY AgeListEntry;
    ULONG AddTime;
    ULONG FreshTime;

    HANDLE ProcessId;
    PVOID FileObject;
    PPH_STRING FileName;
    PPH_STRING FileNameWin32;
    PPH_STRING ProcessName;
    WCHAR ProcessIdString[PH_INT32_STR_LEN_1];

    PPH_PROCESS_ITEM ProcessItem;
    ULONG_PTR ProcessIconIndex;
    BOOLEAN ProcessIconValid;

    PPH_PROCESS_RECORD ProcessRecord;

    ULONG IoPriority;
    ULONG ResponseTimeCount;
    FLOAT ResponseTimeTotal; // in milliseconds
    FLOAT ResponseTimeAverage;

    ULONG64 ReadTotal;
    ULONG64 WriteTotal;
    ULONG64 ReadDelta;
    ULONG64 WriteDelta;
    ULONG64 ReadAverage;
    ULONG64 WriteAverage;

    ULONG64 ReadHistory[HISTORY_SIZE];
    ULONG64 WriteHistory[HISTORY_SIZE];
    ULONG HistoryCount;
    ULONG HistoryPosition;
} ET_DISK_ITEM, *PET_DISK_ITEM;

// Disk node

#define ETDSTNC_NAME 0
#define ETDSTNC_PID 1
#define ETDSTNC_FILE 2
#define ETDSTNC_READRATEAVERAGE 3
#define ETDSTNC_WRITERATEAVERAGE 4
#define ETDSTNC_TOTALRATEAVERAGE 5
#define ETDSTNC_IOPRIORITY 6
#define ETDSTNC_RESPONSETIME 7
#define ETDSTNC_ORIGINALNAME 8
#define ETDSTNC_READRATE 9
#define ETDSTNC_WRITERATE 10
#define ETDSTNC_TOTALRATE 11
#define ETDSTNC_READBYTES 12
#define ETDSTNC_WRITEBYTES 13
#define ETDSTNC_TOTALBYTES 14
#define ETDSTNC_MAXIMUM 15

typedef struct _ET_DISK_NODE
{
    PH_TREENEW_NODE Node;

    PET_DISK_ITEM DiskItem;

    PPH_STRING TooltipText;
    PPH_STRING ProcessNameText;
    PH_STRINGREF TextCache[ETDSTNC_MAXIMUM];

    WCHAR ReadRateAverageText[PH_INT64_STR_LEN_1 + 5];
    WCHAR WriteRateAverageText[PH_INT64_STR_LEN_1 + 5];
    WCHAR TotalRateAverageText[PH_INT64_STR_LEN_1 + 5];
    WCHAR ReadRateText[PH_INT64_STR_LEN_1 + 5];
    WCHAR WriteRateText[PH_INT64_STR_LEN_1 + 5];
    WCHAR TotalRateText[PH_INT64_STR_LEN_1 + 5];
    WCHAR ReadBytesText[PH_INT64_STR_LEN_1 + 5];
    WCHAR WriteBytesText[PH_INT64_STR_LEN_1 + 5];
    WCHAR TotalBytesText[PH_INT64_STR_LEN_1 + 5];
    WCHAR ResponseTimeText[PH_INT64_STR_LEN_1 + 5];
} ET_DISK_NODE, *PET_DISK_NODE;

// Process tree columns

#define ETPRTNC_DISKREADS 1
#define ETPRTNC_DISKWRITES 2
#define ETPRTNC_DISKREADBYTES 3
#define ETPRTNC_DISKWRITEBYTES 4
#define ETPRTNC_DISKTOTALBYTES 5
#define ETPRTNC_DISKREADSDELTA 6
#define ETPRTNC_DISKWRITESDELTA 7
#define ETPRTNC_DISKREADBYTESDELTA 8
#define ETPRTNC_DISKWRITEBYTESDELTA 9
#define ETPRTNC_DISKTOTALBYTESDELTA 10
#define ETPRTNC_NETWORKRECEIVES 11
#define ETPRTNC_NETWORKSENDS 12
#define ETPRTNC_NETWORKRECEIVEBYTES 13
#define ETPRTNC_NETWORKSENDBYTES 14
#define ETPRTNC_NETWORKTOTALBYTES 15
#define ETPRTNC_NETWORKRECEIVESDELTA 16
#define ETPRTNC_NETWORKSENDSDELTA 17
#define ETPRTNC_NETWORKRECEIVEBYTESDELTA 18
#define ETPRTNC_NETWORKSENDBYTESDELTA 19
#define ETPRTNC_NETWORKTOTALBYTESDELTA 20
#define ETPRTNC_HARDFAULTS 21
#define ETPRTNC_HARDFAULTSDELTA 22
#define ETPRTNC_PEAKTHREADS 23
#define ETPRTNC_GPU 24
#define ETPRTNC_GPUDEDICATEDBYTES 25
#define ETPRTNC_GPUSHAREDBYTES 26
#define ETPRTNC_DISKREADRATE 27
#define ETPRTNC_DISKWRITERATE 28
#define ETPRTNC_DISKTOTALRATE 29
#define ETPRTNC_NETWORKRECEIVERATE 30
#define ETPRTNC_NETWORKSENDRATE 31
#define ETPRTNC_NETWORKTOTALRATE 32
#define ETPRTNC_FPS 33
#define ETPRTNC_NPU 34
#define ETPRTNC_NPUDEDICATEDBYTES 35
#define ETPRTNC_NPUSHAREDBYTES 36
#define ETPRTNC_FIREWALLALLOWS 37
#define ETPRTNC_FIREWALLBLOCKS 38
#define ETPRTNC_FIREWALLALLOWSDELTA 39
#define ETPRTNC_FIREWALLBLOCKSDELTA 40
#define ETPRTNC_GPUDEDICATEDCOMMITTEDBYTES 41
#define ETPRTNC_GPUSHAREDCOMMITTEDBYTES 42
#define ETPRTNC_NPUDEDICATEDCOMMITTEDBYTES 43
#define ETPRTNC_NPUSHAREDCOMMITTEDBYTES 44
#define ETPRTNC_MAXIMUM 44
#define ETPRTNC_GPUADAPTER_FIRST 0x800
#define ETPRTNC_GPUNODE_FIRST 0x1000

// Network list columns

#define ETNETNC_RECEIVES 1
#define ETNETNC_SENDS 2
#define ETNETNC_RECEIVEBYTES 3
#define ETNETNC_SENDBYTES 4
#define ETNETNC_TOTALBYTES 5
#define ETNETNC_RECEIVESDELTA 6
#define ETNETNC_SENDSDELTA 7
#define ETNETNC_RECEIVEBYTESDELTA 8
#define ETNETNC_SENDBYTESDELTA 9
#define ETNETNC_TOTALBYTESDELTA 10
#define ETNETNC_FIREWALLSTATUS 11
#define ETNETNC_RECEIVERATE 12
#define ETNETNC_SENDRATE 13
#define ETNETNC_TOTALRATE 14
#define ETNETNC_MAXIMUM 14

typedef enum _ET_PROCESS_STATISTICS_CATEGORY
{
    ET_PROCESS_STATISTICS_CATEGORY_GPU,
    ET_PROCESS_STATISTICS_CATEGORY_DISK,
    ET_PROCESS_STATISTICS_CATEGORY_NETWORK,
    ET_PROCESS_STATISTICS_CATEGORY_NPU,
    ET_PROCESS_STATISTICS_CATEGORY_GPUADAPTER,
    ET_PROCESS_STATISTICS_CATEGORY_MAX
} ET_PROCESS_STATISTICS_CATEGORY;

typedef enum _ET_PROCESS_STATISTICS_INDEX
{
    ET_PROCESS_STATISTICS_INDEX_GPUTOTALDEDICATED,
    ET_PROCESS_STATISTICS_INDEX_GPUTOTALSHARED,
    ET_PROCESS_STATISTICS_INDEX_GPUTOTALCOMMIT,
    ET_PROCESS_STATISTICS_INDEX_GPUTOTAL,

    ET_PROCESS_STATISTICS_INDEX_DISKREADS,
    ET_PROCESS_STATISTICS_INDEX_DISKREADBYTES,
    ET_PROCESS_STATISTICS_INDEX_DISKREADBYTESDELTA,
    ET_PROCESS_STATISTICS_INDEX_DISKWRITES,
    ET_PROCESS_STATISTICS_INDEX_DISKWRITEBYTES,
    ET_PROCESS_STATISTICS_INDEX_DISKWRITEBYTESDELTA,
    ET_PROCESS_STATISTICS_INDEX_DISKTOTAL,
    ET_PROCESS_STATISTICS_INDEX_DISKTOTALBYTES,
    ET_PROCESS_STATISTICS_INDEX_DISKTOTALBYTESDELTA,

    ET_PROCESS_STATISTICS_INDEX_NETWORKREADS,
    ET_PROCESS_STATISTICS_INDEX_NETWORKREADBYTES,
    ET_PROCESS_STATISTICS_INDEX_NETWORKREADBYTESDELTA,
    ET_PROCESS_STATISTICS_INDEX_NETWORKWRITES,
    ET_PROCESS_STATISTICS_INDEX_NETWORKWRITEBYTES,
    ET_PROCESS_STATISTICS_INDEX_NETWORKWRITEBYTESDELTA,
    ET_PROCESS_STATISTICS_INDEX_NETWORKTOTAL,
    ET_PROCESS_STATISTICS_INDEX_NETWORKTOTALBYTES,
    ET_PROCESS_STATISTICS_INDEX_NETWORKTOTALBYTESDELTA,

    ET_PROCESS_STATISTICS_INDEX_NPUTOTALDEDICATED,
    ET_PROCESS_STATISTICS_INDEX_NPUTOTALSHARED,
    ET_PROCESS_STATISTICS_INDEX_NPUTOTALCOMMIT,
    ET_PROCESS_STATISTICS_INDEX_NPUTOTAL,

    ET_PROCESS_STATISTICS_INDEX_GPUVIRTUALMEMORY,
    ET_PROCESS_STATISTICS_INDEX_GPUEVICTED,
    ET_PROCESS_STATISTICS_INDEX_GPUDMASIZE,
    ET_PROCESS_STATISTICS_INDEX_GPUDMAALLOCLIST,
    ET_PROCESS_STATISTICS_INDEX_GPUDMAPATCHLIST,
    ET_PROCESS_STATISTICS_INDEX_GPUINTERFERENCE,
    ET_PROCESS_STATISTICS_INDEX_GPUVIDPNSOURCES,

    ET_PROCESS_STATISTICS_INDEX_MAX
} ET_PROCESS_STATISTICS_INDEX;

#define ET_PROCESS_STATISTICS_PARAM(Index) ((ULONG)(0x40000000ul | (ULONG)(Index)))

// Firewall status

typedef enum _ET_FIREWALL_STATUS
{
    FirewallUnknownStatus,
    FirewallAllowedNotRestricted,
    FirewallAllowedRestricted,
    FirewallNotAllowedNotRestricted,
    FirewallNotAllowedRestricted,
    FirewallMaximumStatus
} ET_FIREWALL_STATUS;

// Object extensions

typedef struct _ET_PROCESS_BLOCK
{
    LIST_ENTRY ListEntry;
    PPH_PROCESS_ITEM ProcessItem;
    PPH_PROCESS_NODE ProcessNode;

    BOOLEAN HaveDiskSample;
    BOOLEAN HaveNetworkSample;

    // Disk/Network

    ULONG64 DiskReadCount;
    ULONG64 DiskWriteCount;
    ULONG64 NetworkReceiveCount;
    ULONG64 NetworkSendCount;

    ULONG64 DiskReadRaw;
    ULONG64 DiskWriteRaw;
    //ULONG64 LastDiskReadValue;
    //ULONG64 LastDiskWriteValue;
    ULONG64 NetworkReceiveRaw;
    ULONG64 NetworkSendRaw;

    ULONG64 CurrentDiskRead;
    ULONG64 CurrentDiskWrite;
    ULONG64 CurrentNetworkSend;
    ULONG64 CurrentNetworkReceive;

    PH_CIRCULAR_BUFFER_ULONG64 DiskReadHistory;
    PH_CIRCULAR_BUFFER_ULONG64 DiskWriteHistory;
    PH_CIRCULAR_BUFFER_ULONG64 NetworkSendHistory;
    PH_CIRCULAR_BUFFER_ULONG64 NetworkReceiveHistory;

    PH_UINT64_DELTA DiskReadDelta;
    PH_UINT64_DELTA DiskReadRawDelta;
    PH_UINT64_DELTA DiskWriteDelta;
    PH_UINT64_DELTA DiskWriteRawDelta;
    PH_UINT64_DELTA NetworkReceiveDelta;
    PH_UINT64_DELTA NetworkReceiveRawDelta;
    PH_UINT64_DELTA NetworkSendDelta;
    PH_UINT64_DELTA NetworkSendRawDelta;

    ULONG64 DiskReadCountMin; ULONG64 DiskReadCountMax; ULONG64 DiskReadCountDiff;
    ULONG64 DiskReadRawMin; ULONG64 DiskReadRawMax; ULONG64 DiskReadRawDiff;
    ULONG64 DiskReadRawDeltaMin; ULONG64 DiskReadRawDeltaMax; ULONG64 DiskReadRawDeltaDiff;
    ULONG64 DiskWriteCountMin; ULONG64 DiskWriteCountMax; ULONG64 DiskWriteCountDiff;
    ULONG64 DiskWriteRawMin; ULONG64 DiskWriteRawMax; ULONG64 DiskWriteRawDiff;
    ULONG64 DiskWriteRawDeltaMin; ULONG64 DiskWriteRawDeltaMax; ULONG64 DiskWriteRawDeltaDiff;
    ULONG64 DiskTotalCountMin; ULONG64 DiskTotalCountMax; ULONG64 DiskTotalCountDiff;
    ULONG64 DiskTotalRawMin; ULONG64 DiskTotalRawMax; ULONG64 DiskTotalRawDiff;
    ULONG64 DiskTotalRawDeltaMin; ULONG64 DiskTotalRawDeltaMax; ULONG64 DiskTotalRawDeltaDiff;

    ULONG64 NetworkReceiveCountMin; ULONG64 NetworkReceiveCountMax; ULONG64 NetworkReceiveCountDiff;
    ULONG64 NetworkReceiveRawMin; ULONG64 NetworkReceiveRawMax; ULONG64 NetworkReceiveRawDiff;
    ULONG64 NetworkReceiveRawDeltaMin; ULONG64 NetworkReceiveRawDeltaMax; ULONG64 NetworkReceiveRawDeltaDiff;
    ULONG64 NetworkSendCountMin; ULONG64 NetworkSendCountMax; ULONG64 NetworkSendCountDiff;
    ULONG64 NetworkSendRawMin; ULONG64 NetworkSendRawMax; ULONG64 NetworkSendRawDiff;
    ULONG64 NetworkSendRawDeltaMin; ULONG64 NetworkSendRawDeltaMax; ULONG64 NetworkSendRawDeltaDiff;
    ULONG64 NetworkTotalCountMin; ULONG64 NetworkTotalCountMax; ULONG64 NetworkTotalCountDiff;
    ULONG64 NetworkTotalRawMin; ULONG64 NetworkTotalRawMax; ULONG64 NetworkTotalRawDiff;
    ULONG64 NetworkTotalRawDeltaMin; ULONG64 NetworkTotalRawDeltaMax; ULONG64 NetworkTotalRawDeltaDiff;

    // GPU

    PH_UINT64_DELTA GpuRunningTimeDelta;
    PPH_UINT64_DELTA GpuNodesRunningTimeDelta;
    PFLOAT GpuNodesUtilization;
    PBOOLEAN GpuNodesTextCacheValid;
    PSIZE_T GpuNodesTextCacheLength;
    PWCHAR GpuNodesTextCache;
    //PPH_CIRCULAR_BUFFER_FLOAT GpuTotalNodesHistory;

    FLOAT GpuCurrentUsage;
    ULONG GpuCurrentMemUsage;
    ULONG GpuCurrentMemSharedUsage;
    ULONG GpuCurrentCommitUsage;
    PH_CIRCULAR_BUFFER_FLOAT GpuHistory;
    PH_CIRCULAR_BUFFER_ULONG GpuMemoryHistory;
    PH_CIRCULAR_BUFFER_ULONG GpuMemorySharedHistory;
    PH_CIRCULAR_BUFFER_ULONG GpuCommittedHistory;

    FLOAT GpuNodeUtilization;
    ULONG64 GpuDedicatedUsage;
    ULONG64 GpuSharedUsage;
    ULONG64 GpuCommitUsage;
    ULONG64 GpuDedicatedCommitted;
    ULONG64 GpuSharedCommitted;
    ULONG64 GpuDedicatedUsageMin; ULONG64 GpuDedicatedUsageMax; ULONG64 GpuDedicatedUsageDiff;
    ULONG64 GpuSharedUsageMin; ULONG64 GpuSharedUsageMax; ULONG64 GpuSharedUsageDiff;
    ULONG64 GpuCommitUsageMin; ULONG64 GpuCommitUsageMax; ULONG64 GpuCommitUsageDiff;
    ULONG64 GpuTotalUsageMin; ULONG64 GpuTotalUsageMax; ULONG64 GpuTotalUsageDiff;

    // GPU PROCESS_ADAPTER diagnostics (populated only when EtGpuAdapterStatsEnabled)
    ULONG GpuVirtualMemoryUsage;
    ULONG GpuVidPnSourceCount;
    ULONG64 GpuTotalBytesEvicted;
    ULONG64 GpuDmaBufferSize;
    ULONG GpuDmaAllocationListBytes;
    ULONG GpuDmaPatchLocationListBytes;
    ULONG64 GpuInterferenceTotal;

    // NPU

    PH_UINT64_DELTA NpuRunningTimeDelta;
    //PPH_UINT64_DELTA NpuTotalRunningTimeDelta;
    //PPH_CIRCULAR_BUFFER_FLOAT NpuTotalNodesHistory;

    FLOAT NpuCurrentUsage;
    ULONG NpuCurrentMemUsage;
    ULONG NpuCurrentMemSharedUsage;
    ULONG NpuCurrentCommitUsage;
    PH_CIRCULAR_BUFFER_FLOAT NpuHistory;
    PH_CIRCULAR_BUFFER_ULONG NpuMemoryHistory;
    PH_CIRCULAR_BUFFER_ULONG NpuMemorySharedHistory;
    PH_CIRCULAR_BUFFER_ULONG NpuCommittedHistory;

    FLOAT NpuNodeUtilization;
    ULONG64 NpuDedicatedUsage;
    ULONG64 NpuSharedUsage;
    ULONG64 NpuCommitUsage;
    ULONG64 NpuDedicatedCommitted;
    ULONG64 NpuSharedCommitted;

    // Frames

    FLOAT FramesPerSecond;
    FLOAT FramesLatency;
    FLOAT FramesMsBetweenPresents;
    FLOAT FramesMsInPresentApi;
    FLOAT FramesMsUntilRenderComplete;
    FLOAT FramesMsUntilDisplayed;
    FLOAT FramesDisplayLatency;
    USHORT FramesRuntime;
    USHORT FramesPresentMode;
    PH_CIRCULAR_BUFFER_FLOAT FramesPerSecondHistory;
    PH_CIRCULAR_BUFFER_FLOAT FramesLatencyHistory;
    PH_CIRCULAR_BUFFER_FLOAT FramesMsBetweenPresentsHistory;
    PH_CIRCULAR_BUFFER_FLOAT FramesMsInPresentApiHistory;
    PH_CIRCULAR_BUFFER_FLOAT FramesMsUntilRenderCompleteHistory;
    PH_CIRCULAR_BUFFER_FLOAT FramesMsUntilDisplayedHistory;
    PH_CIRCULAR_BUFFER_FLOAT FramesDisplayLatencyHistory;

    // Firewall

    ULONG64 FirewallAllowCount;
    ULONG64 FirewallBlockCount;
    PH_UINT64_DELTA FirewallAllowDelta;
    PH_UINT64_DELTA FirewallBlockDelta;
    PH_CIRCULAR_BUFFER_ULONG64 FirewallAllowHistory;
    PH_CIRCULAR_BUFFER_ULONG64 FirewallBlockHistory;

    ULONG ListViewGroupCache[ET_PROCESS_STATISTICS_CATEGORY_MAX + 1];
    ULONG ListViewRowCache[ET_PROCESS_STATISTICS_INDEX_MAX + 1];

    PH_QUEUED_LOCK TextCacheLock;
    BOOLEAN TextCacheValid[ETPRTNC_MAXIMUM + 1];
    SIZE_T TextCacheLength[ETPRTNC_MAXIMUM + 1];
    WCHAR TextCache[ETPRTNC_MAXIMUM + 1][64];
} ET_PROCESS_BLOCK, *PET_PROCESS_BLOCK;

typedef struct _ET_NETWORK_BLOCK
{
    LIST_ENTRY ListEntry;
    PPH_NETWORK_ITEM NetworkItem;
    BOOLEAN HaveFirstSample;

    ULONG64 ReceiveCount;
    ULONG64 SendCount;
    ULONG64 ReceiveRaw;
    ULONG64 SendRaw;

    union
    {
        struct
        {
            PH_UINT64_DELTA ReceiveDelta;
            PH_UINT64_DELTA ReceiveRawDelta;
            PH_UINT64_DELTA SendDelta;
            PH_UINT64_DELTA SendRawDelta;
        };
        PH_UINT64_DELTA Deltas[4];
    };

    ET_FIREWALL_STATUS FirewallStatus;

    union
    {
        BOOLEAN Flags;
        struct
        {
            BOOLEAN FirewallStatusValid : 1;
            BOOLEAN IsWow64Process : 1;
            BOOLEAN Spare : 6;
        };
    };

    PH_QUEUED_LOCK TextCacheLock;
    SIZE_T TextCacheLength[ETNETNC_MAXIMUM + 1];
    BOOLEAN TextCacheValid[ETNETNC_MAXIMUM + 1];
    WCHAR TextCache[ETNETNC_MAXIMUM + 1][64];
} ET_NETWORK_BLOCK, *PET_NETWORK_BLOCK;

// main

PET_PROCESS_BLOCK EtGetProcessBlock(
    _In_ PPH_PROCESS_ITEM ProcessItem
    );

PET_NETWORK_BLOCK EtGetNetworkBlock(
    _In_ PPH_NETWORK_ITEM NetworkItem
    );

// etwstat

// utils

VOID EtFormatInt64(
    _In_ ULONG64 Value,
    _In_ PET_PROCESS_BLOCK Block,
    _In_ PPH_PLUGIN_TREENEW_MESSAGE Message
    );

VOID EtFormatNetworkInt64(
    _In_ ULONG64 Value,
    _In_ PET_NETWORK_BLOCK Block,
    _In_ PPH_PLUGIN_TREENEW_MESSAGE Message
    );

VOID EtFormatSize(
    _In_ ULONG64 Value,
    _In_ PET_PROCESS_BLOCK Block,
    _In_ PPH_PLUGIN_TREENEW_MESSAGE Message
    );

VOID EtFormatNetworkSize(
    _In_ ULONG64 Value,
    _In_ PET_NETWORK_BLOCK Block,
    _In_ PPH_PLUGIN_TREENEW_MESSAGE Message
    );

VOID EtFormatDouble(
    _In_ FLOAT Value,
    _In_ PET_PROCESS_BLOCK Block,
    _In_ PPH_PLUGIN_TREENEW_MESSAGE Message
    );

ULONG64 EtCalculateRate(
    _In_ ULONG64 ValuePerPeriod
    );

VOID EtFormatRate(
    _In_ ULONG64 ValuePerPeriod,
    _In_ PET_PROCESS_BLOCK Block,
    _In_ PPH_PLUGIN_TREENEW_MESSAGE Message
    );

VOID EtFormatNetworkRate(
    _In_ ULONG64 ValuePerPeriod,
    _In_ PET_NETWORK_BLOCK Block,
    _In_ PPH_PLUGIN_TREENEW_MESSAGE Message
    );

NTSTATUS EtOpenAdapterFromDeviceName(
    _Out_ PD3DKMT_HANDLE AdapterHandle,
    _Out_opt_ PLUID AdapterLuid,
    _In_ PCWSTR DeviceName
    );

NTSTATUS EtCloseAdapterHandle(
    _In_ D3DKMT_HANDLE AdapterHandle
    );

NTSTATUS EtQueryAdapterInformation(
    _In_ D3DKMT_HANDLE AdapterHandle,
    _In_ KMTQUERYADAPTERINFOTYPE InformationClass,
    _Out_writes_bytes_opt_(InformationLength) PVOID Information,
    _In_ UINT32 InformationLength
    );

NTSTATUS EtAdapterEnumProcessList(
    _In_ LUID AdapterLuid,
    _In_ SIZE_T PreviousProcessCount,
    _Outptr_result_buffer_(*ProcessCount) PULONG* ProcessIds,
    _Out_ PSIZE_T ProcessCount
    );

NTSTATUS EtAdapterGetProcessList(
    _In_ LUID AdapterLuid,
    _In_ SIZE_T PreviousProcessCount,
    _Outptr_result_buffer_(*ProcessCount) PHANDLE* ProcessHandles,
    _Out_ PSIZE_T ProcessCount
    );

// HardwareDevices!_GX_ATTRIBUTES
typedef union _ET_ADAPTER_ATTRIBUTES
{
    struct
    {
        ULONG TypeGpu : 1;                // DXCORE_HARDWARE_TYPE_ATTRIBUTE_GPU
        ULONG TypeComputeAccelerator : 1; // DXCORE_HARDWARE_TYPE_ATTRIBUTE_COMPUTE_ACCELERATOR
        ULONG TypeNpu : 1;                // DXCORE_HARDWARE_TYPE_ATTRIBUTE_NPU
        ULONG TypeMediaAccelerator : 1;   // DXCORE_HARDWARE_TYPE_ATTRIBUTE_MEDIA_ACCELERATOR
        ULONG D3D11Graphics : 1;          // DXCORE_ADAPTER_ATTRIBUTE_D3D11_GRAPHICS
        ULONG D3D12Graphics : 1;          // DXCORE_ADAPTER_ATTRIBUTE_D3D12_GRAPHICS
        ULONG D3D12CoreCompute : 1;       // DXCORE_ADAPTER_ATTRIBUTE_D3D12_CORE_COMPUTE
        ULONG D3D12GenericML : 1;         // DXCORE_ADAPTER_ATTRIBUTE_D3D12_GENERIC_ML
        ULONG D3D12GenericMedia : 1;      // DXCORE_ADAPTER_ATTRIBUTE_D3D12_GENERIC_MEDIA
        ULONG WSL : 1;                    // DXCORE_ADAPTER_ATTRIBUTE_WSL
        ULONG Spare : 22;
    };

    ULONG Flags;
} ET_ADAPTER_ATTRIBUTES, *PET_ADAPTER_ATTRIBUTES;

NTSTATUS EtQueryAdapterAttributes(
    _In_ D3DKMT_HANDLE AdapterHandle,
    _Out_ PET_ADAPTER_ATTRIBUTES Attributes
    );

_Success_(return)
BOOLEAN EtQueryDeviceProperties(
    _In_ PPH_STRING DeviceInterface,
    _Out_opt_ PPH_STRING *Description,
    _Out_opt_ PPH_STRING *DriverDate,
    _Out_opt_ PPH_STRING *DriverVersion,
    _Out_opt_ PPH_STRING *LocationInfo,
    _Out_opt_ ULONG64 *InstalledMemory
    );

PPH_STRING EtGetNodeEngineTypeString(
    _In_ D3DKMT_NODEMETADATA* NodeMetaData
    );

BOOLEAN EtIsSoftwareDevice(
    _In_ D3DKMT_HANDLE AdapterHandle
    );

// etwmon

extern BOOLEAN EtEtwEnabled;
extern ULONG EtEtwStatus;

// etwstat

extern ULONG EtDiskReadCount;
extern ULONG EtDiskWriteCount;
extern ULONG EtNetworkReceiveCount;
extern ULONG EtNetworkSendCount;

extern PH_UINT32_DELTA EtDiskReadDelta;
extern PH_UINT32_DELTA EtDiskWriteDelta;
extern PH_UINT32_DELTA EtNetworkReceiveDelta;
extern PH_UINT32_DELTA EtNetworkSendDelta;

extern PH_UINT32_DELTA EtDiskReadCountDelta;
extern PH_UINT32_DELTA EtDiskWriteCountDelta;
extern PH_UINT32_DELTA EtNetworkReceiveCountDelta;
extern PH_UINT32_DELTA EtNetworkSendCountDelta;

extern PH_CIRCULAR_BUFFER_ULONG EtDiskReadHistory;
extern PH_CIRCULAR_BUFFER_ULONG EtDiskWriteHistory;
extern PH_CIRCULAR_BUFFER_ULONG EtNetworkReceiveHistory;
extern PH_CIRCULAR_BUFFER_ULONG EtNetworkSendHistory;
extern PH_CIRCULAR_BUFFER_ULONG EtMaxDiskHistory;
extern PH_CIRCULAR_BUFFER_ULONG EtMaxNetworkHistory;
#ifdef PH_RECORD_MAX_USAGE
extern PH_CIRCULAR_BUFFER_ULONG64 PhMaxDiskUsageHistory;
extern PH_CIRCULAR_BUFFER_ULONG64 PhMaxNetworkUsageHistory;
#endif

VOID EtEtwStatisticsInitialization(
    VOID
    );

VOID EtEtwStatisticsUninitialization(
    VOID
    );

// etwdisk

extern BOOLEAN EtDiskEnabled;
extern ULONG EtRunCount;

extern PPH_OBJECT_TYPE EtDiskItemType;
extern PH_CALLBACK EtDiskItemAddedEvent;
extern PH_CALLBACK EtDiskItemModifiedEvent;
extern PH_CALLBACK EtDiskItemRemovedEvent;
extern PH_CALLBACK EtDiskItemsUpdatedEvent;

VOID EtInitializeDiskInformation(
    VOID
    );

PET_DISK_ITEM EtCreateDiskItem(
    VOID
    );

PET_DISK_ITEM EtReferenceDiskItem(
    _In_ HANDLE ProcessId,
    _In_ PVOID FileObject
    );

PPH_STRING EtFileObjectToFileName(
    _In_ PVOID FileObject
    );

// etwprprp

VOID EtProcessEtwPropertiesInitializing(
    _In_ PVOID Parameter
    );

// disktab

VOID EtInitializeDiskTab(
    VOID
    );

VOID EtLoadSettingsDiskTreeList(
    _In_ HWND WindowHandle
    );

VOID EtSaveSettingsDiskTreeList(
    _In_ HWND WindowHandle
    );

// gpumon

typedef struct _ETP_GPU_ADAPTER
{
    LUID AdapterLuid;
    ULONG SegmentCount;
    ULONG NodeCount;
    ULONG FirstNodeIndex;

    PPH_STRING DeviceInterface;
    PPH_STRING Description;
    PPH_LIST NodeNameList;

    D3DKMT_HANDLE CachedAdapterHandle;  // 0 = invalid, non-zero = valid
    SIZE_T ProcessIdCount;
    SIZE_T ProcessHandleCount;

    RTL_BITMAP ApertureBitMap;
    ULONG ApertureBitMapBuffer[1];
} ETP_GPU_ADAPTER, *PETP_GPU_ADAPTER;

EXTERN_C BOOLEAN EtGpuEnabled;
EXTERN_C BOOLEAN EtGpuSupported;
EXTERN_C BOOLEAN EtGpuD3DEnabled;
EXTERN_C BOOLEAN EtGpuAdapterStatsEnabled;
EXTERN_C BOOLEAN EtGpuD3DEnumProcesses;
EXTERN_C BOOLEAN EtFramesEnabled;
EXTERN_C PPH_LIST EtpGpuAdapterList;

EXTERN_C ULONG EtGpuTotalNodeCount;
EXTERN_C ULONG EtGpuTotalSegmentCount;
EXTERN_C ULONG64 EtGpuDedicatedLimit;
EXTERN_C ULONG64 EtGpuSharedLimit;

EXTERN_C FLOAT EtGpuNodeUsage;
EXTERN_C PH_CIRCULAR_BUFFER_FLOAT EtGpuNodeHistory;
EXTERN_C PH_CIRCULAR_BUFFER_ULONG EtMaxGpuNodeHistory; // ID of max. GPU usage process
EXTERN_C PH_CIRCULAR_BUFFER_FLOAT EtMaxGpuNodeUsageHistory;

EXTERN_C PPH_UINT64_DELTA EtGpuNodesTotalRunningTimeDelta;
EXTERN_C PPH_UINT64_DELTA EtGpuNodesSystemRunningTimeDelta;
EXTERN_C ULONG64 EtGpuSystemRunningTimeDelta;
EXTERN_C PPH_CIRCULAR_BUFFER_FLOAT EtGpuNodesHistory;

EXTERN_C ULONG64 EtGpuDedicatedUsage;
EXTERN_C ULONG64 EtGpuSharedUsage;
EXTERN_C FLOAT EtGpuPowerUsageLimit;
EXTERN_C FLOAT EtGpuPowerUsage;
EXTERN_C FLOAT EtGpuTemperatureLimit;
EXTERN_C FLOAT EtGpuTemperature;
EXTERN_C ULONG64 EtGpuFanRpmLimit;
EXTERN_C ULONG64 EtGpuFanRpm;
EXTERN_C PH_CIRCULAR_BUFFER_ULONG64 EtGpuDedicatedHistory;
EXTERN_C PH_CIRCULAR_BUFFER_ULONG64 EtGpuSharedHistory;
EXTERN_C PH_CIRCULAR_BUFFER_FLOAT EtGpuPowerUsageHistory;
EXTERN_C PH_CIRCULAR_BUFFER_FLOAT EtGpuTemperatureHistory;
EXTERN_C PH_CIRCULAR_BUFFER_ULONG64 EtGpuFanRpmHistory;

// Lazy-allocation helpers for per-process circular history buffers.
// Data remains NULL until the first sample is added, so processes that
// never produce a sample do not allocate backing storage. This can save
// several hundred MB on systems with many running processes. (dmex)
#define ET_CIRCULAR_BUFFER_ADD_ULONG64(CircularBuffer, Value) \
do { \
    if (!(CircularBuffer)->Data) PhInitializeCircularBuffer_ULONG64((CircularBuffer), EtSampleCount); \
    PhAddItemCircularBuffer_ULONG64((CircularBuffer), (Value)); \
} while (0)

#define ET_CIRCULAR_BUFFER_ADD_ULONG(CircularBuffer, Value) \
do { \
    if (!(CircularBuffer)->Data) PhInitializeCircularBuffer_ULONG((CircularBuffer), EtSampleCount); \
    PhAddItemCircularBuffer_ULONG((CircularBuffer), (Value)); \
} while (0)

#define ET_CIRCULAR_BUFFER_ADD_FLOAT(CircularBuffer, Value) \
do { \
    if (!(CircularBuffer)->Data) PhInitializeCircularBuffer_FLOAT((CircularBuffer), EtSampleCount); \
    PhAddItemCircularBuffer_FLOAT((CircularBuffer), (Value)); \
} while (0)

VOID EtGpuMonitorInitialization(
    _In_opt_ PPH_LIST DiscoveredAdapterList
    );

typedef struct _ET_PROCESS_GPU_STATISTICS
{
    ULONG SegmentCount;
    ULONG NodeCount;

    ULONG64 DedicatedCommitted;
    ULONG64 SharedCommitted;

    ULONG64 BytesAllocated;
    ULONG64 BytesReserved;
    ULONG64 WriteCombinedBytesAllocated;
    ULONG64 WriteCombinedBytesReserved;
    ULONG64 CachedBytesAllocated;
    ULONG64 CachedBytesReserved;
    ULONG64 SectionBytesAllocated;
    ULONG64 SectionBytesReserved;

    ULONG64 RunningTime;
    ULONG64 ContextSwitches;
} ET_PROCESS_GPU_STATISTICS, *PET_PROCESS_GPU_STATISTICS;

VOID EtSaveGpuMonitorSettings(
    VOID
    );

ULONG EtGetGpuAdapterCount(
    VOID
    );

ULONG EtGetGpuAdapterIndexFromNodeIndex(
    _In_ ULONG NodeIndex
    );

PPH_STRING EtGetGpuAdapterNodeDescription(
    _In_ ULONG Index,
    _In_ ULONG NodeIndex
    );

PPH_STRING EtGetGpuAdapterDescription(
    _In_ ULONG Index
    );

VOID EtQueryProcessGpuStatistics(
    _In_ HANDLE ProcessHandle,
    _Out_ PET_PROCESS_GPU_STATISTICS Statistics
    );

// gpudetails

VOID EtShowGpuDetailsDialog(
    _In_ HWND ParentWindowHandle
    );

// gpuprprp

VOID EtProcessGpuPropertiesInitializing(
    _In_ PVOID Parameter
    );

// gpunodes

VOID EtShowGpuNodesDialog(
    _In_ HWND ParentWindowHandle
    );

// gpusys

VOID EtGpuSystemInformationInitializing(
    _In_ PPH_PLUGIN_SYSINFO_POINTERS Pointers
    );

// gpumini

VOID EtGpuMiniInformationInitializing(
    _In_ PPH_PLUGIN_MINIINFO_POINTERS Pointers
    );

// npumon

typedef struct _ETP_NPU_ADAPTER
{
    LUID AdapterLuid;
    ULONG SegmentCount;
    ULONG NodeCount;
    ULONG FirstNodeIndex;

    PPH_STRING DeviceInterface;
    PPH_STRING Description;
    PPH_LIST NodeNameList;

    RTL_BITMAP ApertureBitMap;
    ULONG ApertureBitMapBuffer[1];
} ETP_NPU_ADAPTER, *PETP_NPU_ADAPTER;

extern BOOLEAN EtNpuEnabled;
extern BOOLEAN EtNpuSupported;
extern BOOLEAN EtNpuD3DEnabled;
extern PPH_LIST EtpNpuAdapterList;

extern ULONG EtNpuTotalNodeCount;
extern ULONG EtNpuTotalSegmentCount;
extern ULONG64 EtNpuDedicatedLimit;
extern ULONG64 EtNpuSharedLimit;

extern FLOAT EtNpuNodeUsage;
extern PH_CIRCULAR_BUFFER_FLOAT EtNpuNodeHistory;
extern PH_CIRCULAR_BUFFER_ULONG EtMaxNpuNodeHistory; // ID of max. GPU usage process
extern PH_CIRCULAR_BUFFER_FLOAT EtMaxNpuNodeUsageHistory;

extern PPH_UINT64_DELTA EtNpuNodesTotalRunningTimeDelta;
extern PPH_UINT64_DELTA EtNpuNodesSystemRunningTimeDelta;
extern ULONG64 EtNpuSystemRunningTimeDelta;
extern PPH_CIRCULAR_BUFFER_FLOAT EtNpuNodesHistory;

extern ULONG64 EtNpuDedicatedUsage;
extern ULONG64 EtNpuSharedUsage;
extern FLOAT EtNpuPowerUsageLimit;
extern FLOAT EtNpuPowerUsage;
extern FLOAT EtNpuTemperatureLimit;
extern FLOAT EtNpuTemperature;
extern ULONG64 EtNpuFanRpmLimit;
extern ULONG64 EtNpuFanRpm;
extern PH_CIRCULAR_BUFFER_ULONG64 EtNpuDedicatedHistory;
extern PH_CIRCULAR_BUFFER_ULONG64 EtNpuSharedHistory;
extern PH_CIRCULAR_BUFFER_FLOAT EtNpuPowerUsageHistory;
extern PH_CIRCULAR_BUFFER_FLOAT EtNpuTemperatureHistory;
extern PH_CIRCULAR_BUFFER_ULONG64 EtNpuFanRpmHistory;

VOID EtNpuMonitorInitialization(
    _In_opt_ PPH_LIST DiscoveredAdapterList
    );

PPH_STRING EtGetDeviceInterfaceFromLuid(
    _In_ PLUID AdapterLuid
    );

PPH_LIST EtInitializeGraphicsAdapters(
    VOID
    );

VOID EtUninitializeGraphicsAdapters(
    _In_ PPH_LIST AdapterList
    );

typedef struct _ET_DISCOVERED_ADAPTER
{
    D3DKMT_HANDLE AdapterHandle;
    LUID AdapterLuid;
    PPH_STRING DeviceInterface;
    ET_ADAPTER_ATTRIBUTES Attributes;
    BOOLEAN AttributesValid; // TRUE when EtQueryAdapterAttributes succeeded
} ET_DISCOVERED_ADAPTER, *PET_DISCOVERED_ADAPTER;

typedef struct _ET_PROCESS_NPU_STATISTICS
{
    ULONG SegmentCount;
    ULONG NodeCount;

    ULONG64 DedicatedCommitted;
    ULONG64 SharedCommitted;

    ULONG64 BytesAllocated;
    ULONG64 BytesReserved;
    ULONG64 WriteCombinedBytesAllocated;
    ULONG64 WriteCombinedBytesReserved;
    ULONG64 CachedBytesAllocated;
    ULONG64 CachedBytesReserved;
    ULONG64 SectionBytesAllocated;
    ULONG64 SectionBytesReserved;

    ULONG64 RunningTime;
    ULONG64 ContextSwitches;
} ET_PROCESS_NPU_STATISTICS, *PET_PROCESS_NPU_STATISTICS;

VOID EtSaveNpuMonitorSettings(
    VOID
    );

ULONG EtGetNpuAdapterCount(
    VOID
    );

ULONG EtGetNpuAdapterIndexFromNodeIndex(
    _In_ ULONG NodeIndex
    );

PPH_STRING EtGetNpuAdapterNodeDescription(
    _In_ ULONG Index,
    _In_ ULONG NodeIndex
    );

PPH_STRING EtGetNpuAdapterDescription(
    _In_ ULONG Index
    );

VOID EtQueryProcessNpuStatistics(
    _In_ HANDLE ProcessHandle,
    _Out_ PET_PROCESS_NPU_STATISTICS Statistics
    );

// npudetails

VOID EtShowNpuDetailsDialog(
    _In_ HWND ParentWindowHandle
    );

// npuprprp

VOID EtProcessNpuPropertiesInitializing(
    _In_ PVOID Parameter
    );

// npunodes

VOID EtShowNpuNodesDialog(
    _In_ HWND ParentWindowHandle
    );

// npusys

VOID EtNpuSystemInformationInitializing(
    _In_ PPH_PLUGIN_SYSINFO_POINTERS Pointers
    );

// npumini

VOID EtNpuMiniInformationInitializing(
    _In_ PPH_PLUGIN_MINIINFO_POINTERS Pointers
    );

// treeext

VOID EtProcessTreeNewInitializing(
    _In_ PVOID Parameter
    );

VOID EtProcessTreeNewMessage(
    _In_ PVOID Parameter
    );

VOID EtNetworkTreeNewInitializing(
    _In_ PVOID Parameter
    );

VOID EtNetworkTreeNewMessage(
    _In_ PVOID Parameter
    );

ET_FIREWALL_STATUS EtQueryFirewallStatus(
    _In_ PPH_NETWORK_ITEM NetworkItem
    );

// etwsys

VOID EtEtwSystemInformationInitializing(
    _In_ PPH_PLUGIN_SYSINFO_POINTERS Pointers
    );

// etwmini

VOID EtEtwMiniInformationInitializing(
    _In_ PPH_PLUGIN_MINIINFO_POINTERS Pointers
    );

// iconext

extern BOOLEAN EtTrayIconTransparencyEnabled;

VOID EtLoadTrayIconGuids(
    VOID
    );

VOID EtRegisterNotifyIcons(
    _In_ PPH_TRAY_ICON_POINTERS Pointers
    );

VOID EtRegisterToolbarGraphs(
    VOID
    );

// modsrv

VOID EtShowModuleServicesDialog(
    _In_ HWND ParentWindowHandle,
    _In_ HANDLE ProcessId,
    _In_ PPH_STRING ModuleName
    );

// objprp

VOID EtShowObjectProperties(
    _In_opt_ HWND ParentWindowHandle,
    _In_ HANDLE ProcessId,
    _In_ PPH_HANDLE_ITEM HandleItem,
    _In_ BOOLEAN ObjectManagerContext,
    _In_ BOOLEAN SelectHandlesPage,
    _In_opt_ PPH_OPEN_OBJECT SecurityOpenObject,
    _In_opt_ PPH_CLOSE_OBJECT SecurityCloseObject,
    _In_opt_ PVOID SecurityContext
    );

// options

INT_PTR CALLBACK OptionsDlgProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

/**
 * Shows the environment variables dialog.
 *
 * \param ParentWindowHandle The handle to the parent window.
 */
EXTERN_C VOID EtShowEnvironmentVariablesDialog(
    _In_ HWND ParentWindowHandle
    );

// thrdact

BOOLEAN EtUiCancelIoThread(
    _In_ HWND hWnd,
    _In_ PPH_THREAD_ITEM Thread
    );

// unldll

VOID EtShowUnloadedDllsDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PPH_PROCESS_ITEM ProcessItem
    );

// wswatch

VOID EtShowWsWatchDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PPH_PROCESS_ITEM ProcessItem
    );

// counters

VOID EtPerfCounterInitialization(
    VOID
    );

FLOAT EtLookupProcessGpuUtilization(
    _In_ HANDLE ProcessId
    );

FLOAT EtLookupProcessGpuEngineUtilization(
    _In_ HANDLE ProcessId,
    _In_ LUID AdapterLuid,
    _In_ ULONG EngineId
    );

_Success_(return)
BOOLEAN EtLookupProcessGpuMemoryCounters(
    _In_opt_ HANDLE ProcessId,
    _Out_ PULONG64 SharedUsage,
    _Out_ PULONG64 DedicatedUsage,
    _Out_ PULONG64 CommitUsage,
    _Out_ PULONG64 DedicatedCommitted,
    _Out_ PULONG64 SharedCommitted
    );

FLOAT EtLookupTotalGpuUtilization(
    VOID
    );

FLOAT EtLookupTotalGpuEngineUtilization(
    _In_ ULONG EngineId
    );

ULONG64 EtLookupTotalGpuDedicated(
    VOID
    );

ULONG64 EtLookupTotalGpuShared(
    VOID
    );

FLOAT EtLookupProcessNpuUtilization(
    _In_ HANDLE ProcessId
    );

_Success_(return)
BOOLEAN EtLookupProcessNpuMemoryCounters(
    _In_opt_ HANDLE ProcessId,
    _Out_ PULONG64 SharedUsage,
    _Out_ PULONG64 DedicatedUsage,
    _Out_ PULONG64 CommitUsage,
    _Out_ PULONG64 DedicatedCommitted,
    _Out_ PULONG64 SharedCommitted
    );

FLOAT EtLookupTotalNpuUtilization(
    VOID
    );

FLOAT EtLookupTotalNpuEngineUtilization(
    _In_ ULONG EngineId
    );

ULONG64 EtLookupTotalNpuDedicated(
    VOID
    );

ULONG64 EtLookupTotalNpuShared(
    VOID
    );

// EXTENDEDTOOLS_INTERFACE
FLOAT EtLookupTotalGpuAdapterUtilization(
    _In_ LUID AdapterLuid
    );

// EXTENDEDTOOLS_INTERFACE
FLOAT EtLookupTotalGpuAdapterEngineUtilization(
    _In_ LUID AdapterLuid,
    _In_ ULONG EngineId
    );

// EXTENDEDTOOLS_INTERFACE
ULONG64 EtLookupTotalGpuAdapterDedicated(
    _In_ LUID AdapterLuid
    );

// EXTENDEDTOOLS_INTERFACE
ULONG64 EtLookupTotalGpuAdapterShared(
    _In_ LUID AdapterLuid
    );

// EXTENDEDTOOLS_INTERFACE
BOOLEAN EtLookupProcessGpuStatistics(
    _In_ HANDLE ProcessId,
    _Out_ PEXTENDEDTOOLS_PROCESS_GPU Statistics
    );

// EXTENDEDTOOLS_INTERFACE
BOOLEAN EtLookupProcessIoStatistics(
    _In_ HANDLE ProcessId,
    _Out_ PEXTENDEDTOOLS_PROCESS_IO Statistics
    );

// Firewall
extern BOOLEAN EtFwEnabled;
extern ULONG EtFwFlagsMask;
extern ULONG EtFwStatus;
extern ULONG FwRunCount;
extern HANDLE EtFwEngineHandle;
extern HANDLE EtFwEngineEnumHandle;
extern PH_CALLBACK FwItemAddedEvent;
extern PH_CALLBACK FwItemModifiedEvent;
extern PH_CALLBACK FwItemRemovedEvent;
extern PH_CALLBACK FwItemsUpdatedEvent;
extern PH_CALLBACK EtFwItemAddedEvent;
extern PH_CALLBACK EtFwItemModifiedEvent;
extern PH_CALLBACK EtFwItemRemovedEvent;
extern PH_CALLBACK EtFwItemsUpdatedEvent;

typedef enum _FW_COLUMN_TYPE
{
    FW_COLUMN_NAME,
    FW_COLUMN_PROCESSID,
    FW_COLUMN_ACTION,
    FW_COLUMN_DIRECTION,
    FW_COLUMN_RULENAME,
    FW_COLUMN_RULEDESCRIPTION,
    FW_COLUMN_FILTER_ORIGIN,
    FW_COLUMN_LOCALADDRESS,
    FW_COLUMN_LOCALPORT,
    FW_COLUMN_LOCALHOSTNAME,
    FW_COLUMN_REMOTEADDRESS,
    FW_COLUMN_REMOTEPORT,
    FW_COLUMN_REMOTEHOSTNAME,
    FW_COLUMN_PROTOCOL,
    FW_COLUMN_TIMESTAMP,
    FW_COLUMN_USER,
    FW_COLUMN_PACKAGE,
    FW_COLUMN_COUNTRY,
    FW_COLUMN_LOCALADDRESSCLASS,
    FW_COLUMN_REMOTEADDRESSCLASS,
    FW_COLUMN_LOCALADDRESSSSCOPE,
    FW_COLUMN_REMOTEADDRESSSCOPE,
    FW_COLUMN_ORIGINALNAME,
    FW_COLUMN_LOCALSERVICENAME,
    FW_COLUMN_REMOTESERVICENAME,
    FW_COLUMN_INTERFACE_LUID,
    FW_COLUMN_COMPARTMENT_ID,
    FW_COLUMN_POLICY_APP_ID,
    FW_COLUMN_SERVICE_SIDS,
    FW_COLUMN_FQBN_NAME,
    FW_COLUMN_MAXIMUM
} FW_COLUMN_TYPE;

typedef enum _FW_EVENT_DIRECTION
{
    FW_EVENT_DIRECTION_NONE,
    FW_EVENT_DIRECTION_INBOUND,
    FW_EVENT_DIRECTION_OUTBOUND,
    FW_EVENT_DIRECTION_FORWARD,
    FW_EVENT_DIRECTION_BIDIRECTIONAL,
    FW_EVENT_DIRECTION_MAX
} FW_EVENT_DIRECTION;

typedef struct _FW_EVENT_ITEM
{
    PH_TREENEW_NODE Node;
    PH_SH_STATE ShState;

    LIST_ENTRY AgeListEntry;
    ULONG RunId;
    ULONG64 Index;
    LARGE_INTEGER TimeStamp;

    union
    {
        ULONG Flags;
        struct
        {
            ULONG Loopback : 1;
            ULONG LocalPortServiceResolved : 1;
            ULONG RemotePortServiceResolved : 1;
            ULONG LocalHostnameResolved : 1;
            ULONG RemoteHostnameResolved : 1;
            ULONG LocalAddressResolved : 1;
            ULONG LocalPortResolved : 1;
            ULONG RemoteAddressResolved : 1;
            ULONG RemotePortResolved : 1;
            ULONG ServiceSidsResolved : 1;
            ULONG Spare : 22;
        };
    };

    volatile LONG JustResolved;

    FW_EVENT_DIRECTION Direction;
    ULONG Type; // FWPM_NET_EVENT_TYPE
    ULONG IpProtocol;
    ULONG ScopeId;

    ULONG64 FilterId;
    ULONG LayerId;
    PH_IP_ENDPOINT LocalEndpoint;
    PH_IP_ENDPOINT RemoteEndpoint;

    PSID UserSid;
    //PSID PackageSid;
    PPH_STRING UserName;
    //PPH_STRING PackageName;

    PPH_PROCESS_ITEM ProcessItem;
    ULONG_PTR ProcessIconIndex;
    BOOLEAN ProcessIconValid;

    ULONG ProcessId;

    NET_LUID InterfaceLuid;
    NET_IF_COMPARTMENT_ID CompartmentId;

    PPH_STRING ProcessFileName;
    PPH_STRING ProcessFileNameWin32;
    PPH_STRING ProcessBaseString;

    PPH_STRING LocalHostnameString;
    PPH_STRING RemoteHostnameString;

    ULONG LocalAddressStringLength;
    ULONG RemoteAddressStringLength;
    ULONG LocalPortStringLength;
    ULONG RemotePortStringLength;

    WCHAR LocalAddressString[INET6_ADDRSTRLEN];
    WCHAR RemoteAddressString[INET6_ADDRSTRLEN];
    WCHAR LocalPortString[PH_INT32_STR_LEN_1];
    WCHAR RemotePortString[PH_INT32_STR_LEN_1];

    PPH_STRING RuleName;
    PPH_STRING RuleDescription;
    PPH_STRING RemoteCountryName;
    LONG CountryIconIndex;

    PPH_STRING TimeString;
    PPH_STRING TooltipText;

    PPH_STRINGREF LocalPortServiceName;
    PPH_STRINGREF RemotePortServiceName;

    PPH_STRING FilterOrigin;
    PPH_STRING PolicyAppId;
    PPH_STRING ServiceSids;
    PPH_STRING FqbnName;

    PPH_STRING InterfaceLuidString;
    PPH_STRING CompartmentIdString;
    PPH_STRING ProcessIdString;

    PH_STRINGREF TextCache[FW_COLUMN_MAXIMUM];
} FW_EVENT_ITEM, *PFW_EVENT_ITEM;

ULONG EtFwMonitorInitialize(
    VOID
    );

VOID EtFwMonitorUninitialize(
    VOID
    );

ULONG EtFwMonitorEnumEvents(
    VOID
    );

VOID EtInitializeFirewallTab(
    VOID
    );

VOID InitializeFwTreeListDpi(
    _In_ HWND TreeNewHandle
    );

VOID LoadSettingsFwTreeList(
    _In_ HWND TreeNewHandle
    );

VOID SaveSettingsFwTreeList(
     _In_ HWND TreeNewHandle
    );

VOID EtFwFlushResolveCache(
    VOID
    );

VOID EtFwQueryHostnameForEntry(
    _In_ PFW_EVENT_ITEM Entry
    );

_Success_(return)
BOOLEAN EtFwLookupAddressClass(
    _In_ PPH_IP_ADDRESS Address,
    _Out_ PPH_STRINGREF ClassString
    );

_Success_(return)
BOOLEAN EtFwLookupAddressScope(
    _In_ PPH_IP_ADDRESS Address,
    _Out_ PPH_STRINGREF ScopeString
    );

PPH_STRING EtFwGetSidFullNameCachedSlow(
    _In_ PSID Sid
    );

VOID EtFwDrawCountryIcon(
    _In_ HDC hdc,
    _In_ RECT rect,
    _In_ LONG Index
    );

VOID EtFwShowPingWindow(
    _In_ HWND ParentWindowHandle,
    _In_ PH_IP_ENDPOINT Endpoint
    );

VOID EtFwShowTracerWindow(
    _In_ HWND ParentWindowHandle,
    _In_ PH_IP_ENDPOINT Endpoint
    );

VOID EtFwShowWhoisWindow(
    _In_ HWND ParentWindowHandle,
    _In_ PH_IP_ENDPOINT Endpoint
    );

//VOID EtFwShowEventProperties(
//    _In_ HWND ParentWindowHandle,
//    _In_ PFW_EVENT_ITEM Item
//    );

HANDLE EtFwGetEngineHandle(
    VOID
    );

_Success_(return)
BOOLEAN EtFwLookupPortServiceName(
    _In_ ULONG Port,
    _In_ ULONG ProtocolType,
    _Out_ PPH_STRINGREF* ServiceName
    );

typedef struct _SEC_WINNT_AUTH_IDENTITY_W SEC_WINNT_AUTH_IDENTITY_W, *PSEC_WINNT_AUTH_IDENTITY_W;
typedef struct FWPM_SESSION0_ FWPM_SESSION0;

typedef ULONG (WINAPI* _FwpmEngineOpen0)(
    _In_opt_ const wchar_t* serverName,
    _In_ UINT32 authnService,
    _In_opt_ SEC_WINNT_AUTH_IDENTITY_W* authIdentity,
    _In_opt_ const FWPM_SESSION0* session,
    _Out_ HANDLE* engineHandle
    );

typedef ULONG (WINAPI* _FwpmEngineClose0)(
    _Inout_ HANDLE engineHandle
    );

typedef VOID (WINAPI* _FwpmFreeMemory0)(
    _Inout_ PVOID* p
    );

typedef enum FWPM_ENGINE_OPTION_ FWPM_ENGINE_OPTION;
typedef struct FWP_VALUE0_ FWP_VALUE0;

typedef ULONG (WINAPI* _FwpmEngineSetOption0)(
    _In_ HANDLE engineHandle,
    _In_ FWPM_ENGINE_OPTION option,
    _In_ const FWP_VALUE0* newValue
    );

typedef struct FWPM_FILTER0_ FWPM_FILTER0;

typedef ULONG (WINAPI* _FwpmFilterGetById0)(
   _In_ HANDLE engineHandle,
   _In_ UINT64 id,
   _Outptr_ FWPM_FILTER0** filter
   );

typedef struct FWPM_LAYER0_ FWPM_LAYER0;

typedef ULONG (WINAPI* _FwpmLayerGetById0)(
   _In_ HANDLE engineHandle,
   _In_ UINT16 id,
   _Outptr_ FWPM_LAYER0** layer
   );

typedef ULONG (WINAPI* _FwpmNetEventSubscribe4)(
    _In_ HANDLE engineHandle,
    _In_ PVOID subscription,
    _In_ PVOID callback,
    _In_opt_ PVOID context,
    _Out_ HANDLE* eventsHandle
    );

typedef ULONG (WINAPI* _FwpmNetEventUnsubscribe0)(
    _In_ HANDLE engineHandle,
    _Inout_ HANDLE eventsHandle
    );

typedef struct FWPM_NET_EVENT_ENUM_TEMPLATE0_ FWPM_NET_EVENT_ENUM_TEMPLATE0;

typedef ULONG (WINAPI* _FwpmNetEventCreateEnumHandle0)(
    _In_ HANDLE engineHandle,
    _In_opt_ const FWPM_NET_EVENT_ENUM_TEMPLATE0* enumTemplate,
    _Out_ HANDLE* enumHandle
    );

typedef ULONG (WINAPI* _FwpmNetEventDestroyEnumHandle0)(
   _In_ HANDLE engineHandle,
   _Inout_ HANDLE enumHandle
   );

typedef ULONG (WINAPI* _FwpmNetEventEnum5)(
    _In_ HANDLE engineHandle,
    _In_ HANDLE enumHandle,
    _In_ UINT32 numEntriesRequested,
    _Out_ PVOID** entries,
    _Out_ UINT32* numEntriesReturned
    );

// FwpmGetProcessHeap0 returns the fwpuclnt.dll heap
// FwpmNetEventEnum allocations come from the same heap FwpmFreeMemory0 frees to. (dmex)
typedef PVOID (WINAPI* _FwpmGetProcessHeap0)(
    VOID
    );

// ETW Microsoft-Windows-WFP::DirectionMap
#define FWP_DIRECTION_MAP_INBOUND 0x3900
#define FWP_DIRECTION_MAP_OUTBOUND 0x3901
#define FWP_DIRECTION_MAP_FORWARD 0x3902
#define FWP_DIRECTION_MAP_BIDIRECTIONAL 0x3903

typedef enum _FW_PROVIDER_FLAG
{
    FW_PROVIDER_FLAG_HOSTNAME = 0x1,
} FW_PROVIDER_FLAG;

VOID InitializeFwTreeList(
    _In_ HWND WindowHandle
    );

PFW_EVENT_ITEM AddFwNode(
    _In_ PFW_EVENT_ITEM FwItem,
    _In_ ULONG RunId
    );

VOID RemoveFwNode(
    _In_ PFW_EVENT_ITEM FwNode
    );

VOID UpdateFwNode(
    _In_ PFW_EVENT_ITEM FwNode
    );

BOOLEAN NTAPI FwTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_opt_ PVOID Context
    );

PFW_EVENT_ITEM EtFwGetSelectedFwItem(
    VOID
    );

_Success_(return)
BOOLEAN EtFwGetSelectedFwItems(
    _Out_ PFW_EVENT_ITEM **FwItems,
    _Out_ PULONG NumberOfFwItems
    );

VOID EtFwDeselectAllFwNodes(
    _In_ HWND TreeNewHandle
    );

VOID EtFwSelectAndEnsureVisibleFwNode(
    _In_ HWND TreeNewHandle,
    _In_ PFW_EVENT_ITEM FwNode
    );

VOID EtFwInvalidateAllFwNodes(
    _In_ HWND TreeNewHandle
    );

VOID EtFwInvalidateAllFwNodesHostnames(
    _In_ HWND TreeNewHandle
    );

VOID EtFwCopyFwList(
    VOID
    );

VOID EtFwWriteFwList(
    _In_ PPH_FILE_STREAM FileStream,
    _In_ ULONG Mode
    );

VOID EtFwHandleFwCommand(
    _In_ HWND TreeWindowHandle,
    _In_ ULONG Id
    );

VOID InitializeFwMenu(
    _In_ PPH_EMENU Menu,
    _In_ PFW_EVENT_ITEM *FwItems,
    _In_ ULONG NumberOfFwItems
    );

VOID ShowFwContextMenu(
    _In_ HWND TreeWindowHandle,
    _In_ PPH_TREENEW_CONTEXT_MENU TreeMouseEvent
    );

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI FwItemAddedHandler(
    _In_ PVOID Parameter,
    _In_ PVOID Context
    );

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI FwItemModifiedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    );

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI FwItemRemovedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    );

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI FwItemsUpdatedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    );

VOID NTAPI OnFwItemsUpdated(
    _In_ ULONG RunId
    );

_Function_class_(PH_TN_FILTER_FUNCTION)
BOOLEAN NTAPI FwSearchFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
    );

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI FwSearchChangedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    );

_Function_class_(TOOLSTATUS_TAB_ACTIVATE_CONTENT)
VOID NTAPI FwToolStatusActivateContent(
    _In_ BOOLEAN Select
    );

_Function_class_(TOOLSTATUS_GET_TREENEW_HANDLE)
HWND NTAPI FwToolStatusGetTreeNewHandle(
    VOID
    );

// frames

VOID EtProcessFramesPropertiesInitializing(
    _In_ PVOID Parameter
    );

// wct

VOID EtShowWaitChainProcessDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PPH_PROCESS_ITEM ProcessItem
    );

VOID EtShowWaitChainThreadDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PPH_THREAD_ITEM ThreadItem
    );

// reparse

VOID EtShowReparseDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PVOID Context
    );

// pipe_enum

VOID EtShowPipeEnumDialog(
    _In_ HWND ParentWindowHandle
    );

// firmware

typedef struct _UEFI_WINDOW_CONTEXT
{
    HWND WindowHandle;
    HWND ListViewHandle;
    HWND ParentWindowHandle;
    PH_LAYOUT_MANAGER LayoutManager;
    HFONT WindowFont;
} UEFI_WINDOW_CONTEXT, *PUEFI_WINDOW_CONTEXT;

typedef struct _EFI_ENTRY
{
    ULONG Attributes;
    ULONG Length;
    PPH_STRING Name;
    PPH_STRING GuidString;
} EFI_ENTRY, *PEFI_ENTRY;

VOID EtShowFirmwareEditDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PEFI_ENTRY Entry
    );

VOID EtShowFirmwareDialog(
    _In_ HWND ParentWindowHandle
    );

// objmgr

#define PH_OBJ_KERNEL_ACCESS_ONLY                0x00010000L

extern HWND EtObjectManagerDialogHandle;
extern PPH_LIST EtObjectManagerOwnHandles;
extern PH_QUEUED_LOCK EtObjectManagerOwnHandlesLock;
extern HICON EtObjectManagerPropIcon;

extern ULONG EtAlpcPortTypeIndex;
extern ULONG EtDeviceTypeIndex;
extern ULONG EtFilterPortTypeIndex;
extern ULONG EtFileTypeIndex;
extern ULONG EtKeyTypeIndex;
extern ULONG EtSectionTypeIndex;
extern ULONG EtWinStaTypeIndex;

VOID EtShowObjectManagerDialog(
    _In_ HWND ParentWindowHandle
    );

NTSTATUS EtDuplicateHandleFromProcessEx(
    _Out_ PHANDLE Handle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE ProcessId,
    _In_opt_ HANDLE ProcessHandle,
    _In_ HANDLE SourceHandle
    );

PPH_STRING EtGetWindowStationType(
    _In_ PCPH_STRINGREF StationName
    );

NTSTATUS EtObjectManagerGetHandleInfoEx(
    _In_ HANDLE ProcessId,
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE ObjectHandle,
    _Out_opt_ PVOID* Object,
    _Out_opt_ PULONG TypeIndex,
    _Out_opt_ PULONG Attributes
    );

#include <winsta.h>

ULONG EtSessionIdFromObjectName(
    _In_ PCPH_STRINGREF Name
    );

PCWSTR EtMapSessionConnectState(
    _In_ WINSTATIONSTATECLASS State
    );

#define ET_OBJMGR_HISTORY_SEPARATOR L"||"

// poolmon

VOID EtShowPoolTableDialog(
    _In_ HWND ParentWindowHandle
    );

// tpm

BOOLEAN EtTpmIsReady(
    VOID
    );

VOID EtShowTpmDialog(
    _In_ HWND ParentWindowHandle
    );

// wbcl

VOID EtShowWbclDialog(
    _In_ HWND ParentWindowHandle
    );

// process trace

VOID EtShowProcessTraceDialog(
    _In_ HWND ParentWindowHandle
    );

// startup apps

VOID EtShowStartupAppsDialog(
    _In_ HWND ParentWindowHandle
    );

// Microsoft SIPA tag decoding, shared with the runtime attestation report.

PCWSTR EtWbclSipaTypeToString(
    _In_ ULONG SipaType
    );

PPH_STRING EtWbclFormatLeaf(
    _In_reads_bytes_(Size) PVOID Data,
    _In_ ULONG Size
    );

// attestation

VOID EtShowAttestationDialog(
    _In_ HWND ParentWindowHandle
    );

_Must_inspect_result_
NTSTATUS EtTpmOpen(
    _Out_ PTBS_HCONTEXT TbsContextHandle
    );

NTSTATUS EtTpmClose(
    _In_ TBS_HCONTEXT TbsContextHandle
    );

_Must_inspect_result_
NTSTATUS EtTpmReadPublic(
    _In_ TBS_HCONTEXT TbsContextHandle,
    _In_ TPM_NV_INDEX Index,
    _Out_ TPMA_NV* Attributes,
    _Out_ PUSHORT DataSize
    );

_Must_inspect_result_
NTSTATUS EtTpmRead(
    _In_ TBS_HCONTEXT TbsContextHandle,
    _In_ TPM_NV_INDEX Index,
    _Out_writes_bytes_all_(DataSize) PBYTE Data,
    _In_ USHORT DataSize
    );

// tpm pcr

_Must_inspect_result_
NTSTATUS EtTpmPcrRead(
    _In_ TBS_HCONTEXT TbsContextHandle,
    _In_ USHORT HashAlgorithm,
    _Out_writes_bytes_all_(TPM_PCR_COUNT * DigestSize) PVOID PcrValues,
    _In_ USHORT DigestSize,
    _Out_ PULONG ValidPcrMask
    );

// tpm_editor

VOID EtShowTpmEditDialog(
    _In_ HWND ParentWindowHandle,
    _In_ TPM_NV_INDEX Index
    );

// smbios

VOID EtShowSMBIOSDialog(
    _In_ HWND ParentWindowHandle
    );

// acpitable

VOID EtShowAcpiTableDialog(
    _In_ HWND ParentWindowHandle
    );

// pwrprp

EXTERN_C VOID EtShowPowerPoliciesDialog(
    _In_ HWND ParentWindowHandle
    );

// powergrid

EXTERN_C VOID EtShowPowerGridDialog(
    _In_ HWND ParentWindowHandle
    );

// srum

EXTERN_C VOID EtShowSrumDialog(
    _In_ HWND ParentWindowHandle
    );

VOID EtShowCacheLatencyDialog(
    _In_ HWND ParentWindowHandle
    );

// This plugin's own instance of the interface it publishes.
extern EXTENDEDTOOLS_INTERFACE PluginInterface;

RTL_ATOM EtCacheGraphInitialization(
    VOID
    );

#endif

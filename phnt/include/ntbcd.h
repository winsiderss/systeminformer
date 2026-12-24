/*
 * Boot Configuration Data (BCD) support functions
 *
 * This file is part of System Informer.
 */

#ifndef _NTBCD_H
#define _NTBCD_H

//
// BCD.dll Exported Types
//

#ifndef PHNT_INLINE_BCD_GUIDS
// 5189B25C-5558-4BF2-BCA4-289B11BD29E2 // {badmemory}
DEFINE_GUID(GUID_BAD_MEMORY_GROUP, 0x5189B25C, 0x5558, 0x4BF2, 0xBC, 0xA4, 0x28, 0x9B, 0x11, 0xBD, 0x29, 0xE2);
// 6EFB52BF-1766-41DB-A6B3-0EE5EFF72BD7 // {bootloadersettings}
DEFINE_GUID(GUID_BOOT_LOADER_SETTINGS_GROUP, 0x6EFB52BF, 0x1766, 0x41DB, 0xA6, 0xB3, 0x0E, 0xE5, 0xEF, 0xF7, 0x2B, 0xD7);
// FA926493-6F1C-4193-A414-58F0B2456D1E // {current}
DEFINE_GUID(GUID_CURRENT_BOOT_ENTRY, 0xFA926493, 0x6F1C, 0x4193, 0xA4, 0x14, 0x58, 0xF0, 0xB2, 0x45, 0x6D, 0x1E);
// 4636856E-540F-4170-A130-A84776F4C654 // {eventsettings} {dbgsettings}
DEFINE_GUID(GUID_DEBUGGER_SETTINGS_GROUP, 0x4636856E, 0x540F, 0x4170, 0xA1, 0x30, 0xA8, 0x47, 0x76, 0xF4, 0xC6, 0x54);
// 1CAE1EB7-A0DF-4D4D-9851-4860E34EF535 // {default}
DEFINE_GUID(GUID_DEFAULT_BOOT_ENTRY, 0x1CAE1EB7, 0xA0DF, 0x4D4D, 0x98, 0x51, 0x48, 0x60, 0xE3, 0x4E, 0xF5, 0x35);
// 0CE4991B-E6B3-4B16-B23C-5E0D9250E5D9 // {emssettings}
DEFINE_GUID(GUID_EMS_SETTINGS_GROUP, 0x0CE4991B, 0xE6B3, 0x4B16, 0xB2, 0x3C, 0x5E, 0x0D, 0x92, 0x50, 0xE5, 0xD9);
// A5A30FA2-3D06-4E9F-B5F4-A01DF9D1FCBA // {fwbootmgr}
DEFINE_GUID(GUID_FIRMWARE_BOOTMGR, 0xA5A30FA2, 0x3D06, 0x4E9F, 0xB5, 0xF4, 0xA0, 0x1D, 0xF9, 0xD1, 0xFC, 0xBA);
// 7EA2E1AC-2E61-4728-AAA3-896D9D0A9F0E // {globalsettings}
DEFINE_GUID(GUID_GLOBAL_SETTINGS_GROUP, 0x7EA2E1AC, 0x2E61, 0x4728, 0xAA, 0xA3, 0x89, 0x6D, 0x9D, 0x0A, 0x9F, 0x0E);
// 7FF607E0-4395-11DB-B0DE-0800200C9A66 // {hypervisorsettings}
DEFINE_GUID(GUID_HYPERVISOR_SETTINGS_GROUP, 0x7FF607E0, 0x4395, 0x11DB, 0xB0, 0xDE, 0x08, 0x00, 0x20, 0x0C, 0x9A, 0x66);
// 313E8EED-7098-4586-A9BF-309C61F8D449 // {kerneldbgsettings}
DEFINE_GUID(GUID_KERNEL_DEBUGGER_SETTINGS_GROUP, 0x313E8EED, 0x7098, 0x4586, 0xA9, 0xBF, 0x30, 0x9C, 0x61, 0xF8, 0xD4, 0x49);
// 1AFA9C49-16AB-4A5C-4A90-212802DA9460 // {resumeloadersettings}
DEFINE_GUID(GUID_RESUME_LOADER_SETTINGS_GROUP, 0x1AFA9C49, 0x16AB, 0x4A5C, 0x4A, 0x90, 0x21, 0x28, 0x02, 0xDA, 0x94, 0x60);
// 9DEA862C-5CDD-4E70-ACC1-F32B344D4795 // {bootmgr}
DEFINE_GUID(GUID_WINDOWS_BOOTMGR, 0x9DEA862C, 0x5CDD, 0x4E70, 0xAC, 0xC1, 0xF3, 0x2B, 0x34, 0x4D, 0x47, 0x95);
// 466F5A88-0AF2-4F76-9038-095B170DC21C // {ntldr} {legacy}
DEFINE_GUID(GUID_WINDOWS_LEGACY_NTLDR, 0x466F5A88, 0x0AF2, 0x4F76, 0x90, 0x38, 0x09, 0x5B, 0x17, 0x0D, 0xC2, 0x1C);
// B2721D73-1DB4-4C62-BF78-C548A880142D // {memdiag}
DEFINE_GUID(GUID_WINDOWS_MEMORY_TESTER, 0xB2721D73, 0x1DB4, 0x4C62, 0xBF, 0x78, 0xC5, 0x48, 0xA8, 0x80, 0x14, 0x2D);
// B012B84D-C47C-4ED5-B722-C0C42163E569
DEFINE_GUID(GUID_WINDOWS_OS_TARGET_TEMPLATE_EFI, 0xB012B84D, 0xC47C, 0x4ED5, 0xB7, 0x22, 0xC0, 0xC4, 0x21, 0x63, 0xE5, 0x69);
// A1943BBC-EA85-487C-97C7-C9EDE908A38A
DEFINE_GUID(GUID_WINDOWS_OS_TARGET_TEMPLATE_PCAT, 0xA1943BBC, 0xEA85, 0x487C, 0x97, 0xC7, 0xC9, 0xED, 0xE9, 0x08, 0xA3, 0x8A);
// 0C334284-9A41-4DE1-99B3-A7E87E8FF07E
DEFINE_GUID(GUID_WINDOWS_RESUME_TARGET_TEMPLATE_EFI, 0x0C334284, 0x9A41, 0x4DE1, 0x99, 0xB3, 0xA7, 0xE8, 0x7E, 0x8F, 0xF0, 0x7E);
// 98B02A23-0674-4CE7-BDAD-E0A15A8FF97B
DEFINE_GUID(GUID_WINDOWS_RESUME_TARGET_TEMPLATE_PCAT, 0x98B02A23, 0x0674, 0x4CE7, 0xBD, 0xAD, 0xE0, 0xA1, 0x5A, 0x8F, 0xF9, 0x7B);
// 7254a080-1510-4e85-ac0f-e7fb3d444736
DEFINE_GUID(GUID_WINDOWS_SETUP_EFI, 0x7254A080, 0x1510, 0x4E85, 0xAC, 0x0F, 0xE7, 0xFB, 0x3D, 0x44, 0x47, 0x36);
// CBD971BF-B7B8-4885-951A-FA03044F5D71
DEFINE_GUID(GUID_WINDOWS_SETUP_PCAT, 0xCBD971BF, 0xB7B8, 0x4885, 0x95, 0x1A, 0xFA, 0x03, 0x04, 0x4F, 0x5D, 0x71);
// AE5534E0-A924-466C-B836-758539A3EE3A // {ramdiskoptions}
DEFINE_GUID(GUID_WINDOWS_SETUP_RAMDISK_OPTIONS, 0xAE5534E0, 0xA924, 0x466C, 0xB8, 0x36, 0x75, 0x85, 0x39, 0xA3, 0xEE, 0x3A);
// 7619dcc9-fafe-11d9-b411-000476eba25f
DEFINE_GUID(GUID_WINDOWS_SETUP_BOOT_ENTRY, 0x7619dcc9, 0xfafe, 0x11d9, 0xb4, 0x11, 0x00, 0x04, 0x76, 0xeb, 0xa2, 0x5f);
// A62C8016-CA4E-4687-8032-D666C51A280C
DEFINE_GUID(GUID_VHD_BOOT_OPTIONS, 0xa62c8016, 0xca4e, 0x4687, 0x80, 0x32, 0xd6, 0x66, 0xc5, 0x1a, 0x28, 0x0c);
// C63C9BDF-5FA5-4208-B03F-6B458B365592
DEFINE_GUID(GUID_VMBFS_BOOT_INSTANCE, 0xc63c9bdf, 0x5fa5, 0x4208, 0xb0, 0x3f, 0x6b, 0x45, 0x8b, 0x36, 0x55, 0x92);
// EBD0A0A2-B9E5-4433-87C0-68B6B72699C7
DEFINE_GUID(PARTITION_BASIC_DATA_GUID, 0xebd0a0a2, 0xb9e5, 0x4433, 0x87, 0xc0, 0x68, 0xb6, 0xb7, 0x26, 0x99, 0xc7);
// DB97DBA9-0840-4BAE-97F0-FFB9A327C7E1
DEFINE_GUID(PARTITION_CLUSTER_GUID, 0xdb97dba9, 0x0840, 0x4bae, 0x97, 0xf0, 0xff, 0xb9, 0xa3, 0x27, 0xc7, 0xe1);
// 00000000-0000-0000-0000-000000000000
DEFINE_GUID(PARTITION_ENTRY_UNUSED_GUID, 0x00000000, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
// AF9B60A0-1431-4F62-BC68-3311714A69AD
DEFINE_GUID(PARTITION_LDM_DATA_GUID, 0xaf9b60a0, 0x1431, 0x4f62, 0xbc, 0x68, 0x33, 0x11, 0x71, 0x4a, 0x69, 0xad);
// 5808C8AA-7E8F-42E0-85D2-E1E90434CFB3
DEFINE_GUID(PARTITION_LDM_METADATA_GUID, 0x5808c8aa, 0x7e8f, 0x42e0, 0x85, 0xd2, 0xe1, 0xe9, 0x04, 0x34, 0xcf, 0xb3);
// DE94BBA4-06D1-4D40-A16A-BFD50179D6AC
DEFINE_GUID(PARTITION_MSFT_RECOVERY_GUID, 0xde94bba4, 0x06d1, 0x4d40, 0xa1, 0x6a, 0xbf, 0xd5, 0x01, 0x79, 0xd6, 0xac);
// E3C9E316-0B5C-4DB8-817D-F92DF00215AE
DEFINE_GUID(PARTITION_MSFT_RESERVED_GUID, 0xe3c9e316, 0x0b5c, 0x4db8, 0x81, 0x7d, 0xf9, 0x2d, 0xf0, 0x02, 0x15, 0xae);
// CADDEBF1-4400-4DE8-B103-12117DCF3CC
DEFINE_GUID(PARTITION_MSFT_SNAPSHOT_GUID, 0xcaddebf1, 0x4400, 0x4de8, 0xb1, 0x03, 0x12, 0x11, 0x7d, 0xcf, 0x3c, 0xcf);
// E75CAF8F-F680-4CEE-AFA3-B001E56EFC2D
DEFINE_GUID(PARTITION_SPACES_GUID, 0xe75caf8f, 0xf680, 0x4cee, 0xaf, 0xa3, 0xb0, 0x01, 0xe5, 0x6e, 0xfc, 0x2d);
// C12A7328-F81F-11D2-BA4B-00A0C93EC93B
DEFINE_GUID(PARTITION_SYSTEM_GUID, 0xc12a7328, 0xf81f, 0x11d2, 0xba, 0x4b, 0x00, 0xa0, 0xc9, 0x3e, 0xc9, 0x3b);
#else
NTSYSAPI GUID GUID_BAD_MEMORY_GROUP; // {badmemory}
NTSYSAPI GUID GUID_BOOT_LOADER_SETTINGS_GROUP; // {bootloadersettings}
NTSYSAPI GUID GUID_CURRENT_BOOT_ENTRY; // {current}
NTSYSAPI GUID GUID_DEBUGGER_SETTINGS_GROUP; // {eventsettings} {dbgsettings}
NTSYSAPI GUID GUID_DEFAULT_BOOT_ENTRY; // {default}
NTSYSAPI GUID GUID_EMS_SETTINGS_GROUP; // {emssettings}
NTSYSAPI GUID GUID_FIRMWARE_BOOTMGR; // {fwbootmgr}
NTSYSAPI GUID GUID_GLOBAL_SETTINGS_GROUP; // {globalsettings}
NTSYSAPI GUID GUID_HYPERVISOR_SETTINGS_GROUP; // {hypervisorsettings}
NTSYSAPI GUID GUID_KERNEL_DEBUGGER_SETTINGS_GROUP; // {kerneldbgsettings}
NTSYSAPI GUID GUID_RESUME_LOADER_SETTINGS_GROUP; // {resumeloadersettings}
NTSYSAPI GUID GUID_WINDOWS_BOOTMGR; // {bootmgr}
NTSYSAPI GUID GUID_WINDOWS_LEGACY_NTLDR; // {ntldr} {legacy}
NTSYSAPI GUID GUID_WINDOWS_MEMORY_TESTER; // {memdiag}
NTSYSAPI GUID GUID_WINDOWS_OS_TARGET_TEMPLATE_EFI;
NTSYSAPI GUID GUID_WINDOWS_OS_TARGET_TEMPLATE_PCAT;
NTSYSAPI GUID GUID_WINDOWS_RESUME_TARGET_TEMPLATE_EFI;
NTSYSAPI GUID GUID_WINDOWS_RESUME_TARGET_TEMPLATE_PCAT;
NTSYSAPI GUID GUID_WINDOWS_SETUP_EFI;
NTSYSAPI GUID GUID_WINDOWS_SETUP_PCAT;
NTSYSAPI GUID GUID_WINDOWS_SETUP_RAMDISK_OPTIONS; // {ramdiskoptions}
NTSYSAPI GUID GUID_VHD_BOOT_OPTIONS;
NTSYSAPI GUID PARTITION_BASIC_DATA_GUID;
NTSYSAPI GUID PARTITION_CLUSTER_GUID;
NTSYSAPI GUID PARTITION_ENTRY_UNUSED_GUID;
NTSYSAPI GUID PARTITION_LDM_DATA_GUID;
NTSYSAPI GUID PARTITION_LDM_METADATA_GUID;
NTSYSAPI GUID PARTITION_MSFT_RECOVERY_GUID;
NTSYSAPI GUID PARTITION_MSFT_RESERVED_GUID;
NTSYSAPI GUID PARTITION_MSFT_SNAPSHOT_GUID;
NTSYSAPI GUID PARTITION_SPACES_GUID;
NTSYSAPI GUID PARTITION_SYSTEM_GUID;
#endif // PHNT_INLINE_BCD_GUIDS

/**
 * The BCD_MESSAGE_TYPE enumeration represents the types of messages for BCD operations.
 */
typedef enum _BCD_MESSAGE_TYPE
{
    BCD_MESSAGE_TYPE_NONE,
    BCD_MESSAGE_TYPE_TRACE,
    BCD_MESSAGE_TYPE_INFORMATION,
    BCD_MESSAGE_TYPE_WARNING,
    BCD_MESSAGE_TYPE_ERROR,
    BCD_MESSAGE_TYPE_MAXIMUM
} BCD_MESSAGE_TYPE;

typedef _Function_class_(BCD_MESSAGE_CALLBACK)
VOID NTAPI BCD_MESSAGE_CALLBACK(
    _In_ BCD_MESSAGE_TYPE type,
    _In_ PCWSTR Message
    );
typedef BCD_MESSAGE_CALLBACK* PBCD_MESSAGE_CALLBACK;

/**
 * The BcdSetLogging routine installs a process-local BCD diagnostic callback, or removes it when
 * BcdMessageCallbackRoutine is NULL. Installing over an existing callback and removing an absent callback
 * return STATUS_INVALID_PARAMETER. Registration stores a borrowed callback address; keep its code alive
 * until removal. No store is opened by this entry.
 *
 * \param BcdLoggingLevel Diagnostic message level to report.
 * \param BcdMessageCallbackRoutine Optional diagnostic callback; NULL removes it.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdSetLogging(
    _In_ BCD_MESSAGE_TYPE BcdLoggingLevel,
    _In_opt_ PBCD_MESSAGE_CALLBACK BcdMessageCallbackRoutine
    );

/**
 * The BcdInitializeBcdSyncMutant routine is a historical synchronization-initialization declaration that was
 * not located in the inspected BCD client exports or symbols. Do not infer callable availability from this
 * declaration or substitute a similarly named internal helper.
 */
NTSYSAPI
VOID
NTAPI
BcdInitializeBcdSyncMutant(
    VOID
    );

/**
 * The BcdGetSystemStorePath routine returns an allocated, NUL-terminated system-store path through a
 * required output slot. Free the returned string itself with RtlFreeHeap(RtlProcessHeap(),0,string), not the
 * address of the output slot. Firmware/platform lookup failures can leave the slot unchanged; initialize it
 * before calling.
 *
 * \param BcdSystemStorePath Receives an allocated system-store path.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdGetSystemStorePath(
    _Outptr_ PWSTR* BcdSystemStorePath // Free *BcdSystemStorePath with RtlFreeHeap(RtlProcessHeap(), 0, ...).
    );

/**
 * The BcdSetSystemStoreDevice routine sets the device for the system BCD store.
 *
 * \param SystemPartition The system partition to set.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdSetSystemStoreDevice(
    _In_ PCUNICODE_STRING SystemPartition
    );

/**
 * The BcdOpenSystemStore routine selects the system-store open path. Opening/closing can involve firmware
 * synchronization or registry-store maintenance; do not treat this as a harmless existence probe.
 *
 * \param BcdStoreHandle Receives the opened system-store handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdOpenSystemStore(
    _Out_ PHANDLE BcdStoreHandle
    );

/**
 * The BcdOpenStoreFromFile routine forwards the counted path to BcdOpenStore with flags zero. Opening can
 * update store metadata; it is not a side-effect-free file query. The output is a BCD store handle, not an
 * ordinary file handle.
 *
 * \param BcdFilePath Path to the BCD store file.
 * \param BcdStoreHandle Receives the opened store handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdOpenStoreFromFile(
    _In_ PCUNICODE_STRING BcdFilePath,
    _Out_ PHANDLE BcdStoreHandle
    );

/**
 * The BcdCreateStore routine creates a BCD store.
 *
 * \param BcdFilePath The NT file path at which to create the BCD store.
 * \param BcdStoreHandle The handle to receive the BCD store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdCreateStore(
    _In_ PCUNICODE_STRING BcdFilePath,
    _Out_ PHANDLE BcdStoreHandle
    );

/**
 * The BcdExportStore routine exports the system BCD store to a file.
 *
 * \param BcdFilePath The file path to export the BCD store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdExportStore(
    _In_ PCUNICODE_STRING BcdFilePath
    );

#if (PHNT_VERSION > PHNT_WINDOWS_11)
/**
 * The BcdExportStoreEx routine exports the BCD store to a file with additional flags.
 *
 * \param BcdStoreHandle The handle to the BCD store.
 * \param Flags The flags for exporting the store.
 * \param BcdFilePath The file path to export the BCD store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdExportStoreEx(
    _In_ HANDLE BcdStoreHandle,
    _In_ ULONG Flags,
    _In_ PCUNICODE_STRING BcdFilePath
    );
#endif // PHNT_VERSION > PHNT_WINDOWS_11

/**
 * The BcdImportStore routine imports a BCD store from a file.
 *
 * \param BcdFilePath The file path to import the BCD store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdImportStore(
    _In_ PCUNICODE_STRING BcdFilePath
    );

typedef enum _BCD_IMPORT_FLAGS
{
    BCD_IMPORT_NONE,
    BCD_IMPORT_DELETE_FIRMWARE_OBJECTS
} BCD_IMPORT_FLAGS;

/**
 * The BcdImportStoreWithFlags routine imports a BCD store from a file with additional flags.
 *
 * \param BcdFilePath The file path to import the BCD store.
 * \param BcdImportFlags The flags for importing the store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdImportStoreWithFlags(
    _In_ PCUNICODE_STRING BcdFilePath,
    _In_ BCD_IMPORT_FLAGS BcdImportFlags
    );

/**
 * The BcdDeleteObjectReferences routine deletes object references in the BCD store.
 *
 * \param BcdStoreHandle The handle to the BCD store.
 * \param Identifier The identifier of the object to delete references for.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdDeleteObjectReferences(
    _In_ HANDLE BcdStoreHandle,
    _In_ PCGUID Identifier
    );

/**
 * The BcdDeleteSystemStore routine deletes the system store for BCD.
 *
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdDeleteSystemStore(
    VOID
    );

typedef enum _BCD_OPEN_FLAGS
{
    BCD_OPEN_NONE,
    BCD_OPEN_OPEN_STORE_OFFLINE,
    BCD_OPEN_SYNC_FIRMWARE_ENTRIES
} BCD_OPEN_FLAGS;

/**
 * The BcdOpenStore routine opens an explicit BCD path or, when BcdFilePath is NULL and offline flag 0x1 is
 * clear, the system store. NULL with offline flag 0x1 is rejected. Opening an explicit file can delete
 * GuidCache and clear the system-store marker; this is not guaranteed to be a read-only operation. Close
 * only with BcdCloseStore.
 *
 * \param BcdFilePath Optional path to the BCD store file.
 * \param BcdOpenFlags Flags controlling how the store is opened.
 * \param BcdStoreHandle Receives the opened store handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdOpenStore(
    _In_opt_ PCUNICODE_STRING BcdFilePath,
    _In_ BCD_OPEN_FLAGS BcdOpenFlags,
    _Out_ PHANDLE BcdStoreHandle
    );

/**
 * The BcdCloseStore routine closes a store using flags derived from system-store identity, handle tags and
 * WinPE state. Close can perform store or firmware maintenance; it is not merely a kernel-handle close. Use
 * only a handle returned by the BCD library.
 *
 * \param BcdStoreHandle BCD store handle to close.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdCloseStore(
    _In_ HANDLE BcdStoreHandle
    );

/**
 * The BcdFlushStore routine flushes a BCD store.
 *
 * \param BcdStoreHandle The handle to the BCD store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdFlushStore(
    _In_ HANDLE BcdStoreHandle
    );

/**
 * The BcdForciblyUnloadStore routine forcibly unloads a BCD store.
 *
 * \param BcdStoreHandle The handle to the BCD store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdForciblyUnloadStore(
    _In_ HANDLE BcdStoreHandle
    );

/**
 * The BcdMarkAsSystemStore routine marks the specified BCD store as the system store
 * and used by the boot manager and other boot components as the primary source of boot configuration data.
 *
 * \param BcdStoreHandle Handle to the BCD store to be marked as the system store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdMarkAsSystemStore(
    _In_ HANDLE BcdStoreHandle
    );

//
// System-partition discovery helpers exported by bcd.dll and used by bcdsrv.dll.
//

/**
 * The SyspartGetSystemDisk routine retrieves the system-disk device name, first through a system-information
 * query and then through a fallback when necessary. BufferSize and RequiredSize are bytes, including the
 * UTF-16 terminator. Short storage returns STATUS_INFO_LENGTH_MISMATCH on the primary path; fallback
 * behavior was not executed in this review.
 *
 * \param Buffer Optional buffer receiving the system-disk device name.
 * \param BufferSize Capacity of Buffer in bytes.
 * \param RequiredSize Receives the required buffer size in bytes.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
SyspartGetSystemDisk(
    _Out_writes_bytes_opt_(BufferSize) PWSTR Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG RequiredSize
    );

/**
 * The SyspartGetSystemPartition routine retrieves the system-partition device name using
 * system-information/fallback discovery. BufferSize and RequiredSize are byte counts rather than WCHAR
 * counts. A sizing request is not an open BCD store and does not return a BCD handle.
 *
 * \param Buffer Optional buffer receiving the system-partition device name.
 * \param BufferSize Capacity of Buffer in bytes.
 * \param RequiredSize Receives the required buffer size in bytes.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
SyspartGetSystemPartition(
    _Out_writes_bytes_opt_(BufferSize) PWSTR Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG RequiredSize
    );

/**
 * The BCD_OBJECT_TYPE enumeration represents the types of BCD (Boot Configuration Data) objects.
 */
typedef enum _BCD_OBJECT_TYPE
{
    BCD_OBJECT_TYPE_NONE,
    BCD_OBJECT_TYPE_APPLICATION, // 0x10000000
    BCD_OBJECT_TYPE_INHERITED, // 0x20000000
    BCD_OBJECT_TYPE_DEVICE, // 0x30000000
} BCD_OBJECT_TYPE;

/**
 * The BCD_APPLICATION_OBJECT_TYPE enumeration represents the various types
 * of application objects in the Boot Configuration Data (BCD).
 */
typedef enum _BCD_APPLICATION_OBJECT_TYPE
{
    BCD_APPLICATION_OBJECT_NONE = 0,
    BCD_APPLICATION_OBJECT_FIRMWARE_BOOT_MANAGER = 1, // 0x00000001
    BCD_APPLICATION_OBJECT_WINDOWS_BOOT_MANAGER = 2, // 0x00000002
    BCD_APPLICATION_OBJECT_WINDOWS_BOOT_LOADER = 3, // 0x00000003
    BCD_APPLICATION_OBJECT_WINDOWS_RESUME_APPLICATION = 4, // 0x00000004
    BCD_APPLICATION_OBJECT_MEMORY_TESTER = 5, // 0x00000005
    BCD_APPLICATION_OBJECT_LEGACY_NTLDR = 6, // 0x00000006
    BCD_APPLICATION_OBJECT_LEGACY_SETUPLDR = 7, // 0x00000007
    BCD_APPLICATION_OBJECT_BOOT_SECTOR = 8, // 0x00000008
    BCD_APPLICATION_OBJECT_STARTUP_MODULE = 9, // 0x00000009
    BCD_APPLICATION_OBJECT_GENERIC_APPLICATION = 10, // 0x0000000a
    BCD_APPLICATION_OBJECT_RESERVED = 0xFFFFF // 0x000fffff
} BCD_APPLICATION_OBJECT_TYPE;

/**
 * The BCD_APPLICATION_IMAGE_TYPE enumeration represents the types of images for BCD applications.
 */
typedef enum _BCD_APPLICATION_IMAGE_TYPE
{
    BCD_APPLICATION_IMAGE_NONE,
    BCD_APPLICATION_IMAGE_FIRMWARE_APPLICATION, // 0x00100000
    BCD_APPLICATION_IMAGE_BOOT_APPLICATION, // 0x00200000
    BCD_APPLICATION_IMAGE_LEGACY_LOADER, // 0x00300000
    BCD_APPLICATION_IMAGE_REALMODE_CODE, // 0x00400000
} BCD_APPLICATION_IMAGE_TYPE;

/**
 * The BCD_INHERITED_CLASS_TYPE enumeration represents the classes of inherited BCD objects.
 */
typedef enum _BCD_INHERITED_CLASS_TYPE
{
    BCD_INHERITED_CLASS_NONE,
    BCD_INHERITED_CLASS_LIBRARY,
    BCD_INHERITED_CLASS_APPLICATION,
    BCD_INHERITED_CLASS_DEVICE
} BCD_INHERITED_CLASS_TYPE;

/**
 * Constructs a BCD (Boot Configuration Data) object identifier with the specified
 * object type, image type, and application type into a single ULONG value.
 * \param ObjectType The type of the BCD object (placed in the highest 4 bits).
 * \param ImageType The type of the image (placed in the next 4 bits).
 * \param ApplicationType The type of the application (placed in the lowest 20 bits).
 * \returns A ULONG value representing the combined BCD object identifier.
 * \remarks Bit Layout:
 * | 31 ... 28 | 27 ... 24 | 23 ... 20 | 19 .......... 0 |
 * | ObjectType| Reserved  | ImageType | ApplicationType |
 */
#define MAKE_BCD_OBJECT(ObjectType, ImageType, ApplicationType) \
    (((ULONG)(ObjectType) << 28) | \
    (((ULONG)(ImageType) & 0xF) << 20) | \
    ((ULONG)(ApplicationType) & 0xFFFFF))

/**
 * Constructs a BCD (Boot Configuration Data) application object identifier.
 * This macro creates a BCD object identifier for an application by combining the object type,
 * image type, and application type into a single value using the MAKE_BCD_OBJECT macro.
 * \param ImageType The type of the image (e.g., Windows Boot Loader, Windows Resume Application).
 * \param ApplicationType The specific application type within the image type.
 * \return A value representing the BCD application object identifier.
 */
#define MAKE_BCD_APPLICATION_OBJECT(ImageType, ApplicationType) \
    MAKE_BCD_OBJECT(BCD_OBJECT_TYPE_APPLICATION, (ULONG)(ImageType), (ULONG)(ApplicationType))

/**
 * Macro to extract the BCD (Boot Configuration Data) object type from a given DataType value.
 * The macro shifts the input DataType 28 bits to the right and masks the result with 0xF,
 * effectively extracting the upper 4 bits, which represent the BCD object type.
 * \param DataType The value containing the BCD object type in its upper 4 bits.
 * \return The extracted BCD_OBJECT_TYPE value.
 */
#define GET_BCD_OBJECT_TYPE(DataType) \
    ((BCD_OBJECT_TYPE)(((((ULONG)(DataType))) >> 28) & 0xF))

/**
 * Extracts the BCD (Boot Configuration Data) application image type from a given data type value.
 * This macro shifts the input value 20 bits to the right and masks the result with 0xF (4 bits),
 * effectively extracting bits 20-23, which represent the BCD application image type.
 * \param DataType The value containing the BCD application image type encoded in bits 20-23.
 * \return The extracted BCD_APPLICATION_IMAGE_TYPE value.
 */
#define GET_BCD_APPLICATION_IMAGE(DataType) \
    ((BCD_APPLICATION_IMAGE_TYPE)(((((ULONG)(DataType))) >> 20) & 0xF))

/**
 * Macro to extract the BCD application object type from a given data type value.
 * \param DataType The value containing the BCD application object type information.
 * \return The extracted BCD_APPLICATION_OBJECT_TYPE, obtained by masking the lower 20 bits of DataType.
 */
#define GET_BCD_APPLICATION_OBJECT(DataType) \
    ((BCD_APPLICATION_OBJECT_TYPE)((((ULONG)(DataType))) & 0xFFFFF))

#define BCD_OBJECT_OSLOADER_TYPE \
    MAKE_BCD_APPLICATION_OBJECT(BCD_APPLICATION_IMAGE_BOOT_APPLICATION, BCD_APPLICATION_OBJECT_WINDOWS_BOOT_LOADER)

/**
 * The BCD_OBJECT_DATATYPE provides multiple views of the packed value for different BCD (Boot Configuration Data) objects.
 * \remarks This union allows for flexible interpretation of BCD object data depending on the context in which it is used.
 */
typedef union _BCD_OBJECT_DATATYPE
{
    ULONG PackedValue;
    union
    {
        struct
        {
            ULONG Reserved : 28;
            BCD_OBJECT_TYPE ObjectType : 4;
        };
        struct
        {
            BCD_APPLICATION_OBJECT_TYPE ApplicationType : 20;
            BCD_APPLICATION_IMAGE_TYPE ImageType : 4;
            ULONG Reserved : 4;
            BCD_OBJECT_TYPE ObjectType : 4;
        } Application;
        struct
        {
            ULONG Value : 20;
            BCD_INHERITED_CLASS_TYPE Class : 4;
            ULONG Reserved : 4;
            BCD_OBJECT_TYPE ObjectType : 4;
        } Inherit;
        struct
        {
            ULONG Reserved : 28;
            BCD_OBJECT_TYPE ObjectType : 4;
        } Device;
    };
} BCD_OBJECT_DATATYPE, *PBCD_OBJECT_DATATYPE;

static_assert(sizeof(BCD_OBJECT_DATATYPE) == sizeof(ULONG), "sizeof(BCD_OBJECT_DATATYPE) is invalid.");

#define BCD_OBJECT_DESCRIPTION_VERSION 0x1

/**
 * The BCD_OBJECT_DESCRIPTION structure contains metadata about a BCD object, including its version and type.
 */
typedef struct _BCD_OBJECT_DESCRIPTION
{
    ULONG Version; // BCD_OBJECT_DESCRIPTION_VERSION
    ULONG Type; // BCD_OBJECT_DATATYPE
} BCD_OBJECT_DESCRIPTION, *PBCD_OBJECT_DESCRIPTION;

/**
 * An entry in the BcdEnumerateObjects result. Description points into the caller
 * supplied result buffer; it is not separately allocated. Copy the description
 * before releasing or relocating that buffer. The entry size is 24 bytes on x64.
 */
typedef struct _BCD_OBJECT
{
    GUID Identifier;
    PBCD_OBJECT_DESCRIPTION Description;
} BCD_OBJECT, *PBCD_OBJECT;

/**
 * The BcdEnumerateObjects routine enumerates matching object GUID/description pairs into caller storage.
 * BufferSize is bytes, ObjectCount is elements. NULL Buffer requires input size zero; descriptor version
 * zero is rejected. The x64 output contains 24-byte object records plus 8-byte descriptions referenced
 * inside the same buffer. Retry on STATUS_INFO_LENGTH_MISMATCH; retain the allocation while using embedded
 * pointers.
 *
 * \param BcdStoreHandle Handle to the BCD store.
 * \param BcdEnumDescriptor Descriptor selecting objects to enumerate.
 * \param Buffer Optional buffer receiving object records and descriptions.
 * \param BufferSize Input capacity and output required size in bytes.
 * \param ObjectCount Receives the number of objects.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdEnumerateObjects(
    _In_ HANDLE BcdStoreHandle,
    _In_ PBCD_OBJECT_DESCRIPTION BcdEnumDescriptor,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer, // BCD_OBJECT[]
    _Inout_ PULONG BufferSize,
    _Out_ PULONG ObjectCount
    );

/**
 * The BcdOpenObject routine opens a BCD object by its identifier.
 *
 * \param BcdStoreHandle Handle to the BCD store.
 * \param Identifier Pointer to the GUID of the object to open.
 * \param BcdObjectHandle Receives the handle to the opened BCD object.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdOpenObject(
    _In_ HANDLE BcdStoreHandle,
    _In_ PCGUID Identifier,
    _Out_ PHANDLE BcdObjectHandle
    );

/**
 * The BcdCreateObject routine creates a new BCD object in the specified store.
 *
 * \param BcdStoreHandle Handle to the BCD store.
 * \param Identifier Optional GUID for the new object. Pass NULL to generate an identifier.
 * Retrieve the generated identifier with BcdQueryObject.
 * \param Description Pointer to a BCD_OBJECT_DESCRIPTION structure describing the object.
 * \param BcdObjectHandle Receives the handle to the created BCD object.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdCreateObject(
    _In_ HANDLE BcdStoreHandle,
    _In_opt_ PCGUID Identifier,
    _In_ PBCD_OBJECT_DESCRIPTION Description,
    _Out_ PHANDLE BcdObjectHandle
    );

/**
 * The BcdDeleteObject routine deletes a BCD object.
 *
 * \param BcdObjectHandle Handle to the BCD object to delete.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdDeleteObject(
    _In_ HANDLE BcdObjectHandle
    );

/**
 * The BcdCloseObject routine closes the object key under BCD synchronization. The inspected wrapper returns
 * the synchronization-release result after BiCloseKey; it is not an independent validity test for arbitrary
 * handles. Do not substitute NtClose for this BCD lifecycle operation.
 *
 * \param BcdObjectHandle BCD object handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdCloseObject(
    _In_ HANDLE BcdObjectHandle
    );

/**
 * The BCD_COPY_FLAGS specify the behavior of Boot Configuration Data (BCD) copy operations,
 * controlling how objects and elements are handled during BCD copy procedures.
 */
typedef _Enum_is_bitflag_ enum _BCD_COPY_FLAGS
{
    BCD_COPY_NONE = 0x0,
    BCD_COPY_COPY_CREATE_NEW_OBJECT_IDENTIFIER = 0x1,
    BCD_COPY_COPY_DELETE_EXISTING_OBJECT = 0x2,
    BCD_COPY_COPY_UNKNOWN_FIRMWARE_APPLICATION = 0x4,
    BCD_COPY_IGNORE_SETUP_TEMPLATE_ELEMENTS = 0x8,
    BCD_COPY_RETAIN_ELEMENT_DATA = 0x10,
    BCD_COPY_MIGRATE_ELEMENT_DATA = 0x20
} BCD_COPY_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(BCD_COPY_FLAGS);

/**
 * The BcdCopyObject routine copies a BCD object from one store to another.
 *
 * \param BcdStoreHandle Handle to the source BCD store.
 * \param BcdObjectHandle Handle to the BCD object to copy.
 * \param BcdCopyFlags Flags that control the copy operation.
 * \param TargetStoreHandle Handle to the target BCD store.
 * \param TargetObjectHandle Receives the handle to the copied BCD object in the target store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdCopyObject(
    _In_ HANDLE BcdStoreHandle,
    _In_ HANDLE BcdObjectHandle,
    _In_ BCD_COPY_FLAGS BcdCopyFlags,
    _In_ HANDLE TargetStoreHandle,
    _Out_ PHANDLE TargetObjectHandle
    );

/**
 * The BcdCopyObjectEx routine copies a BCD object from one store to another, specifying the target object identifier.
 *
 * \param BcdStoreHandle Handle to the source BCD store.
 * \param BcdObjectHandle Handle to the BCD object to copy.
 * \param BcdCopyFlags Flags that control the copy operation.
 * \param TargetStoreHandle Handle to the target BCD store.
 * \param TargetObjectId Pointer to the GUID for the new object in the target store.
 * \param TargetObjectHandle Receives the handle to the copied BCD object in the target store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdCopyObjectEx(
    _In_ HANDLE BcdStoreHandle,
    _In_ HANDLE BcdObjectHandle,
    _In_ BCD_COPY_FLAGS BcdCopyFlags,
    _In_ HANDLE TargetStoreHandle,
    _In_ PCGUID TargetObjectId,
    _Out_ PHANDLE TargetObjectHandle
    );

/**
 * The BcdCopyObjects routine copies multiple BCD objects from one store to another based on specified characteristics.
 *
 * \param BcdStoreHandle Handle to the source BCD store.
 * \param Characteristics Pointer to a BCD_OBJECT_DESCRIPTION structure specifying the objects to copy.
 * \param BcdCopyFlags Flags that control the copy operation.
 * \param TargetStoreHandle Handle to the target BCD store.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdCopyObjects(
    _In_ HANDLE BcdStoreHandle,
    _In_ PBCD_OBJECT_DESCRIPTION Characteristics,
    _In_ BCD_COPY_FLAGS BcdCopyFlags,
    _In_ HANDLE TargetStoreHandle
    );

/**
 * The BcdMigrateObjectElementValues routine migrates element values from a source BCD object to a target BCD object using a template.
 *
 * \param TemplateObjectHandle Handle to the template BCD object.
 * \param SourceObjectHandle Handle to the source BCD object.
 * \param TargetObjectHandle Handle to the target BCD object.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdMigrateObjectElementValues(
    _In_ HANDLE TemplateObjectHandle,
    _In_ HANDLE SourceObjectHandle,
    _In_ HANDLE TargetObjectHandle
    );

/**
 * The BcdQueryObject routine reads an object description and/or GUID. At least one output is required.
 * BcdVersion must equal 1 when Description is requested; identifier-only queries bypass that version check.
 * Both outputs NULL reject before acquiring the synchronization mutant or using the object handle.
 *
 * \param BcdObjectHandle BCD object handle.
 * \param BcdVersion Object description version.
 * \param Description Optional output for the object description.
 * \param Identifier Optional output for the object identifier.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdQueryObject(
    _In_ HANDLE BcdObjectHandle,
    _In_ ULONG BcdVersion, // BCD_OBJECT_DESCRIPTION_VERSION
    _Out_opt_ PBCD_OBJECT_DESCRIPTION Description,
    _Out_opt_ PGUID Identifier
    );

/**
 * The BCD_ELEMENT_DATATYPE_FORMAT enumeration represents the data formats for BCD elements.
 */
typedef enum _BCD_ELEMENT_DATATYPE_FORMAT
{
    BCD_ELEMENT_DATATYPE_FORMAT_UNKNOWN,
    BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, // 0x01000000
    BCD_ELEMENT_DATATYPE_FORMAT_STRING, // 0x02000000
    BCD_ELEMENT_DATATYPE_FORMAT_OBJECT, // 0x03000000
    BCD_ELEMENT_DATATYPE_FORMAT_OBJECTLIST, // 0x04000000
    BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, // 0x05000000
    BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, // 0x06000000
    BCD_ELEMENT_DATATYPE_FORMAT_INTEGERLIST, // 0x07000000
    BCD_ELEMENT_DATATYPE_FORMAT_BINARY // 0x08000000
} BCD_ELEMENT_DATATYPE_FORMAT;

/**
 * The BCD_ELEMENT_DATATYPE_CLASS enumeration represents the classes for BCD elements.
 */
typedef enum _BCD_ELEMENT_DATATYPE_CLASS
{
    BCD_ELEMENT_DATATYPE_CLASS_NONE,
    BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, // 0x10000000
    BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, // 0x20000000
    BCD_ELEMENT_DATATYPE_CLASS_DEVICE, // 0x30000000
    BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, // 0x40000000
    BCD_ELEMENT_DATATYPE_CLASS_OEM // 0x50000000
} BCD_ELEMENT_DATATYPE_CLASS;

/**
 * The BCD_ELEMENT_DEVICE_TYPE enumeration represents the types of devices for BCD elements.
 */
typedef enum _BCD_ELEMENT_DEVICE_TYPE
{
    BCD_ELEMENT_DEVICE_TYPE_NONE,
    BCD_ELEMENT_DEVICE_TYPE_BOOT_DEVICE,
    BCD_ELEMENT_DEVICE_TYPE_PARTITION,
    BCD_ELEMENT_DEVICE_TYPE_FILE,
    BCD_ELEMENT_DEVICE_TYPE_RAMDISK,
    BCD_ELEMENT_DEVICE_TYPE_UNKNOWN,
    BCD_ELEMENT_DEVICE_TYPE_QUALIFIED_PARTITION,
    BCD_ELEMENT_DEVICE_TYPE_VMBUS,
    BCD_ELEMENT_DEVICE_TYPE_LOCATE_DEVICE,
    BCD_ELEMENT_DEVICE_TYPE_URI,
    BCD_ELEMENT_DEVICE_TYPE_COMPOSITE
} BCD_ELEMENT_DEVICE_TYPE;

/**
 * Macro to construct a BCD element data type value from its class, format, and subtype.
 *
 * \param Class The class of the BCD element.
 * \param Format The format of the BCD element data.
 * \param Subtype The subtype identifier for the element.
 * \return A ULONG value representing the combined BCD element data type.
 */
#define MAKE_BCDE_DATA_TYPE(Class, Format, Subtype) \
    (((((ULONG)(Class)) & 0xF) << 28) | ((((ULONG)(Format)) & 0xF) << 24) | (((ULONG)(Subtype)) & 0x00FFFFFF))

/**
 * Macro to extract the BCD element class from a given data type value.
 *
 * \param DataType The value containing the BCD element information.
 * \return The extracted BCD_ELEMENT_DATATYPE_CLASS.
 */
#define GET_BCDE_DATA_CLASS(DataType) \
    ((BCD_ELEMENT_DATATYPE_CLASS)(((((ULONG)(DataType))) >> 28) & 0xF))

/**
 * Macro to extract the BCD element data format from a given data type value.
 *
 * \param DataType The value containing the BCD element information.
 * \return The extracted BCD_ELEMENT_DATATYPE_FORMAT.
 */
#define GET_BCDE_DATA_FORMAT(DataType) \
    ((BCD_ELEMENT_DATATYPE_FORMAT)(((((ULONG)(DataType))) >> 24) & 0xF))

/**
 * Macro to extract the BCD element subtype identifier from a given data type value.
 *
 * \param DataType The value containing the BCD element information.
 * \return The extracted subtype identifier as a ULONG value.
 */
#define GET_BCDE_DATA_SUBTYPE(DataType) \
    ((ULONG)((((ULONG)(DataType))) & 0x00FFFFFF))

/**
 * The BCD_ELEMENT_DATATYPE union represents the data type for a BCD element.
 */
typedef union _BCD_ELEMENT_DATATYPE
{
    ULONG PackedValue;
    struct
    {
        ULONG SubType : 24;
        BCD_ELEMENT_DATATYPE_FORMAT Format : 4;
        BCD_ELEMENT_DATATYPE_CLASS Class : 4;
    };
} BCD_ELEMENT_DATATYPE, *PBCD_ELEMENT_DATATYPE;

static_assert(sizeof(BCD_ELEMENT_DATATYPE) == sizeof(ULONG), "sizeof(BCD_ELEMENT_DATATYPE) is invalid.");

/**
 * The BcdEnumerateElementTypes routine enumerates 32-bit BCD element type values. BufferSize is bytes and
 * becomes 4 times ElementCount. A short buffer can receive a prefix before STATUS_BUFFER_TOO_SMALL
 * (0xC0000023); the returned count is not proof that every element was copied. NULL Buffer requires input
 * size zero.
 *
 * \param BcdObjectHandle BCD object handle.
 * \param Buffer Optional buffer receiving element data types.
 * \param BufferSize Input capacity and output required size in bytes.
 * \param ElementCount Receives the number of elements.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdEnumerateElementTypes(
    _In_ HANDLE BcdObjectHandle,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer, // BCD_ELEMENT_DATATYPE[]
    _Inout_ PULONG BufferSize,
    _Out_ PULONG ElementCount
    );

/**
 * Native locate-device selector, as decoded by bcdsrv.dll. Type 0 selects an
 * element; ParentOffset = 0 uses that element directly, while a nonzero offset
 * supplies a nested device (used for VHD boot). Type 1 selects Path and requires
 * ParentOffset = 0. The COM locate-element-child discriminator 2 is not stored
 * in this field.
 */
typedef enum _BCD_ELEMENT_DEVICE_LOCATE_TYPE
{
    BCD_ELEMENT_DEVICE_LOCATE_TYPE_ELEMENT = 0,
    BCD_ELEMENT_DEVICE_LOCATE_TYPE_STRING = 1
} BCD_ELEMENT_DEVICE_LOCATE_TYPE;

// Serialized device payloads can contain nested devices at unaligned offsets.
#include <pshpack1.h>

/**
 * Identifies a partition by disk identity and partition identity rather than by
 * its current device path. PartitionStyle 0 selects MBR (disk signature plus
 * partition byte offset); PartitionStyle 1 selects GPT (disk and partition GUIDs).
 * The 40-byte payload follows the 20-byte BCD_ELEMENT_DEVICE prefix. MBR fields
 * are consecutive, not alternatives; the MBR and GPT representations overlap.
 */
typedef struct _BCD_ELEMENT_DEVICE_QUALIFIED_PARTITION
{
    ULONG PartitionStyle;
    ULONG Reserved; // Zero when writing.
    union
    {
        struct
        {
            ULONG DiskSignature;
            ULONG64 PartitionOffset; // Bytes from the start of the disk.
        } Mbr;
        struct
        {
            GUID DiskSignature;
            GUID PartitionSignature;
        } Gpt;
    };
} BCD_ELEMENT_DEVICE_QUALIFIED_PARTITION, *PBCD_ELEMENT_DEVICE_QUALIFIED_PARTITION;

/**
 * Serialized device-format element data passed to BcdSetElementData and returned
 * by BcdGetElementData. DeviceType selects the serialized payload layout.
 * DeviceType selects the payload at byte offset 20. AdditionalOptions identifies
 * a device-options object, or is GUID_NULL when there is no such object.
 *
 * ParentOffset is a byte offset from the start of the containing device, not
 * from the File/Locate member. It locates another BCD_ELEMENT_DEVICE inside the
 * same buffer. Validate offsets and variable-length paths against DataSize before
 * dereferencing them. ANYSIZE_ARRAY is a placeholder, not the payload capacity.
 * A fixed boot/qualified-partition device occupies 60 bytes; partition/file/locate
 * records use their actual variable payload length, not sizeof this structure.
 */
typedef struct _BCD_ELEMENT_DEVICE
{
    ULONG DeviceType; // BCD_ELEMENT_DEVICE_TYPE
    GUID AdditionalOptions;
    union
    {
        struct
        {
            ULONG ParentOffset;
            WCHAR Path[ANYSIZE_ARRAY]; // NUL-terminated; starts at device offset 24.
        } File;
        struct
        {
            WCHAR Path[ANYSIZE_ARRAY]; // NUL-terminated; starts at device offset 20.
        } Partition;
        struct
        {
            ULONG Type; // BCD_ELEMENT_DEVICE_LOCATE_TYPE
            ULONG ParentOffset;
            ULONG ElementType; // Packed BCD_ELEMENT_DATATYPE for Type 0.
            WCHAR Path[ANYSIZE_ARRAY]; // Type 1; starts at device offset 32.
        } Locate;
        struct
        {
            GUID InterfaceInstance;
        } Vmbus;
        struct
        {
            UCHAR Data[ANYSIZE_ARRAY]; // Opaque bytes after the 20-byte prefix.
        } Unknown;
        BCD_ELEMENT_DEVICE_QUALIFIED_PARTITION QualifiedPartition;
    };
} BCD_ELEMENT_DEVICE, *PBCD_ELEMENT_DEVICE;

#include <poppack.h>

static_assert(sizeof(BCD_ELEMENT_DEVICE_QUALIFIED_PARTITION) == 40, "Invalid qualified partition size.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE_QUALIFIED_PARTITION, Mbr.PartitionOffset) == 12, "Invalid MBR offset.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE_QUALIFIED_PARTITION, Gpt.PartitionSignature) == 24, "Invalid GPT offset.");
static_assert(sizeof(BCD_ELEMENT_DEVICE) == 60, "Invalid device size.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE, AdditionalOptions) == 4, "Invalid options offset.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE, QualifiedPartition) == 20, "Invalid device payload offset.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE, File.Path) == 24, "Invalid file path offset.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE, Partition.Path) == 20, "Invalid partition path offset.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE, Locate.ParentOffset) == 24, "Invalid locate parent offset.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE, Locate.ElementType) == 28, "Invalid locate element offset.");
static_assert(FIELD_OFFSET(BCD_ELEMENT_DEVICE, Locate.Path) == 32, "Invalid locate path offset.");

/**
 * A NUL-terminated UTF-16 element payload. When setting the value, include the
 * terminating WCHAR in BufferSize; bcdsrv.dll passes 2 * (character count + 1).
 */
typedef struct _BCD_ELEMENT_STRING
{
    WCHAR Value[ANYSIZE_ARRAY];
} BCD_ELEMENT_STRING, *PBCD_ELEMENT_STRING;

/**
 * The BCD_ELEMENT_OBJECT structure contains a GUID value for a BCD object element.
 */
typedef struct _BCD_ELEMENT_OBJECT
{
    GUID Object;
} BCD_ELEMENT_OBJECT, *PBCD_ELEMENT_OBJECT;

/**
 * A contiguous array of object GUIDs, used for ordered boot entries and other
 * object references. There is no embedded count: divide the payload byte count
 * by sizeof(GUID) (16). Each GUID can be passed to BcdOpenObject.
 */
typedef struct _BCD_ELEMENT_OBJECT_LIST
{
    GUID ObjectList[ANYSIZE_ARRAY];
} BCD_ELEMENT_OBJECT_LIST, *PBCD_ELEMENT_OBJECT_LIST;

/**
 * The BCD_ELEMENT_INTEGER structure contains a 64-bit integer value for a BCD element.
 */
typedef struct _BCD_ELEMENT_INTEGER
{
    ULONG64 Value;
} BCD_ELEMENT_INTEGER, *PBCD_ELEMENT_INTEGER;

/**
 * A contiguous array of unsigned 64-bit values. There is no embedded count:
 * divide the payload byte count by sizeof(ULONG64) (8).
 */
typedef struct _BCD_ELEMENT_INTEGER_LIST
{
    ULONG64 Value[ANYSIZE_ARRAY];
} BCD_ELEMENT_INTEGER_LIST, *PBCD_ELEMENT_INTEGER_LIST;

/**
 * Boolean payload written by bcdsrv.dll: Value is normalized to 0 or 1 and
 * Pad is zero, for a 2-byte BcdSetElementData buffer. The COM getter reads only
 * the first byte; do not confuse this serialized payload with BOOL or the
 * one-byte COM boolean argument. Honor the returned DataSize when reading.
 */
typedef struct _BCD_ELEMENT_BOOLEAN
{
    BOOLEAN Value;
    BOOLEAN Pad; // Zero when writing the 2-byte payload.
} BCD_ELEMENT_BOOLEAN, *PBCD_ELEMENT_BOOLEAN;

static_assert(sizeof(BCD_ELEMENT_BOOLEAN) == 2, "sizeof(BCD_ELEMENT_BOOLEAN) is invalid.");

#define BCD_ELEMENT_DESCRIPTION_VERSION 0x1

/**
 * Describes an element payload for enumeration and decoding. Version is 1,
 * Type is the packed BCD_ELEMENT_DATATYPE, and DataSize is the payload size in
 * bytes. This 12-byte descriptor is separate from the payload returned by
 * BcdGetElementData; that function does not prepend a description.
 */
typedef struct BCD_ELEMENT_DESCRIPTION
{
    ULONG Version; // BCD_ELEMENT_DESCRIPTION_VERSION
    ULONG Type;
    ULONG DataSize;
} BCD_ELEMENT_DESCRIPTION, *PBCD_ELEMENT_DESCRIPTION;

/**
 * An entry in the BcdEnumerateElements result. Description and Data point into
 * the caller supplied result buffer and must not be freed individually. DataSize
 * in the description is the payload byte count, not the size of this entry.
 * Copy any needed metadata and payload before releasing or relocating the buffer.
 */
typedef struct _BCD_ELEMENT
{
    PBCD_ELEMENT_DESCRIPTION Description;
    PVOID Data;
} BCD_ELEMENT, *PBCD_ELEMENT;

/**
 * The BcdEnumerateElements routine enumerates the elements present in a specified BCD object.
 *
 * \param BcdObjectHandle Handle to the BCD object whose elements are to be enumerated.
 * \param Buffer Optional pointer to a buffer that receives an array of BCD_ELEMENT structures.
 * If this parameter is NULL, the function will return the required buffer size in BufferSize.
 * \param BufferSize On input, specifies the size of the buffer in bytes. On output, receives the required or actual size of the buffer.
 * \param ElementCount Receives the number of elements returned in the buffer.
 * \return NTSTATUS Successful or errant status.
 * \remarks To query the size, pass Buffer = NULL and *BufferSize = 0. On
 * STATUS_BUFFER_TOO_SMALL, allocate *BufferSize bytes and retry. The buffer
 * remains caller-owned; it is not allocated by the BCD library.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdEnumerateElements(
    _In_ HANDLE BcdObjectHandle,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer, // BCD_ELEMENT[]
    _Inout_ PULONG BufferSize,
    _Out_ PULONG ElementCount
    );

/**
 * The BCD_FLAGS enumeration defines flags that control the behavior of BCD object enumeration,
 * device translation, and policy checks in the context of system boot configuration.
 */
typedef enum _BCD_FLAGS
{
    BCD_FLAG_NONE = 0x0,
    BCD_FLAG_QUALIFIED_PARTITION = 0x1,
    BCD_FLAG_NO_DEVICE_TRANSLATION = 0x2,
    BCD_FLAG_ENUMERATE_INHERITED_OBJECTS = 0x4,
    BCD_FLAG_ENUMERATE_DEVICE_OPTIONS = 0x8,
    BCD_FLAG_OBSERVE_PRECEDENCE = 0x10,
    BCD_FLAG_DISABLE_VHD_NT_TRANSLATION = 0x20,
    BCD_FLAG_DISABLE_VHD_DEVICE_DETECTION = 0x40,
    BCD_FLAG_DISABLE_POLICY_CHECKS = 0x80
} BCD_FLAGS;

/**
 * The BcdEnumerateElementsWithFlags routine enumerates the elements present in a specified BCD object, using additional flags to control enumeration behavior.
 *
 * \param BcdObjectHandle Handle to the BCD object whose elements are to be enumerated.
 * \param BcdFlags Flags that control the enumeration behavior (see BCD_FLAGS).
 * \param Buffer Optional pointer to a buffer that receives an array of BCD_ELEMENT structures.
 * If this parameter is NULL, the function will return the required buffer size in BufferSize.
 * \param BufferSize On input, specifies the size of the buffer in bytes. On output, receives the required or actual size of the buffer.
 * \param ElementCount Receives the number of elements returned in the buffer.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdEnumerateElementsWithFlags(
    _In_ HANDLE BcdObjectHandle,
    _In_ BCD_FLAGS BcdFlags,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer, // BCD_ELEMENT[]
    _Inout_ PULONG BufferSize,
    _Out_ PULONG ElementCount
    );

/**
 * The BcdEnumerateAndUnpackElements routine enumerates and unpacks the elements of a specified BCD object from a BCD store, using additional flags.
 *
 * \param BcdStoreHandle Handle to the BCD store.
 * \param BcdObjectHandle Handle to the BCD object whose elements are to be enumerated and unpacked.
 * \param BcdFlags Flags that control the enumeration and unpacking behavior.
 * \param Buffer Optional pointer to a buffer that receives an array of BCD_ELEMENT structures.
 * If this parameter is NULL, the function will return the required buffer size in BufferSize.
 * \param BufferSize On input, specifies the size of the buffer in bytes. On output, receives the required or actual size of the buffer.
 * \param ElementCount Receives the number of elements returned in the buffer.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdEnumerateAndUnpackElements(
    _In_ HANDLE BcdStoreHandle,
    _In_ HANDLE BcdObjectHandle,
    _In_ BCD_FLAGS BcdFlags,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer, // BCD_ELEMENT[]
    _Inout_ PULONG BufferSize,
    _Out_ PULONG ElementCount
    );

/**
 * The BcdGetElementData routine reads an element through BcdGetElementDataWithFlags with flags zero.
 * BufferSize is a required input/output byte count; NULL Buffer is valid only with initial size zero.
 * Returned representation depends on the element format, not solely the registry value type.
 *
 * \param BcdObjectHandle BCD object handle.
 * \param BcdElement BCD element data type to query.
 * \param Buffer Optional buffer receiving element data.
 * \param BufferSize Input capacity and output required size in bytes.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdGetElementData(
    _In_ HANDLE BcdObjectHandle,
    _In_ ULONG BcdElement, // BCD_ELEMENT_DATATYPE
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer,
    _Inout_ PULONG BufferSize
    );

/**
 * The BcdGetElementDataWithFlags routine reads and converts registry-backed element data according to
 * BcdFlags. A missing BufferSize or NULL Buffer with nonzero input size returns STATUS_INVALID_PARAMETER
 * before object access. Do not interpret uninitialized storage after failure or assume all element formats
 * have the same layout.
 *
 * \param BcdObjectHandle BCD object handle.
 * \param BcdElement BCD element data type to query.
 * \param BcdFlags Flags controlling element data conversion.
 * \param Buffer Optional buffer receiving converted element data.
 * \param BufferSize Input capacity and output required size in bytes.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdGetElementDataWithFlags(
    _In_ HANDLE BcdObjectHandle,
    _In_ ULONG BcdElement, // BCD_ELEMENT_DATATYPE
    _In_ BCD_FLAGS BcdFlags,
    _Out_writes_bytes_opt_(*BufferSize) PVOID Buffer,
    _Inout_ PULONG BufferSize
    );

/**
 * The BcdSetElementData routine sets the data for a specified element in a BCD object.
 *
 * \param BcdObjectHandle Handle to the BCD object.
 * \param BcdElement The element type to set (BCD_ELEMENT_DATATYPE).
 * \param Buffer Pointer to the buffer containing the data to set.
 * \param BufferSize The size of the buffer in bytes.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdSetElementData(
    _In_ HANDLE BcdObjectHandle,
    _In_ ULONG BcdElement, // BCD_ELEMENT_DATATYPE
    _In_reads_bytes_opt_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize
    );

/**
 * The BcdSetElementDataWithFlags routine sets the data for a specified element in a BCD object, using additional flags.
 *
 * \param BcdObjectHandle Handle to the BCD object.
 * \param BcdElement The element type to set (BCD_ELEMENT_DATATYPE).
 * \param BcdFlags Flags that control the set operation.
 * \param Buffer Pointer to the buffer containing the data to set.
 * \param BufferSize The size of the buffer in bytes.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdSetElementDataWithFlags(
    _In_ HANDLE BcdObjectHandle,
    _In_ ULONG BcdElement, // BCD_ELEMENT_DATATYPE
    _In_ BCD_FLAGS BcdFlags,
    _In_reads_bytes_opt_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize
    );

/**
 * The BcdDeleteElement routine deletes a specified element from a BCD object.
 *
 * \param BcdObjectHandle Handle to the BCD object.
 * \param BcdElement The element type to delete (BCD_ELEMENT_DATATYPE).
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
BcdDeleteElement(
    _In_ HANDLE BcdObjectHandle,
    _In_ ULONG BcdElement // BCD_ELEMENT_DATATYPE
    );

//
// Element types
//

/**
 * Specifies the device object element types.
 * \sa https://learn.microsoft.com/en-us/previous-versions/windows/desktop/bcd/bcddeviceobjectelementtypes
 */
typedef enum BcdDeviceObjectElementTypes
{
    // The RAM disk image offset. The element data format is BcdIntegerElement.
    BcdDeviceInteger_RamdiskImageOffset = 0x35000001,
    // The IP port number to be used for Trivial File Transfer Protocol (TFTP) reads. The element data format is BcdIntegerElement.
    BcdDeviceInteger_TftpClientPort = 0x35000002,
    // The device that contains the SDI object. The element data format is BcdDeviceElement.
    BcdDeviceDevice_SdiDevice = 0x31000003,
    BcdDeviceInteger_SdiDevice = BcdDeviceDevice_SdiDevice, // Historical alias; device format, not integer.
    // The path from the root of the SDI device to the RAM disk file. The element data format is BcdStringElement.
    BcdDeviceString_SdiPath = 0x32000004,
    BcdDeviceInteger_SdiPath = BcdDeviceString_SdiPath, // Historical alias; string format, not integer.
    // The length of the image for the RAM disk. The element data format is BcdIntegerElement.
    BcdDeviceInteger_RamdiskImageLength = 0x35000005,
    // Enables exporting the RAM disk as a CD. The element data format is BcdBooleanElement.
    BcdDeviceBoolean_RamdiskExportAsCd = 0x36000006,
    // Defines the TFTP block size for the RAM disk Windows Imaging (WIM) file. The element data format is BcdIntegerElement.
    BcdDeviceInteger_RamdiskTftpBlockSize = 0x35000007,
    // Defines the TFTP window size for the RAM disk WIM file. The element data format is BcdIntegerElement.
    BcdDeviceInteger_RamdiskTftpWindowSize = 0x35000008,
    // Enables or disables multicast for the RAM disk WIM file. The element data format is BcdBooleanElement.
    BcdDeviceBoolean_RamdiskMulticastEnabled = 0x36000009,
    // Enables fallback to TFTP if multicast fails. The element data format is BcdBooleanElement.
    BcdDeviceBoolean_RamdiskMulticastTftpFallback = 0x3600000A,
    // Enables or disables the TFTP variable window size extension. The element data format is BcdBooleanElement.
    BcdDeviceBoolean_RamdiskTftpVarWindow = 0x3600000B,
    // Enables or disables booting a VHD as a RAM disk. The element data format is BcdBooleanElement. (BCDE_DEVICE_TYPE_VHD_RAMDISK_BOOT)
    BcdDeviceBoolean_VhdRamdiskBoot = 0x3600000C,
    // Specifies the expansion size in megabytes for a VHD RAM disk. The element data format is BcdIntegerElement. (BCDE_DEVICE_TYPE_VHD_RAMDISK_EXPANSION_SIZE_MB)
    BcdDeviceInteger_VhdRamdiskExpansionSizeMb = 0x3500000D,
    // Specifies the primary device for a composite device. The element data format is BcdDeviceElement. (BCDE_DEVICE_TYPE_COMPOSITE_PRIMARY_DEVICE)
    BcdDeviceDevice_CompositePrimaryDevice = 0x3100000E,
    // Specifies the secondary device for a composite device. The element data format is BcdDeviceElement. (BCDE_DEVICE_TYPE_COMPOSITE_SECONDARY_DEVICE)
    BcdDeviceDevice_CompositeSecondaryDevice = 0x3100000F,
    // Specifies the Storage Spaces disk device. The element data format is BcdDeviceElement. (BCDE_DEVICE_TYPE_SPACES_DISK_DEVICE)
    BcdDeviceDevice_SpacesDiskDevice = 0x31000010,
    // Specifies the root directory for a CimFS device. The element data format is BcdStringElement. (BCDE_DEVICE_TYPE_CIMFS_ROOT_DIRECTORY)
    BcdDeviceString_CimfsRootDirectory = 0x32000011,
    // Specifies the parent device for a CimFS device. The element data format is BcdDeviceElement. (BCDE_DEVICE_TYPE_CIMFS_PARENT_DEVICE)
    BcdDeviceDevice_CimfsParentDevice = 0x31000012,
    // Specifies the root prefix path for PrefixFS mounting (FileIoOpen / PrefixFsMount). The element data format is BcdStringElement.
    BcdDeviceString_PrefixFsRoot = 0x32000014,
    // Companion PrefixFS device option checked during device option merging (BmpCreateDevices / BmpOptionDeviceCreate). The element data format is BcdBooleanElement.
    BcdDeviceBoolean_PrefixFsOption = 0x36000015,
    // Specifies the size in megabytes for a memory disk device. The element data format is BcdIntegerElement. (BCDE_DEVICE_TYPE_MEMDISK_SIZE_MB)
    BcdDeviceInteger_MemdiskSizeMb = 0x35000020,
    // Enables or disables Direct Access (DAX) mode for a memory disk device (LocateUpdateMemdiskDax). The element data format is BcdBooleanElement.
    BcdDeviceBoolean_MemdiskDax = 0x36000021
} BcdDeviceObjectElementTypes;

/**
 * BCD configuration elements for the Boot Manager types.
 */
typedef enum _BcdBootMgrElementTypes
{
    /// <summary>
    /// The order in which BCD objects should be displayed.
    /// Objects are displayed using the string specified by the BcdLibraryString_Description element.
    /// </summary>
    /// <remarks>0x24000001 - BCDE_BOOTMGR_TYPE_DISPLAY_ORDER</remarks>
    BcdBootMgrObjectList_DisplayOrder = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_OBJECTLIST, 1),
    /// <summary>
    /// List of boot environment applications the boot manager should execute.
    /// The applications are executed in the order they appear in this list.
    /// If the firmware boot manager does not support loading multiple applications, this list cannot contain more than one entry.
    /// </summary>
    /// <remarks>0x24000002 - BCDE_BOOTMGR_TYPE_BOOT_SEQUENCE</remarks>
    BcdBootMgrObjectList_BootSequence = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_OBJECTLIST, 2),
    /// <summary>
    /// The default boot environment application to load if the user does not select one.
    /// </summary>
    /// <remarks>0x23000003 - BCDE_BOOTMGR_TYPE_DEFAULT_OBJECT</remarks>
    BcdBootMgrObject_DefaultObject = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_OBJECT, 3),
    /// <summary>
    /// The maximum number of seconds a boot selection menu is to be displayed to the user.
    /// The menu is displayed until the user selects an option or the time-out expires.
    /// If this value is not specified, the boot manager waits for the user to make a selection.
    /// </summary>
    /// <remarks>0x25000004 - BCDE_BOOTMGR_TYPE_TIMEOUT</remarks>
    BcdBootMgrInteger_Timeout = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 4),
    /// <summary>
    /// Indicates that a resume operation should be attempted during a system restart.
    /// </summary>
    /// <remarks>0x26000005 - BCDE_BOOTMGR_TYPE_ATTEMPT_RESUME</remarks>
    BcdBootMgrBoolean_AttemptResume = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 5),
    /// <summary>
    /// The resume application object.
    /// </summary>
    /// <remarks>0x23000006 - BCDE_BOOTMGR_TYPE_RESUME_OBJECT</remarks>
    BcdBootMgrObject_ResumeObject = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_OBJECT, 6),
    /// <summary>
    /// The startup sequence.
    /// </summary>
    /// <remarks>0x24000007 - BCDE_BOOTMGR_TYPE_STARTUP_SEQUENCE</remarks>
    BcdBootMgrObjectList_StartupSequence = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_OBJECTLIST, 7),
    /// <summary>
    /// The boot manager tools display order list.
    /// </summary>
    /// <remarks>0x24000010 - BCDE_BOOTMGR_TYPE_TOOLS_DISPLAY_ORDER</remarks>
    BcdBootMgrObjectList_ToolsDisplayOrder = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_OBJECTLIST, 16),
    /// <summary>
    /// Forces the display of the legacy boot menu, regardless of the number of OS entries in the BCD store and their BcdOSLoaderInteger_BootMenuPolicy.
    /// </summary>
    /// <remarks>0x26000020 - BCDE_BOOTMGR_TYPE_DISPLAY_BOOT_MENU</remarks>
    BcdBootMgrBoolean_DisplayBootMenu = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 32),
    /// <summary>
    /// Indicates whether the display of errors should be suppressed. If this setting is enabled, the boot manager exits to the multi-OS menu on OS launch error.
    /// </summary>
    /// <remarks>0x26000021 - BCDE_BOOTMGR_TYPE_NO_ERROR_DISPLAY</remarks>
    BcdBootMgrBoolean_NoErrorDisplay = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 33),
    /// <summary>
    /// The device on which the boot application resides.
    /// </summary>
    /// <remarks>0x21000022 - BCDE_BOOTMGR_TYPE_BCD_DEVICE</remarks>
    BcdBootMgrDevice_BcdDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 34),
    /// <summary>
    /// The boot application.
    /// </summary>
    /// <remarks>0x22000023 - BCDE_BOOTMGR_TYPE_BCD_FILEPATH</remarks>
    BcdBootMgrString_BcdFilePath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 35),
    /// <summary>
    /// Indicates whether HORM (Hibernate Once/Resume Many) is enabled.
    /// </summary>
    /// <remarks>0x26000024 - BCDE_BOOTMGR_TYPE_HIBERBOOT</remarks>
    BcdBootMgrBoolean_HormEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 36),
    /// <summary>
    /// Indicates whether the system is in hibernation root mode.
    /// </summary>
    /// <remarks>0x26000025</remarks>
    BcdBootMgrBoolean_HiberRoot = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 37),
    /// <summary>
    /// The password override string.
    /// </summary>
    /// <remarks>0x22000026</remarks>
    BcdBootMgrString_PasswordOverride = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 38),
    /// <summary>
    /// The PIN/passphrase override string.
    /// </summary>
    /// <remarks>0x22000027</remarks>
    BcdBootMgrString_PinpassPhraseOverride = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 39),
    /// <summary>
    /// Controls whether custom actions are processed before a boot sequence. Note This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x26000028 - BCDE_BOOTMGR_TYPE_PROCESS_CUSTOM_ACTIONS_FIRST</remarks>
    BcdBootMgrBoolean_ProcessCustomActionsFirst = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 40),
    /// <summary>
    /// Controls whether the boot manager logs Boot Status Data event 0x19 prior to recovery BCD selection (BmMain).
    /// </summary>
    /// <remarks>0x2600002A</remarks>
    BcdBootMgrBoolean_LogRecoveryBcd = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 42),
    /// <summary>
    /// Specifies an alternate boot device for the boot manager.
    /// </summary>
    /// <remarks>0x2100002B - BCDE_BOOTMGR_TYPE_ALTERNATE_BOOT_DEVICE</remarks>
    BcdBootMgrDevice_AlternateBootDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 43),
    /// <summary>
    /// Indicates whether the boot manager should cache the boot BCD store.
    /// </summary>
    /// <remarks>0x2600002C - BCDE_BOOTMGR_TYPE_CACHE_BOOT_BCD</remarks>
    BcdBootMgrBoolean_CacheBootBcd = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 44),
    /// <summary>
    /// Custom Bootstrap Actions.
    /// </summary>
    /// <remarks>0x27000030 - BCDE_BOOTMGR_TYPE_CUSTOM_ACTIONS_LIST</remarks>
    BcdBootMgrIntegerList_CustomActionsList = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGERLIST, 48),
    /// <summary>
    /// Controls whether a boot sequence persists across multiple boots. Note This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x26000031 - BCDE_BOOTMGR_TYPE_PERSIST_BOOT_SEQUENCE</remarks>
    BcdBootMgrBoolean_PersistBootSequence = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 49),
    /// <summary>
    /// Indicates whether to skip the startup sequence.
    /// </summary>
    /// <remarks>0x26000032 - BCDE_BOOTMGR_TYPE_SKIP_STARTUP_SEQUENCE</remarks>
    BcdBootMgrBoolean_SkipStartupSequence = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 50),
    /// <summary>
    /// Indicates whether the boot manager should fall back to the next entry on failure.
    /// </summary>
    /// <remarks>0x26000033 - BCDE_BOOTMGR_TYPE_NEXT_ENTRY_ON_FAILURE</remarks>
    BcdBootMgrBoolean_NextEntryOnFailure = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 51),
    /// <summary>
    /// Specifies a custom BitLocker recovery URL displayed on the BitLocker recovery screen.
    /// </summary>
    /// <remarks>0x22000040 - BCDE_BOOTMGR_TYPE_FVE_RECOVERY_URL</remarks>
    BcdBootMgrString_FveRecoveryUrl = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 64),
    /// <summary>
    /// Specifies a custom BitLocker recovery message displayed on the BitLocker recovery screen.
    /// </summary>
    /// <remarks>0x22000041 - BCDE_BOOTMGR_TYPE_FVE_RECOVERY_MESSAGE</remarks>
    BcdBootMgrString_FveRecoveryMessage = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 65),
    /// <summary>
    /// Indicates whether the flighted boot manager is enabled.
    /// </summary>
    /// <remarks>0x26000042 - BCDE_BOOTMGR_TYPE_BOOT_FLIGHT_BOOTMGR</remarks>
    BcdBootMgrBoolean_BootFlightBootMgr = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 66),
    /// <summary>
    /// Specifies the maximum BitLocker Network Unlock retry count over IPv4 (NbpInitializeConfigurationValues -> FveMaxUnlockRetryCountIPV4).
    /// </summary>
    /// <remarks>0x25000043</remarks>
    BcdBootMgrInteger_FveMaxUnlockRetryCountIpv4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 67),
    /// <summary>
    /// Specifies the maximum BitLocker Network Unlock retry count over IPv6 (NbpInitializeConfigurationValues -> FveMaxUnlockRetryCountIPV6).
    /// </summary>
    /// <remarks>0x25000044</remarks>
    BcdBootMgrInteger_FveMaxUnlockRetryCountIpv6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 68),
    /// <summary>
    /// Specifies the BitLocker Network Unlock server IPv4 address string (NbpInitializeConfigurationValues -> FveServerAddressStringV4).
    /// </summary>
    /// <remarks>0x22000045</remarks>
    BcdBootMgrString_FveServerAddressV4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 69),
    /// <summary>
    /// Specifies the BitLocker Network Unlock server IPv6 address string (NbpInitializeConfigurationValues -> FveServerAddressStringV6).
    /// </summary>
    /// <remarks>0x22000046</remarks>
    BcdBootMgrString_FveServerAddressV6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 70),
    /// <summary>
    /// Specifies the BitLocker Network Unlock client IPv4 address string (NbpInitializeConfigurationValues -> FveStationIpStringV4).
    /// </summary>
    /// <remarks>0x22000047</remarks>
    BcdBootMgrString_FveStationIpV4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 71),
    /// <summary>
    /// Specifies the BitLocker Network Unlock client IPv6 address string (NbpInitializeConfigurationValues -> FveStationIpStringV6).
    /// </summary>
    /// <remarks>0x22000048</remarks>
    BcdBootMgrString_FveStationIpV6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 72),
    /// <summary>
    /// Specifies the BitLocker Network Unlock client IPv4 subnet mask string (NbpInitializeConfigurationValues -> FveSubnetMaskStringV4).
    /// </summary>
    /// <remarks>0x22000049</remarks>
    BcdBootMgrString_FveSubnetMaskV4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 73),
    /// <summary>
    /// Specifies the BitLocker Network Unlock client IPv6 prefix string (NbpInitializeConfigurationValues -> FveStationIpPrefixStringV6).
    /// </summary>
    /// <remarks>0x2200004A</remarks>
    BcdBootMgrString_FveStationIpPrefixV6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 74),
    /// <summary>
    /// Specifies the BitLocker Network Unlock IPv4 gateway string (NbpInitializeConfigurationValues -> FveGatewayStringV4).
    /// </summary>
    /// <remarks>0x2200004B</remarks>
    BcdBootMgrString_FveGatewayV4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 75),
    /// <summary>
    /// Specifies the BitLocker Network Unlock IPv6 gateway string (NbpInitializeConfigurationValues -> FveGatewayStringV6).
    /// </summary>
    /// <remarks>0x2200004C</remarks>
    BcdBootMgrString_FveGatewayV6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 76),
    /// <summary>
    /// Specifies the BitLocker Network Unlock timeout value (NbpInitializeConfigurationValues -> FveNetworkTimeout).
    /// </summary>
    /// <remarks>0x2500004D</remarks>
    BcdBootMgrInteger_FveNetworkTimeout = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 77),
    /// <summary>
    /// Specifies the BitLocker Network Unlock remote UDP port over IPv4 (NbpInitializeConfigurationValues -> FveRemotePortV4).
    /// </summary>
    /// <remarks>0x2500004E</remarks>
    BcdBootMgrInteger_FveRemotePortV4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 78),
    /// <summary>
    /// Specifies the BitLocker Network Unlock remote UDP port over IPv6 (NbpInitializeConfigurationValues -> FveRemotePortV6).
    /// </summary>
    /// <remarks>0x2500004F</remarks>
    BcdBootMgrInteger_FveRemotePortV6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 79),
    /// <summary>
    /// Specifies the BitLocker Network Unlock local client UDP port over IPv4 (NbpInitializeConfigurationValues -> FveStationPortV4).
    /// </summary>
    /// <remarks>0x25000050</remarks>
    BcdBootMgrInteger_FveStationPortV4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 80),
    /// <summary>
    /// Specifies the BitLocker Network Unlock local client UDP port over IPv6 (NbpInitializeConfigurationValues -> FveStationPortV6).
    /// </summary>
    /// <remarks>0x25000051</remarks>
    BcdBootMgrInteger_FveStationPortV6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 81),
    /// <summary>
    /// Specifies a custom Secure Boot policy file path/prefix string (BmpSecureBootInitializePolicy).
    /// </summary>
    /// <remarks>0x22000052</remarks>
    BcdBootMgrString_SecureBootPolicyPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 82),
    /// <summary>
    /// Specifies the device containing additional Code Integrity (SI) policy files (BlSIPolicyPackagePolicyFiles).
    /// </summary>
    /// <remarks>0x21000053</remarks>
    BcdBootMgrDevice_AdditionalCiPolicyDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 83),
} BcdBootMgrElementTypes;

/**
 * Specifies the policy for using the first megabyte of memory.
 */
typedef enum _BcdLibrary_FirstMegabytePolicy
{
    /* Use none of the first megabyte of memory. */
    FirstMegabytePolicyUseNone,
    /* Use all of the first megabyte of memory. */
    FirstMegabytePolicyUseAll,
    /* Reserved for future use. */
    FirstMegabytePolicyUsePrivate
} BcdLibrary_FirstMegabytePolicy;

/**
 * Specifies the type of debugger.
 */
typedef enum _BcdLibrary_DebuggerType
{
    /* Serial debugger. */
    DebuggerSerial = 0,
    /* 1394 debugger. */
    Debugger1394 = 1,
    /* USB debugger. */
    DebuggerUsb = 2,
    /* Network debugger. */
    DebuggerNet = 3,
    /* Local debugger. */
    DebuggerLocal = 4
} BcdLibrary_DebuggerType;

/**
 * Specifies the start policy for the debugger.
 */
typedef enum _BcdLibrary_DebuggerStartPolicy
{
    /* The debugger will start active. */
    DebuggerStartActive,
    /**
     * The debugger will start in the auto-enabled state.
     * If a debugger is attached it will be used; otherwise the debugger port will be available for other applications.
     */
    DebuggerStartAutoEnable,
    /* The debugger will not start. */
    DebuggerStartDisable
} BcdLibrary_DebuggerStartPolicy;

/**
 * Specifies the access policy for PCI configuration space.
 */
typedef enum _BcdLibrary_ConfigAccessPolicy
{
    /**
     * Access to PCI configuration space through the memory-mapped region is allowed.
     */
    ConfigAccessPolicyDefault,
    /**
     * Access to PCI configuration space through the memory-mapped region is not allowed.
     * This setting is used for platforms that implement memory-mapped configuration space incorrectly.
     * The CFC/CF8 access mechanism can be used to access configuration space on these platforms.
     */
    ConfigAccessPolicyDisallowMmConfig
} BcdLibrary_ConfigAccessPolicy;

/**
 * Enumeration for UX Display Message Types in the Boot Configuration Data (BCD) library.
 * This enumeration defines the different UX display message types that can be specified in the BCD library.
 */
typedef enum _BcdLibrary_UxDisplayMessageType
{
    DisplayMessageTypeDefault = 0,              // Default display message type.
    DisplayMessageTypeResume = 1,               // Display message type for resume.
    DisplayMessageTypeHyperV = 2,               // Display message type for Hyper-V.
    DisplayMessageTypeRecovery = 3,             // Display message type for recovery.
    DisplayMessageTypeStartupRepair = 4,        // Display message type for startup repair.
    DisplayMessageTypeSystemImageRecovery = 5,  // Display message type for system image recovery.
    DisplayMessageTypeCommandPrompt = 6,        // Display message type for command prompt.
    DisplayMessageTypeSystemRestore = 7,        // Display message type for system restore.
    DisplayMessageTypePushButtonReset = 8       // Display message type for push button reset.
} BcdLibrary_UxDisplayMessageType;

/**
 * Enumeration for Safe Boot options in the Boot Configuration Data (BCD) library.
 * This enumeration defines the different safe boot modes that can be specified in the BCD library.
 */
typedef enum BcdLibrary_SafeBoot
{
    /**
     * Load the drivers and services specified by name or group under the following registry key:
     * HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\SafeBoot\Minimal.
     */
    SafemodeMinimal = 0,
    /**
     * Load the drivers and services specified by name or group under the following registry key:
     * HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\SafeBoot\Network.
     */
    SafemodeNetwork = 1,
    /**
     * Boot the system into a repair mode that restores the Active Directory service from backup medium.
     */
    SafemodeDsRepair = 2
} BcdLibrary_SafeBoot;

typedef enum _BcdLibrary_BootUxPolicy
{
    BootUxPolicyDisabled = 0,
    BootUxPolicyBasic = 1,
    BootUxPolicyStandard = 2,
} BcdLibrary_BootUxPolicy;

typedef enum _BcdLibrary_SiPolicy
{
    SiPolicyDefault = 0,
    SiPolicyEnable = 1,
    SiPolicyDisable = 2
} BcdLibrary_SiPolicy;

typedef enum _BcdLibrary_GraphicsResolution
{
    GraphicsResolution1024x768 = 0,
    GraphicsResolution800x600 = 1,
    GraphicsResolution1024x600 = 2
} BcdLibrary_GraphicsResolution;

typedef enum _BcdLibrary_HttpClientPolicy
{
    HttpClientPolicyDefault = 0,
    HttpClientPolicyTcp4Only = 1,
    HttpClientPolicyNativeOnly = 2
} BcdLibrary_HttpClientPolicy;

typedef enum _BcdLibrary_BootErrorUx
{
    BootErrorUxLegacy = 0,
    BootErrorUxStandard = 1,
    BootErrorUxSimple = 2
} BcdLibrary_BootErrorUx;

typedef enum _BcdLibrary_BootMeasurementLogFormat
{
    BootMeasurementLogFormatDefault = 0,
    BootMeasurementLogFormatSha1 = 1
} BcdLibrary_BootMeasurementLogFormat;

typedef enum _BcdLibrary_DisplayRotation
{
    DisplayRotation0 = 0,
    DisplayRotation90 = 1,
    DisplayRotation180 = 2,
    DisplayRotation270 = 3
} BcdLibrary_DisplayRotation;

typedef enum _BcdLibrary_LinearAddress57Policy
{
    LinearAddress57PolicyDefault = 0,
    LinearAddress57PolicyOptOut = 1,
    LinearAddress57PolicyOptIn = 2
} BcdLibrary_LinearAddress57Policy;

// BcdLibraryElementTypes based on geoffchappell: https://www.geoffchappell.com/notes/windows/boot/bcd/elements.htm (dmex)
typedef enum _BcdLibraryElementTypes
{
    /// <summary>
    /// Device on which a boot environment application resides.
    /// </summary>
    /// <remarks>0x11000001</remarks>
    // alternate name: BCDE_LIBRARY_TYPE_APPLICATION_DEVICE
    BcdLibraryDevice_ApplicationDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 1),
    /// <summary>
    /// Path to a boot environment application.
    /// </summary>
    /// <remarks>0x12000002</remarks>
    // alternate name: BCDE_LIBRARY_TYPE_APPLICATION_PATH
    BcdLibraryString_ApplicationPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 2),
    /// <summary>
    /// Display name of the boot environment application.
    /// </summary>
    /// <remarks>0x12000004</remarks>
    // alternate name: BCDE_LIBRARY_TYPE_APPLICATION_DESCRIPTION
    BcdLibraryString_Description = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 4),
    /// <summary>
    /// Preferred locale, in RFC 3066 format.
    /// </summary>
    /// <remarks>0x12000005</remarks>
    // alternate name: BCDE_LIBRARY_TYPE_APPLICATION_PREFERRED_LOCALE
    BcdLibraryString_PreferredLocale = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 5),
    /// <summary>
    /// List of BCD objects from which the current object should inherit elements.
    /// </summary>
    /// <remarks>0x14000006</remarks>
    // alternate name: BCDE_LIBRARY_TYPE_APPLICATION_INHERITED_OBJECTS
    BcdLibraryObjectList_InheritedObjects = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_OBJECTLIST, 6),
    /// <summary>
    /// Maximum physical address a boot environment application should recognize. All memory above this address is ignored.
    /// </summary>
    /// <remarks>0x15000007</remarks>
    BcdLibraryInteger_TruncatePhysicalMemory = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 7),
    /// <summary>
    /// List of boot environment applications to be executed if the associated application fails. The applications are executed in the order they appear in this list.
    /// </summary>
    /// <remarks>0x14000008</remarks>
    BcdLibraryObjectList_RecoverySequence = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_OBJECTLIST, 8),
    /// <summary>
    /// Indicates whether the recovery sequence executes automatically if the boot application fails. Otherwise, the recovery sequence only runs on demand.
    /// </summary>
    /// <remarks>0x16000009</remarks>
    BcdLibraryBoolean_AutoRecoveryEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 9),
    /// <summary>
    /// List of page frame numbers describing faulty memory in the system.
    /// </summary>
    /// <remarks>0x1700000A</remarks>
    BcdLibraryIntegerList_BadMemoryList = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGERLIST, 10),
    /// <summary>
    /// If TRUE, indicates that a boot application can use memory listed in the BcdLibraryIntegerList_BadMemoryList.
    /// </summary>
    /// <remarks>0x1600000B</remarks>
    BcdLibraryBoolean_AllowBadMemoryAccess = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 11),
    /// <summary>
    /// Indicates how the first megabyte of memory is to be used. The Integer property is one of the values from the BcdLibrary_FirstMegabytePolicy enumeration. (BCDE_POLICY_LIBRARY_TYPE_FIRST_MEGABYTE_POLICY)
    /// </summary>
    /// <remarks>0x1500000C</remarks>
    BcdLibraryInteger_FirstMegabytePolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 12),
    /// <summary>
    /// Relocates physical memory on certain AMD processors.
    /// This value is not used in Windows 8 or Windows Server 2012.
    /// </summary>
    /// <remarks>0x1500000D</remarks>
    BcdLibraryInteger_RelocatePhysicalMemory = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 13),
    /// <summary>
    /// Specifies a minimum physical address to use in the boot environment.
    /// </summary>
    /// <remarks>0x1500000E</remarks>
    BcdLibraryInteger_AvoidLowPhysicalMemory = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 14),
    /// <summary>
    /// Indicates whether traditional KSEG mappings are to be used.
    /// KSEG refers to the kernel segment address space in Windows NT-based systems, typically mapping physical memory into a fixed virtual address range for the kernel (e.g., KSEG0/KSEG1 in MIPS, or the equivalent region in x86/x64).
    /// Traditional KSEG mappings use a static, direct mapping of physical memory for kernel access, as opposed to dynamic or flexible mappings introduced in newer Windows versions.
    /// Enabling this option forces the kernel to use legacy, fixed mappings for physical memory, which may be required for compatibility with certain drivers or hardware.
    /// </summary>
    /// <remarks>0x1600000F</remarks>
    // alternate name: BCDE_LIBRARY_TYPE_TRADITIONAL_KSEG_MAPPINGS
    BcdLibraryBoolean_TraditionalKsegMappings = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 15),
    /// <summary>
    /// Indicates whether the boot debugger should be enabled.
    /// </summary>
    /// <remarks>0x16000010</remarks>
    BcdLibraryBoolean_DebuggerEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 16),
    /// <summary>
    /// Debugger type. The Integer property is one of the values from the BcdLibrary_DebuggerType enumeration.
    /// </summary>
    /// <remarks>0x15000011</remarks>
    BcdLibraryInteger_DebuggerType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 17),
    /// <summary>
    /// I/O port address for the serial debugger.
    /// </summary>
    /// <remarks>0x15000012</remarks>
    BcdLibraryInteger_SerialDebuggerPortAddress = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 18),
    /// <summary>
    /// Serial port number for serial debugging.
    /// If this value is not specified, the default is specified by the DBGP ACPI table settings.
    /// </summary>
    /// <remarks>0x15000013</remarks>
    BcdLibraryInteger_SerialDebuggerPort = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 19),
    /// <summary>
    /// Baud rate for serial debugging.
    /// </summary>
    /// <remarks>0x15000014</remarks>
    BcdLibraryInteger_SerialDebuggerBaudRate = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 20),
    /// <summary>
    /// Channel number for 1394 debugging.
    /// </summary>
    /// <remarks>0x15000015</remarks>
    BcdLibraryInteger_1394DebuggerChannel = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 21),
    /// <summary>
    /// The target name for the USB debugger. The target name is arbitrary but must match between the debugger and the debug target.
    /// </summary>
    /// <remarks>0x12000016</remarks>
    BcdLibraryString_UsbDebuggerTargetName = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 22),
    /// <summary>
    /// If TRUE, the debugger will ignore user mode exceptions and only stop for kernel mode exceptions.
    /// </summary>
    /// <remarks>0x16000017</remarks>
    BcdLibraryBoolean_DebuggerIgnoreUsermodeExceptions = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 23),
    /// <summary>
    /// Indicates the debugger start policy. The Integer property is one of the values from the BcdLibrary_DebuggerStartPolicy enumeration.
    /// </summary>
    /// <remarks>0x15000018</remarks>
    BcdLibraryInteger_DebuggerStartPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 24),
    /// <summary>
    /// Defines the PCI bus, device, and function numbers of the debugging device. For example, 1.5.0 describes the debugging device on bus 1, device 5, function 0.
    /// </summary>
    /// <remarks>0x12000019</remarks>
    BcdLibraryString_DebuggerBusParameters = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 25),
    /// <summary>
    /// Defines the host IP address for the network debugger.
    /// </summary>
    /// <remarks>0x1500001A</remarks>
    BcdLibraryInteger_DebuggerNetHostIP = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 26),
    /// <summary>
    /// Defines the network port for the network debugger.
    /// </summary>
    /// <remarks>0x1500001B</remarks>
    BcdLibraryInteger_DebuggerNetPort = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 27),
    /// <summary>
    /// Controls the use of DHCP by the network debugger. Setting this to false causes the OS to only use link-local addresses.
    /// This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x1600001C</remarks>
    BcdLibraryBoolean_DebuggerNetDhcp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 28),
    /// <summary>
    /// Holds the key used to encrypt the network debug connection.
    /// This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x1200001D</remarks>
    BcdLibraryString_DebuggerNetKey = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 29),
    /// <summary>
    /// Indicates whether the network debugger is connected through a virtual machine (VM).
    /// </summary>
    /// <remarks>0x1600001E</remarks>
    BcdLibraryBoolean_DebuggerNetVM = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 30),
    /// <summary>
    /// Defines the host IPv6 address for the network debugger.
    /// </summary>
    /// <remarks>0x1200001F</remarks>
    BcdLibraryString_DebuggerNetHostIpv6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 31),
    /// <summary>
    /// Indicates whether EMS redirection should be enabled.
    /// </summary>
    /// <remarks>0x16000020</remarks>
    BcdLibraryBoolean_EmsEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 32),
    /// <summary>
    /// Defines the target IPv4 address for the network debugger.
    /// </summary>
    /// <remarks>0x15000021 - BCDE_LIBRARY_TYPE_DEBUGGER_NET_TARGET_IP</remarks>
    BcdLibraryInteger_DebuggerNetTargetIP = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 33),
    /// <summary>
    /// COM port number for EMS redirection.
    /// </summary>
    /// <remarks>0x15000022</remarks>
    BcdLibraryInteger_EmsPort = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 34),
    /// <summary>
    /// Baud rate for EMS redirection.
    /// </summary>
    /// <remarks>0x15000023</remarks>
    BcdLibraryInteger_EmsBaudRate = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 35),
    /// <summary>
    /// Defines the gateway IPv4 address for the network debugger.
    /// </summary>
    /// <remarks>0x15000024 - BCDE_LIBRARY_TYPE_DEBUGGER_NET_GATEWAY_IP</remarks>
    BcdLibraryInteger_DebuggerNetGatewayIP = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 36),
    /// <summary>
    /// Enables JTAG break during boot debugging.
    /// </summary>
    /// <remarks>0x16000025 - BCDE_LIBRARY_TYPE_DEBUGGER_ENABLE_JTAG_BREAK</remarks>
    BcdLibraryBoolean_DebuggerEnableJtagBreak = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 37),
    /// <summary>
    /// String that is appended to the load options string passed to the kernel to be consumed by kernel-mode components.
    /// This is useful for communicating with kernel-mode components that are not BCD-aware.
    /// </summary>
    /// <remarks>0x12000030</remarks>
    BcdLibraryString_LoadOptionsString = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 48),
    /// <summary>
    /// Indicates whether an attempt should be made to start a non-BCD-aware boot application.
    /// </summary>
    /// <remarks>0x16000031</remarks>
    BcdLibraryBoolean_AttemptNonBcdStart = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 49),
    /// <summary>
    /// Indicates whether the advanced options boot menu (F8) is displayed.
    /// </summary>
    /// <remarks>0x16000040</remarks>
    BcdLibraryBoolean_DisplayAdvancedOptions = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 64),
    /// <summary>
    /// Indicates whether the boot options editor is enabled.
    /// </summary>
    /// <remarks>0x16000041</remarks>
    BcdLibraryBoolean_DisplayOptionsEdit = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 65),
    /// <summary>
    /// Represents a reference to the address of the FVE (Full Volume Encryption) Key Ring as an integer.
    /// </summary>
    /// <remarks>0x15000042</remarks>
    BcdLibraryInteger_FVEKeyRingAddress = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 66),
    /// <summary>
    /// Allows a device override for the bootstat.dat log in the boot manager and winload.exe.
    /// </summary>
    /// <remarks>0x11000043</remarks>
    BcdLibraryDevice_BsdLogDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 67),
    /// <summary>
    /// Allows a path override for the bootstat.dat log file in the boot manager and winload.exe.
    /// </summary>
    /// <remarks>0x12000044</remarks>
    BcdLibraryString_BsdLogPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 68),
    /// <summary>
    /// Indicates whether graphics mode is disabled and boot applications must use text mode display.
    /// </summary>
    /// <remarks>0x16000045</remarks>
    BcdLibraryBoolean_BsdPreserveLog = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 69),
    /// <summary>
    /// Indicates whether graphics mode is disabled, requiring boot applications to use text mode display.
    /// </summary>
    /// <remarks>0x16000046 - BCDE_LIBRARY_TYPE_GRAPHICS_MODE_DISABLED</remarks>
    BcdLibraryBoolean_GraphicsModeDisabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 70),
    /// <summary>
    /// Indicates the access policy for PCI configuration space.
    /// </summary>
    /// <remarks>0x15000047</remarks>
    BcdLibraryInteger_ConfigAccessPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 71),
    /// <summary>
    /// Disables integrity checks.
    /// Cannot be set when secure boot is enabled.
    /// This value is ignored by Windows 7 and Windows 8.
    /// </summary>
    /// <remarks>0x16000048</remarks>
    BcdLibraryBoolean_DisableIntegrityChecks = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 72),
    /// <summary>
    /// Indicates whether the test code signing certificate is supported.
    /// </summary>
    /// <remarks>0x16000049</remarks>
    BcdLibraryBoolean_AllowPrereleaseSignatures = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 73),
    /// <summary>
    /// Overrides the default location of the boot fonts.
    /// </summary>
    /// <remarks>0x1200004A - BCDE_LIBRARY_TYPE_FONT_PATH</remarks>
    BcdLibraryString_FontPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 74),
    /// <summary>
    /// Specifies the System Integrity Policy (SIP) version.
    /// </summary>
    /// <remarks>0x1500004B</remarks>
    BcdLibraryInteger_SiPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 75),
    /// <summary>
    /// This value (if present) should not be modified.
    /// </summary>
    /// <remarks>0x1500004C</remarks>
    BcdLibraryInteger_FveBandId = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 76),
    /// <summary>
    /// Specifies that legacy BIOS systems should use INT 16h Function 10h for console input instead of INT 16h Function 0h.
    /// </summary>
    /// <remarks>0x16000050</remarks>
    BcdLibraryBoolean_ConsoleExtendedInput = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 80),
    /// <summary>
    /// Specifies the initial device for console input.
    /// </summary>
    /// <remarks>0x15000051</remarks>
    BcdLibraryInteger_InitialConsoleInput = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 81),
    /// <summary>
    /// Forces a specific graphics resolution at boot.
    /// Possible values include GraphicsResolution1024x768 (0), GraphicsResolution800x600 (1), and GraphicsResolution1024x600 (2).
    /// </summary>
    /// <remarks>0x15000052</remarks>
    BcdLibraryInteger_GraphicsResolution = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 82),
    /// <summary>
    /// If enabled, specifies that boot error screens are not shown when OS launch errors occur, and the system is reset rather than exiting directly back to the firmware.
    /// </summary>
    /// <remarks>0x16000053</remarks>
    BcdLibraryBoolean_RestartOnFailure = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 83),
    /// <summary>
    /// Forces highest available graphics resolution at boot.
    /// This value can only be used on UEFI systems.
    /// This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x16000054</remarks>
    BcdLibraryBoolean_GraphicsForceHighestMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 84),
    /// <summary>
    /// Specifies the HTTP Boot network client stack selection policy (HttppMakeRequest).
    /// The Integer property is one of the values from the BcdLibrary_HttpClientPolicy enumeration.
    /// </summary>
    /// <remarks>0x15000054</remarks>
    BcdLibraryInteger_HttpClientPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 84),
    /// <summary>
    /// Internal Boot UX integer element ignored by BitLocker enhanced BCD validation (fveapi.dll).
    /// </summary>
    /// <remarks>0x15000055</remarks>
    BcdLibraryInteger_BootUxSetting55 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 85),
    /// <summary>
    /// Internal Boot UX integer element ignored by BitLocker enhanced BCD validation (fveapi.dll).
    /// </summary>
    /// <remarks>0x15000056</remarks>
    BcdLibraryInteger_BootUxSetting56 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 86),
    /// <summary>
    /// Internal Boot UX integer element ignored by BitLocker enhanced BCD validation (fveapi.dll).
    /// </summary>
    /// <remarks>0x15000057</remarks>
    BcdLibraryInteger_BootUxSetting57 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 87),
    /// <summary>
    /// Internal Boot UX integer element ignored by BitLocker enhanced BCD validation (fveapi.dll).
    /// </summary>
    /// <remarks>0x15000058</remarks>
    BcdLibraryInteger_BootUxSetting58 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 88),
    /// <summary>
    /// Internal Boot UX integer element ignored by BitLocker enhanced BCD validation (fveapi.dll).
    /// </summary>
    /// <remarks>0x15000059</remarks>
    BcdLibraryInteger_BootUxSetting59 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 89),
    /// <summary>
    /// This setting is used to differentiate between the Windows 7 and Windows 8 implementations of UEFI.
    /// Do not modify this setting.
    /// If this setting is removed from a Windows 8 installation, it will not boot.
    /// If this setting is added to a Windows 7 installation, it will not boot.
    /// </summary>
    /// <remarks>0x16000060</remarks>
    BcdLibraryBoolean_IsolatedExecutionContext = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 96),
    /// <summary>
    /// Forces firmware Block I/O operations above 4GB to use a low-memory bounce buffer (BlpDeviceInitialize -> BlPlatformFlags bit 0x16 / BlockIopFirmwareOperation).
    /// </summary>
    /// <remarks>0x16000064</remarks>
    BcdLibraryBoolean_BlockIoForceBounceBuffer = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 100),
    /// <summary>
    /// This setting disables the progress bar and default Windows logo. If a custom text string has been defined, it is also disabled by this setting.
    /// The Integer property is one of the values from the BcdLibrary_UxDisplayMessageType enumeration.
    /// </summary>
    /// <remarks>0x15000065</remarks>
    BcdLibraryInteger_BootUxDisplayMessage = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 101),
    /// <summary>
    /// This setting allows setting an integer representing a custom message that will be shown during the boot user experience (Boot UX).
    /// </summary>
    /// <remarks>0x15000066</remarks>
    BcdLibraryInteger_BootUxDisplayMessageOverride = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 102),
    /// <summary>
    /// This setting disables the boot logo.
    /// </summary>
    /// <remarks>0x16000067</remarks>
    BcdLibraryBoolean_BootUxLogoDisable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 103),
    /// <summary>
    /// This setting disables the boot status text.
    /// </summary>
    /// <remarks>0x16000068</remarks>
    BcdLibraryBoolean_BootUxTextDisable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 104),
    /// <summary>
    /// This setting disables the boot progress bar.
    /// </summary>
    /// <remarks>0x16000069</remarks>
    BcdLibraryBoolean_BootUxProgressDisable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 105),
    /// <summary>
    /// This setting disables the boot transition fading.
    /// </summary>
    /// <remarks>0x1600006A</remarks>
    BcdLibraryBoolean_BootUxFadeDisable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 106),
    /// <summary>
    /// Enables pool reservation debugging for the Boot UX (User Experience) subsystem.
    /// </summary>
    /// <remarks>0x1600006B</remarks>
    BcdLibraryBoolean_BootUxReservePoolDebug = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 107),
    /// <summary>
    /// Disables the Boot UX (User Experience) animation subsystem.
    /// </summary>
    /// <remarks>0x1600006C</remarks>
    BcdLibraryBoolean_BootUxDisable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 108),
    /// <summary>
    /// Specifies the number of frames used for the Boot UX fade animation.
    /// </summary>
    /// <remarks>0x1500006D</remarks>
    BcdLibraryInteger_BootUxFadeFrames = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 109),
    /// <summary>
    /// Enables dumping of Boot UX performance statistics.
    /// </summary>
    /// <remarks>0x1600006E</remarks>
    BcdLibraryBoolean_BootUxDumpStats = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 110),
    /// <summary>
    /// Enables display of Boot UX performance statistics on screen.
    /// </summary>
    /// <remarks>0x1600006F</remarks>
    BcdLibraryBoolean_BootUxShowStats = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 111),
    /// <summary>
    /// Indicates whether the system is configured as a multi-boot system.
    /// </summary>
    /// <remarks>0x16000071</remarks>
    BcdLibraryBoolean_MultiBootSystem = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 113),
    /// <summary>
    /// Disables keyboard input during the boot process.
    /// </summary>
    /// <remarks>0x16000072</remarks>
    BcdLibraryBoolean_ForceNoKeyboard = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 114),
    /// <summary>
    /// Remaps the Windows keyboard key from the standard scan code to the extended scan code.
    /// </summary>
    /// <remarks>0x15000073</remarks>
    BcdLibraryInteger_AliasWindowsKey = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 115),
    /// <summary>
    /// Disables the 1-minute timer that triggers shutdown on boot error screens, and the F8 menu, on UEFI systems.
    /// </summary>
    /// <remarks>0x16000074</remarks>
    BcdLibraryBoolean_BootShutdownDisabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 116),
    /// <summary>
    /// Represents the performance counter frequency, in hertz.
    /// </summary>
    /// <remarks>0x15000075</remarks>
    BcdLibraryInteger_PerformanceFrequency = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 117),
    /// <summary>
    /// This setting is used to configure Secure Boot policies at a low level.
    /// </summary>
    /// <remarks>0x15000076. The Windows 11 24H2 bcdsrv.dll type library instead
    /// reports 0x18000076 (binary); the native value is not resolved by its callers.</remarks>
    BcdLibraryInteger_SecurebootRawPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 118),
    /// <summary>
    /// Indicates whether or not an in-memory BCD setting passed between boot apps will trigger BitLocker recovery.
    /// This value should not be modified as it could trigger a BitLocker recovery action.
    /// </summary>
    /// <remarks>0x17000077</remarks>
    BcdLibraryIntegerList_AllowedInMemorySettings = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGERLIST, 119),
    /// <summary>
    /// Sets Boot Graphics / Boot UX internal flag bit 0xE (FwpConfigureBcdOptions -> BgInternal+0x70).
    /// </summary>
    /// <remarks>0x16000078</remarks>
    BcdLibraryBoolean_BootUxGraphicsFlag = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 120),
    /// <summary>
    /// Specifies the duration in milliseconds for the Boot UX bitmap transition effect.
    /// </summary>
    /// <remarks>0x15000079</remarks>
    BcdLibraryInteger_BootUxBitmapTransitionTime = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 121),
    /// <summary>
    /// Indicates whether two boot images are used during the Boot UX transition animation.
    /// </summary>
    /// <remarks>0x1600007A</remarks>
    BcdLibraryBoolean_TwoBootImages = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 122),
    /// <summary>
    /// Force the use of FIPS cryptography checks on boot applications.
    /// The Windows 11 24H2 bcdsrv.dll type library also reports the documented
    /// value 0x16000079; that metadata is not proof of the native boot-element value.
    /// </summary>
    /// <remarks>0x1600007B</remarks>
    BcdLibraryBoolean_ForceFipsCrypto = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 123),
    /// <summary>
    /// Internal library integer element ignored by BitLocker enhanced BCD validation (fveapi.dll).
    /// </summary>
    /// <remarks>0x1500007B</remarks>
    BcdLibraryInteger_FveIgnored7B = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 123),
    /// <summary>
    /// Specifies the Boot UX mode for displaying boot errors.
    /// </summary>
    /// <remarks>0x1500007D</remarks>
    BcdLibraryInteger_BootErrorUx = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 125),
    /// <summary>
    /// Allows flight-signed (canary) binaries to be loaded during boot.
    /// </summary>
    /// <remarks>0x1600007E</remarks>
    BcdLibraryBoolean_AllowFlightSignatures = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 126),
    /// <summary>
    /// Specifies the format of the boot measurement log for security auditing.
    /// </summary>
    /// <remarks>0x1500007F</remarks>
    BcdLibraryInteger_BootMeasurementLogFormat = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 127),
    /// <summary>
    /// Specifies the display rotation angle (in degrees) to apply during boot.
    /// </summary>
    /// <remarks>0x15000080</remarks>
    BcdLibraryInteger_DisplayRotation = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 128),
    /// <summary>
    /// Specifies the level of logging for boot measurement.
    /// </summary>
    /// <remarks>0x15000081</remarks>
    BcdLibraryInteger_LogControl = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 129),
    /// <summary>
    /// Disables BCD (Boot Configuration Data) synchronization with UEFI firmware during boot.
    /// </summary>
    /// <remarks>0x16000082</remarks>
    BcdLibraryBoolean_NoFirmwareSync = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 130),
    /// <summary>
    /// Specifies the associated OS device unlocked via BitLocker for Trusted WIM Boot / WinRE (BmpLaunchBootEntry).
    /// </summary>
    /// <remarks>0x11000083</remarks>
    BcdLibraryDevice_TrustedWimBootOsDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 131),
    /// <summary>
    /// Specifies the Windows system device used for boot.
    /// </summary>
    /// <remarks>0x11000084</remarks>
    BcdLibraryDevice_WindowsSystemDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 132),
    /// <summary>
    /// Enables the Unified Write Filter (UWF) boot device filter (UWFBOOT_FILTER::deviceOpenRoutine).
    /// </summary>
    /// <remarks>0x16000085</remarks>
    BcdLibraryBoolean_UwfBootFilterEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 133),
    /// <summary>
    /// Specifies the Intel TXT / DRTM MLE launch policy (1 = enabled; TxtMleLoadCallback / HbPrepareTcbLaunch / BlVsmpBcdSettings).
    /// </summary>
    /// <remarks>0x15000086</remarks>
    BcdLibraryInteger_TxtMleLaunchPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 134),
    /// <summary>
    /// Enables the NumLock key during boot.
    /// </summary>
    /// <remarks>0x16000087</remarks>
    BcdLibraryBoolean_NumLockOn = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 135),
    /// <summary>
    /// Additional Code Integrity (CI) policies to be applied during boot.
    /// </summary>
    /// <remarks>0x12000088</remarks>
    BcdLibraryString_AdditionalCiPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 136),
    /// <summary>
    /// Enabling the 5-Level Paging feature. 0 = Default, 1 = OptOut, 2 = OptIn.
    /// </summary>
    /// <remarks>0x15000088</remarks>
    BcdLibraryInteger_LinearAddress57 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 136),
    /// <summary>
    /// Disables IPMI initialization in the boot library (BlIpmiInitialize).
    /// </summary>
    /// <remarks>0x1600008A</remarks>
    BcdLibraryBoolean_DisableIpmi = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 138),
    /// <summary>
    /// Specifies the Microsoft Pluton security processor disable policy (1 = treat Pluton as absent; BlpIsPlutonPresent).
    /// </summary>
    /// <remarks>0x1500008C</remarks>
    BcdLibraryInteger_PlutonDisablePolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 140),
    /// <summary>
    /// Prefers UEFI GOP Blt over direct framebuffer access (DsppInitialize -> ConsolePreferEfiGopBltOverFrameBuffer; BmpGetSelectedBootEntry).
    /// </summary>
    /// <remarks>0x1600008D</remarks>
    BcdLibraryBoolean_ConsolePreferEfiGopBltOverFrameBuffer = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 141),
    /// <summary>
    /// Specifies the boot library heap validation interval count.
    /// </summary>
    /// <remarks>0x1500008E - BCDE_LIBRARY_TYPE_HEAP_VALIDATE_COUNT</remarks>
    BcdLibraryInteger_HeapValidateCount = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 142),
    /// <summary>
    /// Specifies the Overlay / CimFS boot mode flag (IsOverlayBootInternal).
    /// </summary>
    /// <remarks>0x15000090</remarks>
    BcdLibraryInteger_OverlayBootMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 144),
    /// <summary>
    /// Enables Microsoft Pluton detection on Pluton development platforms (non-zero = opt-in; BlpIsPlutonPresent).
    /// </summary>
    /// <remarks>0x15000091</remarks>
    BcdLibraryInteger_PlutonDevPlatformEnable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 145),
    /// <summary>
    /// Internal BitLocker (BDE) debug flag ignored by BitLocker enhanced BCD validation (fveapi.dll).
    /// </summary>
    /// <remarks>0x16BDEDEB</remarks>
    BcdLibraryBoolean_FveBdeDebug = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_LIBRARY, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 0xBDEDEB),
} BcdLibraryElementTypes;

typedef enum _BcdTemplateElementTypes
{
    /// <summary>
    /// Specifies the device type for the setup boot template.
    /// </summary>
    /// <remarks>0x45000001</remarks>
    BcdSetupInteger_DeviceType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 1),
    /// <summary>
    /// Specifies the relative path to the boot application for the setup template.
    /// </summary>
    /// <remarks>0x42000002</remarks>
    BcdSetupString_ApplicationRelativePath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 2),
    /// <summary>
    /// Specifies the relative path to the RAM disk device for the setup template.
    /// </summary>
    /// <remarks>0x42000003</remarks>
    BcdSetupString_RamdiskDeviceRelativePath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 3),
    /// <summary>
    /// Indicates whether to omit OS loader elements when copying objects to the setup template.
    /// </summary>
    /// <remarks>0x46000004</remarks>
    BcdSetupBoolean_OmitOsLoaderElements = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 4),
    /// <summary>
    /// Specifies pairs of (ElementType, ResourceMessageId) integers formatted via FormatMessageW to populate localized string elements (bcdboot.exe::BfspSetObjectStringElements).
    /// </summary>
    /// <remarks>0x47000005</remarks>
    BcdSetupIntegerList_LocalizedStringElements = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_INTEGERLIST, 5),
    /// <summary>
    /// Specifies the list of element types to migrate from the setup template.
    /// </summary>
    /// <remarks>0x47000006</remarks>
    BcdSetupIntegerList_ElementsToMigrateList = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_INTEGERLIST, 6),
    /// <summary>
    /// Indicates whether all elements should be migrated from the setup template (BcdCopyObjectEx).
    /// </summary>
    /// <remarks>0x46000007 - BCDE_TEMPLATE_TYPE_MIGRATE_ALL_ELEMENTS</remarks>
    BcdSetupBoolean_MigrateAllElements = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 7),
    /// <summary>
    /// Indicates whether parent device elements should be populated when setting object devices (bcdboot.exe::BfspSetObjectDeviceAndPath).
    /// </summary>
    /// <remarks>0x46000008</remarks>
    BcdSetupBoolean_SetParentDevices = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 8),
    /// <summary>
    /// Indicates whether the setup template targets the recovery operating system.
    /// </summary>
    /// <remarks>0x46000010</remarks>
    BcdSetupBoolean_RecoveryOs = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_SETUPTEMPLATE, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 16),
} BcdTemplateElementTypes;

/**
 * Specifies the no-execute page protection policies.
 */
typedef enum _BcdOSLoader_NxPolicy
{
    /**
     * The no-execute page protection is off by default.
     */
    NxPolicyOptIn = 0,
    /**
     * The no-execute page protection is on by default.
     */
    NxPolicyOptOut = 1,
    /**
     * The no-execute page protection is always off.
     */
    NxPolicyAlwaysOff = 2,
    /**
     * The no-execute page protection is always on.
     */
    NxPolicyAlwaysOn = 3
} BcdOSLoader_NxPolicy;

/**
 * Specifies the Physical Address Extension (PAE) policies.
 */
typedef enum _BcdOSLoader_PAEPolicy
{
    /**
     * Enable PAE if hot-pluggable memory is defined above 4GB.
     */
    PaePolicyDefault = 0,
    /**
     * PAE is enabled.
     */
    PaePolicyForceEnable = 1,
    /**
     * PAE is disabled.
     */
    PaePolicyForceDisable = 2
} BcdOSLoader_PAEPolicy;

/**
 * Specifies the boot status policies.
 */
typedef enum _BcdOSLoader_BootStatusPolicy
{
    /**
     * Display all boot failures.
     */
    BootStatusPolicyDisplayAllFailures = 0,
    /**
     * Ignore all boot failures.
     */
    BootStatusPolicyIgnoreAllFailures = 1,
    /**
     * Ignore all shutdown failures.
     */
    BootStatusPolicyIgnoreShutdownFailures = 2,
    /**
     * Ignore all boot failures.
     */
    BootStatusPolicyIgnoreBootFailures = 3,
    /**
     * Ignore checkpoint failures.
     */
    BootStatusPolicyIgnoreCheckpointFailures = 4,
    /**
     * Display shutdown failures.
     */
    BootStatusPolicyDisplayShutdownFailures = 5,
    /**
     * Display boot failures.
     */
    BootStatusPolicyDisplayBootFailures = 6,
    /**
     * Display checkpoint failures.
     */
    BootStatusPolicyDisplayCheckpointFailures = 7,
    /**
     * Always display startup failures.
     */
    BootStatusPolicyAlwaysDisplayStartupFailures = 8
} BcdOSLoaderBootStatusPolicy;

typedef enum _BcdOSLoader_X2ApicPolicy
{
    X2ApicPolicyDefault = 0,
    X2ApicPolicyDisable = 1,
    X2ApicPolicyEnable = 2
} BcdOSLoader_X2ApicPolicy;

typedef enum _BcdOSLoader_MsiPolicy
{
    MsiPolicyDefault = 0,
    MsiPolicyForceDisable = 1
} BcdOSLoader_MsiPolicy;

typedef enum _BcdOSLoader_PciExpressPolicy
{
    PciExpressPolicyDefault = 0,
    PciExpressPolicyForceDisable = 1
} BcdOSLoader_PciExpressPolicy;

typedef enum _BcdOSLoader_TscSyncPolicy
{
    TscSyncPolicyDefault = 0,
    TscSyncPolicyLegacy = 1,
    TscSyncPolicyEnhanced = 2
} BcdOSLoader_TscSyncPolicy;

typedef enum _BcdOSLoader_DriverLoadFailurePolicy
{
    DriverLoadFailurePolicyFatal = 0,
    DriverLoadFailurePolicyUseErrorControl = 1
} BcdOSLoader_DriverLoadFailurePolicy;

typedef enum _BcdOSLoader_BootMenuPolicy
{
    BootMenuPolicyLegacy = 0,
    BootMenuPolicyStandard = 1
} BcdOSLoader_BootMenuPolicy;

typedef enum _BcdOSLoader_HypervisorLaunchType
{
    HypervisorLaunchOff = 0,
    HypervisorLaunchAuto = 1,
    HypervisorLaunchOn = 2
} BcdOSLoader_HypervisorLaunchType;

typedef enum _BcdOSLoader_HypervisorDebuggerType
{
    HypervisorDebuggerSerial = 0,
    HypervisorDebugger1394 = 1,
    HypervisorDebuggerNone = 2,
    HypervisorDebuggerNet = 3
} BcdOSLoader_HypervisorDebuggerType;

typedef enum _BcdOSLoader_TpmBootEntropyPolicy
{
    TpmBootEntropyPolicyDefault = 0,
    TpmBootEntropyPolicyForceDisable = 1,
    TpmBootEntropyPolicyForceEnable = 2
} BcdOSLoader_TpmBootEntropyPolicy;

typedef enum _BcdOSLoader_HypervisorIommuPolicy
{
    HypervisorIommuPolicyDefault = 0,
    HypervisorIommuPolicyEnable = 1,
    HypervisorIommuPolicyDisable = 2
} BcdOSLoader_HypervisorIommuPolicy;

typedef enum _BcdOSLoader_HypervisorMsrFilterPolicy
{
    HypervisorMsrFilterPolicyDisable = 0,
    HypervisorMsrFilterPolicyEnable = 1
} BcdOSLoader_HypervisorMsrFilterPolicy;

typedef enum _BcdOSLoader_HypervisorMmioNxPolicy
{
    HypervisorMmioNxPolicyDisable = 0,
    HypervisorMmioNxPolicyEnable = 1
} BcdOSLoader_HypervisorMmioNxPolicy;

typedef enum _BcdOSLoader_HypervisorSchedulerType
{
    HypervisorSchedulerTypeClassic = 0,
    HypervisorSchedulerTypeCore = 1,
    HypervisorSchedulerTypeRoot = 2
} BcdOSLoader_HypervisorSchedulerType;

typedef enum _BcdOSLoader_HypervisorPerfmon
{
    HypervisorPerfmonSystem = 0,
    HypervisorPerfmonHypervisor = 1
} BcdOSLoader_HypervisorPerfmon;

typedef enum _BcdOSLoader_KernelDebuggerType
{
    KernelDebuggerSerial = 0,
    KernelDebugger1394 = 1,
    KernelDebuggerUsb = 2,
    KernelDebuggerNet = 3
} BcdOSLoader_KernelDebuggerType;

typedef enum _BcdOSLoader_SecureKernelDebuggerType
{
    SecureKernelDebuggerSerial = 0,
    SecureKernelDebuggerNet = 3
} BcdOSLoader_SecureKernelDebuggerType;

typedef enum _BcdOSLoader_VsmLaunchType
{
    VsmLaunchOff = 0,
    VsmLaunchAuto = 1
} BcdOSLoader_VsmLaunchType;

typedef enum _BcdOSLoader_HypervisorEnforcedCodeIntegrity
{
    HypervisorEnforcedCodeIntegrityDisable = 0,
    HypervisorEnforcedCodeIntegrityEnable = 1,
    HypervisorEnforcedCodeIntegrityStrict = 2
} BcdOSLoader_HypervisorEnforcedCodeIntegrity;

// BcdOSLoaderElementTypes based on geoffchappell: https://www.geoffchappell.com/notes/windows/boot/bcd/elements.htm (dmex)
typedef enum _BcdOSLoaderElementTypes
{
    /// <summary>
    /// The device on which the operating system resides.
    /// </summary>
    /// <remarks>0x21000001</remarks>
    BcdOSLoaderDevice_OSDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 1),
    /// <summary>
    /// The file path to the operating system (%SystemRoot% minus the volume).
    /// </summary>
    /// <remarks>0x22000002</remarks>
    BcdOSLoaderString_SystemRoot = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 2),
    /// <summary>
    /// The resume application associated with the operating system.
    /// </summary>
    /// <remarks>0x23000003</remarks>
    BcdOSLoaderObject_AssociatedResumeObject = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_OBJECT, 3),
    /// <summary>
    /// Indicates whether the OS loader should stamp disks during the boot process.
    /// The OS loader writes a stamp or marker to disk(s) during boot for identifying boot disks, tracking boot status,
    /// or supporting features like BitLocker or recovery. The marker helps the boot environment recognize which disk
    /// was used to boot, and used for diagnostics or recovery.
    /// </summary>
    /// <remarks>0x26000004</remarks>
    BcdOSLoaderBoolean_StampDisks = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 4),
    /// <summary>
    /// Indicates whether the operating system loader should determine the kernel and HAL to load based on the platform features.
    /// </summary>
    /// <remarks>0x26000010</remarks>
    BcdOSLoaderBoolean_DetectKernelAndHal = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 16),
    /// <summary>
    /// The kernel to be loaded by the operating system loader. This value overrides the default kernel.
    /// </summary>
    /// <remarks>0x22000011</remarks>
    BcdOSLoaderString_KernelPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 17),
    /// <summary>
    /// The HAL to be loaded by the operating system loader. This value overrides the default HAL.
    /// </summary>
    /// <remarks>0x22000012</remarks>
    BcdOSLoaderString_HalPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 18),
    /// <summary>
    /// The transport DLL to be loaded by the operating system loader. This value overrides the default Kdcom.dll.
    /// </summary>
    /// <remarks>0x22000013</remarks>
    BcdOSLoaderString_DbgTransportPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 19),
    /// <summary>
    /// The no-execute page protection policy. The Integer property is one of the values from the BcdOSLoader_NxPolicy enumeration.
    /// </summary>
    /// <remarks>0x25000020</remarks>
    BcdOSLoaderInteger_NxPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 32),
    /// <summary>
    /// The Physical Address Extension (PAE) policy. The Integer property is one of the values from the BcdOSLoader_PAEPolicy enumeration.
    /// </summary>
    /// <remarks>0x25000021</remarks>
    BcdOSLoaderInteger_PAEPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 33),
    /// <summary>
    /// Indicates that the system should be started in Windows Preinstallation Environment (Windows PE) mode.
    /// </summary>
    /// <remarks>0x26000022</remarks>
    BcdOSLoaderBoolean_WinPEMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 34),
    /// <summary>
    /// Indicates that the system should not automatically reboot when it crashes.
    /// </summary>
    /// <remarks>0x26000024</remarks>
    BcdOSLoaderBoolean_DisableCrashAutoReboot = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 36),
    /// <summary>
    /// Indicates that the system should use the last-known good settings.
    /// </summary>
    /// <remarks>0x26000025</remarks>
    BcdOSLoaderBoolean_UseLastGoodSettings = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 37),
    /// <summary>
    /// Indicates that the system should disable code integrity checks during boot.
    /// </summary>
    /// <remarks>0x26000026</remarks>
    BcdOSLoaderBoolean_DisableCodeIntegrityChecks = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 38),
    /// <summary>
    /// Indicates whether the test code signing certificate is supported.
    /// </summary>
    /// <remarks>0x26000027</remarks>
    BcdOSLoaderBoolean_AllowPrereleaseSignatures = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 39),
    /// <summary>
    /// Legacy BIOS/PCAT Secure Boot enabled state/override (winload.exe::SbIsEnabled2).
    /// </summary>
    /// <remarks>0x26000029</remarks>
    BcdOSLoaderBoolean_SecureBootEnabledLegacy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 41),
    /// <summary>
    /// Indicates whether the system should utilize the first 4GB of physical memory.
    /// This option requires 5GB of physical memory, and on x86 systems it requires PAE to be enabled.
    /// </summary>
    /// <remarks>0x26000030</remarks>
    BcdOSLoaderBoolean_NoLowMemory = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 48),
    /// <summary>
    /// The amount of memory the system should ignore.
    /// </summary>
    /// <remarks>0x25000031</remarks>
    BcdOSLoaderInteger_RemoveMemory = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 49),
    /// <summary>
    /// The amount of memory that should be utilized by the process address space, in bytes.
    /// This value should be between 2GB and 3GB.
    /// Increasing this value from the default 2GB decreases the amount of virtual address space available to the system and device drivers.
    /// </summary>
    /// <remarks>0x25000032</remarks>
    BcdOSLoaderInteger_IncreaseUserVa = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 50),
    /// <summary>
    /// The amount of memory that should be reserved for performance data.
    /// </summary>
    /// <remarks>0x25000033 - BCDE_OSLOADER_TYPE_PERFORMANCE_DATA_MEMORY</remarks>
    BcdOSLoaderInteger_PerformaceDataMemory = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 51),
    /// <summary>
    /// Disables access-bit replacement (/NOACCESSBITREPLACEMENT in ArcConvertOptionToSubString).
    /// </summary>
    /// <remarks>0x26000034</remarks>
    BcdOSLoaderBoolean_NoAccessBitReplacement = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 52),
    /// <summary>
    /// Indicates whether the system should use the standard VGA display driver instead of a high-performance display driver.
    /// </summary>
    /// <remarks>0x26000040</remarks>
    BcdOSLoaderBoolean_UseVgaDriver = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 64),
    /// <summary>
    /// Indicates whether the system should initialize the VGA driver responsible for displaying simple graphics during the boot process.
    /// If not, there is no display is presented during the boot process.
    /// </summary>
    /// <remarks>0x26000041</remarks>
    BcdOSLoaderBoolean_DisableBootDisplay = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 65),
    /// <summary>
    /// Indicates whether the VGA driver should avoid VESA BIOS calls.
    /// Note This value is ignored by Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x26000042</remarks>
    BcdOSLoaderBoolean_DisableVesaBios = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 66),
    /// <summary>
    /// Disables the use of VGA modes in the OS.
    /// </summary>
    /// <remarks>0x26000043</remarks>
    BcdOSLoaderBoolean_DisableVgaMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 67),
    /// <summary>
    /// Indicates that cluster-mode APIC addressing should be utilized, and the value is the maximum number of processors per cluster.
    /// </summary>
    /// <remarks>0x25000050</remarks>
    BcdOSLoaderInteger_ClusterModeAddressing = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 80),
    /// <summary>
    /// Indicates whether to enable physical-destination mode for all APIC messages.
    /// </summary>
    /// <remarks>0x26000051</remarks>
    BcdOSLoaderBoolean_UsePhysicalDestination = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 81),
    /// <summary>
    /// The maximum number of APIC clusters that should be used by cluster-mode addressing.
    /// </summary>
    /// <remarks>0x25000052</remarks>
    BcdOSLoaderInteger_RestrictApicCluster = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 82),
    /// <summary>
    /// Represents the OS Loader Type EV Store string element for the BCD (Boot Configuration Data) OS Loader.
    /// The "EV Store" refers to the Event Log Store, which is a boot-time log or storage area used by Windows
    /// typically used in scenarios involving secure boot, measured boot, or advanced diagnostics to record
    /// boot-related events, diagnostics, or measurements for security, reliability, or troubleshooting.
    /// </summary>
    /// <remarks>0x22000053</remarks>
    BcdOSLoaderString_OSLoaderTypeEVStore = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 83),
    /// <summary>
    /// Used to force legacy APIC mode, even if the processors and chipset support extended APIC mode.
    /// </summary>
    /// <remarks>0x26000054</remarks>
    BcdOSLoaderBoolean_UseLegacyApicMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 84),
    /// <summary>
    /// Enables the use of extended APIC mode, if supported.
    /// Zero (0) indicates default behavior, one (1) indicates that extended APIC mode is disabled, and two (2) indicates that extended APIC mode is enabled.
    /// The system defaults to using extended APIC mode if available.
    /// </summary>
    /// <remarks>0x25000055</remarks>
    BcdOSLoaderInteger_X2ApicPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 85),
    /// <summary>
    /// Indicates whether the operating system should initialize or start non-boot processors.
    /// </summary>
    /// <remarks>0x26000060</remarks>
    BcdOSLoaderBoolean_UseBootProcessorOnly = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 96),
    /// <summary>
    /// The maximum number of processors that can be utilized by the system; all other processors are ignored.
    /// </summary>
    /// <remarks>0x25000061</remarks>
    BcdOSLoaderInteger_NumberOfProcessors = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 97),
    /// <summary>
    /// Indicates whether the system should use the maximum number of processors.
    /// </summary>
    /// <remarks>0x26000062</remarks>
    BcdOSLoaderBoolean_ForceMaximumProcessors = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 98),
    /// <summary>
    /// Indicates whether processor specific configuration flags are to be used.
    /// </summary>
    /// <remarks>0x25000063</remarks>
    BcdOSLoaderBoolean_ProcessorConfigurationFlags = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 99),
    /// <summary>
    /// Maximizes the number of groups created when assigning nodes to processor groups.
    /// </summary>
    /// <remarks>0x26000064</remarks>
    BcdOSLoaderBoolean_MaximizeGroupsCreated = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 100),
    /// <summary>
    /// This setting makes drivers group aware and can be used to determine improper group usage.
    /// </summary>
    /// <remarks>0x26000065</remarks>
    BcdOSLoaderBoolean_ForceGroupAwareness = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 101),
    /// <summary>
    /// Specifies the size of all processor groups. Must be set to a power of 2.
    /// </summary>
    /// <remarks>0x25000066</remarks>
    BcdOSLoaderInteger_GroupSize = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 102),
    /// <summary>
    /// Indicates whether the system should use I/O and IRQ resources created by the system firmware instead of using dynamically configured resources.
    /// </summary>
    /// <remarks>0x26000070</remarks>
    BcdOSLoaderInteger_UseFirmwarePciSettings = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 112),
    /// <summary>
    /// The PCI Message Signaled Interrupt (MSI) policy. Zero (0) indicates default, and one (1) indicates that MSI interrupts are forcefully disabled.
    /// </summary>
    /// <remarks>0x25000071</remarks>
    BcdOSLoaderInteger_MsiPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 113),
    /// <summary>
    /// Zero (0) indicates default, and one (1) indicates that PCI Express is forcefully disabled.
    /// </summary>
    /// <remarks>0x25000072</remarks>
    BcdOSLoaderInteger_PciExpressPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 114),
    /// <summary>
    /// The Integer property is one of the values from the BcdLibrary_SafeBoot enumeration.
    /// </summary>
    /// <remarks>0x25000080</remarks>
    BcdOSLoaderInteger_SafeBoot = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 128),
    /// <summary>
    /// Indicates whether the system should use the shell specified under the following registry key instead of the default shell:
    /// HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\SafeBoot\AlternateShell.
    /// </summary>
    /// <remarks>0x26000081</remarks>
    BcdOSLoaderBoolean_SafeBootAlternateShell = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 129),
    /// <summary>
    /// Indicates whether the system should write logging information to %SystemRoot%\Ntbtlog.txt during initialization.
    /// </summary>
    /// <remarks>0x26000090</remarks>
    BcdOSLoaderBoolean_BootLogInitialization = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 144),
    /// <summary>
    /// Indicates whether the system should display verbose information.
    /// </summary>
    /// <remarks>0x26000091</remarks>
    BcdOSLoaderBoolean_VerboseObjectLoadMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 145),
    /// <summary>
    /// Indicates whether the kernel debugger should be enabled using the settings in the inherited debugger object.
    /// </summary>
    /// <remarks>0x260000A0</remarks>
    BcdOSLoaderBoolean_KernelDebuggerEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 160),
    /// <summary>
    /// Indicates whether the HAL should call DbgBreakPoint at the start of HalInitSystem for phase 0 initialization of the kernel.
    /// </summary>
    /// <remarks>0x260000A1</remarks>
    BcdOSLoaderBoolean_DebuggerHalBreakpoint = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 161),
    /// <summary>
    /// Forces the use of the platform clock as the system's performance counter.
    /// </summary>
    /// <remarks>0x260000A2 - BCDE_OSLOADER_TYPE_USE_PLATFORM_CLOCK</remarks>
    BcdOSLoaderBoolean_UsePlatformClock = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 162),
    /// <summary>
    /// Forces the OS to assume the presence of legacy PC devices like CMOS and keyboard controllers.
    /// This value should only be used for debugging.
    /// </summary>
    /// <remarks>0x260000A3</remarks>
    BcdOSLoaderBoolean_ForceLegacyPlatform = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 163),
    /// <summary>
    /// Forces the kernel to use the platform legacy periodic timer interrupt (platform tick)
    /// instead of newer tick suppression mechanisms (high-resolution timer, TSC deadline, or dynamic tick).
    /// This corresponds to the BCDEdit boot option 'useplatformtick'.
    /// Use this option when diagnosing timekeeping, scheduler, or idle state issues on systems with
    /// problematic TSC/HPET implementations, or when consistent periodic interrupts are required for debugging.
    /// Value TRUE enables the behavior; absence or FALSE uses default adaptive clock tick behavior.
    /// </summary>
    /// <remarks>0x260000A4</remarks>
    BcdOSLoaderBoolean_UsePlatformTick = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 164),
    /// <summary>
    /// Disables dynamic tick (tickless kernel) so the system continues generating periodic clock interrupts.
    /// Dynamic tick allows the kernel to stop the periodic timer when all CPUs are idle to reduce power usage;
    /// disabling this feature helps improve performance with older hardware, high-resolution latency measurements, certain debuggers,
    /// or troubleshooting missed timer events.
    /// Value TRUE disables tick suppression; absence or FALSE leaves dynamic tick enabled (default).
    /// </summary>
    /// <remarks>0x260000A5</remarks>
    BcdOSLoaderBoolean_DisableDynamicTick = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 165),
    /// <summary>
    /// Controls the TSC synchronization policy. Possible values include default (0), legacy (1), or enhanced (2).
    /// This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x250000A6</remarks>
    BcdOSLoaderInteger_TscSyncPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 166),
    /// <summary>
    /// Indicates whether EMS should be enabled in the kernel.
    /// </summary>
    /// <remarks>0x260000B0</remarks>
    BcdOSLoaderBoolean_EmsEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 176),
    /// <summary>
    /// Represents the BCDE data type for forcing the OS loader to fail during the boot process.
    /// </summary>
    /// <remarks>0x250000C0</remarks>
    BcdOSLoaderInteger_ForceFailure = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 192),
    /// <summary>
    /// Indicates the driver load failure policy. Zero (0) indicates that a failed driver load is fatal and the boot will not continue,
    /// one (1) indicates that the standard error control is used.
    /// </summary>
    /// <remarks>0x250000C1</remarks>
    BcdOSLoaderInteger_DriverLoadFailurePolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 193),
    /// <summary>
    /// Defines the type of boot menus the system will use. Possible values include menupolicylegacy (0) or menupolicystandard (1).
    /// The default value is menupolicylegacy (0).
    /// </summary>
    /// <remarks>0x250000C2</remarks>
    BcdOSLoaderInteger_BootMenuPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 194),
    /// <summary>
    /// Controls whether the system boots to the legacy menu (F8 menu) on the next boot.
    /// Note This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x260000C3</remarks>
    BcdOSLoaderBoolean_AdvancedOptionsOneTime = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 195),
    /// <summary>
    /// Allows for a one-time system boot using the specified boot options before returning to the original boot behavior.
    /// </summary>
    /// <remarks>0x260000C4</remarks>
    BcdOSLoaderBoolean_OptionsEditOneTime = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 196),
    /// <summary>
    /// The boot status policy. The Integer property is one of the values from the BcdOSLoaderBootStatusPolicy enumeration
    /// </summary>
    /// <remarks>0x250000E0</remarks>
    BcdOSLoaderInteger_BootStatusPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 224),
    /// <summary>
    /// The OS loader removes this entry for security reasons. This option can only be triggered by using the F8 menu; a user must be physically present to trigger this option.
    /// This value is supported starting in Windows 8 and Windows Server 2012.
    /// </summary>
    /// <remarks>0x260000E1</remarks>
    BcdOSLoaderBoolean_DisableElamDrivers = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 225),
    /// <summary>
    /// Enables System Guard Secure Launch / DRTM TCB Launch (OslIsTcbLaunchEnabled / BlVsmpBcdSettings).
    /// </summary>
    /// <remarks>0x260000E2</remarks>
    BcdOSLoaderBoolean_TcbLaunchEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 226),
    /// <summary>
    /// Internal/synthetic finalized ARC load options string (AhCreateLoadOptionsString).
    /// </summary>
    /// <remarks>0x220000E4</remarks>
    BcdOSLoaderString_BootLoadOptions = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 228),
    /// <summary>
    /// Controls the hypervisor launch type. Options are HypervisorLaunchOff (0), HypervisorLaunchAuto (1), and HypervisorLaunchOn (2).
    /// </summary>
    /// <remarks>0x250000F0</remarks>
    BcdOSLoaderInteger_HypervisorLaunchType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 240),
    /// <summary>
    /// Specifies the path to the hypervisor binary used for launching virtualization features.
    /// This string value typically points to the location of the hypervisor image (e.g., hvloader.efi or hvloader.exe).
    /// Used when configuring custom hypervisor binaries or alternate launch paths.
    /// </summary>
    /// <remarks>0x220000F1</remarks>
    BcdOSLoaderString_HypervisorPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 241),
    /// <summary>
    /// Controls whether the hypervisor debugger is enabled.
    /// </summary>
    /// <remarks>0x260000F2</remarks>
    BcdOSLoaderBoolean_HypervisorDebuggerEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 242),
    /// <summary>
    /// Controls the hypervisor debugger type. Can be set to Serial (0), 1394 (1), None (2), or NET (3).
    /// </summary>
    /// <remarks>0x250000F3</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 243),
    /// <summary>
    /// Specifies the serial port number for serial debugging.
    /// </summary>
    /// <remarks>0x250000F4</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerPortNumber = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 244),
    /// <summary>
    /// Specifies the baud rate for serial debugging.
    /// </summary>
    /// <remarks>0x250000F5</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerBaudrate = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 245),
    /// <summary>
    /// Specifies the channel number for 1394 debugging.
    /// </summary>
    /// <remarks>0x250000F6</remarks>
    BcdOSLoaderInteger_HypervisorDebugger1394Channel = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 246),
    /// <summary>
    /// Values are Disabled (0), Basic (1), and Standard (2).
    /// </summary>
    /// <remarks>0x250000F7</remarks>
    BcdOSLoaderInteger_BootUxPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 247),
    /// <summary>
    /// Indicates whether Second Level Address Translation (SLAT) is disabled for the hypervisor.
    /// SLAT is a hardware virtualization feature; disabling it may impact performance or compatibility.
    /// </summary>
    /// <remarks>0x260000F8 - BCDE_OSLOADER_TYPE_HYPERVISOR_SLAT_DISABLED</remarks>
    BcdOSLoaderBoolean_HypervisorSlatDisabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 248),
    /// <summary>
    /// Defines the PCI bus, device, and function numbers of the debugging device used with the hypervisor.
    /// For example, 1.5.0 describes the debugging device on bus 1, device 5, function 0.
    /// </summary>
    /// <remarks>0x220000F9</remarks>
    BcdOSLoaderString_HypervisorDebuggerBusParams = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 249),
    /// <summary>
    /// Specifies the number of processors to be used by the hypervisor.
    /// Used to limit or configure processor usage for virtualization.
    /// </summary>
    /// <remarks>0x250000FA</remarks>
    BcdOSLoaderInteger_HypervisorNumProc = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 250),
    /// <summary>
    /// Specifies the number of root processors per NUMA node for the hypervisor.
    /// Used for advanced NUMA and processor topology configuration.
    /// </summary>
    /// <remarks>0x250000FB</remarks>
    BcdOSLoaderInteger_HypervisorRootProcPerNode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 251),
    /// <summary>
    /// Indicates whether the hypervisor should use large virtual TLBs (Translation Lookaside Buffers).
    /// May improve performance for certain workloads.
    /// </summary>
    /// <remarks>0x260000FC</remarks>
    BcdOSLoaderBoolean_HypervisorUseLargeVTlb = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 252),
    /// <summary>
    /// Specifies the IPv4 address for the hypervisor debugger network host.
    /// Used for remote debugging over the network.
    /// </summary>
    /// <remarks>0x250000FD</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerNetHostIp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 253),
    /// <summary>
    /// Specifies the network port for the hypervisor debugger.
    /// Used for remote debugging over the network.
    /// </summary>
    /// <remarks>0x250000FE</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerNetHostPort = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 254),
    /// <summary>
    /// Specifies the number of memory pages allocated for the hypervisor debugger.
    /// Used to control debugger memory usage.
    /// </summary>
    /// <remarks>0x250000FF</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerPages = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 255),
    /// <summary>
    /// Specifies the TPM boot entropy policy for the hypervisor.
    /// Used to configure Trusted Platform Module entropy usage during boot.
    /// </summary>
    /// <remarks>0x25000100</remarks>
    BcdOSLoaderInteger_TpmBootEntropyPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 256),
    /// <summary>
    /// Specifies the encryption key for the hypervisor debugger network connection.
    /// Used to secure remote debugging sessions.
    /// </summary>
    /// <remarks>0x22000110</remarks>
    BcdOSLoaderString_HypervisorDebuggerNetKey = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 272),
    /// <summary>
    /// Specifies the product SKU type for the hypervisor.
    /// Used for licensing and feature differentiation.
    /// </summary>
    /// <remarks>0x22000112</remarks>
    BcdOSLoaderString_HypervisorProductSkuType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 274),
    /// <summary>
    /// Specifies the root processor configuration for the hypervisor.
    /// Used for advanced processor topology settings.
    /// </summary>
    /// <remarks>0x25000113</remarks>
    BcdOSLoaderInteger_HypervisorRootProc = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 275),
    /// <summary>
    /// Indicates whether DHCP should be used for the hypervisor debugger network connection.
    /// TRUE enables DHCP; FALSE requires manual configuration.
    /// </summary>
    /// <remarks>0x26000114</remarks>
    BcdOSLoaderBoolean_HypervisorDebuggerNetDhcp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 276),
    /// <summary>
    /// Specifies the IOMMU policy for the hypervisor.
    /// Used to configure Input-Output Memory Management Unit behavior.
    /// </summary>
    /// <remarks>0x25000115</remarks>
    BcdOSLoaderInteger_HypervisorIommuPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 277),
    /// <summary>
    /// Indicates whether the hypervisor should use virtual APICs.
    /// May affect interrupt handling and virtualization performance.
    /// </summary>
    /// <remarks>0x26000116</remarks>
    BcdOSLoaderBoolean_HypervisorUseVApic = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 278),
    /// <summary>
    /// Specifies additional load options for the hypervisor.
    /// Used to pass custom command-line or configuration parameters.
    /// </summary>
    /// <remarks>0x22000117</remarks>
    BcdOSLoaderString_HypervisorLoadOptions = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 279),
    /// <summary>
    /// Specifies the MSR filter policy for the hypervisor.
    /// Used to control Model-Specific Register access filtering.
    /// </summary>
    /// <remarks>0x25000118</remarks>
    BcdOSLoaderInteger_HypervisorMsrFilterPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 280),
    /// <summary>
    /// Specifies the MMIO NX policy for the hypervisor.
    /// Used to configure No-Execute protection for memory-mapped I/O regions.
    /// </summary>
    /// <remarks>0x25000119</remarks>
    BcdOSLoaderInteger_HypervisorMmioNxPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 281),
    /// <summary>
    /// Specifies the scheduler type for the hypervisor.
    /// Used to select between different scheduling algorithms.
    /// </summary>
    /// <remarks>0x2500011A</remarks>
    BcdOSLoaderInteger_HypervisorSchedulerType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 282),
    /// <summary>
    /// Specifies the NUMA node configuration for root processors in the hypervisor.
    /// Used for advanced NUMA topology settings.
    /// </summary>
    /// <remarks>0x2200011B</remarks>
    BcdOSLoaderString_HypervisorRootProcNumaNodes = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 283),
    /// <summary>
    /// Enables or configures performance monitoring for the hypervisor.
    /// Used for diagnostics and performance analysis.
    /// </summary>
    /// <remarks>0x2500011C</remarks>
    BcdOSLoaderInteger_HypervisorPerfmon = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 284),
    /// <summary>
    /// Specifies the number of root processors per core for the hypervisor.
    /// Used for advanced processor topology configuration.
    /// </summary>
    /// <remarks>0x2500011D</remarks>
    BcdOSLoaderInteger_HypervisorRootProcPerCore = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 285),
    /// <summary>
    /// Specifies NUMA node logical processor settings for root processors in the hypervisor.
    /// Used for advanced NUMA topology configuration.
    /// </summary>
    /// <remarks>0x2200011E</remarks>
    BcdOSLoaderString_HypervisorRootProcNumaNodeLps = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 286),
    /// <summary>
    /// Specifies the xsave policy for processor state saving in the hypervisor.
    /// Used to configure processor feature usage.
    /// </summary>
    /// <remarks>0x25000120</remarks>
    BcdOSLoaderInteger_XSavePolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 288),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 0).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000121</remarks>
    BcdOSLoaderInteger_XSaveAddFeature0 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 289),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 1).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000122</remarks>
    BcdOSLoaderInteger_XSaveAddFeature1 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 290),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 2).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000123</remarks>
    BcdOSLoaderInteger_XSaveAddFeature2 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 291),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 3).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000124</remarks>
    BcdOSLoaderInteger_XSaveAddFeature3 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 292),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 4).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000125</remarks>
    BcdOSLoaderInteger_XSaveAddFeature4 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 293),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 5).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000126</remarks>
    BcdOSLoaderInteger_XSaveAddFeature5 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 294),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 6).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000127</remarks>
    BcdOSLoaderInteger_XSaveAddFeature6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 295),
    /// <summary>
    /// Adds processor features to the xsave mask for processor state saving (feature 7).
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000128</remarks>
    BcdOSLoaderInteger_XSaveAddFeature7 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 296),
    /// <summary>
    /// Removes processor features from the xsave mask for processor state saving.
    /// Used for advanced processor feature configuration.
    /// </summary>
    /// <remarks>0x25000129</remarks>
    BcdOSLoaderInteger_XSaveRemoveFeature = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 297),
    /// <summary>
    /// Specifies the processor mask for xsave operations.
    /// Used to configure which processors participate in state saving.
    /// </summary>
    /// <remarks>0x2500012A</remarks>
    BcdOSLoaderInteger_XSaveProcessorsMask = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 298),
    /// <summary>
    /// Disables xsave processor state saving.
    /// Used for compatibility or troubleshooting.
    /// </summary>
    /// <remarks>0x2500012B</remarks>
    BcdOSLoaderInteger_XSaveDisable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 299),
    /// <summary>
    /// Specifies the kernel debugger type for the OS loader.
    /// Used to select between serial, 1394, USB, or network debugging.
    /// </summary>
    /// <remarks>0x2500012C</remarks>
    BcdOSLoaderInteger_KernelDebuggerType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 300),
    /// <summary>
    /// PCI bus parameters for the kernel debugger device.
    /// Format: "bus.device.function" (e.g., "1.5.0").
    /// Used to specify the hardware location for debugging.
    /// </summary>
    /// <remarks>0x2200012D</remarks>
    BcdOSLoaderString_KernelDebuggerBusParameters = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 301),
    /// <summary>
    /// Specifies the port address for the kernel debugger.
    /// Used for configuring hardware debugging.
    /// </summary>
    /// <remarks>0x2500012E</remarks>
    BcdOSLoaderInteger_KernelDebuggerPortAddress = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 302),
    /// <summary>
    /// Specifies the port number for the kernel debugger.
    /// Used for configuring hardware debugging.
    /// </summary>
    /// <remarks>0x2500012F</remarks>
    BcdOSLoaderInteger_KernelDebuggerPortNumber = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 303),
    /// <summary>
    /// Specifies the claimed TPM counter value for the OS loader.
    /// Used for advanced TPM and security configuration.
    /// </summary>
    /// <remarks>0x25000130</remarks>
    BcdOSLoaderInteger_ClaimedTpmCounter = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 304),
    /// <summary>
    /// Specifies the channel number for 1394 kernel debugging.
    /// Used for configuring FireWire debugging.
    /// </summary>
    /// <remarks>0x25000131</remarks>
    BcdOSLoaderInteger_KernelDebugger1394Channel = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 305),
    /// <summary>
    /// Specifies the USB target name for kernel debugging.
    /// Used for configuring USB debugging.
    /// </summary>
    /// <remarks>0x22000132</remarks>
    BcdOSLoaderString_KernelDebuggerUsbTargetname = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 306),
    /// <summary>
    /// Specifies the IPv4 address for the kernel debugger network host.
    /// Used for remote debugging over the network.
    /// </summary>
    /// <remarks>0x25000133</remarks>
    BcdOSLoaderInteger_KernelDebuggerNetHostIp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 307),
    /// <summary>
    /// Specifies the network port for the kernel debugger.
    /// Used for remote debugging over the network.
    /// </summary>
    /// <remarks>0x25000134</remarks>
    BcdOSLoaderInteger_KernelDebuggerNetHostPort = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 308),
    /// <summary>
    /// Indicates whether DHCP should be used for the kernel debugger network connection.
    /// TRUE enables DHCP; FALSE requires manual configuration.
    /// </summary>
    /// <remarks>0x26000135</remarks>
    BcdOSLoaderBoolean_KernelDebuggerNetDhcp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 309),
    /// <summary>
    /// Specifies the encryption key for the kernel debugger network connection.
    /// Used to secure remote debugging sessions.
    /// </summary>
    /// <remarks>0x22000136</remarks>
    BcdOSLoaderString_KernelDebuggerNetKey = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 310),
    /// <summary>
    /// Specifies the IMC hive name for the OS loader.
    /// Used for advanced configuration or diagnostics.
    /// </summary>
    /// <remarks>0x22000137</remarks>
    BcdOSLoaderString_IMCHiveName = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 311),
    /// <summary>
    /// Specifies the IMC device for the OS loader.
    /// Used for advanced configuration or diagnostics.
    /// </summary>
    /// <remarks>0x21000138</remarks>
    BcdOSLoaderDevice_IMCDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 312),
    /// <summary>
    /// Specifies the baud rate for kernel debugging.
    /// Used for configuring hardware debugging.
    /// </summary>
    /// <remarks>0x25000139</remarks>
    BcdOSLoaderInteger_KernelDebuggerBaudrate = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 313),
    /// <summary>
    /// Specifies the Secure Kernel (VSM/SK) debugger transport type (0 = Serial, 3 = NET; OslVsmDebugSetup / OslpVsmInitializeSecureCoreInfo).
    /// </summary>
    /// <remarks>0x2500013A</remarks>
    BcdOSLoaderInteger_SecureKernelDebuggerType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 314),
    /// <summary>
    /// Specifies the manufacturing mode string for the OS loader.
    /// Used for OEM or factory configuration.
    /// </summary>
    /// <remarks>0x22000140</remarks>
    BcdOSLoaderString_ManufacturingMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 320),
    /// <summary>
    /// Indicates whether event logging is enabled for the OS loader.
    /// Used for diagnostics and troubleshooting.
    /// </summary>
    /// <remarks>0x26000141</remarks>
    BcdOSLoaderBoolean_EventLoggingEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 321),
    /// <summary>
    /// Specifies the launch type for Virtual Secure Mode (VSM).
    /// Used for configuring virtualization-based security.
    /// </summary>
    /// <remarks>0x25000142. The Windows 11 24H2 bcdsrv.dll type library instead
    /// reports 0x25000140; the native value is not resolved by its callers.</remarks>
    BcdOSLoaderInteger_VsmLaunchType = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 322),
    /// <summary>
    /// Specifies the code integrity enforcement policy for the hypervisor.
    /// 0 = Disabled, 1 = Enabled, 2 = Strict.
    /// Used for security and compliance.
    /// </summary>
    /// <remarks>0x25000144</remarks>
    BcdOSLoaderInteger_HypervisorEnforcedCodeIntegrity = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 324),
    /// <summary>
    /// Indicates whether DTrace is enabled for the OS loader.
    /// Used for advanced diagnostics and tracing.
    /// </summary>
    /// <remarks>0x26000145</remarks>
    BcdOSLoaderBoolean_DtraceEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 325),
    /// <summary>
    /// Specifies the system data device for the OS loader.
    /// Used for advanced configuration or diagnostics.
    /// </summary>
    /// <remarks>0x21000150</remarks>
    BcdOSLoaderDevice_SystemDataDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 336),
    /// <summary>
    /// Specifies the OS ARC device for the OS loader.
    /// Used for advanced configuration or diagnostics.
    /// </summary>
    /// <remarks>0x21000151</remarks>
    BcdOSLoaderDevice_OsArcDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 337),
    /// <summary>
    /// Specifies the fallback device used to save UEFI firmware capsule crash dumps to \tmpgfile.sys (OslpFwSaveCapsuleDump).
    /// </summary>
    /// <remarks>0x21000152</remarks>
    BcdOSLoaderDevice_CapsuleDumpDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 338),
    /// <summary>
    /// Specifies the OS data device for the OS loader.
    /// Used for advanced configuration or diagnostics.
    /// </summary>
    /// <remarks>0x21000153</remarks>
    BcdOSLoaderDevice_OsDataDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 339),
    /// <summary>
    /// Specifies the BSP device for the OS loader.
    /// Used for advanced configuration or diagnostics.
    /// </summary>
    /// <remarks>0x21000154</remarks>
    BcdOSLoaderDevice_BspDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 340),
    /// <summary>
    /// Specifies the BSP file path for the OS loader.
    /// Used for advanced configuration or diagnostics.
    /// </summary>
    /// <remarks>0x22000155 - BCDE_OSLOADER_TYPE_BSP_FILEPATH</remarks>
    BcdOSLoaderString_BspFilepath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 341),
    /// <summary>
    /// Specifies the IPv6 address for the kernel debugger network host.
    /// Used for remote debugging over IPv6.
    /// </summary>
    /// <remarks>0x22000156</remarks>
    BcdOSLoaderString_KernelDebuggerNetHostIpv6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 342),
    /// <summary>
    /// Specifies the target IPv4 address for the kernel network debugger.
    /// </summary>
    /// <remarks>0x25000158 - BCDE_OSLOADER_TYPE_KERNEL_DEBUGGER_NET_TARGET_IP</remarks>
    BcdOSLoaderInteger_KernelDebuggerNetTargetIp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 344),
    /// <summary>
    /// Forces UEFI firmware capsule updates to be processed even when suppressed by application attributes (OslFwProcessUpdates).
    /// </summary>
    /// <remarks>0x26000158</remarks>
    BcdOSLoaderBoolean_ForceFirmwareUpdates = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 344),
    /// <summary>
    /// Specifies the gateway IPv4 address for the kernel network debugger.
    /// </summary>
    /// <remarks>0x25000159 - BCDE_OSLOADER_TYPE_KERNEL_DEBUGGER_NET_GATEWAY_IP</remarks>
    BcdOSLoaderInteger_KernelDebuggerNetGatewayIp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 345),
    /// <summary>
    /// Resets Boot Status Data entries and clears revocation list information during boot (OslProcessBootStatusData).
    /// </summary>
    /// <remarks>0x26000159</remarks>
    BcdOSLoaderBoolean_ResetBootStatusData = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 345),
    /// <summary>
    /// Specifies the initial system power state populated into LOADER_PARAMETER_EXTENSION.InitialSystemPowerState (OslInitializeLoaderBlock).
    /// </summary>
    /// <remarks>0x2500015A</remarks>
    BcdOSLoaderInteger_InitialSystemPowerState = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 346),
    /// <summary>
    /// Disables the KDNET virtual network adapter (kdnic).
    /// </summary>
    /// <remarks>0x2600015B - BCDE_OSLOADER_TYPE_NO_KDNIC</remarks>
    BcdOSLoaderBoolean_NoKdNic = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 347),
    /// <summary>
    /// Binary blob containing an embedded registry hive loaded via OuLoadHive for Overlay / CimFS boot (CreateOverlayDeviceInternal).
    /// </summary>
    /// <remarks>0x2800015D</remarks>
    BcdOSLoaderBinary_OverlayHive = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BINARY, 349),
    /// <summary>
    /// One-shot flag to skip Trusted WIM Boot BitLocker unlock; purged from BCD once consumed (BmpLaunchBootEntry).
    /// </summary>
    /// <remarks>0x2600015E</remarks>
    BcdOSLoaderBoolean_SkipTrustedWimBootUnlockOneShot = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 350),
    /// <summary>
    /// Specifies the ACPI device path for the hypervisor debugger (/HYPERVISORDBGACPIPATH= in HvlpLoadHypervisor / ArcConvertOptionToSubString).
    /// </summary>
    /// <remarks>0x22000160</remarks>
    BcdOSLoaderString_HypervisorDebuggerAcpiPath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 352),
    /// <summary>
    /// Specifies the IPv6 address for the hypervisor debugger network host.
    /// Used for remote debugging over IPv6.
    /// </summary>
    /// <remarks>0x22000161</remarks>
    BcdOSLoaderString_HypervisorDebuggerNetHostIpv6 = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 353),
    /// <summary>
    /// Specifies the target IPv4 address for the hypervisor network debugger.
    /// </summary>
    /// <remarks>0x25000162 - BCDE_OSLOADER_TYPE_HYPERVISOR_DEBUGGER_NET_TARGET_IP</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerNetTargetIp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 354),
    /// <summary>
    /// Specifies the gateway IPv4 address for the hypervisor network debugger.
    /// </summary>
    /// <remarks>0x25000163 - BCDE_OSLOADER_TYPE_HYPERVISOR_DEBUGGER_NET_GATEWAY_IP</remarks>
    BcdOSLoaderInteger_HypervisorDebuggerNetGatewayIp = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 355),
} BcdOSLoaderElementTypes;

/**
 * BCD configuration elements for the Windows Resume Application (BCD_APPLICATION_OBJECT_WINDOWS_RESUME_APPLICATION).
 */
typedef enum _BcdResumeLoaderElementTypes
{
    /// <summary>
    /// The device on which the hibernation file resides.
    /// </summary>
    /// <remarks>0x21000001 - BCDE_RESUME_LOADER_TYPE_HIBERFILE_DEVICE</remarks>
    BcdResumeDevice_HiberFileDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 1),
    /// <summary>
    /// The file path to the hibernation file.
    /// </summary>
    /// <remarks>0x22000002 - BCDE_RESUME_LOADER_TYPE_HIBERFILE_PATH</remarks>
    BcdResumeString_HiberFilePath = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 2),
    /// <summary>
    /// Indicates whether custom settings are used during resume.
    /// </summary>
    /// <remarks>0x26000003 - BCDE_RESUME_LOADER_TYPE_USE_CUSTOM_SETTINGS</remarks>
    BcdResumeBoolean_UseCustomSettings = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 3),
    /// <summary>
    /// Indicates whether x86 PAE mode is enabled for the hibernated system.
    /// </summary>
    /// <remarks>0x26000004 - BCDE_RESUME_LOADER_TYPE_X86_PAE_MODE</remarks>
    BcdResumeBoolean_X86PaeMode = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 4),
    /// <summary>
    /// The OS device associated with the resume application.
    /// </summary>
    /// <remarks>0x21000005 - BCDE_RESUME_LOADER_TYPE_ASSOCIATED_OS_DEVICE</remarks>
    BcdResumeDevice_AssociatedOsDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 5),
    /// <summary>
    /// Indicates whether debug options are enabled for the resume application.
    /// </summary>
    /// <remarks>0x26000006 - BCDE_RESUME_LOADER_TYPE_DEBUG_OPTION_ENABLED</remarks>
    BcdResumeBoolean_DebugOptionEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 6),
    /// <summary>
    /// Specifies the Boot UX policy for the resume application (BcdLibrary_BootUxPolicy).
    /// </summary>
    /// <remarks>0x25000007 - BCDE_RESUME_LOADER_TYPE_BOOTUX_POLICY</remarks>
    BcdResumeInteger_BootUxPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 7),
    /// <summary>
    /// Specifies the boot menu policy for the resume application (BcdOSLoader_BootMenuPolicy).
    /// </summary>
    /// <remarks>0x25000008 - BCDE_RESUME_LOADER_TYPE_BOOT_MENU_POLICY</remarks>
    BcdResumeInteger_BootMenuPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 8),
    /// <summary>
    /// Specifies the hiberfile option / TCB-launch ramdisk device (winresume.efi::HbpGetHiberfileOptionDevice / HbpTcbLaunchCreateRamdisk).
    /// </summary>
    /// <remarks>0x21000026</remarks>
    BcdResumeDevice_HiberFileOptionDevice = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_DEVICE, 38),
} BcdResumeLoaderElementTypes;

typedef enum _BcdMemTest_TestMix
{
    MemTestTestMixBasic = 0,
    MemTestTestMixExtended = 1
} BcdMemTest_TestMix;

/**
 * BCD configuration elements for the Windows Memory Tester (BCD_APPLICATION_OBJECT_MEMORY_TESTER).
 */
typedef enum _BcdMemTestElementTypes
{
    /// <summary>
    /// The number of memory test passes to execute.
    /// </summary>
    /// <remarks>0x25000001 - BCDE_MEMTEST_TYPE_PASS_COUNT</remarks>
    BcdMemTestInteger_PassCount = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 1),
    /// <summary>
    /// The memory test mix (BcdMemTest_TestMix).
    /// </summary>
    /// <remarks>0x25000002 - BCDE_MEMTEST_TYPE_TESTMIX</remarks>
    BcdMemTestInteger_TestMix = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 2),
    /// <summary>
    /// Indicates whether processor caching is enabled during memory testing.
    /// </summary>
    /// <remarks>0x26000003 - BCDE_MEMTEST_TYPE_CACHE_ENABLE</remarks>
    BcdMemTestBoolean_CacheEnable = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 3),
    /// <summary>
    /// Indicates whether failure count tracking is enabled.
    /// </summary>
    /// <remarks>0x26000004 - BCDE_MEMTEST_TYPE_FAILURES_ENABLED</remarks>
    BcdMemTestBoolean_FailuresEnabled = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 4),
    /// <summary>
    /// The stride test failure count.
    /// </summary>
    /// <remarks>0x25000005 - BCDE_MEMTEST_TYPE_STRIDE_FAILURE_COUNT</remarks>
    BcdMemTestInteger_StrideFailureCount = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 5),
    /// <summary>
    /// The INVC test failure count.
    /// </summary>
    /// <remarks>0x25000006 - BCDE_MEMTEST_TYPE_INVC_FAILURE_COUNT</remarks>
    BcdMemTestInteger_InvcFailureCount = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 6),
    /// <summary>
    /// The MATS+ test failure count.
    /// </summary>
    /// <remarks>0x25000007 - BCDE_MEMTEST_TYPE_MATS_FAILURE_COUNT</remarks>
    BcdMemTestInteger_MatsFailureCount = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 7),
    /// <summary>
    /// The random pattern test failure count.
    /// </summary>
    /// <remarks>0x25000008 - BCDE_MEMTEST_TYPE_RAND_FAILURE_COUNT</remarks>
    BcdMemTestInteger_RandFailureCount = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 8),
    /// <summary>
    /// The checkerboard test failure count.
    /// </summary>
    /// <remarks>0x25000009 - BCDE_MEMTEST_TYPE_CHCKR_FAILURE_COUNT</remarks>
    BcdMemTestInteger_ChckrFailureCount = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 9),
} BcdMemTestElementTypes;

/**
 * BCD configuration elements for the Legacy NTLDR Loader (BCD_APPLICATION_OBJECT_LEGACY_NTLDR).
 */
typedef enum _BcdLegacyLoaderElementTypes
{
    /// <summary>
    /// The BIOS Parameter Block (BPB) string for legacy loader entries.
    /// </summary>
    /// <remarks>0x22000001 - BCDE_LEGACY_LOADER_TYPE_BPB_STRING</remarks>
    BcdLegacyLoaderString_BpbString = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 1),
} BcdLegacyLoaderElementTypes;

/**
 * BCD configuration elements for Startup Modules (BCD_APPLICATION_OBJECT_STARTUP_MODULE).
 */
typedef enum _BcdStartupElementTypes
{
    /// <summary>
    /// Indicates whether PXE soft reboot is enabled.
    /// </summary>
    /// <remarks>0x26000001 - BCDE_STARTUP_TYPE_PXE_SOFT_REBOOT</remarks>
    BcdStartupBoolean_PxeSoftReboot = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 1),
    /// <summary>
    /// The PXE startup application name.
    /// </summary>
    /// <remarks>0x22000002 - BCDE_STARTUP_TYPE_PXE_APPLICATION_NAME</remarks>
    BcdStartupString_PxeApplicationName = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_STRING, 2),
} BcdStartupElementTypes;

/**
 * BCD configuration elements for Mobile Startup Applications (BCD_APPLICATION_OBJECT_GENERIC_APPLICATION).
 */
typedef enum _BcdMobileStartupElementTypes
{
    /// <remarks>0x26000145 - BCDE_MOBILESTARTUP_TYPE_ENABLE_BOOT_DEBUG_POLICY</remarks>
    BcdMobileStartupBoolean_EnableBootDebugPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 325),
    /// <remarks>0x26000146 - BCDE_MOBILESTARTUP_TYPE_ENABLE_BOOT_ORDER_CLEAN</remarks>
    BcdMobileStartupBoolean_EnableBootOrderClean = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 326),
    /// <remarks>0x26000147 - BCDE_MOBILESTARTUP_TYPE_ENABLE_DEVICE_ID</remarks>
    BcdMobileStartupBoolean_EnableDeviceId = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 327),
    /// <remarks>0x26000148 - BCDE_MOBILESTARTUP_TYPE_ENABLE_FFU_LOADER</remarks>
    BcdMobileStartupBoolean_EnableFfuLoader = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 328),
    /// <remarks>0x26000149 - BCDE_MOBILESTARTUP_TYPE_ENABLE_IU_LOADER</remarks>
    BcdMobileStartupBoolean_EnableIuLoader = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 329),
    /// <remarks>0x2600014A - BCDE_MOBILESTARTUP_TYPE_ENABLE_MASS_STORAGE</remarks>
    BcdMobileStartupBoolean_EnableMassStorage = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 330),
    /// <remarks>0x2600014B - BCDE_MOBILESTARTUP_TYPE_ENABLE_RPMB_PROVISIONING</remarks>
    BcdMobileStartupBoolean_EnableRpmbProvisioning = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 331),
    /// <remarks>0x2600014C - BCDE_MOBILESTARTUP_TYPE_ENABLE_SECURE_BOOT_POLICY</remarks>
    BcdMobileStartupBoolean_EnableSecureBootPolicy = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 332),
    /// <remarks>0x2600014D - BCDE_MOBILESTARTUP_TYPE_ENABLE_START_CHARGE</remarks>
    BcdMobileStartupBoolean_EnableStartCharge = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 333),
    /// <remarks>0x2600014E - BCDE_MOBILESTARTUP_TYPE_ENABLE_RESET_TPM</remarks>
    BcdMobileStartupBoolean_EnableResetTpm = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 334),
} BcdMobileStartupElementTypes;

/**
 * BCD configuration elements for FFU Loader, Charging, and Global application settings.
 */
typedef enum _BcdFfuLoaderElementTypes
{
    /// <remarks>0x26000202 - BCDE_FFULOADER_TYPE_ONESHOTSKIP_FFU_UPDATE</remarks>
    BcdFfuLoaderBoolean_OneShotSkipFfuUpdate = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 514),
    /// <remarks>0x26000203 - BCDE_FFULOADER_TYPE_FORCE_FFU</remarks>
    BcdFfuLoaderBoolean_ForceFfu = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 515),
} BcdFfuLoaderElementTypes;

typedef enum _BcdChargingElementTypes
{
    /// <remarks>0x25000510 - BCDE_CHARGING_TYPE_BOOT_THRESHOLD</remarks>
    BcdChargingInteger_BootThreshold = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 1296),
    /// <remarks>0x26000512 - BCDE_CHARGING_TYPE_OFF_MODE_CHARGING</remarks>
    BcdChargingBoolean_OffModeCharging = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_BOOLEAN, 1298),
} BcdChargingElementTypes;

typedef enum _BcdGlobalElementTypes
{
    /// <remarks>0x25000AAA - BCDE_GLOBAL_TYPE_BOOTFLOW</remarks>
    BcdGlobalInteger_BootFlow = MAKE_BCDE_DATA_TYPE(BCD_ELEMENT_DATATYPE_CLASS_APPLICATION, BCD_ELEMENT_DATATYPE_FORMAT_INTEGER, 2730),
} BcdGlobalElementTypes;

#endif // _NTBCD_H

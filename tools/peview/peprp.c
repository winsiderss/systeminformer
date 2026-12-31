/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2011
 *     dmex    2017-2026
 *
 */

#include <peview.h>
#include <workqueue.h>
#include <verify.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <math.h>
#include <base64.h>

#define PVM_CHECKSUM_DONE (WM_APP + 1)
#define PVM_VERIFY_DONE (WM_APP + 2)
#define PVM_ENTROPY_DONE (WM_APP + 3)
#define PVM_ENTRYPOINT_DONE (WM_APP + 4)

typedef enum _PVP_IMAGE_GENERAL_CATEGORY
{
    PVP_IMAGE_GENERAL_CATEGORY_BASICINFO,
    PVP_IMAGE_GENERAL_CATEGORY_FILEINFO,
    PVP_IMAGE_GENERAL_CATEGORY_DEBUGINFO,
    PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO,
    PVP_IMAGE_GENERAL_CATEGORY_CERTIFICATEINFO,
    PVP_IMAGE_GENERAL_CATEGORY_MAXIMUM
} PVP_IMAGE_GENERAL_CATEGORY;

// Accent per metadata category, indexed by PVP_IMAGE_GENERAL_CATEGORY and
// terminated for PvThemeSetListViewGroupAccents. Static, because the theme keeps the
// pointer rather than a copy.
static CONST PV_THEME_ACCENT PvpImageGeneralCategoryAccents[PVP_IMAGE_GENERAL_CATEGORY_MAXIMUM + 1] =
{
    PvThemeAccentInfo,      // PVP_IMAGE_GENERAL_CATEGORY_BASICINFO
    PvThemeAccentInfo,      // PVP_IMAGE_GENERAL_CATEGORY_FILEINFO
    PvThemeAccentDebug,     // PVP_IMAGE_GENERAL_CATEGORY_DEBUGINFO
    PvThemeAccentInternal,  // PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO
    PvThemeAccentTrust,     // PVP_IMAGE_GENERAL_CATEGORY_CERTIFICATEINFO
    PvThemeAccentMax
};

typedef enum _PVP_IMAGE_GENERAL_INDEX
{
    PVP_IMAGE_GENERAL_INDEX_NAME,
    PVP_IMAGE_GENERAL_INDEX_TIMESTAMP,
    PVP_IMAGE_GENERAL_INDEX_ENTROPY,
    PVP_IMAGE_GENERAL_INDEX_IMAGEBASE,
    PVP_IMAGE_GENERAL_INDEX_IMAGESIZE,
    PVP_IMAGE_GENERAL_INDEX_ENTRYPOINT,
    PVP_IMAGE_GENERAL_INDEX_CHECKSUM,
    //PVP_IMAGE_GENERAL_INDEX_CHECKSUMIAT,
    PVP_IMAGE_GENERAL_INDEX_HEADERSPARE,
    PVP_IMAGE_GENERAL_INDEX_SECTIONSLACK,
    PVP_IMAGE_GENERAL_INDEX_SUBSYSTEM,
    PVP_IMAGE_GENERAL_INDEX_SUBSYSTEMVERSION,
    PVP_IMAGE_GENERAL_INDEX_CHARACTERISTICS,

    //PVP_IMAGE_GENERAL_INDEX_FILEATTRIBUTES,
    PVP_IMAGE_GENERAL_INDEX_FILECREATEDTIME,
    PVP_IMAGE_GENERAL_INDEX_FILELASTACCESSTIME,
    PVP_IMAGE_GENERAL_INDEX_FILELASTMODIFIEDTIME,
    PVP_IMAGE_GENERAL_INDEX_FILELASTWRITETIME,
    PVP_IMAGE_GENERAL_INDEX_FILEINDEX,
    PVP_IMAGE_GENERAL_INDEX_FILEID,
    PVP_IMAGE_GENERAL_INDEX_FILEOBJECTID,
    PVP_IMAGE_GENERAL_INDEX_FILEUSN,
    PVP_IMAGE_GENERAL_INDEX_FILEVOLUMESERIAL,

    PVP_IMAGE_GENERAL_INDEX_DEBUGPDB,
    PVP_IMAGE_GENERAL_INDEX_DEBUGIMAGE,
    PVP_IMAGE_GENERAL_INDEX_DEBUGVCFEATURE,
    PVP_IMAGE_GENERAL_INDEX_DEBUGREPRO,

    PVP_IMAGE_GENERAL_INDEX_CERTISSUEDTO,
    PVP_IMAGE_GENERAL_INDEX_CERTSIGNINGTIME,
    PVP_IMAGE_GENERAL_INDEX_CERTSPKI,
    PVP_IMAGE_GENERAL_INDEX_CERTSPC,

    PVP_IMAGE_GENERAL_INDEX_MAXIMUM
} PVP_IMAGE_GENERAL_INDEX;

typedef struct _PVP_PE_GENERAL_CONTEXT
{
    HWND WindowHandle;
    HWND ListViewHandle;
    HICON FileIcon;
    BOOLEAN FileIconShared;
    HFONT TitleFont;                // bold title on the hero card, owned here
    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;
    ULONG ListViewRowCache[PVP_IMAGE_GENERAL_INDEX_MAXIMUM];
} PVP_PE_GENERAL_CONTEXT, *PPVP_PE_GENERAL_CONTEXT;

// IMAGE_DEBUG_REPRO_ENTRY is defined in mapimg.h. (dmex)

typedef struct _IMAGE_DEBUG_VC_FEATURE_ENTRY
{
    ULONG PreVCPlusPlusCount;
    ULONG CAndCPlusPlusCount;
    ULONG GuardStackCount;
    ULONG SdlCount;
    ULONG GuardCount;
} IMAGE_DEBUG_VC_FEATURE_ENTRY, *PIMAGE_DEBUG_VC_FEATURE_ENTRY;

PH_MAPPED_IMAGE PvMappedImage;
PIMAGE_COR20_HEADER PvImageCor20Header = NULL;
PPH_SYMBOL_PROVIDER PvSymbolProvider = NULL;
HICON PvImageSmallIcon = NULL;
HICON PvImageLargeIcon = NULL;
PH_IMAGE_VERSION_INFO PvImageVersionInfo;
static VERIFY_RESULT PvImageVerifyResult;
static PPH_STRING PvImageSignerName;

static NTSTATUS CopyPeHeaders(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Inout_ PIMAGE_NT_HEADERS64 Headers
    )
{
    __try
    {
        memcpy(Headers, MappedImage->NtHeaders, UFIELD_OFFSET(IMAGE_NT_HEADERS, OptionalHeader));
        memcpy(&Headers->OptionalHeader, &MappedImage->NtHeaders->OptionalHeader,
            min(Headers->FileHeader.SizeOfOptionalHeader, sizeof(Headers->OptionalHeader)));
        return STATUS_SUCCESS;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }
}

VOID PvPeProperties(
    VOID
    )
{
    PPV_PROPCONTEXT propContext = NULL;
    PPH_STRING fileName = NULL;
    PH_MAPPED_IMAGE_IMPORTS imports;
    PH_MAPPED_IMAGE_EXPORTS exports = { 0 };
    PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;
    PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;
    PIMAGE_DATA_DIRECTORY entry;

    __try
    {
        if (!PhExtractIcon(PvFileName->Buffer, &PvImageLargeIcon, &PvImageSmallIcon))
        {
            PhGetStockApplicationIcon(&PvImageSmallIcon, &PvImageLargeIcon, USER_DEFAULT_SCREEN_DPI);
        }
    
        if (PvpLoadDbgHelp(&PvSymbolProvider))
        {
    
            if (NT_SUCCESS(PhGetProcessMappedFileName(NtCurrentProcess(), PvMappedImage.ViewBase, &fileName)))
            {
                if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
                {
                    PhLoadModuleSymbolProvider(
                        PvSymbolProvider,
                        fileName,
                        (PVOID)(ULONG_PTR)PvMappedImage.NtHeaders32->OptionalHeader.ImageBase,
                        PvMappedImage.NtHeaders32->OptionalHeader.SizeOfImage
                        );
                }
                else
                {
                    PhLoadModuleSymbolProvider(
                        PvSymbolProvider,
                        fileName,
                        (PVOID)PvMappedImage.NtHeaders->OptionalHeader.ImageBase,
                        PvMappedImage.NtHeaders->OptionalHeader.SizeOfImage
                        );
                }
    
                PhClearReference(&fileName);
            }
    
            PhLoadModulesForVirtualSymbolProvider(PvSymbolProvider, NtCurrentProcessId(), NtCurrentProcess());
        }
    
        if (propContext = PvCreatePropContext(PvFileName))
        {
            PPV_PROPPAGECONTEXT newPage;
    
            // General page
            newPage = PvCreatePropPageContext(
                MAKEINTRESOURCE(IDD_PEGENERAL),
                PvPeGeneralDlgProc,
                NULL
                );
            PvAddPropPage(propContext, newPage);
    
            // Headers page
            newPage = PvCreatePropPageContext(
                MAKEINTRESOURCE(IDD_PEHEADERS),
                PvPeHeadersDlgProc,
                NULL
                );
            PvAddPropPage(propContext, newPage);
    
            // Load Config page
            if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG, &entry)))
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PELOADCONFIG),
                    PvPeLoadConfigDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Sections page
            newPage = PvCreatePropPageContext(
                MAKEINTRESOURCE(IDD_PESECTIONS),
                PvPeSectionsDlgProc,
                NULL
                );
            PvAddPropPage(propContext, newPage);
    
            // Directories page
            newPage = PvCreatePropPageContext(
                MAKEINTRESOURCE(IDD_PEDIRECTORY),
                PvPeDirectoryDlgProc,
                NULL
                );
            PvAddPropPage(propContext, newPage);
    
            // Imports page
            if ((NT_SUCCESS(PhGetMappedImageImports(&imports, &PvMappedImage)) && imports.NumberOfDlls != 0) ||
                (NT_SUCCESS(PhGetMappedImageDelayImports(&imports, &PvMappedImage)) && imports.NumberOfDlls != 0))
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PEIMPORTS),
                    PvPeImportsDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Exports page
            if (NT_SUCCESS(PhGetMappedImageExports(&exports, &PvMappedImage)) && exports.NumberOfEntries != 0)
            {
                PV_EXPORTS_PAGECONTEXT exportsPageContext;
    
                memset(&exportsPageContext, 0, sizeof(PV_EXPORTS_PAGECONTEXT));
                exportsPageContext.FreePropPageContext = FALSE;
                exportsPageContext.Context = ULongToPtr(0); // PhGetMappedImageExportsEx with no flags
    
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PEEXPORTS),
                    PvPeExportsDlgProc,
                    &exportsPageContext
                    );
                PvAddPropPage(propContext, newPage);
    
                // NativeAOT
                {
                    PH_MAPPED_IMAGE_EXPORT_FUNCTION runtimeDebugFunction;
    
                    if (NT_SUCCESS(PhGetMappedImageExportFunction(
                        &exports,
                        "DotNetRuntimeDebugHeader",
                        0,
                        &runtimeDebugFunction
                        )) && runtimeDebugFunction.Function)
                    {
                        newPage = PvCreatePropPageContext(
                            MAKEINTRESOURCE(IDD_PERUNTIMEDEBUG),
                            PvPeRuntimeDebugDlgProc,
                            NULL
                            );
                        PvAddPropPage(propContext, newPage);
                    }
                }
                PhDeleteMappedImageExports(&exports);
            }
    
            if (NT_SUCCESS(PhGetMappedImageExportsEx(&exports, &PvMappedImage, PH_GET_IMAGE_EXPORTS_ARM64X)) && exports.NumberOfEntries != 0)
            {
                PV_EXPORTS_PAGECONTEXT exportsPageContext;
    
                memset(&exportsPageContext, 0, sizeof(PV_EXPORTS_PAGECONTEXT));
                exportsPageContext.FreePropPageContext = FALSE;
                exportsPageContext.Context = ULongToPtr(PH_GET_IMAGE_EXPORTS_ARM64X);
    
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PEEXPORTS),
                    PvPeExportsDlgProc,
                    &exportsPageContext
                    );
                PvAddPropPage(propContext, newPage);
                PhDeleteMappedImageExports(&exports);
            }
    
            // Resources page
            if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_RESOURCE, &entry)))
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PERESOURCES),
                    PvPeResourcesDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // CLR page
            if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR, &entry)) &&
                NT_SUCCESS(PhMappedImageRvaToVa(&PvMappedImage, entry->VirtualAddress, (PVOID *)&PvImageCor20Header)))
            {
                NTSTATUS status = STATUS_SUCCESS;
    
                __try
                {
                    PhProbeAddress(
                        PvImageCor20Header,
                        sizeof(IMAGE_COR20_HEADER),
                        PvMappedImage.ViewBase,
                        PvMappedImage.ViewSize,
                        4
                        );
                }
                __except (EXCEPTION_EXECUTE_HANDLER)
                {
                    status = GetExceptionCode();
                }
    
                if (NT_SUCCESS(status))
                {
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PECLR),
                        PvpPeClrDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
    
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PECLRIMPORTS),
                        PvpPeClrImportsDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
    
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PECLRTABLES),
                        PvPeClrTablesDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
                }
            }
    
            // CFG page
            if (PvMappedImage.NtHeaders->OptionalHeader.DllCharacteristics & IMAGE_DLLCHARACTERISTICS_GUARD_CF)
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PECFG),
                    PvpPeCgfDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // TLS page
            if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_TLS, &entry)))
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_TLS),
                    PvpPeTlsDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // ProdId page
            {
                ULONG imageDosStubLength = ((PIMAGE_DOS_HEADER)PvMappedImage.ViewBase)->e_lfanew - RTL_SIZEOF_THROUGH_FIELD(IMAGE_DOS_HEADER, e_lfanew);
    
                if (imageDosStubLength != 0 && imageDosStubLength != 64)
                {
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PEPRODID),
                        PvpPeProdIdDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
                }
            }
    
            {
                BOOLEAN hasExceptions = FALSE;
                BOOLEAN hasExceptionsArm64X = FALSE;
    
                if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
                {
                    if (NT_SUCCESS(PhGetMappedImageLoadConfig32(&PvMappedImage, &config32)) &&
                        RTL_CONTAINS_FIELD(config32, config32->Size, SEHandlerCount))
                    {
                        if (config32->SEHandlerCount && config32->SEHandlerTable)
                            hasExceptions = TRUE;
                    }
                }
                else
                {
                    if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_EXCEPTION, &entry)))
                    {
                        IMAGE_DATA_DIRECTORY entryArm64X;
    
                        hasExceptions = TRUE;
    
                        if (NT_SUCCESS(PhRelocateMappedImageDataEntryARM64X(&PvMappedImage, entry, &entryArm64X)))
                            hasExceptionsArm64X = TRUE;
                    }
                }
    
                // Exceptions page
                if (hasExceptions)
                {
                    PV_EXCEPTIONS_PAGECONTEXT exceptionsPageContext;
    
                    memset(&exceptionsPageContext, 0, sizeof(PV_EXPORTS_PAGECONTEXT));
                    exceptionsPageContext.FreePropPageContext = FALSE;
                    exceptionsPageContext.Context = ULongToPtr(0); // PhGetMappedImageExceptionsEx with no flags
    
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PEEXCEPTIONS),
                        PvpPeExceptionDlgProc,
                        &exceptionsPageContext
                        );
                    PvAddPropPage(propContext, newPage);
                }
    
                // Exceptions ARM64X page
                if (hasExceptionsArm64X)
                {
                    PV_EXCEPTIONS_PAGECONTEXT exceptionsPageContext;
    
                    memset(&exceptionsPageContext, 0, sizeof(PV_EXPORTS_PAGECONTEXT));
                    exceptionsPageContext.FreePropPageContext = FALSE;
                    exceptionsPageContext.Context = ULongToPtr(PH_GET_IMAGE_EXCEPTIONS_ARM64X);
    
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PEEXCEPTIONS),
                        PvpPeExceptionDlgProc,
                        &exceptionsPageContext
                        );
                    PvAddPropPage(propContext, newPage);
                }
            }
    
            // Relocations page
            {
                if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_BASERELOC, &entry)))
                {
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PERELOCATIONS),
                        PvpPeRelocationDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
                }
            }
    
            // Certificates page
            if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_SECURITY, &entry)))
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PESECURITY),
                    PvpPeSecurityDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Debug page
            if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_DEBUG, &entry)))
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PEDEBUG),
                    PvpPeDebugDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Volatile page
            {
                BOOLEAN valid = FALSE;
    
                if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
                {
                    if (NT_SUCCESS(PhGetMappedImageLoadConfig32(&PvMappedImage, &config32)) &&
                        RTL_CONTAINS_FIELD(config32, config32->Size, VolatileMetadataPointer))
                    {
                        if (config32->VolatileMetadataPointer)
                            valid = TRUE;
                    }
                }
                else
                {
                    if (NT_SUCCESS(PhGetMappedImageLoadConfig64(&PvMappedImage, &config64)) &&
                        RTL_CONTAINS_FIELD(config64, config64->Size, VolatileMetadataPointer))
                    {
                        if (config64->VolatileMetadataPointer)
                            valid = TRUE;
                    }
                }
    
                if (valid)
                {
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PEVOLATILE),
                        PvpPeVolatileDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
                }
            }
    
            // EH continuation page
            {
                BOOLEAN has_ehcont = FALSE;
    
                if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
                {
                    if (NT_SUCCESS(PhGetMappedImageLoadConfig32(&PvMappedImage, &config32)) &&
                        RTL_CONTAINS_FIELD(config32, config32->Size, GuardEHContinuationCount))
                    {
                        if (config32->GuardEHContinuationTable && config32->GuardEHContinuationCount)
                            has_ehcont = TRUE;
                    }
                }
                else
                {
                    if (NT_SUCCESS(PhGetMappedImageLoadConfig64(&PvMappedImage, &config64)) &&
                        RTL_CONTAINS_FIELD(config64, config64->Size, GuardEHContinuationCount))
                    {
                        if (config64->GuardEHContinuationTable && config64->GuardEHContinuationCount)
                            has_ehcont = TRUE;
                    }
                }
    
                if (has_ehcont)
                {
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PEEHCONT),
                        PvpPeEhContDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
                }
            }
    
            // Debug POGO page
            {
                BOOLEAN debugPogoValid = FALSE;
                PVOID debugEntry;
    
                if (NT_SUCCESS(PhGetMappedImageDebugEntryByType(
                    &PvMappedImage,
                    IMAGE_DEBUG_TYPE_POGO,
                    NULL,
                    &debugEntry
                    )))
                {
                    debugPogoValid = TRUE;
                }
    
                if (debugPogoValid)
                {
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PEDEBUGPOGO),
                        PvpPeDebugPogoDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
    
                    newPage = PvCreatePropPageContext(
                        MAKEINTRESOURCE(IDD_PEDEBUGCRT),
                        PvpPeDebugCrtDlgProc,
                        NULL
                        );
                    PvAddPropPage(propContext, newPage);
                }
            }
    
            // Properties page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PEPROPSTORAGE),
                    PvpPePropStoreDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Extended attributes page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PEATTR),
                    PvpPeExtendedAttributesDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Streams page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PESTREAMS),
                    PvpPeStreamsDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Layout page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PELAYOUT),
                    PvpPeLayoutDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Links page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PELINKS),
                    PvpPeLinksDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Processes page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PIDS),
                    PvpPeProcessesDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Hashes page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PEHASHES),
                    PvpPeHashesDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Text preview page
            {
                //newPage = PvCreatePropPageContext(
                //    MAKEINTRESOURCE(IDD_PEPREVIEW),
                //    PvpPePreviewDlgProc,
                //    NULL
                //    );
                //PvAddPropPage(propContext, newPage);
            }
    
            // Symbols page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_PESYMBOLS),
                    PvpSymbolsDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            // Strings page
            {
                newPage = PvCreatePropPageContext(
                    MAKEINTRESOURCE(IDD_STRINGS),
                    PvStringsDlgProc,
                    NULL
                    );
                PvAddPropPage(propContext, newPage);
            }
    
            PhModalPropertySheet(&propContext->PropSheetHeader);
    
    
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        PhShowStatus(NULL, L"Unable to read the mapped image.", GetExceptionCode(), 0);
    }

    PhClearReference(&fileName);
    PhDeleteMappedImageExports(&exports);
    if (propContext) PhDereferenceObject(propContext);
}

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS CheckSumImageThreadStart(
    _In_ PVOID Parameter
    )
{
    HWND windowHandle = Parameter;
    ULONG checkSum;

    checkSum = PhCheckSumMappedImage(&PvMappedImage);

    PostMessage(windowHandle, PVM_CHECKSUM_DONE, checkSum, 0);

    return STATUS_SUCCESS;
}

PPH_STRING PvGetRelativeTimeString(
    _In_ PLARGE_INTEGER Time
    )
{
    LARGE_INTEGER time;
    LARGE_INTEGER currentTime;
    SYSTEMTIME timeFields;
    PPH_STRING timeRelativeString;
    PPH_STRING timeString;

    time = *Time;
    PhQuerySystemTime(&currentTime);
    timeRelativeString = PH_AUTO(PhFormatTimeSpanRelative(currentTime.QuadPart - time.QuadPart));

    PhLargeIntegerToLocalSystemTime(&timeFields, &time);
    timeString = PhaFormatDateTime(&timeFields);

    return PhFormatString(L"%s (%s ago)", timeString->Buffer, timeRelativeString->Buffer);
}

_Success_(return == VrTrusted)
VERIFY_RESULT PvpVerifyFileWithAdditionalCatalog(
    _In_ PPH_STRING FileName,
    _In_ ULONG Flags,
    _In_opt_ HWND hWnd,
    _Out_opt_ PPH_STRING *SignerName
    )
{
    static CONST PH_STRINGREF codeIntegrityFileName = PH_STRINGREF_INIT(L"\\AppxMetadata\\CodeIntegrity.cat");
    static CONST PH_STRINGREF windowsAppsPathSr = PH_STRINGREF_INIT(L"%ProgramFiles%\\WindowsApps\\");
    NTSTATUS status;
    HANDLE fileHandle;
    VERIFY_RESULT result;
    PH_VERIFY_FILE_INFO info;
    PPH_STRING windowsAppsPath;
    PPH_STRING additionalCatalogFileName = NULL;
    PCERT_CONTEXT *signatures;
    ULONG numberOfSignatures;

    status = PhCreateFileWin32(
        &fileHandle,
        PhGetString(FileName),
        FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
        );

    if (!NT_SUCCESS(status))
    {
        signatures = NULL;
        numberOfSignatures = 0;
        return VrNoSignature;
    }

    memset(&info, 0, sizeof(PH_VERIFY_FILE_INFO));
    info.FileHandle = fileHandle;
    info.Flags = Flags;
    info.hWnd = hWnd;

    if (windowsAppsPath = PhExpandEnvironmentStrings(&windowsAppsPathSr))
    {
        if (PhStartsWithStringRef(&FileName->sr, &windowsAppsPath->sr, TRUE))
        {
            PH_STRINGREF remainingFileName;
            ULONG_PTR indexOfBackslash;
            PH_STRINGREF baseFileName;

            remainingFileName = FileName->sr;
            PhSkipStringRef(&remainingFileName, windowsAppsPath->Length);
            indexOfBackslash = PhFindCharInStringRef(&remainingFileName, OBJ_NAME_PATH_SEPARATOR, FALSE);

            if (indexOfBackslash != SIZE_MAX)
            {
                baseFileName.Buffer = FileName->Buffer;
                baseFileName.Length = windowsAppsPath->Length + indexOfBackslash * sizeof(WCHAR);
                additionalCatalogFileName = PhConcatStringRef2(&baseFileName, &codeIntegrityFileName);
            }
        }

        PhDereferenceObject(windowsAppsPath);
    }

    if (additionalCatalogFileName)
    {
        info.NumberOfCatalogFileNames = 1;
        info.CatalogFileNames = &additionalCatalogFileName->Buffer;
    }

    if (!NT_SUCCESS(PhVerifyFileEx(&info, &result, &signatures, &numberOfSignatures)))
    {
        result = VrNoSignature;
        signatures = NULL;
        numberOfSignatures = 0;
    }

    if (additionalCatalogFileName)
        PhDereferenceObject(additionalCatalogFileName);

    if (SignerName)
    {
        if (numberOfSignatures != 0)
            *SignerName = PhGetSignerNameFromCertificate(signatures[0]);
        else
            *SignerName = NULL;
    }

    PhFreeVerifySignatures(signatures, numberOfSignatures);

    NtClose(fileHandle);

    return result;
}

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS VerifyImageThreadStart(
    _In_ PVOID Parameter
    )
{
    HWND windowHandle;

    windowHandle = Parameter;
    PvImageVerifyResult = PvpVerifyFileWithAdditionalCatalog(PvFileName, PH_VERIFY_PREVENT_NETWORK_ACCESS, NULL, &PvImageSignerName);
    PostMessage(windowHandle, PVM_VERIFY_DONE, 0, 0);

    return STATUS_SUCCESS;
}

PPH_STRING PvpGetSectionCharacteristics(
    _In_ ULONG Characteristics
    )
{
    PH_STRING_BUILDER stringBuilder;
    WCHAR pointer[PH_PTR_STR_LEN_1];

    PhInitializeStringBuilder(&stringBuilder, 10);

    if (Characteristics & IMAGE_SCN_TYPE_NO_PAD)
        PhAppendStringBuilder2(&stringBuilder, L"No Padding, ");
    if (Characteristics & IMAGE_SCN_CNT_CODE)
        PhAppendStringBuilder2(&stringBuilder, L"Code, ");
    if (Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA)
        PhAppendStringBuilder2(&stringBuilder, L"Initialized data, ");
    if (Characteristics & IMAGE_SCN_CNT_UNINITIALIZED_DATA)
        PhAppendStringBuilder2(&stringBuilder, L"Uninitialized data, ");
    if (Characteristics & IMAGE_SCN_LNK_INFO)
        PhAppendStringBuilder2(&stringBuilder, L"Comments, ");
    if (Characteristics & IMAGE_SCN_LNK_REMOVE)
        PhAppendStringBuilder2(&stringBuilder, L"Excluded, ");
    if (Characteristics & IMAGE_SCN_LNK_COMDAT)
        PhAppendStringBuilder2(&stringBuilder, L"COMDAT, ");
    if (Characteristics & IMAGE_SCN_NO_DEFER_SPEC_EXC)
        PhAppendStringBuilder2(&stringBuilder, L"Speculative exceptions, ");
    if (Characteristics & IMAGE_SCN_GPREL)
        PhAppendStringBuilder2(&stringBuilder, L"GP relative, ");
    if (Characteristics & IMAGE_SCN_MEM_PURGEABLE)
        PhAppendStringBuilder2(&stringBuilder, L"Purgeable, ");
    if (Characteristics & IMAGE_SCN_MEM_LOCKED)
        PhAppendStringBuilder2(&stringBuilder, L"Locked, ");
    if (Characteristics & IMAGE_SCN_MEM_PRELOAD)
        PhAppendStringBuilder2(&stringBuilder, L"Preload, ");

    switch (Characteristics & IMAGE_SCN_ALIGN_MASK)
    {
    case IMAGE_SCN_ALIGN_1BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"1 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_2BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"2 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_4BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"4 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_8BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"8 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_16BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"16 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_32BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"32 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_64BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"64 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_128BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"128 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_256BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"256 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_512BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"512 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_1024BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"1024 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_2048BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"2048 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_4096BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"4096 alignment, ");
        break;
    case IMAGE_SCN_ALIGN_8192BYTES:
        PhAppendStringBuilder2(&stringBuilder, L"8192 alignment, ");
        break;
    }

    if (Characteristics & IMAGE_SCN_LNK_NRELOC_OVFL)
        PhAppendStringBuilder2(&stringBuilder, L"Extended relocations, ");
    if (Characteristics & IMAGE_SCN_MEM_DISCARDABLE)
        PhAppendStringBuilder2(&stringBuilder, L"Discardable, ");
    if (Characteristics & IMAGE_SCN_MEM_NOT_CACHED)
        PhAppendStringBuilder2(&stringBuilder, L"Not cachable, ");
    if (Characteristics & IMAGE_SCN_MEM_NOT_PAGED)
        PhAppendStringBuilder2(&stringBuilder, L"Not pageable, ");
    if (Characteristics & IMAGE_SCN_MEM_SHARED)
        PhAppendStringBuilder2(&stringBuilder, L"Shareable, ");
    if (Characteristics & IMAGE_SCN_MEM_EXECUTE)
        PhAppendStringBuilder2(&stringBuilder, L"Executable, ");
    if (Characteristics & IMAGE_SCN_MEM_READ)
        PhAppendStringBuilder2(&stringBuilder, L"Readable, ");
    if (Characteristics & IMAGE_SCN_MEM_WRITE)
        PhAppendStringBuilder2(&stringBuilder, L"Writeable, ");

    if (PhEndsWithString2(stringBuilder.String, L", ", FALSE))
        PhRemoveEndStringBuilder(&stringBuilder, 2);

    PhPrintPointer(pointer, UlongToPtr(Characteristics));
    PhAppendFormatStringBuilder(&stringBuilder, L" (%s)", pointer);

    return PhFinalStringBuilderString(&stringBuilder);
}

static LRESULT CALLBACK PvpPeImageIconSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _In_ UINT_PTR SubclassId,
    _In_ DWORD_PTR Context
    )
{
    UNREFERENCED_PARAMETER(Context);

    switch (Message)
    {
    case WM_PAINT:
        {
            PAINTSTRUCT paint;
            RECT rect;
            HDC dc;
            HICON icon;
            COLORREF backgroundColor;
            COLORREF oldBrushColor;

            icon = Static_GetIcon(WindowHandle, 0);
            dc = BeginPaint(WindowHandle, &paint);
            PhGetClientRect(WindowHandle, &rect);
            backgroundColor = PvThemeEnabled() ? PvGetThemeColors()->ChipBackground : GetSysColor(COLOR_WINDOW);
            oldBrushColor = SetDCBrushColor(dc, backgroundColor);
            FillRect(dc, &rect, GetStockBrush(DC_BRUSH));
            SetDCBrushColor(dc, oldBrushColor);

            if (icon)
                DrawIconEx(dc, 0, 0, icon, rect.right, rect.bottom, 0, NULL, DI_NORMAL);

            EndPaint(WindowHandle, &paint);
            return 0;
        }
    case WM_NCDESTROY:
        RemoveWindowSubclass(WindowHandle, PvpPeImageIconSubclassProc, SubclassId);
        break;
    }

    return DefSubclassProc(WindowHandle, Message, WParam, LParam);
}

static VOID PvpUpdatePeImageIcon(
    _In_ PPVP_PE_GENERAL_CONTEXT Context
    )
{
    HICON icon = NULL;
    BOOLEAN iconShared = FALSE;
    LONG dpiValue;

    dpiValue = PhGetWindowDpi(Context->WindowHandle);

    if (!NT_SUCCESS(PhExtractIconEx(
        &PvFileName->sr,
        FALSE,
        0,
        PhGetSystemMetrics(SM_CXICON, dpiValue),
        PhGetSystemMetrics(SM_CYICON, dpiValue),
        0,
        0,
        &icon,
        NULL
        )) || !icon)
    {
        PhGetStockApplicationIcon(NULL, &icon, dpiValue);
        iconShared = TRUE;
    }

    if (icon)
    {
        Static_SetIcon(GetDlgItem(Context->WindowHandle, IDC_FILEICON), icon);

        if (Context->FileIcon && !Context->FileIconShared)
            DestroyIcon(Context->FileIcon);

        Context->FileIcon = icon;
        Context->FileIconShared = iconShared;
    }
}

// The file name on the hero card is the loudest text on the page, so it gets a
// larger semibold font while everything else keeps the dialog font. Re-created on a
// DPI change because the height is scaled.
// The hero card edits otherwise take a font-dependent left margin, which shifts the
// larger title right of the company line, the signer link and the version. Runs after
// every font change since WM_SETFONT recalculates the margins. (dmex)
static VOID PvpUpdatePeImageTextMargins(
    _In_ PPVP_PE_GENERAL_CONTEXT Context
    )
{
    static CONST ULONG controlIds[] = { IDC_NAME, IDC_COMPANYNAME, IDC_VERSION };
    HWND controlHandle;

    for (ULONG i = 0; i < RTL_NUMBER_OF(controlIds); i++)
    {
        if (controlHandle = GetDlgItem(Context->WindowHandle, controlIds[i]))
        {
            SendMessage(controlHandle, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
        }
    }
}

static VOID PvpUpdatePeImageTitleFont(
    _In_ PPVP_PE_GENERAL_CONTEXT Context
    )
{
    NONCLIENTMETRICS metrics = { sizeof(NONCLIENTMETRICS) };
    HWND controlHandle;
    HFONT fontHandle;
    LONG dpiValue;

    if (!(controlHandle = GetDlgItem(Context->WindowHandle, IDC_NAME)))
        return;

    dpiValue = PhGetWindowDpi(Context->WindowHandle);

    if (!PhGetSystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, dpiValue))
        return;

    metrics.lfMessageFont.lfHeight = PhScaleToDisplay(-15, dpiValue);
    metrics.lfMessageFont.lfWeight = FW_SEMIBOLD;

    if (!(fontHandle = CreateFontIndirect(&metrics.lfMessageFont)))
        return;

    SetWindowFont(controlHandle, fontHandle, TRUE);

    if (Context->TitleFont)
        DeleteFont(Context->TitleFont);

    Context->TitleFont = fontHandle;
}

// Paints the hero card behind the file icon, name, company and version. IDC_FILE is
// kept as the layout anchor only - the frame it used to draw is replaced by this
// rounded surface. (dmex)
static VOID NTAPI PvpDrawPeImageHeroCard(
    _In_ HWND WindowHandle,
    _In_ HDC Hdc
    )
{
    PPVP_PE_GENERAL_CONTEXT Context;
    PCPV_THEME_COLORS colors;
    HWND controlHandle;
    LONG dpiValue;
    LONG radius;
    LONG padding;
    RECT cardRect;
    RECT clipRect;
    RECT visibleRect;

    if (!PvThemeEnabled())
        return;

    // The shapes are anchored to controls, so they are drawn whole; the clip box only
    // decides which of them the invalid region touches. (dmex)
    if (GetClipBox(Hdc, &clipRect) <= NULLREGION)
        return;

    // Reached from the theme's erase callback rather than the dialog procedure, so the
    // page context is picked up from the window here. (dmex)
    if (!(Context = PhGetWindowContext(WindowHandle, PH_WINDOW_CONTEXT_DEFAULT)))
        return;

    if (!(controlHandle = GetDlgItem(Context->WindowHandle, IDC_FILE)))
        return;

    colors = PvGetThemeColors();
    dpiValue = PhGetWindowDpi(Context->WindowHandle);
    radius = PhScaleToDisplay(PV_CARD_CORNER_RADIUS, dpiValue);
    padding = PhScaleToDisplay(6, dpiValue);

    if (!PhGetWindowRect(controlHandle, &cardRect))
        return;

    MapWindowRect(NULL, Context->WindowHandle, &cardRect);

    if (PhIntersectRect(&visibleRect, &cardRect, &clipRect))
        PvThemeFillRoundRect(Hdc, &cardRect, colors->CardBackground, colors->CardBorder, radius);

    // A tile behind the file icon, one step off the card, so the icon has a seat
    // rather than floating on the surface.
    if (controlHandle = GetDlgItem(Context->WindowHandle, IDC_FILEICON))
    {
        RECT iconRect;

        if (PhGetWindowRect(controlHandle, &iconRect))
        {
            MapWindowRect(NULL, Context->WindowHandle, &iconRect);
            InflateRect(&iconRect, padding, padding);

            if (PhIntersectRect(&visibleRect, &iconRect, &clipRect))
            {
                PvThemeFillRoundRect(
                    Hdc,
                    &iconRect,
                    colors->ChipBackground,
                    colors->ChipBackground,
                    radius
                    );
            }
        }
    }
}

VOID PvpSetPeImageVersionInfo(
    _In_ HWND WindowHandle
    )
{
    PPH_STRING string;

    //if (PhGetIntegerSetting(L"EnableVersionSupport"))
    //    PhInitializeImageVersionInfo2(&PvImageVersionInfo, PvFileName->Buffer);
    //else
    PhInitializeImageVersionInfo(&PvImageVersionInfo, PvFileName->Buffer);

    string = PhConcatStrings2(L"(Verifying...) ", PvpGetStringOrNa(PvImageVersionInfo.CompanyName));
    PhSetDialogItemText(WindowHandle, IDC_NAME, PvpGetStringOrNa(PvImageVersionInfo.FileDescription));
    PhSetDialogItemText(WindowHandle, IDC_COMPANYNAME, string->Buffer);
    PhSetDialogItemText(WindowHandle, IDC_VERSION, PvpGetStringOrNa(PvImageVersionInfo.FileVersion));

    PhQueueItemWorkQueue(PhGetGlobalWorkQueue(), VerifyImageThreadStart, WindowHandle);

    PhDereferenceObject(string);
}

VOID PvpSetPeImageMachineType(
    _In_ HWND ListViewHandle
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;

    if (!NT_SUCCESS(CopyPeHeaders(&PvMappedImage, &headers)))
        return;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    ULONG machine;
    PWSTR type;

    if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        machine = mappedImage.NtHeaders32->FileHeader.Machine;
    else
        machine = mappedImage.NtHeaders->FileHeader.Machine;

    switch (machine)
    {
    case IMAGE_FILE_MACHINE_I386:
        type = PhGetMappedImageCHPEVersion(&mappedImage) ? L"i386 (CHPE)" : L"i386";
        break;
    case IMAGE_FILE_MACHINE_AMD64:
        type = PhGetMappedImageCHPEVersion(&mappedImage) ? L"AMD64 (ARM64X)" : L"AMD64";
        break;
    case IMAGE_FILE_MACHINE_IA64:
        type = L"IA64";
        break;
    case IMAGE_FILE_MACHINE_ARMNT:
        type = L"ARM Thumb-2";
        break;
    case IMAGE_FILE_MACHINE_ARM64:
        type = PhGetMappedImageCHPEVersion(&mappedImage) ? L"ARM64 (ARM64X)" : L"ARM64";
        break;
    default:
        type = L"Unknown";
        break;
    }

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_NAME, 1, type);
}

VOID PvpSetPeImageTimeStamp(
    _In_ HWND ListViewHandle
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;

    if (!NT_SUCCESS(CopyPeHeaders(&PvMappedImage, &headers)))
        return;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    LARGE_INTEGER time;
    SYSTEMTIME timeFields;
    PPH_STRING string;
    PPH_STRING reverseTimeStamp;

    PhSecondsSince1970ToTime(mappedImage.NtHeaders->FileHeader.TimeDateStamp, &time);

    if (NT_SUCCESS(PhGetMappedImageDebugEntryByType(
        &mappedImage,
        IMAGE_DEBUG_TYPE_REPRO,
        NULL,
        NULL
        )))
    {
        PhLargeIntegerToLocalSystemTime(&timeFields, &time);
        string = PhFormatDateTime(&timeFields);

        if (mappedImage.NtHeaders->FileHeader.TimeDateStamp)
        {
            reverseTimeStamp = PhBufferToHexStringEx(
                (PBYTE)&mappedImage.NtHeaders->FileHeader.TimeDateStamp,
                sizeof(ULONG),
                FALSE
                );

            PhMoveReference(&string, PhFormatString(
                L"%s (0x%lx) (0x%s) (deterministic)",
                PhGetStringOrEmpty(string),
                mappedImage.NtHeaders->FileHeader.TimeDateStamp,
                reverseTimeStamp->Buffer
                ));

            PhDereferenceObject(reverseTimeStamp);
        }
        else
        {
            PhMoveReference(&string, PhFormatString(
                L"%s (deterministic)",
                PhGetStringOrEmpty(string)
                ));
        }
    }
    else
    {
        string = PvGetRelativeTimeString(&time);
    }

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_TIMESTAMP, 1, PhGetStringOrEmpty(string));
    PhDereferenceObject(string);
}

VOID PvpSetPeImageBaseAddress(
    _In_ HWND ListViewHandle
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;

    if (!NT_SUCCESS(CopyPeHeaders(&PvMappedImage, &headers)))
        return;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    ULONGLONG imagebase;
    PPH_STRING string;

    if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        imagebase = mappedImage.NtHeaders32->OptionalHeader.ImageBase;
    else
        imagebase = mappedImage.NtHeaders->OptionalHeader.ImageBase;

    string = PhFormatString(L"0x%llx", imagebase);
    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_IMAGEBASE, 1, string->Buffer);
    PhDereferenceObject(string);
}

VOID PvpSetPeImageSize(
    _In_ HWND ListViewHandle
    )
{
    PPH_STRING string;
    ULONG lastRawDataAddress = 0;
    ULONG64 lastRawDataOffset = 0;

    // https://reverseengineering.stackexchange.com/questions/2014/how-can-one-extract-the-appended-data-of-a-portable-executable/2015#2015

    for (ULONG i = 0; i < PvMappedImage.NumberOfSections; i++)
    {
        if (PvMappedImage.Sections[i].PointerToRawData > lastRawDataAddress)
        {
            lastRawDataAddress = PvMappedImage.Sections[i].PointerToRawData;
            lastRawDataOffset = UInt32Add32To64(lastRawDataAddress, PvMappedImage.Sections[i].SizeOfRawData);
        }
    }

    if (PvMappedImage.ViewSize != lastRawDataOffset)
    {
        BOOLEAN success = FALSE;
        PIMAGE_DATA_DIRECTORY dataDirectory;

        if (NT_SUCCESS(PhGetMappedImageDataDirectory(
            &PvMappedImage,
            IMAGE_DIRECTORY_ENTRY_SECURITY,
            &dataDirectory
            )))
        {
            if ((lastRawDataOffset + dataDirectory->Size == PvMappedImage.ViewSize) &&
                (lastRawDataOffset == dataDirectory->VirtualAddress))
            {
                success = TRUE;
            }
        }

        if (success)
        {
            string = PhFormatSize(PvMappedImage.ViewSize, ULONG_MAX);
        }
        else
        {
            WCHAR pointer[PH_PTR_STR_LEN_1];

            PhPrintPointer(pointer, UlongToPtr(lastRawDataAddress));

            string = PhFormatString(
                L"%s (incorrect, %s) (overlay, %s - %s)",
                PhaFormatSize(lastRawDataOffset, ULONG_MAX)->Buffer,
                PhaFormatSize(PvMappedImage.ViewSize, ULONG_MAX)->Buffer,
                pointer,
                PhaFormatSize(PvMappedImage.ViewSize - lastRawDataOffset, ULONG_MAX)->Buffer
                );
        }
    }
    else
    {
        string = PhFormatSize(PvMappedImage.ViewSize, ULONG_MAX);
    }

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_IMAGESIZE, 1, string->Buffer);
    PhDereferenceObject(string);
}

typedef struct _PVP_ENTROPY_RESULT
{
    FLOAT ImageEntropy;
    FLOAT ImageAvgMean;
    FLOAT ImageVariance;
} PVP_ENTROPY_RESULT, *PPVP_ENTROPY_RESULT;

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS PvpEntropyImageThreadStart(
    _In_ PVOID Parameter
    )
{
    HWND windowHandle = Parameter;
    PPVP_ENTROPY_RESULT result;
    FLOAT imageEntropy = 0.0f;
    FLOAT imageAvgMean = 0.0f;
    FLOAT imageVariance = 0.0f;

    PhGetMappedImageEntropy(
        &PvMappedImage,
        &imageEntropy,
        &imageAvgMean,
        &imageVariance
        );

    result = PhAllocateZero(sizeof(PVP_ENTROPY_RESULT));
    result->ImageEntropy = imageEntropy;
    result->ImageAvgMean = imageAvgMean;
    result->ImageVariance = imageVariance;

    PostMessage(windowHandle, PVM_ENTROPY_DONE, 0, (LPARAM)result);

    return STATUS_SUCCESS;
}

VOID PvpSetPeImageEntropy(
    _In_ HWND WindowHandle,
    _In_ HWND ListViewHandle
    )
{
    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_ENTROPY, 1, L"Calculating...");

    PhQueueItemWorkQueue(PhGetGlobalWorkQueue(), PvpEntropyImageThreadStart, WindowHandle);
}

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS PvpEntryPointImageThreadStart(
    _In_ PVOID Parameter
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;

    NTSTATUS mappedReadStatus = CopyPeHeaders(&PvMappedImage, &headers);

    if (!NT_SUCCESS(mappedReadStatus))
        return mappedReadStatus;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    ULONG addressOfEntryPoint;
    PPH_STRING string;
    PPH_STRING symbol = NULL;
    PPH_STRING symbolName = NULL;
    PPH_STRING fileName = NULL;
    PH_SYMBOL_RESOLVE_LEVEL symbolResolveLevel = PhsrlInvalid;
    ULONG64 displacement = 0;

    if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        addressOfEntryPoint = mappedImage.NtHeaders32->OptionalHeader.AddressOfEntryPoint;
    else
        addressOfEntryPoint = mappedImage.NtHeaders->OptionalHeader.AddressOfEntryPoint;

    if (addressOfEntryPoint)
    {
        if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        {
            symbol = PhGetSymbolFromAddress(
                PvSymbolProvider,
                PTR_ADD_OFFSET(UlongToPtr(mappedImage.NtHeaders32->OptionalHeader.ImageBase), addressOfEntryPoint),
                &symbolResolveLevel,
                &fileName,
                &symbolName,
                &displacement
                );
        }
        else
        {
            symbol = PhGetSymbolFromAddress(
                PvSymbolProvider,
                PTR_ADD_OFFSET(mappedImage.NtHeaders->OptionalHeader.ImageBase, addressOfEntryPoint),
                &symbolResolveLevel,
                &fileName,
                &symbolName,
                &displacement
                );
        }
    }

    switch (symbolResolveLevel)
    {
    case PhsrlFunction:
        {
            if (displacement)
                string = PhFormatString(L"0x%I32x (%s+0x%llx)", addressOfEntryPoint, PhGetStringOrEmpty(symbolName), displacement);
            else
                string = PhFormatString(L"0x%I32x (%s)", addressOfEntryPoint, PhGetStringOrEmpty(symbolName));
        }
        break;
    case PhsrlModule:
    case PhsrlAddress:
        string = PhFormatString(L"0x%I32x", addressOfEntryPoint);
        break;
    default:
    case PhsrlInvalid:
        string = PhFormatString(L"0x%I32x", addressOfEntryPoint);
        break;
    }

    // The page owns the listview and is the shell's model, so the value goes back to
    // the dialog thread rather than being written from here. (dmex)
    PostMessage((HWND)Parameter, PVM_ENTRYPOINT_DONE, 0, (LPARAM)string);

    PhClearReference(&symbolName);
    PhClearReference(&symbol);
    return STATUS_SUCCESS;
}

VOID PvpSetPeImageEntryPoint(
    _In_ HWND WindowHandle,
    _In_ HWND ListViewHandle
    )
{
    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_ENTRYPOINT, 1, L"Resolving...");

    PhQueueItemWorkQueue(PhGetGlobalWorkQueue(), PvpEntryPointImageThreadStart, WindowHandle);
}

VOID PvpSetPeImageCheckSum(
    _In_ HWND WindowHandle,
    _In_ HWND ListViewHandle
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;

    if (!NT_SUCCESS(CopyPeHeaders(&PvMappedImage, &headers)))
        return;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    PPH_STRING string;

    string = PhFormatString(L"0x%I32x (verifying...)", mappedImage.NtHeaders->OptionalHeader.CheckSum); // same for 32-bit and 64-bit images

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CHECKSUM, 1, string->Buffer);

    PhQueueItemWorkQueue(PhGetGlobalWorkQueue(), CheckSumImageThreadStart, WindowHandle);

    PhDereferenceObject(string);
}

VOID PvpSetPeImageSpareHeaderBytes(
    _In_ HWND ListViewHandle
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;
    ULONG ntHeadersOffset = PtrToUlong(PTR_SUB_OFFSET(PvMappedImage.NtHeaders, PvMappedImage.ViewBase));

    if (!NT_SUCCESS(CopyPeHeaders(&PvMappedImage, &headers)))
        return;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        ULONG nativeHeadersLength = ntHeadersOffset;
        ULONG optionalHeadersLength = UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader) + mappedImage.NtHeaders32->FileHeader.SizeOfOptionalHeader;
        ULONG sectionsLength = mappedImage.NtHeaders32->FileHeader.NumberOfSections * IMAGE_SIZEOF_SECTION_HEADER;
        ULONG totalLength = nativeHeadersLength + optionalHeadersLength + sectionsLength;
        ULONG spareLength = (mappedImage.NtHeaders32->OptionalHeader.SizeOfHeaders - totalLength);

        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_HEADERSPARE, 1, PhaFormatSize(spareLength, ULONG_MAX)->Buffer);
    }
    else if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        ULONG nativeHeadersLength = ntHeadersOffset;
        ULONG optionalHeadersLength = UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader) + mappedImage.NtHeaders->FileHeader.SizeOfOptionalHeader;
        ULONG sectionsLength = mappedImage.NtHeaders->FileHeader.NumberOfSections * IMAGE_SIZEOF_SECTION_HEADER;
        ULONG totalLength = nativeHeadersLength + optionalHeadersLength + sectionsLength;
        ULONG spareLength = (mappedImage.NtHeaders->OptionalHeader.SizeOfHeaders - totalLength);

        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_HEADERSPARE, 1, PhaFormatSize(spareLength, ULONG_MAX)->Buffer);
    }
}

VOID PvpSetPeImageSectionSlackBytes(
    _In_ HWND ListViewHandle
    )
{
    ULONG64 slackLength = 0;

    __try
    {
        for (ULONG i = 0; i < PvMappedImage.NumberOfSections; i++)
        {
            PIMAGE_SECTION_HEADER section = &PvMappedImage.Sections[i];

            if (section->SizeOfRawData > section->Misc.VirtualSize)
                slackLength += UInt32Sub32To64(section->SizeOfRawData, section->Misc.VirtualSize);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return;
    }

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_SECTIONSLACK, 1, PhaFormatSize(slackLength, ULONG_MAX)->Buffer);
}

VOID PvpSetPeImageSubsystem(
    _In_ HWND ListViewHandle
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;

    if (!NT_SUCCESS(CopyPeHeaders(&PvMappedImage, &headers)))
        return;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    ULONG subsystem;
    PWSTR type;

    if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        subsystem = mappedImage.NtHeaders32->OptionalHeader.Subsystem;
    else
        subsystem = mappedImage.NtHeaders->OptionalHeader.Subsystem;

    switch (subsystem)
    {
    case IMAGE_SUBSYSTEM_NATIVE:
        type = L"Native";
        break;
    case IMAGE_SUBSYSTEM_WINDOWS_GUI:
        type = L"Windows GUI";
        break;
    case IMAGE_SUBSYSTEM_WINDOWS_CUI:
        type = L"Windows CUI";
        break;
    case IMAGE_SUBSYSTEM_OS2_CUI:
        type = L"OS/2 CUI";
        break;
    case IMAGE_SUBSYSTEM_POSIX_CUI:
        type = L"POSIX CUI";
        break;
    case IMAGE_SUBSYSTEM_WINDOWS_CE_GUI:
        type = L"Windows CE CUI";
        break;
    case IMAGE_SUBSYSTEM_EFI_APPLICATION:
        type = L"EFI Application";
        break;
    case IMAGE_SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER:
        type = L"EFI Boot Service Driver";
        break;
    case IMAGE_SUBSYSTEM_EFI_RUNTIME_DRIVER:
        type = L"EFI Runtime Driver";
        break;
    case IMAGE_SUBSYSTEM_EFI_ROM:
        type = L"EFI ROM";
        break;
    case IMAGE_SUBSYSTEM_XBOX:
        type = L"Xbox";
        break;
    case IMAGE_SUBSYSTEM_WINDOWS_BOOT_APPLICATION:
        type = L"Windows Boot Application";
        break;
    default:
        type = L"Unknown";
        break;
    }

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_SUBSYSTEM, 1, type);
    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_SUBSYSTEMVERSION, 1, PhaFormatString(
        L"%u.%u",
        mappedImage.NtHeaders->OptionalHeader.MajorSubsystemVersion, // same for 32-bit and 64-bit images
        mappedImage.NtHeaders->OptionalHeader.MinorSubsystemVersion
        )->Buffer);
}

VOID PvpSetPeImageCharacteristics(
    _In_ HWND ListViewHandle
    )
{
    IMAGE_NT_HEADERS64 headers = { 0 };
    PH_MAPPED_IMAGE mappedImage = PvMappedImage;

    if (!NT_SUCCESS(CopyPeHeaders(&PvMappedImage, &headers)))
        return;

    mappedImage.NtHeaders = (PIMAGE_NT_HEADERS)&headers;

    ULONG characteristics;
    ULONG characteristicsDll;
    PH_STRING_BUILDER stringBuilder;
    ULONG debugEntryLength;
    PVOID debugEntry;
    //WCHAR pointer[PH_PTR_STR_LEN_1];

    if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        characteristics = mappedImage.NtHeaders32->FileHeader.Characteristics;
    else
        characteristics = mappedImage.NtHeaders->FileHeader.Characteristics;

    if (mappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        characteristicsDll = mappedImage.NtHeaders32->OptionalHeader.DllCharacteristics;
    else
        characteristicsDll = mappedImage.NtHeaders->OptionalHeader.DllCharacteristics;

    PhInitializeStringBuilder(&stringBuilder, 10);

    if (characteristics & IMAGE_FILE_EXECUTABLE_IMAGE)
        PhAppendStringBuilder2(&stringBuilder, L"Executable, ");
    if (characteristics & IMAGE_FILE_DLL)
        PhAppendStringBuilder2(&stringBuilder, L"DLL, ");
    if (characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE)
        PhAppendStringBuilder2(&stringBuilder, L"Large address aware, ");
    if (characteristics & IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP)
        PhAppendStringBuilder2(&stringBuilder, L"Removable run from swap, ");
    if (characteristics & IMAGE_FILE_NET_RUN_FROM_SWAP)
        PhAppendStringBuilder2(&stringBuilder, L"Net run from swap, ");
    if (characteristics & IMAGE_FILE_SYSTEM)
        PhAppendStringBuilder2(&stringBuilder, L"System, ");
    if (characteristics & IMAGE_FILE_UP_SYSTEM_ONLY)
        PhAppendStringBuilder2(&stringBuilder, L"Uni-processor only, ");

    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA)
        PhAppendStringBuilder2(&stringBuilder, L"High entropy VA, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE)
        PhAppendStringBuilder2(&stringBuilder, L"Dynamic base, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY)
        PhAppendStringBuilder2(&stringBuilder, L"Force integrity check, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_NX_COMPAT)
        PhAppendStringBuilder2(&stringBuilder, L"NX compatible, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_NO_ISOLATION)
        PhAppendStringBuilder2(&stringBuilder, L"No isolation, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_NO_SEH)
        PhAppendStringBuilder2(&stringBuilder, L"No SEH, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_NO_BIND)
        PhAppendStringBuilder2(&stringBuilder, L"Do not bind, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_APPCONTAINER)
        PhAppendStringBuilder2(&stringBuilder, L"AppContainer, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_WDM_DRIVER)
        PhAppendStringBuilder2(&stringBuilder, L"WDM driver, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_GUARD_CF)
        PhAppendStringBuilder2(&stringBuilder, L"Control Flow Guard, ");
    if (characteristicsDll & IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE)
        PhAppendStringBuilder2(&stringBuilder, L"Terminal server aware, ");

    if (NT_SUCCESS(PhGetMappedImageDebugEntryByType(
        &mappedImage,
        IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS,
        &debugEntryLength,
        &debugEntry
        )))
    {
        ULONG characteristicsEx = ULONG_MAX;

        if (debugEntryLength == sizeof(ULONG))
            characteristicsEx = *(ULONG*)debugEntry;

        if (characteristicsEx != ULONG_MAX)
        {
            if (characteristicsEx & IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT)
                PhAppendStringBuilder2(&stringBuilder, L"CET compatible, ");
            if (characteristicsEx & IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT_STRICT_MODE)
                PhAppendStringBuilder2(&stringBuilder, L"CET compatible (Strict), ");
            if (characteristicsEx & IMAGE_DLLCHARACTERISTICS_EX_CET_SET_CONTEXT_IP_VALIDATION_RELAXED_MODE)
                PhAppendStringBuilder2(&stringBuilder, L"CET context validation (Relaxed), ");
            if (characteristicsEx & IMAGE_DLLCHARACTERISTICS_EX_CET_DYNAMIC_APIS_ALLOW_IN_PROC)
                PhAppendStringBuilder2(&stringBuilder, L"CET dynamic APIs allowed, ");
            if (characteristicsEx & IMAGE_DLLCHARACTERISTICS_EX_FORWARD_CFI_COMPAT)
                PhAppendStringBuilder2(&stringBuilder, L"CFI shadow stack compatible, ");
            if (characteristicsEx & IMAGE_DLLCHARACTERISTICS_EX_HOTPATCH_COMPATIBLE)
                PhAppendStringBuilder2(&stringBuilder, L"Hotpatch compatible, ");
        }
    }

    if (PhEndsWithString2(stringBuilder.String, L", ", FALSE))
        PhRemoveEndStringBuilder(&stringBuilder, 2);

    //PhPrintPointer(pointer, UlongToPtr(characteristics));
    //PhAppendFormatStringBuilder(&stringBuilder, L" (%s)", pointer);

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CHARACTERISTICS, 1, PhFinalStringBuilderString(&stringBuilder)->Buffer);
    PhDeleteStringBuilder(&stringBuilder);
}

static VOID PvpSetPeImageLastAccessTime(
    _In_ HWND ListViewHandle
    )
{
    if (PhLargeIntegerNotEqualToZero(PvFileLastAccessTime))
    {
        PPH_STRING string = PvGetRelativeTimeString(&PvFileLastAccessTime);
        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILELASTACCESSTIME, 1, PhGetString(string));
        PhDereferenceObject(string);
    }
}

VOID PvpSetPeImageFileProperties(
    _In_ HWND ListViewHandle
    )
{
    HANDLE fileHandle;
    FILE_BASIC_INFORMATION basicInfo;
    FILE_INTERNAL_INFORMATION internalInfo;
    FILE_OBJECTID_BUFFER objectInfo;
    FILE_ID_INFORMATION fileIdInfo;

    PvpSetPeImageLastAccessTime(ListViewHandle);

    if (NT_SUCCESS(PhCreateFileWin32(
        &fileHandle,
        PhGetString(PvFileName),
        FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
        )))
    {
        if (NT_SUCCESS(PhGetFileBasicInformation(fileHandle, &basicInfo)))
        {
            if (PhLargeIntegerNotEqualToZero(basicInfo.CreationTime))
            {
                PPH_STRING string = PvGetRelativeTimeString(&basicInfo.CreationTime);
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILECREATEDTIME, 1, PhGetString(string));
                PhDereferenceObject(string);
            }

            if (PhLargeIntegerNotEqualToZero(basicInfo.LastWriteTime))
            {
                PPH_STRING string = PvGetRelativeTimeString(&basicInfo.LastWriteTime);
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILELASTMODIFIEDTIME, 1, PhGetString(string));
                PhDereferenceObject(string);
            }

            if (PhLargeIntegerNotEqualToZero(basicInfo.ChangeTime))
            {
                PPH_STRING string = PvGetRelativeTimeString(&basicInfo.ChangeTime);
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILELASTWRITETIME, 1, PhGetString(string));
                PhDereferenceObject(string);
            }

            if (basicInfo.FileAttributes != 0)
            {
                //PH_STRING_BUILDER stringBuilder;
                //WCHAR pointer[PH_PTR_STR_LEN_1];
                //
                //PhInitializeStringBuilder(&stringBuilder, 0x100);
                //
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_READONLY)
                //    PhAppendStringBuilder2(&stringBuilder, L"Readonly, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_HIDDEN)
                //    PhAppendStringBuilder2(&stringBuilder, L"Hidden, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_SYSTEM)
                //    PhAppendStringBuilder2(&stringBuilder, L"System, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                //    PhAppendStringBuilder2(&stringBuilder, L"Directory, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_ARCHIVE)
                //    PhAppendStringBuilder2(&stringBuilder, L"Archive, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_DEVICE)
                //    PhAppendStringBuilder2(&stringBuilder, L"Device, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_NORMAL)
                //    PhAppendStringBuilder2(&stringBuilder, L"Normal, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_TEMPORARY)
                //    PhAppendStringBuilder2(&stringBuilder, L"Temporary, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_SPARSE_FILE)
                //    PhAppendStringBuilder2(&stringBuilder, L"Sparse, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                //    PhAppendStringBuilder2(&stringBuilder, L"Reparse point, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_COMPRESSED)
                //    PhAppendStringBuilder2(&stringBuilder, L"Compressed, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_OFFLINE)
                //    PhAppendStringBuilder2(&stringBuilder, L"Offline, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_NOT_CONTENT_INDEXED)
                //    PhAppendStringBuilder2(&stringBuilder, L"Not indexed, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_ENCRYPTED)
                //    PhAppendStringBuilder2(&stringBuilder, L"Encrypted, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_INTEGRITY_STREAM)
                //    PhAppendStringBuilder2(&stringBuilder, L"Integrity, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_VIRTUAL)
                //    PhAppendStringBuilder2(&stringBuilder, L"Virtual, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_NO_SCRUB_DATA)
                //    PhAppendStringBuilder2(&stringBuilder, L"No scrub, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_EA)
                //    PhAppendStringBuilder2(&stringBuilder, L"Extended attributes, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_PINNED)
                //    PhAppendStringBuilder2(&stringBuilder, L"Pinned, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_UNPINNED)
                //    PhAppendStringBuilder2(&stringBuilder, L"Unpinned, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_RECALL_ON_OPEN)
                //    PhAppendStringBuilder2(&stringBuilder, L"Recall on opened, ");
                //if (basicInfo.FileAttributes & FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)
                //    PhAppendStringBuilder2(&stringBuilder, L"Recall on data, ");
                //if (PhEndsWithString2(stringBuilder.String, L", ", FALSE))
                //    PhRemoveEndStringBuilder(&stringBuilder, 2);

                //PhPrintPointer(pointer, UlongToPtr(basicInfo.FileAttributes));
                //PhAppendFormatStringBuilder(&stringBuilder, L" (%s)", pointer);

                //PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILEATTRIBUTES, 1, PhFinalStringBuilderString(&stringBuilder)->Buffer);
                //PhDeleteStringBuilder(&stringBuilder);
            }
        }

        if (NT_SUCCESS(PhGetFileIndexNumber(fileHandle, &internalInfo)))
        {
            PPH_STRING string;
            PH_FORMAT format[10];

            PhInitFormatI64U(&format[0], internalInfo.IndexNumber.QuadPart);
            PhInitFormatS(&format[1], L" (0x");
            PhInitFormatI64X(&format[2], internalInfo.IndexNumber.QuadPart);
            PhInitFormatS(&format[3], L")");

            PhInitFormatS(&format[4], L" (MFT record: ");
            PhInitFormatI64U(&format[5], internalInfo.MftRecordIndex);
            PhInitFormatS(&format[6], L")");

            PhInitFormatS(&format[7], L" (Sequence number: ");
            PhInitFormatI64U(&format[8], internalInfo.SequenceNumber);
            PhInitFormatS(&format[9], L")");

            string = PhFormat(format, RTL_NUMBER_OF(format), 0x80);
            PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILEINDEX, 1, string->Buffer);
            PhDereferenceObject(string);
        }

        if (NT_SUCCESS(PhGetFileId(fileHandle, &fileIdInfo)))
        {
            PPH_STRING string;
            PPH_STRING guidstring;
            PH_FORMAT format[7];

            // The identifier gets used as both a GUID and ULONGLONG (dmex)
            guidstring = PhFormatGuid((PGUID)fileIdInfo.FileId.Identifier);
            PhInitFormatSR(&format[0], guidstring->sr);
            PhInitFormatS(&format[1], L" (0x");
            PhInitFormatI64X(&format[2], fileIdInfo.FileIdLowPart);
            PhInitFormatS(&format[3], L")");

            if (fileIdInfo.FileIdHighPart != 0)
            {
                PhInitFormatS(&format[4], L" (0x");
                PhInitFormatI64X(&format[5], fileIdInfo.FileIdHighPart);
                PhInitFormatS(&format[6], L")");

                string = PhFormat(format, RTL_NUMBER_OF(format), 0x80);
            }
            else
            {
                string = PhFormat(format, 4, 0x80);
            }

            PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILEID, 1, string->Buffer);
            PhDereferenceObject(string);
            PhDereferenceObject(guidstring);
        }

        if (NT_SUCCESS(PhDeviceIoControlFile(
            fileHandle,
            FSCTL_GET_OBJECT_ID,
            NULL,
            0,
            &objectInfo,
            sizeof(FILE_OBJECTID_BUFFER),
            NULL
            )))
        {
            PPH_STRING string;
            PGUID guid = (PGUID)objectInfo.ObjectId;

            // The swap returns the same value as 'fsutil objectid query filepath' (dmex)
            PhReverseGuid(guid);
            //TODO: highlight IsEqualGUID(objectInfo.ObjectId, objectInfo.BirthObjectId)

            string = PhFormatGuid(guid);
            PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILEOBJECTID, 1, string->Buffer);
            PhDereferenceObject(string);
        }

        {
            LONGLONG fileUsn;

            if (NT_SUCCESS(PhGetFileUsn(fileHandle, &fileUsn)))
            {
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILEUSN, 1, PhaFormatUInt64(fileUsn, FALSE)->Buffer);
            }
        }

        {
            NTSTATUS status;
            IO_STATUS_BLOCK ioStatusBlock;
            UCHAR volumeBuffer[sizeof(FILE_FS_VOLUME_INFORMATION) + MAX_PATH * sizeof(WCHAR)];
            PFILE_FS_VOLUME_INFORMATION volumeInfo = (PFILE_FS_VOLUME_INFORMATION)volumeBuffer;

            status = NtQueryVolumeInformationFile(
                fileHandle,
                &ioStatusBlock,
                volumeInfo,
                sizeof(volumeBuffer),
                FileFsVolumeInformation
                );

            // N.B. STATUS_BUFFER_OVERFLOW still returns the fixed part with the serial number. (dmex)

            if (!NT_ERROR(status))
            {
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILEVOLUMESERIAL, 1, PhaFormatString(L"%08lX", volumeInfo->VolumeSerialNumber)->Buffer);
            }
        }

        NtClose(fileHandle);
    }
}

VOID PvUpdatePeFileTimes(
    _In_ HWND ListViewHandle
    )
{
    HANDLE fileHandle;
    FILE_BASIC_INFORMATION basicInfo;

    PvpSetPeImageLastAccessTime(ListViewHandle);

    if (NT_SUCCESS(PhCreateFileWin32(
        &fileHandle,
        PhGetString(PvFileName),
        FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
        )))
    {
        if (NT_SUCCESS(PhGetFileBasicInformation(fileHandle, &basicInfo)))
        {
            if (PhLargeIntegerNotEqualToZero(basicInfo.CreationTime))
            {
                PPH_STRING string = PvGetRelativeTimeString(&basicInfo.CreationTime);
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILECREATEDTIME, 1, PhGetString(string));
                PhDereferenceObject(string);
            }

            if (PhLargeIntegerNotEqualToZero(basicInfo.LastWriteTime))
            {
                PPH_STRING string = PvGetRelativeTimeString(&basicInfo.LastWriteTime);
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILELASTMODIFIEDTIME, 1, PhGetString(string));
                PhDereferenceObject(string);
            }

            if (PhLargeIntegerNotEqualToZero(basicInfo.ChangeTime))
            {
                PPH_STRING string = PvGetRelativeTimeString(&basicInfo.ChangeTime);
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_FILELASTWRITETIME, 1, PhGetString(string));
                PhDereferenceObject(string);
            }
        }

        NtClose(fileHandle);
    }
}

VOID PvpSetPeImageDebugRepoHash(
    _In_ HWND ListViewHandle
    )
{
    PIMAGE_DEBUG_REPRO_ENTRY debugEntry;
    ULONG debugEntryLength;
    PPH_STRING string = NULL;
    PVOID copy = NULL;

    if (NT_SUCCESS(PhGetMappedImageDebugEntryByType(
        &PvMappedImage,
        IMAGE_DEBUG_TYPE_REPRO,
        &debugEntryLength,
        &debugEntry
        )))
    {
        if (debugEntryLength >= sizeof(ULONG))
        {
            ULONG length = debugEntryLength - sizeof(ULONG);

            copy = PhAllocate(length);
            __try
            {
                PhMappedImageProbe(&PvMappedImage, debugEntry->Buffer, length);
                memcpy(copy, debugEntry->Buffer, length);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                PhFree(copy);
                copy = NULL;
                string = PhGetStatusMessage(GetExceptionCode(), 0);
            }

            if (copy)
            {
                string = PhBufferToHexStringEx(copy, length, FALSE);
                PhFree(copy);
            }
        }
        else if (debugEntryLength == 0) // CLR images
        {
            ULONG timeDateStamp;

            __try
            {
                timeDateStamp = PvMappedImage.NtHeaders->FileHeader.TimeDateStamp;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return;
            }
            string = PhFormatString(L"0x%lx", timeDateStamp);
        }
    }

    if (string)
    {
        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGREPRO, 1, PhGetString(string));
        PhDereferenceObject(string);
    }
    else
    {
        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGREPRO, 1, L"N/A");
    }
}

BOOLEAN NTAPI PvpDrawPeImageDebugRepoHash(
    _In_ LONG Index,
    _In_ LONG SubItem,
    _In_ HDC DeviceContext,
    _In_ PRECT Rect,
    _In_ PVOID Param,
    _In_opt_ PVOID Context
    )
{
    WCHAR buffer[128];
    RECT textRect;
    SIZE size;
    LONG length;
    LONG hashLength;
    LONG firstLength;
    LONG lastLength;
    LONG middleLength;
    ULONG i;
    BOOLEAN darkMode;
    COLORREF textColor;
    COLORREF backgroundColor;
    COLORREF guidColor;
    COLORREF timestampColor;
    HIGHCONTRAST highContrast = { sizeof(HIGHCONTRAST) };
    LVITEM item;

    if (SubItem != 1 || !Context ||
        ListView_GetItemState((HWND)Context, Index, LVIS_SELECTED) ||
        (SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof(highContrast), &highContrast, 0) &&
            (highContrast.dwFlags & HCF_HIGHCONTRASTON)))
    {
        return FALSE;
    }

    SetBkMode(DeviceContext, TRANSPARENT);

    textColor = PvThemeEnabled() ? PvGetThemeColors()->ListText : GetSysColor(COLOR_WINDOWTEXT);
    backgroundColor = PvThemeEnabled() ? PvGetThemeColors()->CardBackground : GetSysColor(COLOR_WINDOW);
    darkMode = PhGetColorBrightness(backgroundColor) < 128;
    guidColor = darkMode ? RGB(89, 191, 255) : RGB(0, 75, 145);
    timestampColor = darkMode ? RGB(255, 185, 100) : RGB(155, 69, 0);

    memset(&item, 0, sizeof(LVITEM));
    item.iSubItem = SubItem;
    item.pszText = buffer;
    item.cchTextMax = RTL_NUMBER_OF(buffer);
    length = (LONG)SendMessage((HWND)Context, LVM_GETITEMTEXT, Index, (LPARAM)&item);

    if (Index == PVP_IMAGE_GENERAL_INDEX_DEBUGPDB || Index == PVP_IMAGE_GENERAL_INDEX_TIMESTAMP)
    {
        LONG openParenthesis = INT_ERROR;
        LONG closeParenthesis = INT_ERROR;
        LONG coloredStart;
        LONG coloredLength;
        LONG prefixLength;
        LONG suffixStart;

        for (i = 0; i < (ULONG)length; i++)
        {
            if (buffer[i] == L'(')
            {
                openParenthesis = i;
                break;
            }
        }

        if (openParenthesis < 0)
            return FALSE;

        for (i = (ULONG)openParenthesis + 1; i < (ULONG)length; i++)
        {
            if (buffer[i] == L')')
            {
                closeParenthesis = i;
                break;
            }
        }

        if (Index == PVP_IMAGE_GENERAL_INDEX_TIMESTAMP && closeParenthesis > 0)
        {
            openParenthesis = INT_ERROR;

            for (i = (ULONG)closeParenthesis + 1; i < (ULONG)length; i++)
            {
                if (buffer[i] == L'(')
                {
                    openParenthesis = i;
                    break;
                }
            }

            if (openParenthesis < 0)
                return FALSE;

            closeParenthesis = INT_ERROR;

            for (i = (ULONG)openParenthesis + 1; i < (ULONG)length; i++)
            {
                if (buffer[i] == L')')
                {
                    closeParenthesis = i;
                    break;
                }
            }
        }

        if (closeParenthesis <= openParenthesis + 1)
            return FALSE;

        coloredStart = openParenthesis + 1;
        coloredLength = closeParenthesis - coloredStart;
        prefixLength = coloredStart;
        suffixStart = closeParenthesis;
        RtlCopyMemory(&textRect, Rect, sizeof(RECT));
        textRect.left += PhScaleToDisplay(4, PhGetWindowDpi((HWND)Context));

        SetTextColor(DeviceContext, textColor);
        DrawText(DeviceContext, buffer, prefixLength, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        GetTextExtentPoint32(DeviceContext, buffer, prefixLength, &size);
        textRect.left += size.cx;
        SetTextColor(DeviceContext, Index == PVP_IMAGE_GENERAL_INDEX_DEBUGPDB ? guidColor : timestampColor);
        DrawText(DeviceContext, buffer + coloredStart, coloredLength, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        GetTextExtentPoint32(DeviceContext, buffer + coloredStart, coloredLength, &size);
        textRect.left += size.cx;
        SetTextColor(DeviceContext, textColor);
        DrawText(DeviceContext, buffer + suffixStart, length - suffixStart, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

        return TRUE;
    }

    if (Index != PVP_IMAGE_GENERAL_INDEX_DEBUGREPRO)
        return FALSE;

    hashLength = length;

    for (i = 0; i < (ULONG)length; i++)
    {
        if (buffer[i] == L' ')
        {
            hashLength = i;
            break;
        }
    }

    if (hashLength < 40)
        return FALSE;

    firstLength = 32;
    lastLength = 8;
    RtlCopyMemory(&textRect, Rect, sizeof(RECT));
    textRect.left += PhScaleToDisplay(4, PhGetWindowDpi((HWND)Context));

    SetTextColor(DeviceContext, guidColor);
    DrawText(DeviceContext, buffer, firstLength, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    GetTextExtentPoint32(DeviceContext, buffer, firstLength, &size);
    textRect.left += size.cx;

    if (hashLength > firstLength + lastLength)
    {
        middleLength = hashLength - firstLength - lastLength;

        SetTextColor(DeviceContext, textColor);
        DrawText(DeviceContext, buffer + firstLength, middleLength, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        GetTextExtentPoint32(DeviceContext, buffer + firstLength, middleLength, &size);
        textRect.left += size.cx;
    }

    SetTextColor(DeviceContext, timestampColor);
    DrawText(DeviceContext, buffer + hashLength - lastLength, lastLength, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    GetTextExtentPoint32(DeviceContext, buffer + hashLength - lastLength, lastLength, &size);
    textRect.left += size.cx;

    if (length > hashLength)
    {
        SetTextColor(DeviceContext, textColor);
        DrawText(DeviceContext, buffer + hashLength, length - hashLength, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }

    return TRUE;
}

VOID PvpSetPeImageDebugPdb(
    _In_ HWND ListViewHandle
    )
{
    PCODEVIEW_INFO_PDB70 codeviewEntry;
    ULONG debugEntryLength;
    PPH_STRING string;

    if (NT_SUCCESS(PhGetMappedImageDebugEntryByType(
        &PvMappedImage,
        IMAGE_DEBUG_TYPE_CODEVIEW,
        &debugEntryLength,
        &codeviewEntry
        )))
    {
        //if (debugEntryLength == sizeof(IMAGE_DEBUG_DIRECTORY_CODEVIEW))
        if (codeviewEntry->Signature == CODEVIEW_SIGNATURE_RSDS)
        {
            if (NT_SUCCESS(PhGetMappedImageDebugEntryByType(
                &PvMappedImage,
                IMAGE_DEBUG_TYPE_REPRO,
                NULL,
                NULL
                )))
            {
                if (debugEntryLength > 0)
                {
                    PPH_STRING hash;

                    // The PDB guid is hash of the PDB file for repro images. (dmex)
                    string = PhFormatGuid(&codeviewEntry->PdbGuid);
                    hash = PhBufferToHexStringEx((PUCHAR)&codeviewEntry->PdbGuid, sizeof(GUID), FALSE);

                    PhMoveReference(&string, PhFormatString(
                        L"%s (%s) (deterministic)",
                        PhGetStringOrEmpty(string),
                        PhGetStringOrEmpty(hash)
                        ));

                    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGPDB, 1, string->Buffer);

                    PhDereferenceObject(string);
                    PhDereferenceObject(hash);
                }
                else
                {
                    string = PhFormatGuid(&codeviewEntry->PdbGuid);
                    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGPDB, 1, string->Buffer);
                    PhDereferenceObject(string);
                }
            }
            else
            {
                string = PhFormatGuid(&codeviewEntry->PdbGuid);
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGPDB, 1, string->Buffer);
                PhDereferenceObject(string);
            }

            string = PhConvertUtf8ToUtf16(codeviewEntry->ImageName);
            PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGIMAGE, 1, string->Buffer);
            PhDereferenceObject(string);
        }
    }
}

VOID PvpSetPeImageDebugVCFeatures(
    _In_ HWND ListViewHandle
    )
{
    PIMAGE_DEBUG_VC_FEATURE_ENTRY debugEntry;
    ULONG debugEntryLength;

    if (NT_SUCCESS(PhGetMappedImageDebugEntryByType(
        &PvMappedImage,
        IMAGE_DEBUG_TYPE_VC_FEATURE,
        &debugEntryLength,
        &debugEntry
        )))
    {
        PPH_STRING vcfeatures;

        if (debugEntryLength != sizeof(IMAGE_DEBUG_VC_FEATURE_ENTRY))
            return;

        // Use the same format as dumpbin (dmex)
        vcfeatures = PhFormatString(
            L"C/C++ (%lu), GS (%lu), sdl (%lu), guardN (%lu), Pre-VC++ 11.00 (%lu)",
            debugEntry->CAndCPlusPlusCount,
            debugEntry->GuardStackCount,
            debugEntry->SdlCount,
            debugEntry->GuardCount,
            debugEntry->PreVCPlusPlusCount
            );

        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGVCFEATURE, 1, vcfeatures->Buffer);
        PhDereferenceObject(vcfeatures);
    }
    else
    {
        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_DEBUGVCFEATURE, 1, L"N/A");
    }
}

BOOLEAN PvpGetSigningTimeFromAttributes(
    _In_ PCRYPT_ATTRIBUTES Attributes,
    _Out_ PLARGE_INTEGER SigningTime
    )
{
    for (ULONG i = 0; i < Attributes->cAttr; i++)
    {
        PCRYPT_ATTRIBUTE attribute = &Attributes->rgAttr[i];
        FILETIME fileTime;
        ULONG fileTimeLength = sizeof(FILETIME);

        if (!PhEqualBytesZ(attribute->pszObjId, szOID_RSA_signingTime, FALSE))
            continue;
        if (attribute->cValue == 0)
            continue;

        if (CryptDecodeObjectEx(
            X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
            szOID_RSA_signingTime,
            attribute->rgValue[0].pbData,
            attribute->rgValue[0].cbData,
            CRYPT_DECODE_NOCOPY_FLAG | CRYPT_DECODE_ALLOC_FLAG,
            NULL,
            &fileTime,
            &fileTimeLength
            ))
        {
            SigningTime->LowPart = fileTime.dwLowDateTime;
            SigningTime->HighPart = fileTime.dwHighDateTime;
            return TRUE;
        }
    }

    return FALSE;
}

BOOLEAN PvpGetSignerSigningTime(
    _In_ PCMSG_SIGNER_INFO SignerInfo,
    _Out_ PLARGE_INTEGER SigningTime
    )
{
    for (ULONG i = 0; i < SignerInfo->UnauthAttrs.cAttr; i++)
    {
        PCRYPT_ATTRIBUTE attribute = &SignerInfo->UnauthAttrs.rgAttr[i];

        if (attribute->cValue == 0)
            continue;

        if (PhEqualBytesZ(attribute->pszObjId, szOID_RFC3161_counterSign, FALSE))
        {
            PCRYPT_TIMESTAMP_CONTEXT timeStampContext;

            if (CryptVerifyTimeStampSignature(
                attribute->rgValue[0].pbData,
                attribute->rgValue[0].cbData,
                NULL,
                0,
                NULL,
                &timeStampContext,
                NULL,
                NULL
                ))
            {
                SigningTime->LowPart = timeStampContext->pTimeStamp->ftTime.dwLowDateTime;
                SigningTime->HighPart = timeStampContext->pTimeStamp->ftTime.dwHighDateTime;
                CryptMemFree(timeStampContext);
                return TRUE;
            }
        }
        else if (PhEqualBytesZ(attribute->pszObjId, szOID_RSA_counterSign, FALSE))
        {
            PCMSG_SIGNER_INFO counterSignerInfo;
            ULONG counterSignerInfoLength = 0;

            if (CryptDecodeObjectEx(
                X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                PKCS7_SIGNER_INFO,
                attribute->rgValue[0].pbData,
                attribute->rgValue[0].cbData,
                CRYPT_DECODE_NOCOPY_FLAG | CRYPT_DECODE_ALLOC_FLAG,
                NULL,
                &counterSignerInfo,
                &counterSignerInfoLength
                ))
            {
                BOOLEAN found = PvpGetSigningTimeFromAttributes(&counterSignerInfo->AuthAttrs, SigningTime);

                LocalFree(counterSignerInfo);

                if (found)
                    return TRUE;
            }
        }
    }

    // Fall back to the primary signer's authenticated signing time.
    return PvpGetSigningTimeFromAttributes(&SignerInfo->AuthAttrs, SigningTime);
}

PPH_STRING PvpGetCertificateNameString(
    _In_ PCCERT_CONTEXT CertificateContext,
    _In_ ULONG Flags
    )
{
    ULONG dataLength;

    if (dataLength = CertGetNameString(CertificateContext, CERT_NAME_SIMPLE_DISPLAY_TYPE, Flags, NULL, NULL, 0))
    {
        PPH_STRING data = PhCreateStringEx(NULL, dataLength * sizeof(WCHAR));

        if (CertGetNameString(
            CertificateContext,
            CERT_NAME_SIMPLE_DISPLAY_TYPE,
            Flags,
            NULL,
            data->Buffer,
            (ULONG)data->Length / sizeof(WCHAR)
            ))
        {
            PhTrimToNullTerminatorString(data);
            return data;
        }

        PhDereferenceObject(data);
    }

    return NULL;
}

VOID PvpSetPeImageCertificateInfo(
    _In_ HWND ListViewHandle
    )
{
    HCERTSTORE certStore = NULL;
    HCRYPTMSG cryptMessage = NULL;
    PCMSG_SIGNER_INFO signerInfo = NULL;
    PCCERT_CONTEXT certificate = NULL;
    ULONG signerInfoLength = 0;

    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTISSUEDTO, 1, L"N/A");
    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTSIGNINGTIME, 1, L"N/A");
    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTSPKI, 1, L"N/A");
    PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTSPC, 1, L"N/A");

    if (!CryptQueryObject(
        CERT_QUERY_OBJECT_FILE,
        PhGetString(PvFileName),
        CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED,
        CERT_QUERY_FORMAT_FLAG_BINARY,
        0,
        NULL,
        NULL,
        NULL,
        &certStore,
        &cryptMessage,
        NULL
        ))
    {
        return;
    }

    if (
        CryptMsgGetParam(cryptMessage, CMSG_SIGNER_INFO_PARAM, 0, NULL, &signerInfoLength) &&
        signerInfoLength > 0
        )
    {
        signerInfo = PhAllocateZero(signerInfoLength);

        if (!CryptMsgGetParam(cryptMessage, CMSG_SIGNER_INFO_PARAM, 0, signerInfo, &signerInfoLength))
        {
            PhFree(signerInfo);
            signerInfo = NULL;
        }
    }

    if (signerInfo)
    {
        CERT_INFO certInfo;
        LARGE_INTEGER signingTime;

        memset(&certInfo, 0, sizeof(CERT_INFO));
        certInfo.Issuer = signerInfo->Issuer;
        certInfo.SerialNumber = signerInfo->SerialNumber;

        for (ULONG i = 0; i < signerInfo->AuthAttrs.cAttr; i++)
        {
            if (PhEqualBytesZ(SPC_SP_OPUS_INFO_OBJID, signerInfo->AuthAttrs.rgAttr[i].pszObjId, TRUE))
            {
                PSPC_SP_OPUS_INFO opusInfo;
                ULONG opusInfoLength = 0;

                if (CryptDecodeObjectEx(
                    X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                    SPC_SP_OPUS_INFO_OBJID,
                    signerInfo->AuthAttrs.rgAttr[i].rgValue[0].pbData,
                    signerInfo->AuthAttrs.rgAttr[i].rgValue[0].cbData,
                    CRYPT_DECODE_NOCOPY_FLAG | CRYPT_DECODE_ALLOC_FLAG,
                    NULL,
                    &opusInfo,
                    &opusInfoLength
                    ))
                {
                    PPH_STRING value = NULL;
                    PPH_STRING publisherUrl = NULL;
                    PPH_STRING moreInfoUrl = NULL;

                    if (opusInfo->pwszProgramName)
                        value = PhCreateString(opusInfo->pwszProgramName);

                    if (opusInfo->pPublisherInfo && opusInfo->pPublisherInfo->dwLinkChoice == SPC_URL_LINK_CHOICE)
                        publisherUrl = PhCreateString(opusInfo->pPublisherInfo->pwszUrl);

                    if (opusInfo->pMoreInfo && opusInfo->pMoreInfo->dwLinkChoice == SPC_URL_LINK_CHOICE)
                        moreInfoUrl = PhCreateString(opusInfo->pMoreInfo->pwszUrl);

                    if (publisherUrl && PhIsNullOrEmptyString(publisherUrl))
                        PhClearReference(&publisherUrl);
                    if (moreInfoUrl && PhIsNullOrEmptyString(moreInfoUrl))
                        PhClearReference(&moreInfoUrl);

                    if (publisherUrl || moreInfoUrl)
                    {
                        PPH_STRING urls;

                        if (publisherUrl && moreInfoUrl)
                            urls = PhFormatString(L"%s/%s", publisherUrl->Buffer, moreInfoUrl->Buffer);
                        else if (publisherUrl)
                            urls = PhReferenceObject(publisherUrl);
                        else
                            urls = PhReferenceObject(moreInfoUrl);

                        if (value)
                            PhMoveReference(&value, PhFormatString(L"%s (%s)", value->Buffer, urls->Buffer));
                        else
                            value = urls;

                        if (value != urls)
                            PhDereferenceObject(urls);
                    }

                    if (value)
                    {
                        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTSPC, 1, value->Buffer);
                        PhDereferenceObject(value);
                    }

                    if (publisherUrl)
                        PhDereferenceObject(publisherUrl);
                    if (moreInfoUrl)
                        PhDereferenceObject(moreInfoUrl);

                    LocalFree(opusInfo);
                }

                break;
            }
        }

        certificate = CertFindCertificateInStore(
            certStore,
            X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
            0,
            CERT_FIND_SUBJECT_CERT,
            &certInfo,
            NULL
            );

        if (certificate)
        {
            PPH_STRING issuedTo;

            if (issuedTo = PvpGetCertificateNameString(certificate, 0))
            {
                PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTISSUEDTO, 1, issuedTo->Buffer);
                PhDereferenceObject(issuedTo);
            }

            {
                PBYTE derBuffer = NULL;
                ULONG derLength = 0;

                if (CryptEncodeObjectEx(
                    X509_ASN_ENCODING,
                    X509_PUBLIC_KEY_INFO,
                    &certificate->pCertInfo->SubjectPublicKeyInfo,
                    CRYPT_ENCODE_ALLOC_FLAG,
                    NULL,
                    &derBuffer,
                    &derLength
                    ))
                {
                    PH_HASH_CONTEXT hashContext;
                    UCHAR hash[PH_HASH_SHA256_LENGTH];
                    CHAR base64Buffer[48];
                    SIZE_T base64Length;

                    if (
                        NT_SUCCESS(PhInitializeHash(&hashContext, Sha256HashAlgorithm)) &&
                        NT_SUCCESS(PhUpdateHash(&hashContext, derBuffer, derLength)) &&
                        NT_SUCCESS(PhFinalHash(&hashContext, hash, sizeof(hash), NULL)) &&
                        PhBase64Encode(hash, sizeof(hash), base64Buffer, sizeof(base64Buffer), &base64Length)
                        )
                    {
                        PPH_STRING pin = PhZeroExtendToUtf16Ex(base64Buffer, base64Length);
                        PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTSPKI, 1, pin->Buffer);
                        PhDereferenceObject(pin);
                    }

                    LocalFree(derBuffer);
                }
            }
        }

        if (PvpGetSignerSigningTime(signerInfo, &signingTime))
        {
            PPH_STRING timeString = PvGetRelativeTimeString(&signingTime);

            PhSetListViewSubItem(ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CERTSIGNINGTIME, 1, timeString->Buffer);
            PhDereferenceObject(timeString);
        }
    }

    if (certificate)
        CertFreeCertificateContext(certificate);
    if (signerInfo)
        PhFree(signerInfo);
    if (cryptMessage)
        CryptMsgClose(cryptMessage);
    if (certStore)
        CertCloseStore(certStore, 0);
}

VOID PvpSetPeImageProperties(
    _In_ PPVP_PE_GENERAL_CONTEXT Context
    )
{
    ExtendedListView_SetRedraw(Context->ListViewHandle, FALSE);
    ListView_DeleteAllItems(Context->ListViewHandle);

    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_NAME, L"Target machine", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_TIMESTAMP, L"Time stamp", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_ENTROPY, L"Image entropy", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_IMAGEBASE, L"Image base", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_IMAGESIZE, L"Image size", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_ENTRYPOINT, L"Entry point", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_CHECKSUM, L"Header checksum", NULL);
    //PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_CHECKSUMIAT, L"Import checksum", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_HEADERSPARE, L"Header spare", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_SECTIONSLACK, L"Section slack", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_SUBSYSTEM, L"Subsystem", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_SUBSYSTEMVERSION, L"Subsystem version", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, PVP_IMAGE_GENERAL_INDEX_CHARACTERISTICS, L"Characteristics", NULL);
    //PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_FILEINFO, PVP_IMAGE_GENERAL_INDEX_FILEATTRIBUTES, L"Attributes", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_FILEINFO, PVP_IMAGE_GENERAL_INDEX_FILECREATEDTIME, L"Created time", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_FILEINFO, PVP_IMAGE_GENERAL_INDEX_FILELASTACCESSTIME, L"Accessed time", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_FILEINFO, PVP_IMAGE_GENERAL_INDEX_FILELASTMODIFIEDTIME, L"Modified time", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_FILEINFO, PVP_IMAGE_GENERAL_INDEX_FILELASTWRITETIME, L"Updated time", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_DEBUGINFO, PVP_IMAGE_GENERAL_INDEX_DEBUGPDB, L"Guid", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_DEBUGINFO, PVP_IMAGE_GENERAL_INDEX_DEBUGIMAGE, L"Image name", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_DEBUGINFO, PVP_IMAGE_GENERAL_INDEX_DEBUGVCFEATURE, L"Feature count", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_DEBUGINFO, PVP_IMAGE_GENERAL_INDEX_DEBUGREPRO, L"Reproducible hash", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO, PVP_IMAGE_GENERAL_INDEX_FILEINDEX, L"File index", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO, PVP_IMAGE_GENERAL_INDEX_FILEID, L"File identifier", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO, PVP_IMAGE_GENERAL_INDEX_FILEOBJECTID, L"File object identifier", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO, PVP_IMAGE_GENERAL_INDEX_FILEUSN, L"File last USN", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO, PVP_IMAGE_GENERAL_INDEX_FILEVOLUMESERIAL, L"Volume serial number (VSN)", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_CERTIFICATEINFO, PVP_IMAGE_GENERAL_INDEX_CERTISSUEDTO, L"Issued to", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_CERTIFICATEINFO, PVP_IMAGE_GENERAL_INDEX_CERTSIGNINGTIME, L"Signing time", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_CERTIFICATEINFO, PVP_IMAGE_GENERAL_INDEX_CERTSPKI, L"SPKI", NULL);
    PhAddListViewGroupItem(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_CERTIFICATEINFO, PVP_IMAGE_GENERAL_INDEX_CERTSPC, L"SPC", NULL);

    PvpSetPeImageMachineType(Context->ListViewHandle);
    PvpSetPeImageTimeStamp(Context->ListViewHandle);
    PvpSetPeImageBaseAddress(Context->ListViewHandle);
    PvpSetPeImageSize(Context->ListViewHandle);
    PvpSetPeImageEntropy(Context->WindowHandle, Context->ListViewHandle);
    PvpSetPeImageEntryPoint(Context->WindowHandle, Context->ListViewHandle);
    PvpSetPeImageCheckSum(Context->WindowHandle, Context->ListViewHandle);
    PvpSetPeImageSpareHeaderBytes(Context->ListViewHandle);
    PvpSetPeImageSectionSlackBytes(Context->ListViewHandle);
    PvpSetPeImageSubsystem(Context->ListViewHandle);
    PvpSetPeImageCharacteristics(Context->ListViewHandle);
    // File information
    PvpSetPeImageFileProperties(Context->ListViewHandle);
    // Debug information
    PvpSetPeImageDebugPdb(Context->ListViewHandle);
    PvpSetPeImageDebugVCFeatures(Context->ListViewHandle);
    PvpSetPeImageDebugRepoHash(Context->ListViewHandle);
    // Certificate information
    PvpSetPeImageCertificateInfo(Context->ListViewHandle);

    ExtendedListView_SetRedraw(Context->ListViewHandle, TRUE);
}

VOID PvPeAddImagePropertiesGroups(
    _In_ PPVP_PE_GENERAL_CONTEXT Context
    )
{
    ExtendedListView_SetRedraw(Context->ListViewHandle, FALSE);

    ListView_EnableGroupView(Context->ListViewHandle, TRUE);
    PhAddListViewGroup(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_BASICINFO, L"Image information");
    PhAddListViewGroup(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_FILEINFO, L"File information");
    PhAddListViewGroup(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_DEBUGINFO, L"Debug information");
    PhAddListViewGroup(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_EXTRAINFO, L"Internal information");
    PhAddListViewGroup(Context->ListViewHandle, PVP_IMAGE_GENERAL_CATEGORY_CERTIFICATEINFO, L"Certificate information");

    ExtendedListView_SetRedraw(Context->ListViewHandle, TRUE);
}

_Function_class_(PH_OPEN_OBJECT)
NTSTATUS PhpOpenFileSecurity(
    _Out_ PHANDLE Handle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status;
    FILE_NETWORK_OPEN_INFORMATION networkOpenInfo;

    status = PhQueryFullAttributesFileWin32(PhGetString(PvFileName), &networkOpenInfo);

    if (!NT_SUCCESS(status))
        return status;

    if (networkOpenInfo.FileAttributes & FILE_ATTRIBUTE_DIRECTORY)
    {
        status = PhCreateFileWin32(
            Handle,
            PhGetString(PvFileName),
            DesiredAccess | READ_CONTROL | WRITE_DAC | SYNCHRONIZE,
            FILE_ATTRIBUTE_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );
    }
    else
    {
        status = PhCreateFileWin32(
            Handle,
            PhGetString(PvFileName),
            DesiredAccess | FILE_WRITE_ATTRIBUTES | READ_CONTROL | WRITE_DAC | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
            );

        if (!NT_SUCCESS(status))
        {
            status = PhCreateFileWin32(
                Handle,
                PhGetString(PvFileName),
                DesiredAccess | READ_CONTROL | SYNCHRONIZE,
                FILE_ATTRIBUTE_NORMAL,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                FILE_OPEN,
                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
                );
        }
    }

    return status;
}

NTSTATUS PhpCloseFileSecurity(
    _In_opt_ HANDLE Handle,
    _In_opt_ BOOLEAN Release,
    _In_opt_ PVOID Context
    )
{
    if (Handle) NtClose(Handle);
    return STATUS_SUCCESS;
}

static COLORREF NTAPI PvpPeCharacteristicsColorFunction(
    _In_ INT Index,
    _In_ PVOID Param,
    _In_opt_ PVOID Context
    )
{
    PIMAGE_SECTION_HEADER imageSection = Param;

    if (imageSection->Characteristics & IMAGE_SCN_MEM_WRITE)
    {
        return RGB(0xf0, 0xa0, 0xa0);
    }
    if (imageSection->Characteristics & IMAGE_SCN_MEM_EXECUTE)
    {
        return RGB(0xf0, 0xb0, 0xb0);
    }
    if (imageSection->Characteristics & IMAGE_SCN_CNT_CODE)
    {
        return RGB(0xe0, 0xf0, 0xe0);
    }
    if (imageSection->Characteristics & IMAGE_SCN_MEM_READ)
    {
        return RGB(0xc0, 0xf0, 0xc0);
    }

    return RGB(0xff, 0xff, 0xff);
}

static INT NTAPI PvpPeVirtualAddressCompareFunction(
    _In_ PVOID Item1,
    _In_ PVOID Item2,
    _In_opt_ PVOID Context
    )
{
    PIMAGE_SECTION_HEADER entry1 = Item1;
    PIMAGE_SECTION_HEADER entry2 = Item2;

    return uintcmp(entry1->VirtualAddress, entry2->VirtualAddress);
}

static INT NTAPI PvpPeSizeOfRawDataCompareFunction(
    _In_ PVOID Item1,
    _In_ PVOID Item2,
    _In_opt_ PVOID Context
    )
{
    PIMAGE_SECTION_HEADER entry1 = Item1;
    PIMAGE_SECTION_HEADER entry2 = Item2;

    return uintcmp(entry1->SizeOfRawData, entry2->SizeOfRawData);
}

static INT NTAPI PvpPeCharacteristicsCompareFunction(
    _In_ PVOID Item1,
    _In_ PVOID Item2,
    _In_opt_ PVOID Context
    )
{
    PIMAGE_SECTION_HEADER entry1 = Item1;
    PIMAGE_SECTION_HEADER entry2 = Item2;

    return uintcmp(entry1->Characteristics, entry2->Characteristics);
}

INT_PTR CALLBACK PvPeGeneralDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPVP_PE_GENERAL_CONTEXT context = NULL;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PVP_PE_GENERAL_CONTEXT));
        PhSetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT, context);

        if (lParam)
        {
            LPPROPSHEETPAGE propSheetPage = (LPPROPSHEETPAGE)lParam;
            context->PropSheetContext = (PPV_PROPPAGECONTEXT)propSheetPage->lParam;
        }
    }
    else
    {
        context = PhGetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
    }

    if (!context)
        return FALSE;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        {
            context->WindowHandle = hwndDlg;
            context->ListViewHandle = GetDlgItem(hwndDlg, IDC_LIST);

            PhSetListViewStyle(context->ListViewHandle, FALSE, TRUE);
            PhAddListViewColumn(context->ListViewHandle, 0, 0, 0, LVCFMT_LEFT, 150, L"Name");
            PhAddListViewColumn(context->ListViewHandle, 1, 1, 1, LVCFMT_LEFT, 300, L"Value");
            PhSetExtendedListView(context->ListViewHandle);
            ExtendedListView_SetContext(context->ListViewHandle, context->ListViewHandle);
            ExtendedListView_SetSubItemDrawFunction(context->ListViewHandle, PvpDrawPeImageDebugRepoHash);
            //PhLoadListViewColumnsFromSetting(L"ImageGeneralPropertiesListViewColumns", context->ListViewHandle);
            //PhLoadListViewSortColumnsFromSetting(L"ImageGeneralPropertiesListViewSort", context->ListViewHandle);
            PvPeAddImagePropertiesGroups(context);
            PhLoadListViewGroupStatesFromSetting(L"ImageGeneralPropertiesListViewGroupStates", context->ListViewHandle);
            PvSetListViewImageList(context->WindowHandle, context->ListViewHandle);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_FILE), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_NAME), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_COMPANYNAME), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_VERSION), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, context->ListViewHandle, NULL, PH_ANCHOR_ALL);

            // The hero card replaces the group box frame, so IDC_FILE is only a layout
            // anchor from here on. Themed group box drawing would paint a frame on top
            // of the card. (dmex)
            if (PvThemeEnabled())
                ShowWindow(GetDlgItem(hwndDlg, IDC_FILE), SW_HIDE);
            else
            {
                HWND groupBox = GetDlgItem(hwndDlg, IDC_FILE);

                PhSetWindowStyle(groupBox, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
                SetWindowPos(groupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                PhInitializeThemeWindowGroupBoxEx(groupBox);
            }

            // Must run before PvThemeApplyListView: phlib's initializer resets the
            // listview colors to its own palette. (dmex)
            PvThemeInitializePageDialog(hwndDlg, PhEnableThemeSupport);
            PvThemeSetListViewGroupAccents(context->ListViewHandle, PvpImageGeneralCategoryAccents);
            PvThemeSetPageEraseCallback(hwndDlg, PvpDrawPeImageHeroCard);
            PvThemeApplyListView(context->ListViewHandle);

            PvpUpdatePeImageTitleFont(context);
            PvpUpdatePeImageTextMargins(context);

            SetWindowSubclass(GetDlgItem(hwndDlg, IDC_FILEICON), PvpPeImageIconSubclassProc, 0, 0);
            PvpUpdatePeImageIcon(context);

            SendMessage(context->ListViewHandle, WM_SETREDRAW, FALSE, 0);
            ListView_SetItemState(context->ListViewHandle, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
            SendMessage(context->ListViewHandle, WM_SETREDRAW, TRUE, 0);

            PvpSetPeImageVersionInfo(hwndDlg);
            PvpSetPeImageProperties(context);

            ExtendedListView_SetColumnWidth(context->ListViewHandle, 1, ELVSCW_AUTOSIZE_REMAININGSPACE);

            PhSetTimer(hwndDlg, PH_WINDOW_TIMER_DEFAULT, 1000, NULL);
        }
        break;
    case WM_DESTROY:
        {
            PhKillTimer(hwndDlg, PH_WINDOW_TIMER_DEFAULT);

            PhSaveListViewGroupStatesToSetting(L"ImageGeneralPropertiesListViewGroupStates", context->ListViewHandle);
            //PhSaveListViewSortColumnsToSetting(L"ImageGeneralPropertiesListViewSort", context->ListViewHandle);
            //PhSaveListViewColumnsToSetting(L"ImageGeneralPropertiesListViewColumns", context->ListViewHandle);
            PhDeleteLayoutManager(&context->LayoutManager);
            PvThemeRemoveListViewGroupAccents(context->ListViewHandle);
            PvThemeRemovePageEraseCallback(hwndDlg);

            if (context->FileIcon)
            {
                Static_SetIcon(GetDlgItem(hwndDlg, IDC_FILEICON), NULL);

                if (!context->FileIconShared)
                    DestroyIcon(context->FileIcon);
            }

            if (context->TitleFont)
            {
                SetWindowFont(GetDlgItem(hwndDlg, IDC_NAME), NULL, FALSE);
                DeleteFont(context->TitleFont);
                context->TitleFont = NULL;
            }
        }
        break;
    case WM_NCDESTROY:
        {
            PhRemoveWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
            PhFree(context);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            PvpUpdatePeImageIcon(context);
            PvpUpdatePeImageTitleFont(context);
            PvpUpdatePeImageTextMargins(context);
            PvSetListViewImageList(context->WindowHandle, context->ListViewHandle);
        }
        break;
    case WM_THEMECHANGED:
        {
            PvThemeApplyListView(context->ListViewHandle);
            InvalidateRect(hwndDlg, NULL, TRUE);
        }
        break;
    case WM_SHOWWINDOW:
        {
            if (context->PropSheetContext && !context->PropSheetContext->LayoutInitialized)
            {
                PvAddPropPageLayoutItem(hwndDlg, hwndDlg, PH_PROP_PAGE_TAB_CONTROL_PARENT, PH_ANCHOR_ALL);
                PvDoPropPageLayout(hwndDlg);

                context->PropSheetContext->LayoutInitialized = TRUE;
            }
        }
        break;
    case WM_SIZE:
        {
            // This page is the only one that re-autosizes a column on every resize.
            // The layout move repaints the listview once and the column autosize
            // repaints it again, so a splitter drag paints it twice per mouse move.
            // Hold redraw across both so they collapse into a single paint. (dmex)
            ExtendedListView_SetRedraw(context->ListViewHandle, FALSE);

            PhLayoutManagerLayout(&context->LayoutManager);

            // The hero card spans the page width with rounded corners, so a resize
            // that only exposes a strip leaves the previous right edge (and its
            // corners) behind. Repaint the whole card after the layout. (dmex)
            if (PvThemeEnabled())
            {
                HWND cardHandle;
                RECT cardRect;

                if ((cardHandle = GetDlgItem(hwndDlg, IDC_FILE)) && PhGetWindowRect(cardHandle, &cardRect))
                {
                    MapWindowRect(NULL, hwndDlg, &cardRect);
                    RedrawWindow(hwndDlg, &cardRect, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
                }
            }

            ExtendedListView_SetColumnWidth(context->ListViewHandle, 1, ELVSCW_AUTOSIZE_REMAININGSPACE);

            ExtendedListView_SetRedraw(context->ListViewHandle, TRUE);
        }
        break;
    case PVM_CHECKSUM_DONE:
        {
            PPH_STRING string;
            ULONG headerCheckSum;
            ULONG realCheckSum;

            __try
            {
                headerCheckSum = PvMappedImage.NtHeaders->OptionalHeader.CheckSum; // same for 32-bit and 64-bit images
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                break;
            }
            realCheckSum = (ULONG)wParam;

            if (headerCheckSum == 0)
            {
                // Some executables, like .NET ones, don't have a check sum.
                string = PhFormatString(L"0x0 (real 0x%I32x)", realCheckSum);
                PhSetListViewSubItem(context->ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CHECKSUM, 1, string->Buffer);
                PhDereferenceObject(string);
            }
            else if (headerCheckSum == realCheckSum)
            {
                string = PhFormatString(L"0x%I32x", headerCheckSum);
                PhSetListViewSubItem(context->ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CHECKSUM, 1, string->Buffer);
                PhDereferenceObject(string);
            }
            else
            {
                string = PhFormatString(L"0x%I32x (incorrect, real 0x%I32x)", headerCheckSum, realCheckSum);
                PhSetListViewSubItem(context->ListViewHandle, PVP_IMAGE_GENERAL_INDEX_CHECKSUM, 1, string->Buffer);
                PhDereferenceObject(string);
            }
        }
        break;
    case PVM_VERIFY_DONE:
        {
            PPH_STRING string;

            if (PvImageVerifyResult == VrTrusted)
            {
                if (PvImageSignerName)
                {
                    string = PhFormatString(L"<a>(Verified) %s</a>", PvImageSignerName->Buffer);
                    PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME_LINK, string->Buffer);
                    PhDereferenceObject(string);
                    ShowWindow(GetDlgItem(hwndDlg, IDC_COMPANYNAME), SW_HIDE);
                    ShowWindow(GetDlgItem(hwndDlg, IDC_COMPANYNAME_LINK), SW_SHOW);
                }
                else
                {
                    string = PhConcatStrings2(L"(Verified) ", PhGetStringOrEmpty(PvImageVersionInfo.CompanyName));
                    PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME, string->Buffer);
                    PhDereferenceObject(string);
                }
            }
            else if (PvImageVerifyResult != VrUnknown)
            {
                string = PhConcatStrings2(L"(UNVERIFIED) ", PhGetStringOrEmpty(PvImageVersionInfo.CompanyName));
                PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME, string->Buffer);
                PhDereferenceObject(string);
            }
            else
            {
                PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME, PvpGetStringOrNa(PvImageVersionInfo.CompanyName));
            }
        }
        break;
    case PVM_ENTROPY_DONE:
        {
            PPVP_ENTROPY_RESULT result = (PPVP_ENTROPY_RESULT)lParam;
            PPH_STRING string;

            string = PhFormatEntropy(result->ImageEntropy, 6, result->ImageAvgMean, 4, result->ImageVariance, 4);
            PhSetListViewSubItem(context->ListViewHandle, PVP_IMAGE_GENERAL_INDEX_ENTROPY, 1, string->Buffer);
            PhDereferenceObject(string);
            PhFree(result);
        }
        break;
    case PVM_ENTRYPOINT_DONE:
        {
            PPH_STRING string = (PPH_STRING)lParam;

            PhSetListViewSubItem(context->ListViewHandle, PVP_IMAGE_GENERAL_INDEX_ENTRYPOINT, 1, PhGetStringOrEmpty(string));

            if (string)
                PhDereferenceObject(string);
        }
        break;
    case WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case NM_CLICK:
                {
                    switch (header->idFrom)
                    {
                    case IDC_COMPANYNAME_LINK:
                        PvpVerifyFileWithAdditionalCatalog(PvFileName, PH_VERIFY_VIEW_PROPERTIES, hwndDlg, NULL);
                        break;
                    }
                }
                break;
            }

            PvHandleListViewNotifyForCopy(lParam, context->ListViewHandle);

            REFLECT_MESSAGE_DLG(hwndDlg, context->ListViewHandle, uMsg, wParam, lParam);
        }
        break;
    case WM_TIMER:
        {
            switch (wParam)
            {
            case PH_WINDOW_TIMER_DEFAULT:
                {
                    ExtendedListView_SetRedraw(context->ListViewHandle, FALSE);
                    PvUpdatePeFileTimes(context->ListViewHandle);
                    ExtendedListView_SetRedraw(context->ListViewHandle, TRUE);
                }
                break;
            }
        }
        break;
    case WM_CONTEXTMENU:
        {
            PvHandleListViewCommandCopy(hwndDlg, lParam, wParam, context->ListViewHandle);
        }
        break;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLOREDIT:
        {
            PCPV_THEME_COLORS colors = PvGetThemeColors();
            HWND controlHandle = (HWND)lParam;
            HBRUSH brush;

            // The hero card controls sit on the card surface, not the window
            // background, and each carries its own place in the text hierarchy: the
            // file name is primary, the company line is secondary and the version is
            // chip text. (dmex)
            if (PvThemeEnabled() && uMsg != WM_CTLCOLORDLG)
            {
                switch (GetDlgCtrlID(controlHandle))
                {
                case IDC_COMPANYNAME:
                case IDC_VERSION:
                    return (INT_PTR)PvThemeHandleCtlColorEx((HDC)wParam, colors->SecondaryText, colors->CardBackground);
                case IDC_FILEICON:
                    return (INT_PTR)PvThemeHandleCtlColorEx((HDC)wParam, colors->WindowText, colors->ChipBackground);
                default:
                    // Every remaining static and edit on this page is part of the hero
                    // card, including the "Version:" label, so the card surface is the
                    // right default here rather than the window background. (dmex)
                    return (INT_PTR)PvThemeHandleCtlColorEx((HDC)wParam, colors->WindowText, colors->CardBackground);
                }
            }

            // Unthemed, the File group box is filled with the window color, so the
            // read-only edits and the signer link on it would otherwise show the dialog
            // color as bands behind their text.
            if (!PvThemeEnabled() && uMsg != WM_CTLCOLORDLG)
            {
                SetTextColor((HDC)wParam, GetSysColor(COLOR_WINDOWTEXT));
                SetBkMode((HDC)wParam, OPAQUE);
                SetBkColor((HDC)wParam, GetSysColor(COLOR_WINDOW));
                return (INT_PTR)GetSysColorBrush(COLOR_WINDOW);
            }

            if (brush = PvThemeHandleCtlColor((HDC)wParam, uMsg != WM_CTLCOLOREDIT))
                return (INT_PTR)brush;
        }
        break;
    }

    return FALSE;
}

BOOLEAN PvpLoadDbgHelp(
    _Inout_ PPH_SYMBOL_PROVIDER *SymbolProvider
    )
{
    static PH_STRINGREF symbolPath = PH_STRINGREF_INIT(L"_NT_SYMBOL_PATH");
    PPH_STRING searchPath = NULL;
    PPH_STRING currentDirectory;
    PPH_SYMBOL_PROVIDER symbolProvider;

    symbolProvider = PhCreateSymbolProvider(NULL);

    PhSetOptionsSymbolProvider(
        PH_SYMOPT_UNDNAME,
        PhGetIntegerSetting(L"DbgHelpUndecorate") ? PH_SYMOPT_UNDNAME : 0
        );

    PhQueryEnvironmentVariable(NULL, &symbolPath, &searchPath);

    if (PhIsNullOrEmptyString(searchPath))
    {
        searchPath = PhGetStringSetting(L"DbgHelpSearchPath");
    }

    if (!PhIsNullOrEmptyString(searchPath))
    {
        if (currentDirectory = PhGetBaseDirectory(PvFileName))
        {
            static PH_STRINGREF seperator = PH_STRINGREF_INIT(L";");

            // Note: dbghelp doesn't automatically load symbols for images in some cases such as when the symbol path was stripped with PDBALTPATH.
            //  We have to prepend the image directory to the symbol search path so dbghelp can load the symbol information. (dmex)
            // Note: Don't include SRV/HTTP with the prepended directory otherwise symsrv will start using the directory for downloaded symbols.
            //  For example D:\Folder is readonly while C:\Symbols is read/write: "D:\folder;SRV*C:\Symbols*msdl.microsoft.com"

            PhMoveReference(&searchPath, PhConcatStringRef3(
                &currentDirectory->sr,
                &seperator,
                &searchPath->sr
                ));

            PhDereferenceObject(currentDirectory);
        }

        PhSetSearchPathSymbolProvider(symbolProvider, PhGetString(searchPath));
    }

    PhClearReference(&searchPath);

    *SymbolProvider = symbolProvider;
    return TRUE;
}

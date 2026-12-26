/*
 * Undocumented UxTheme definitions.
 *
 * This file is part of System Informer.
 */

#ifndef _NTUXTHEME_H
#define _NTUXTHEME_H

// These interfaces are private, ordinal-only uxtheme.dll exports. The
// declarations below describe the x64 ABI in uxtheme.dll on Windows 11 24H2; callers
// must resolve the ordinals dynamically and must not assume cross-version ABI
// compatibility.

#ifndef _UXTHEME_H_
typedef HANDLE HTHEME;
#endif

typedef HANDLE HTHEMEFILE;

typedef struct _UXTHEME_FILE UXTHEME_FILE, *PUXTHEME_FILE;
typedef struct _LOADTHEMEFORTESTPARAMS LOADTHEMEFORTESTPARAMS, *PLOADTHEMEFORTESTPARAMS;

#define UXTHEME_ORDINAL_REGISTER_DEFAULT_THEME 14
#define UXTHEME_ORDINAL_OPEN_THEME_DATA_FROM_FILE 16
#define UXTHEME_ORDINAL_OPEN_THEME_FILE_FROM_DATA 17
#define UXTHEME_ORDINAL_LOADER_LOAD_THEME 92
#define UXTHEME_ORDINAL_SEND_RELEASE_THEME 116
#define UXTHEME_ORDINAL_LOADER_LOAD_THEME_FOR_TESTING 127
#define UXTHEME_ORDINAL_REGISTER_UX_CONTROL_LIBRARY 144

/**
 * A custom handler used by LoaderLoadTheme to pack and load a theme file.
 * \remarks The parameter types and order are present in the Microsoft public
 * symbols. The final two parameters are derived from the only call site in
 * uxtheme.dll on Windows 11 24H2; their semantic names are not available in public
 * symbols.
 */
typedef HRESULT (WINAPI *PUXTHEME_CUSTOM_LOAD_HANDLER)(
    _In_ PUXTHEME_FILE ThemeFile,
    _Out_writes_opt_(SharedSectionNameLength) PWSTR SharedSectionName,
    _In_ ULONG SharedSectionNameLength,
    _In_ ULONG MaximumThemeFileSize,
    _Out_writes_opt_(NonSharedSectionNameLength) PWSTR NonSharedSectionName,
    _In_ ULONG NonSharedSectionNameLength,
    _In_ INT UnknownDataSize,
    _In_ INT UnknownFlags
    );

/**
 * Loads and packs a visual-style file into shared and non-shared sections.
 *
 * \param ThemeFileHandle An optional handle for an already-open theme file.
 * \param ModuleHandle An optional module containing theme resources.
 * \param ThemeFileName The visual-style file name.
 * \param ColorName An optional color variant name.
 * \param SizeName An optional size variant name.
 * \param SharedSectionHandle Receives the shared theme section handle.
 * \param SharedSectionName An optional buffer that receives the shared section name.
 * \param SharedSectionNameLength The size of SharedSectionName, in characters.
 * \param NonSharedSectionHandle Receives the non-shared theme section handle.
 * \param NonSharedSectionName An optional buffer that receives the non-shared section name.
 * \param NonSharedSectionNameLength The size of NonSharedSectionName, in characters.
 * \param CustomLoadHandler An optional callback that replaces the built-in pack/load operation.
 * \param ReuseSectionHandle An optional output for a reusable section handle.
 * \param LanguageId An optional language override. Zero retains the loader default.
 * \param MaximumThemeFileSize The maximum packed theme size. Values below 10 MiB are raised to 10 MiB.
 * \return An HRESULT indicating success or failure.
 * \remarks Reverse-engineered from uxtheme.dll on Windows 11 24H2, ordinal 92. The
 * 15-parameter ABI is confirmed by the public symbol for CThemeLoader::LoadTheme
 * and the export's x64 stack/register forwarding sequence.
 */
HRESULT
WINAPI
LoaderLoadTheme(
    _In_opt_ HANDLE ThemeFileHandle,
    _In_opt_ HINSTANCE ModuleHandle,
    _In_ PCWSTR ThemeFileName,
    _In_opt_ PCWSTR ColorName,
    _In_opt_ PCWSTR SizeName,
    _Out_ PHANDLE SharedSectionHandle,
    _Out_writes_opt_(SharedSectionNameLength) PWSTR SharedSectionName,
    _In_ ULONG SharedSectionNameLength,
    _Out_ PHANDLE NonSharedSectionHandle,
    _Out_writes_opt_(NonSharedSectionNameLength) PWSTR NonSharedSectionName,
    _In_ ULONG NonSharedSectionNameLength,
    _In_opt_ PUXTHEME_CUSTOM_LOAD_HANDLER CustomLoadHandler,
    _Out_opt_ PHANDLE ReuseSectionHandle,
    _In_ LANGID LanguageId,
    _In_ ULONG MaximumThemeFileSize
    );

/**
 * Loads a visual style using a private test-parameter block.
 *
 * \param Parameters A private LOADTHEMEFORTESTPARAMS block. Its layout is
 * intentionally opaque because Microsoft public symbols expose only the tag.
 * \return An HRESULT indicating success or failure.
 * \remarks Reverse-engineered from uxtheme.dll on Windows 11 24H2, ordinal 127.
 */
HRESULT
WINAPI
LoaderLoadThemeForTesting(
    _Inout_ PLOADTHEMEFORTESTPARAMS Parameters
    );

/**
 * Opens theme data from an already-loaded theme file.
 *
 * \param ThemeFile A theme-file object returned by OpenThemeFileFromData or an equivalent private loader.
 * \param WindowHandle An optional window associated with the theme data.
 * \param ClassList An optional semicolon-separated class list. NULL selects the globals class.
 * \param Flags Private open flags. Windows 11 24H2 distinguishes only zero from nonzero.
 * \return A theme-data handle, or NULL on failure. Extended HRESULT-style error information is stored as the last error.
 * \remarks Reverse-engineered from uxtheme.dll on Windows 11 24H2, ordinal 16. The
 * four-parameter ABI agrees with the legacy ReactOS declaration; the current
 * implementation treats Flags as a Boolean choice rather than a bit mask.
 */
HTHEME
WINAPI
OpenThemeDataFromFile(
    _In_ HTHEMEFILE ThemeFile,
    _In_opt_ HWND WindowHandle,
    _In_opt_ PCWSTR ClassList,
    _In_ ULONG Flags
    );

/**
 * Obtains the underlying theme-file object from a theme-data handle.
 *
 * \param ThemeData A theme-data handle.
 * \param ThemeFile Receives the associated theme-file object.
 * \return An HRESULT indicating success or failure.
 * \remarks Reverse-engineered from uxtheme.dll on Windows 11 24H2, ordinal 17. The
 * implementation validates ThemeData through CThemeApiHelper::OpenHandle and
 * copies the first pointer from the resulting render object to ThemeFile.
 */
HRESULT
WINAPI
OpenThemeFileFromData(
    _In_ HTHEME ThemeData,
    _Out_ HTHEMEFILE* ThemeFile
    );

/**
 * Registers the default machine theme with the Theme Manager.
 *
 * \param ThemeFileName The expandable visual-style file path written to the ThemeManager registry key.
 * \param Override TRUE to set the LMOverRide value; FALSE otherwise.
 * \return An HRESULT indicating success or failure.
 * \remarks Reverse-engineered from uxtheme.dll on Windows 11 24H2, ordinal 14. This
 * routine writes HKLM and therefore normally requires administrative access.
 */
HRESULT
WINAPI
RegisterDefaultTheme(
    _In_ PCWSTR ThemeFileName,
    _In_ BOOL Override
    );

/**
 * Registers the version-7 UxControl library module used for control redirection.
 *
 * \param ModuleHandle The loaded UxControl module. NULL triggers fail-fast.
 * \remarks Reverse-engineered from uxtheme.dll on Windows 11 24H2, ordinal 144. The
 * export has one parameter; apparent extra decompiler parameters belong to the
 * inlined WIL fail-fast call and are not part of the export ABI.
 */
VOID
WINAPI
RegisterUxControlLibrary(
    _In_ HINSTANCE ModuleHandle
    );

/**
 * Requests that the theme service release the named theme.
 *
 * \param ThemeName The null-terminated theme name sent to the theme service.
 * \return An HRESULT indicating success or failure. Returns S_OK when no theme-service connection exists.
 * \remarks Reverse-engineered from uxtheme.dll on Windows 11 24H2, ordinal 116. The
 * export is a direct thunk to CThemeServices::SendReleaseTheme.
 */
HRESULT
WINAPI
SendReleaseTheme(
    _In_ PCWSTR ThemeName
    );

#endif // _NTUXTHEME_H

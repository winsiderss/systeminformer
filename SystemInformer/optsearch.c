/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 */

/*
 * The options window can search the text of its pages. The pages don't have to know about the
 * search: the text is read from the controls of a page, or from its dialog template if the page isn't
 * open yet, and matches are marked by subclassing the controls and tinting the matched text after the
 * control has painted itself.
 */

#include <phapp.h>
#include <cpysave.h>

#include <vssym32.h>
#include <mapldr.h>

typedef enum _PHP_OPTIONS_CONTROL_TYPE
{
    OptionsControlTypeNone,
    OptionsControlTypeStatic,
    OptionsControlTypeButton,
    OptionsControlTypeListView,
    OptionsControlTypeTreeNew
} PHP_OPTIONS_CONTROL_TYPE;

// DLGITEMTEMPLATEEX, the class, the title and the creation data follow
typedef struct _PHP_OPTIONS_TEMPLATE_ITEM
{
    ULONG HelpId;
    ULONG ExStyle;
    ULONG Style;
    SHORT X;
    SHORT Y;
    SHORT Width;
    SHORT Height;
    ULONG Id;
} PHP_OPTIONS_TEMPLATE_ITEM, *PPHP_OPTIONS_TEMPLATE_ITEM;

typedef struct _PHP_OPTIONS_CONTROL_CONTEXT
{
    WNDPROC DefaultWindowProc;
    PHP_OPTIONS_CONTROL_TYPE Type;
    BOOLEAN Highlighted;
} PHP_OPTIONS_CONTROL_CONTEXT, *PPHP_OPTIONS_CONTROL_CONTEXT;

typedef struct _PHP_OPTIONS_SEARCH_ALIAS
{
    PH_STRINGREF Label;
    PH_STRINGREF Aliases;
} PHP_OPTIONS_SEARCH_ALIAS, *PPHP_OPTIONS_SEARCH_ALIAS;

#define ALIAS(Label, Aliases) \
    { PH_STRINGREF_INIT(Label), PH_STRINGREF_INIT(Aliases) }

// Other words that find a setting. A label is the exact text of a setting or the name of a page. Leave
// out the mnemonic prefix of labels and buttons, but keep it in list rows, which show it. The aliases
// apply to that text on any page. A search has to match the start of a word of an alias. Leave out
// words the label already contains.
static CONST PHP_OPTIONS_SEARCH_ALIAS PhpOptionsSearchAliases[] =
{
    // Pages
    ALIAS(L"Advanced", L"all settings, hidden settings, expert"),
    ALIAS(L"Highlighting", L"colors, colours, color coding"),
    ALIAS(L"Tray Icon", L"system tray, notification area, notifications, toast, alerts"),
    ALIAS(L"Graphs", L"charts, colors, colours"),
    ALIAS(L"Plugins", L"extensions, add-ons, addons"),
    ALIAS(L"Agent Tools", L"AI assistant, Model Context Protocol, LLM"),
    ALIAS(L"Agent Tools - Agents", L"AI assistant, Model Context Protocol, LLM"),
    ALIAS(L"Notifications - Processes", L"alerts, toast"),
    ALIAS(L"Notifications - Services", L"alerts, toast"),
    ALIAS(L"Notifications - Devices", L"alerts, toast"),
    ALIAS(L"Notifications - Logging", L"alerts"),
    ALIAS(L"ExtendedTools", L"Extended Tools"),
    ALIAS(L"Disk Devices", L"drives, hard disk, HDD, SSD, NVMe, storage"),
    ALIAS(L"Graphics Devices", L"GPU, graphics card, video card"),
    ALIAS(L"Network Devices", L"network adapters, Ethernet, Wi-Fi, WiFi, NIC"),
    ALIAS(L"RAPL Devices", L"power usage, power consumption, watts"),
    ALIAS(L"OnlineChecks", L"Online Checks"),
    ALIAS(L"ToolStatus", L"Tool Status"),
    ALIAS(L"UserNotes", L"User Notes, comments"),

    // General
    ALIAS(L"Search engine:", L"web search, search online, Google, Bing"),
    ALIAS(L"PE viewer:", L"peview, portable executable, executable viewer, inspect"),
    ALIAS(L"Symbol path:", L"debug symbols, PDB, dbghelp"),
    ALIAS(L"Max. size unit:", L"maximum size, KB, MB, GB"),
    ALIAS(L"Icon processes:", L"tray menu, number of processes"),
    ALIAS(L"Application font:", L"typeface, text size, font size"),
    ALIAS(L"Monospace...", L"fixed-width, fixed width"),
    ALIAS(L"Graph history length:", L"sample count, samples"),
    ALIAS(L"Allow only one instance", L"single instance, multiple instances, second instance"),
    ALIAS(L"Hide when closed", L"close to tray, minimize to tray, run in background"),
    ALIAS(L"Hide when minimized", L"minimize to tray"),
    ALIAS(L"Start when I log on", L"startup, start up, autostart, auto-start, login, logon, sign in, boot"),
    ALIAS(L"Start hidden", L"start minimized, start in tray"),
    ALIAS(L"Enable warnings", L"confirmation, confirm, prompts"),
    ALIAS(L"Enable kernel-mode driver", L"kernel driver, KSystemInformer, KSI"),
    ALIAS(L"Enable monospace fonts", L"fixed-width, fixed width"),
    ALIAS(L"Enable plugins", L"extensions, add-ons, addons"),
    ALIAS(L"Enable undecorated symbols", L"demangle, name mangling, mangled names"),
    ALIAS(L"Enable AVX extensions (experimental)", L"SIMD, vector instructions"),
    ALIAS(L"Enable column header totals (experimental)", L"sum"),
    ALIAS(L"Enable cycle-based CPU usage", L"processor usage, cycle time"),
    ALIAS(L"Enable low-latency mode (experimental)", L"high resolution, high-resolution timer"),
    ALIAS(L"Enable fixed graph scaling (experimental)", L"graph scale"),
    ALIAS(L"Enable tray information window", L"system tray, notification area"),
    ALIAS(L"Remember last selected window", L"last tab, selected tab, restore tab"),
    ALIAS(L"Enable theme support (experimental)", L"dark mode, dark theme, light mode, light theme, night mode, appearance, color scheme"),
    ALIAS(L"Enable start as admin (experimental)", L"administrator, run as administrator, elevated, elevation, UAC"),
    ALIAS(L"Enable streamer mode (disable window capture) (experimental)", L"screen sharing, screen share, screen recording, screenshot, privacy"),
    ALIAS(L"Resolve network addresses", L"hostnames, host names, reverse DNS"),
    ALIAS(L"Resolve DNS over HTTPS (DoH)", L"secure DNS, encrypted DNS"),
    ALIAS(L"Show tooltips instantly", L"hover, tooltip delay"),
    ALIAS(L"Check images for coherency", L"process hollowing, tampering, modified images"),
    ALIAS(L"Check images for digital signatures", L"signed, unsigned, verify, certificate, publisher"),
    ALIAS(L"Check services for digital signatures", L"signed, unsigned, verify, certificate, publisher"),
    ALIAS(L"Single-click tray icons", L"system tray, notification area, double-click"),
    ALIAS(L"Icon click toggles visibility", L"tray icon, system tray, notification area"),
    ALIAS(L"Include usage of collapsed processes", L"child processes, subprocesses, process tree"),
    ALIAS(L"Show advanced options", L"all settings, hidden settings, expert"),

    // Highlighting
    ALIAS(L"New objects:", L"started, created"),
    ALIAS(L"Removed objects:", L"terminated, exited, ended, deleted"),
    ALIAS(L"Own processes", L"my processes, current user"),
    ALIAS(L"System processes", L"Local System, NT AUTHORITY"),
    ALIAS(L"Service processes", L"svchost"),
    ALIAS(L"Background processes", L"low priority"),
    ALIAS(L"Job processes", L"job object"),
    ALIAS(L"32-bit processes", L"WOW64, x86"),
    ALIAS(L"Elevated processes", L"administrator, UAC"),
    ALIAS(L"UIAccess processes", L"UI access, accessibility"),
    ALIAS(L"Pico processes", L"WSL, Windows Subsystem for Linux"),
    ALIAS(L"Immersive processes and DLLs", L"UWP, Store apps, Modern UI, Metro, packaged apps"),
    ALIAS(L"Suspended processes and threads", L"paused, frozen"),
    ALIAS(L".NET processes and DLLs", L"dotnet, managed code, CLR"),
    ALIAS(L"Packed processes", L"compressed, UPX"),
    ALIAS(L"Low process image coherency", L"process hollowing, tampering"),
    ALIAS(L"GUI threads", L"user interface"),
    ALIAS(L"Suspended", L"paused, frozen"),
    ALIAS(L"Delay execution", L"sleep"),
    ALIAS(L"Dual mode", L"dual stack, IPv4 and IPv6"),
    ALIAS(L"CMD variables", L"command prompt"),
    ALIAS(L"Elevated", L"administrator, UAC"),
    ALIAS(L"CFG pages", L"Control Flow Guard"),
    ALIAS(L"Execute pages", L"executable memory"),
    ALIAS(L"Untrusted modules", L"unsigned, not signed, digital signature"),
    ALIAS(L"Low image coherency", L"tampering, modified images"),
    ALIAS(L".NET modules", L"dotnet, managed code, CLR"),
    ALIAS(L"Immersive modules", L"UWP, Store apps, Modern UI, Metro, packaged apps"),
    ALIAS(L"Relocated modules", L"rebased, image base, ASLR"),
    ALIAS(L"Known DLLs", L"KnownDLLs"),
    ALIAS(L"Mapped modules", L"memory-mapped files"),
    ALIAS(L"Relocated DLLs", L"rebased, image base, ASLR"),
    ALIAS(L"Protected processes", L"PPL, Protected Process Light"),
    ALIAS(L"Inheritable handles", L"inherited"),
    ALIAS(L"Untrusted DLLs and Services", L"unsigned, not signed, digital signature"),
    ALIAS(L"Power efficiency", L"efficiency mode, eco mode, EcoQoS, power throttling"),

    // Tray Icon
    ALIAS(L"Lazy start", L"delay, delayed start"),
    ALIAS(L"Persist tray icon layout", L"remember position, icon order"),
    ALIAS(L"Transparent tray icons", L"opacity"),
    ALIAS(L"New processes", L"started processes"),
    ALIAS(L"Terminated processes", L"ended, exited, closed, killed"),
    ALIAS(L"New services", L"installed services, created services"),
    ALIAS(L"Deleted services", L"uninstalled services, removed services"),
    ALIAS(L"Modified services", L"changed services"),
    ALIAS(L"Arrived devices", L"connected, plugged in, USB"),
    ALIAS(L"Removed devices", L"disconnected, unplugged, ejected, USB"),
    ALIAS(L"CPU &usage", L"CPU usage, processor"),
    ALIAS(L"CPU &history", L"CPU history, processor"),
    ALIAS(L"&Commit charge history", L"virtual memory, page file"),
    ALIAS(L"&Physical memory history", L"RAM, memory usage"),
    ALIAS(L"CPU usage (text)", L"processor"),
    ALIAS(L"Commit usage (text)", L"virtual memory, page file"),
    ALIAS(L"Physical usage (text)", L"RAM, memory usage"),

    // Graphs
    ALIAS(L"Show commit charge instead of physical memory in summary view", L"RAM, virtual memory, system information"),

    // Agent Tools
    ALIAS(L"Serve agent tools (MCP) for this session", L"AI assistant, Model Context Protocol, LLM"),
    ALIAS(L"Ask before allowing an agent to connect", L"confirm, permission, consent"),

    // Agent Tools - Agents
    ALIAS(L"Revoke grants", L"permissions"),

    // ExtendedTools
    ALIAS(L"Enable Disk and Network monitoring", L"ETW, event tracing"),
    ALIAS(L"Enable GPU monitoring", L"graphics card, video card"),
    ALIAS(L"Enable NPU monitoring", L"neural processing unit, AI accelerator"),
    ALIAS(L"GPU/NPU temperature unit:", L"Celsius, Fahrenheit, degrees"),
    ALIAS(L"Enable FPS monitoring", L"frames per second, frame rate, framerate"),
    ALIAS(L"Enable per-process GPU adapter statistics", L"graphics card, video card"),

    // NetworkTools
    ALIAS(L"Ping packet length:", L"packet size"),
    ALIAS(L"Max Tracert Hops:", L"traceroute, trace route, maximum hops"),
    ALIAS(L"GeoLite Update", L"GeoIP, country, IP location"),

    // OnlineChecks
    ALIAS(L"Enable scanning", L"antivirus, virus, malware"),
    ALIAS(L"Automatic submission", L"upload"),
    ALIAS(L"Scan exclusions", L"allowlist, whitelist, exceptions, ignore"),

    // ToolStatus
    ALIAS(L"Resolve ghost windows to hung windows", L"not responding, frozen"),
    ALIAS(L"Auto-hide main menu (Alt or F10 key toggle)", L"hide menu bar"),
    ALIAS(L"Enable auto focus to search box", L"autofocus"),
    ALIAS(L"Enable large toolbar icons", L"icon size, big icons"),
    ALIAS(L"Use screen overlay when finding windows", L"window finder"),
    ALIAS(L"Use snapshot picker when finding windows", L"window finder, screenshot"),

    // Updater
    ALIAS(L"Check for updates automatically", L"auto-update, auto update, upgrade, new version"),
    ALIAS(L"Show update notifications instead of update prompts", L"toast"),
};

#undef ALIAS

#define PHP_OPTIONS_CONTROL_CONTEXT_TAG 0x4F53 // 'OS'
#define PHP_OPTIONS_MAXIMUM_MATCH_RANGES 32

// Backgrounds between these limits get a frame instead of a tint.
#define PHP_OPTIONS_MAXIMUM_DARK_BRIGHTNESS 90
#define PHP_OPTIONS_MINIMUM_LIGHT_BRIGHTNESS 128

// Raster operations that tint the background and keep the text on top of it readable.
#define PHP_OPTIONS_ROP_AND 0x00A000C9 // destination AND brush
#define PHP_OPTIONS_ROP_OR 0x00FA0089 // destination OR brush

ULONG_PTR PhOptionsSearchMatchHandle = 0;

static BOOLEAN PhpOptionsMatchAliases(
    _In_ PCPH_STRINGREF Aliases
    )
{
    PH_SEARCHCONTROL_MATCH_RANGE ranges[PHP_OPTIONS_MAXIMUM_MATCH_RANGES];
    ULONG rangeCount;

    if (!PhSearchControlMatchEx(PhOptionsSearchMatchHandle, Aliases, ranges, RTL_NUMBER_OF(ranges), &rangeCount))
        return FALSE;

    for (ULONG i = 0; i < rangeCount; i++)
    {
        if (ranges[i].Start == 0 || !iswalnum(Aliases->Buffer[ranges[i].Start - 1]))
            return TRUE;
    }

    return FALSE;
}

static BOOLEAN PhpOptionsMatchLabelAliases(
    _In_ PCPH_STRINGREF Label
    )
{
    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpOptionsSearchAliases); i++)
    {
        if (
            PhEqualStringRef(&PhpOptionsSearchAliases[i].Label, Label, FALSE) &&
            PhpOptionsMatchAliases(&PhpOptionsSearchAliases[i].Aliases)
            )
        {
            return TRUE;
        }
    }

    return FALSE;
}

static BOOLEAN PhpOptionsMatchText(
    _In_ PCPH_STRINGREF Text
    )
{
    return PhSearchControlMatch(PhOptionsSearchMatchHandle, Text) || PhpOptionsMatchLabelAliases(Text);
}

/**
 * Determines whether a section matches the search of the options window.
 *
 * \param Name The name of the section.
 * \param Text The text of the section, see PhOptionsAppendTemplateText.
 * \return TRUE if the name, a text on the page or an alias of either matches the search.
 */
BOOLEAN PhOptionsMatchSection(
    _In_ PCPH_STRINGREF Name,
    _In_ PCPH_STRINGREF Text
    )
{
    PH_STRINGREF remaining = *Text;
    PH_STRINGREF line;

    if (PhpOptionsMatchText(Name) || PhSearchControlMatch(PhOptionsSearchMatchHandle, Text))
        return TRUE;

    while (remaining.Length != 0)
    {
        PhSplitStringRefAtChar(&remaining, L'\n', &line, &remaining);

        if (PhpOptionsMatchLabelAliases(&line))
            return TRUE;
    }

    return FALSE;
}

static PHP_OPTIONS_CONTROL_TYPE PhpOptionsGetControlType(
    _In_ HWND WindowHandle
    )
{
    WCHAR className[MAX_PATH];

    if (!NT_SUCCESS(PhGetClassName(WindowHandle, className, RTL_NUMBER_OF(className), NULL)))
        return OptionsControlTypeNone;

    if (PhEqualStringZ(className, WC_STATIC, TRUE))
        return OptionsControlTypeStatic;
    if (PhEqualStringZ(className, WC_BUTTON, TRUE))
        return OptionsControlTypeButton;
    if (PhEqualStringZ(className, WC_LISTVIEW, TRUE))
        return OptionsControlTypeListView;
    if (PhEqualStringZ(className, PH_TREENEW_CLASSNAME, TRUE))
        return OptionsControlTypeTreeNew;

    return OptionsControlTypeNone;
}

static PPH_STRING PhpOptionsCreateLabelText(
    _In_ PHP_OPTIONS_CONTROL_TYPE Type,
    _In_ ULONG Style,
    _In_opt_ PCWSTR WindowText
    )
{
    PPH_STRING text;
    SIZE_T length;
    SIZE_T count = 0;

    if (Type == OptionsControlTypeStatic)
    {
        switch (Style & SS_TYPEMASK)
        {
        case SS_LEFT:
        case SS_CENTER:
        case SS_RIGHT:
        case SS_SIMPLE:
        case SS_LEFTNOWORDWRAP:
            break;
        default:
            return NULL;
        }
    }

    if (!WindowText)
        return NULL;

    text = PhCreateString(WindowText);

    if (Type == OptionsControlTypeStatic && (Style & SS_NOPREFIX))
        return text;

    // Remove the mnemonic prefixes, they are not a part of the displayed text.

    length = text->Length / sizeof(WCHAR);

    for (SIZE_T i = 0; i < length; i++)
    {
        if (text->Buffer[i] == L'&' && ++i == length)
            break;

        text->Buffer[count++] = text->Buffer[i];
    }

    text->Length = count * sizeof(WCHAR);
    text->Buffer[count] = UNICODE_NULL;

    return text;
}

static PPH_STRING PhpOptionsGetLabelText(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type
    )
{
    PPH_STRING windowText = PhGetWindowText(WindowHandle);
    PPH_STRING text = PhpOptionsCreateLabelText(Type, PhGetWindowStyle(WindowHandle), PhGetString(windowText));

    PhClearReference(&windowText);

    return text;
}

static ULONG PhpOptionsGetRowCount(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type
    )
{
    switch (Type)
    {
    case OptionsControlTypeListView:
        return ListView_GetItemCount(WindowHandle);
    case OptionsControlTypeTreeNew:
        return TreeNew_GetFlatNodeCount(WindowHandle);
    default:
        return 1;
    }
}

static ULONG PhpOptionsGetColumnCount(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type
    )
{
    switch (Type)
    {
    case OptionsControlTypeListView:
        {
            if ((PhGetWindowStyle(WindowHandle) & LVS_TYPEMASK) == LVS_REPORT)
                return Header_GetItemCount(ListView_GetHeader(WindowHandle));
        }
        return 1;
    case OptionsControlTypeTreeNew:
        return TreeNew_GetVisibleColumnCount(WindowHandle);
    default:
        return 1;
    }
}

/**
 * Retrieves the text of a cell of a control. Controls other than lists have a single cell.
 *
 * \param WindowHandle A handle to the control.
 * \param Type The type of the control.
 * \param Row The index of the row.
 * \param Column The index of the column.
 * \return The displayed text, or NULL if the cell has no text.
 */
static PPH_STRING PhpOptionsGetCellText(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type,
    _In_ ULONG Row,
    _In_ ULONG Column
    )
{
    switch (Type)
    {
    case OptionsControlTypeListView:
        return PhGetListViewItemText(WindowHandle, Row, Column);
    case OptionsControlTypeTreeNew:
        {
            PH_TREENEW_COLUMN column;
            PH_TREENEW_GET_CELL_TEXT getCellText;

            memset(&getCellText, 0, sizeof(PH_TREENEW_GET_CELL_TEXT));

            if (!TreeNew_GetVisibleColumn(WindowHandle, Column, &column))
                return NULL;
            if (!(getCellText.Node = TreeNew_GetFlatNode(WindowHandle, Row)))
                return NULL;

            getCellText.Id = column.Id;

            if (!TreeNew_GetCellText(WindowHandle, &getCellText))
                return NULL;

            return PhCreateString2(&getCellText.Text);
        }
    default:
        return PhpOptionsGetLabelText(WindowHandle, Type);
    }
}

static BOOLEAN PhpOptionsFindMatchingCell(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type,
    _Out_ PULONG Row,
    _Out_ PULONG Column
    )
{
    ULONG rowCount = PhpOptionsGetRowCount(WindowHandle, Type);
    ULONG columnCount = PhpOptionsGetColumnCount(WindowHandle, Type);

    // A match in the first column, usually the name, is better than one in the other columns.

    for (ULONG column = 0; column < columnCount; column++)
    {
        for (ULONG row = 0; row < rowCount; row++)
        {
            PPH_STRING text;
            BOOLEAN matched;

            if (!(text = PhpOptionsGetCellText(WindowHandle, Type, row, column)))
                continue;

            matched = PhpOptionsMatchText(&text->sr);
            PhDereferenceObject(text);

            if (matched)
            {
                *Row = row;
                *Column = column;
                return TRUE;
            }
        }
    }

    return FALSE;
}

// Skips a menu, class or title in a dialog template. It's a string or USHRT_MAX and an ordinal.
static PWSTR PhpOptionsSkipTemplateString(
    _In_ PWSTR String
    )
{
    return *String == USHRT_MAX ? String + 2 : String + PhCountStringZ(String) + 1;
}

/**
 * Appends the texts of the visible labels and buttons in the dialog template of an options page.
 *
 * \param StringBuilder A string builder. The texts are separated by newlines.
 * \param Instance The module that contains the template.
 * \param Template The name of the template. Only extended templates are supported.
 * \remarks Creating the dialogs of all pages would delay the first letter of a search.
 */
VOID PhOptionsAppendTemplateText(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ PVOID Instance,
    _In_ PCWSTR Template
    )
{
    PDLGTEMPLATEEX dialogTemplate;
    PWSTR position;

    if (!NT_SUCCESS(PhLoadResource(Instance, Template, RT_DIALOG, NULL, &dialogTemplate)) || dialogTemplate->signature != USHRT_MAX)
        return;

    position = PhpOptionsSkipTemplateString((PWSTR)(&dialogTemplate->cy + 1)); // menu
    position = PhpOptionsSkipTemplateString(position); // class
    position = PhpOptionsSkipTemplateString(position); // title

    if (dialogTemplate->style & DS_SETFONT)
        position = PhpOptionsSkipTemplateString(position + 3); // size, weight, italic and charset

    for (USHORT i = 0; i < dialogTemplate->cDlgItems; i++)
    {
        PPHP_OPTIONS_TEMPLATE_ITEM item = ALIGN_UP_POINTER(position, ULONG);
        PWSTR className = (PWSTR)(item + 1);
        PWSTR title = PhpOptionsSkipTemplateString(className);
        PHP_OPTIONS_CONTROL_TYPE type = OptionsControlTypeNone;
        PPH_STRING text;

        position = PhpOptionsSkipTemplateString(title);
        position = PTR_ADD_OFFSET(position, sizeof(USHORT) + *position); // creation data

        if (className[0] == USHRT_MAX && className[1] == 0x80)
            type = OptionsControlTypeButton;
        else if (className[0] == USHRT_MAX && className[1] == 0x82)
            type = OptionsControlTypeStatic;

        if (type == OptionsControlTypeNone || !(item->Style & WS_VISIBLE) || title[0] == USHRT_MAX)
            continue;

        if (text = PhpOptionsCreateLabelText(type, item->Style, title))
        {
            PhAppendStringBuilder(StringBuilder, &text->sr);
            PhAppendCharStringBuilder(StringBuilder, L'\n');
            PhDereferenceObject(text);
        }
    }
}

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
static BOOLEAN CALLBACK PhpOptionsMatchPageCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PBOOLEAN matched = Context;
    PHP_OPTIONS_CONTROL_TYPE type = PhpOptionsGetControlType(WindowHandle);
    ULONG row;
    ULONG column;

    if (type != OptionsControlTypeNone && (PhGetWindowStyle(WindowHandle) & WS_VISIBLE))
        *matched = PhpOptionsFindMatchingCell(WindowHandle, type, &row, &column);

    return !*matched;
}

/**
 * Determines whether an open page matches the search of the options window.
 *
 * \param Name The name of the section.
 * \param DialogHandle A handle to the page.
 * \return TRUE if the name, a text on the page or an alias of either matches the search.
 */
BOOLEAN PhOptionsMatchPage(
    _In_ PCPH_STRINGREF Name,
    _In_ HWND DialogHandle
    )
{
    BOOLEAN matched = PhpOptionsMatchText(Name);

    if (!matched)
        PhEnumChildWindows(DialogHandle, PhpOptionsMatchPageCallback, &matched);

    return matched;
}

static VOID PhpOptionsHighlightRect(
    _In_ HDC Hdc,
    _In_ PRECT Rect
    )
{
    COLORREF backgroundColor;
    ULONG brightness;
    BOOLEAN darkBackground;
    HBRUSH oldBrush;

    if ((backgroundColor = GetPixel(Hdc, Rect->left + 1, Rect->top + 1)) == CLR_INVALID)
        return;

    brightness = PhGetColorBrightness(backgroundColor);

    if (brightness > PHP_OPTIONS_MAXIMUM_DARK_BRIGHTNESS && brightness < PHP_OPTIONS_MINIMUM_LIGHT_BRIGHTNESS)
    {
        SetDCBrushColor(Hdc, brightness > 100 ? RGB(0, 0, 0) : RGB(255, 255, 255)); // same as extlv.c
        FrameRect(Hdc, Rect, PhStockDcBrush);
        return;
    }

    // The tinted background of a light label or button still has to count as light, and that of a
    // dark one as dark, since its text can be highlighted again without its background being drawn
    // again.

    darkBackground = brightness <= PHP_OPTIONS_MAXIMUM_DARK_BRIGHTNESS;
    oldBrush = SelectBrush(Hdc, PhStockDcBrush);
    SetDCBrushColor(Hdc, darkBackground ? RGB(96, 48, 0) : RGB(255, 224, 64));
    PatBlt(
        Hdc,
        Rect->left,
        Rect->top,
        Rect->right - Rect->left,
        Rect->bottom - Rect->top,
        darkBackground ? PHP_OPTIONS_ROP_OR : PHP_OPTIONS_ROP_AND
        );
    SelectBrush(Hdc, oldBrush);
}

/**
 * Determines the length of the next line of a text, using the line breaks of DrawText.
 *
 * \param Hdc The device context.
 * \param Text The remaining text.
 * \param Length The length of the remaining text, in characters.
 * \param Width The width available for the line.
 * \param Format The DrawText format flags.
 * \param NextLine A variable which receives the offset of the line after this one.
 * \return The length of the line, in characters.
 */
static ULONG PhpOptionsGetTextLine(
    _In_ HDC Hdc,
    _In_reads_(Length) PCWSTR Text,
    _In_ ULONG Length,
    _In_ LONG Width,
    _In_ ULONG Format,
    _Out_ PULONG NextLine
    )
{
    ULONG lineLength;
    ULONG breakOffset;
    INT fitLength;
    SIZE textSize;

    *NextLine = Length;

    if (Format & DT_SINGLELINE)
        return Length;

    for (lineLength = 0; lineLength < Length; lineLength++)
    {
        if (Text[lineLength] == L'\r' || Text[lineLength] == L'\n')
        {
            *NextLine = lineLength + 1;

            if (Text[lineLength] == L'\r' && *NextLine < Length && Text[*NextLine] == L'\n')
                *NextLine += 1;

            break;
        }
    }

    if (!(Format & DT_WORDBREAK))
        return lineLength;
    if (!GetTextExtentExPoint(Hdc, Text, lineLength, Width, &fitLength, NULL, &textSize))
        return lineLength;
    if ((ULONG)fitLength >= lineLength)
        return lineLength;

    // Break at the last space that fits. A word that is wider than the line is not broken.

    for (breakOffset = fitLength; breakOffset != 0 && Text[breakOffset] != L' '; breakOffset--)
        NOTHING;

    if (breakOffset == 0)
    {
        for (breakOffset = fitLength; breakOffset < lineLength && Text[breakOffset] != L' '; breakOffset++)
            NOTHING;

        if (breakOffset == lineLength)
            return lineLength;
    }

    *NextLine = breakOffset + 1;

    return breakOffset;
}

/**
 * Highlights the parts of a text that match the search of the options window.
 *
 * \param Hdc The device context the text was drawn to, with the font of the text selected.
 * \param Text The text.
 * \param Rect The rectangle the text was drawn in.
 * \param Format The DrawText format flags the text was drawn with. DT_CENTER, DT_RIGHT,
 * DT_VCENTER, DT_SINGLELINE and DT_WORDBREAK are supported. DT_VCENTER needs DT_SINGLELINE.
 * \remarks The function does nothing if there is no search. The whole text is highlighted if only
 * an alias of the text matches.
 */
VOID PhOptionsHighlightSearchText(
    _In_ HDC Hdc,
    _In_ PCPH_STRINGREF Text,
    _In_ PRECT Rect,
    _In_ ULONG Format
    )
{
    PH_SEARCHCONTROL_MATCH_RANGE ranges[PHP_OPTIONS_MAXIMUM_MATCH_RANGES];
    ULONG rangeCount;
    ULONG textLength;
    ULONG lineLength;
    ULONG nextLine;
    LONG width;
    LONG y;
    TEXTMETRIC textMetrics;
    RECT clipRect;

    textLength = (ULONG)(Text->Length / sizeof(WCHAR));

    if (!PhSearchControlMatchEx(PhOptionsSearchMatchHandle, Text, ranges, RTL_NUMBER_OF(ranges), &rangeCount))
    {
        if (!PhpOptionsMatchLabelAliases(Text))
            return;

        ranges[0].Start = 0;
        ranges[0].Length = textLength;
        rangeCount = 1;
    }

    if (!GetTextMetrics(Hdc, &textMetrics) || GetClipBox(Hdc, &clipRect) == ERROR)
        return;

    width = Rect->right - Rect->left;
    y = Rect->top;

    if (Format & DT_VCENTER)
        y += (Rect->bottom - Rect->top - textMetrics.tmHeight) / 2;

    for (ULONG line = 0; line < textLength; line += nextLine)
    {
        PCWSTR lineText = Text->Buffer + line;
        SIZE lineSize;
        LONG x = Rect->left;

        lineLength = PhpOptionsGetTextLine(Hdc, lineText, textLength - line, width, Format, &nextLine);

        if ((Format & (DT_CENTER | DT_RIGHT)) && GetTextExtentPoint32(Hdc, lineText, lineLength, &lineSize))
        {
            if (Format & DT_CENTER)
                x += (width - lineSize.cx) / 2;
            else
                x += width - lineSize.cx;
        }

        for (ULONG i = 0; i < rangeCount; i++)
        {
            ULONG start = max(ranges[i].Start, line);
            ULONG end = min(ranges[i].Start + ranges[i].Length, line + lineLength);
            SIZE startSize;
            SIZE endSize;
            RECT rect;

            if (start >= end)
                continue;
            if (!GetTextExtentPoint32(Hdc, lineText, start - line, &startSize))
                continue;
            if (!GetTextExtentPoint32(Hdc, lineText, end - line, &endSize))
                continue;

            rect.left = x + startSize.cx;
            rect.top = y;
            rect.right = x + endSize.cx;
            rect.bottom = y + textMetrics.tmHeight;

            if (PhIntersectRect(&rect, &rect, Rect) && PhIntersectRect(&rect, &rect, &clipRect))
                PhpOptionsHighlightRect(Hdc, &rect);
        }

        y += textMetrics.tmHeight;
    }
}

static LONG PhpOptionsGetCheckBoxTextOffset(
    _In_ HWND WindowHandle,
    _In_ HDC Hdc
    )
{
    LONG dpiValue = PhGetWindowDpi(WindowHandle);
    HTHEME themeHandle;
    SIZE glyphSize;
    SIZE spaceSize;

    glyphSize.cx = PhGetSystemMetrics(SM_CXMENUCHECK, dpiValue);

    if (themeHandle = PhOpenThemeData(WindowHandle, VSCLASS_BUTTON, dpiValue))
    {
        PhGetThemePartSize(themeHandle, Hdc, BP_CHECKBOX, CBS_UNCHECKEDNORMAL, NULL, THEMEPARTSIZE_TRUE, &glyphSize);
        PhCloseThemeData(themeHandle);
    }

    if (PhEnableThemeSupport)
        return glyphSize.cx + 4; // same as PhThemeWindowDrawButton

    if (!GetTextExtentPoint32(Hdc, L"0", 1, &spaceSize))
        spaceSize.cx = 0;

    return glyphSize.cx + spaceSize.cx / 2;
}

static ULONG PhpOptionsGetLabelRect(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type,
    _In_ HDC Hdc,
    _Inout_ PRECT Rect
    )
{
    ULONG style = PhGetWindowStyle(WindowHandle);
    BUTTON_IMAGELIST imageList = { 0 };
    LONG imageWidth;
    LONG imageHeight;

    if (Type == OptionsControlTypeStatic)
    {
        ULONG type = style & SS_TYPEMASK;
        ULONG format = type == SS_CENTER ? DT_CENTER : type == SS_RIGHT ? DT_RIGHT : DT_LEFT;

        if (style & SS_CENTERIMAGE)
            return format | DT_SINGLELINE | DT_VCENTER;
        if (style & SS_ELLIPSISMASK)
            return format | DT_SINGLELINE;
        if (type == SS_LEFT || type == SS_CENTER || type == SS_RIGHT)
            return format | DT_WORDBREAK;

        return format;
    }

    switch (style & BS_TYPEMASK)
    {
    case BS_GROUPBOX:
        // Group boxes drawn by theme.c, which plugin pages use without a theme too, scale the offset
        // of the text. Windows doesn't.
        Rect->left += PhGetWindowContext(WindowHandle, LONG_MAX) ? PhScaleToDisplay(12, PhGetWindowDpi(WindowHandle)) : 9;
        return DT_LEFT | DT_SINGLELINE;
    case BS_CHECKBOX:
    case BS_AUTOCHECKBOX:
    case BS_3STATE:
    case BS_AUTO3STATE:
    case BS_RADIOBUTTON:
    case BS_AUTORADIOBUTTON:
        if (!(style & BS_PUSHLIKE))
        {
            Rect->left += PhpOptionsGetCheckBoxTextOffset(WindowHandle, Hdc);
            return DT_LEFT | DT_VCENTER | DT_SINGLELINE;
        }
        break;
    }

    // An image, such as the shield, moves the centered text to the right.

    if (Button_GetImageList(WindowHandle, &imageList) && imageList.himl)
    {
        if (PhEnableThemeSupport)
            Rect->left += PhScaleToDisplay(6, PhGetWindowDpi(WindowHandle)); // same as PhThemeDrawButtonIcon
        else if (PhImageListGetIconSize(imageList.himl, &imageWidth, &imageHeight))
            Rect->left += imageWidth;
    }

    return DT_CENTER | DT_VCENTER | DT_SINGLELINE;
}

/**
 * Determines where a control draws the text of a cell and selects the font of the text.
 *
 * \param WindowHandle A handle to the control.
 * \param Type The type of the control.
 * \param Row The index of the row.
 * \param Column The index of the column.
 * \param Hdc The device context of the control.
 * \param Rect A variable which receives the rectangle of the text.
 * \param Format A variable which receives the DrawText format flags of the text.
 * \return TRUE if the control draws the text of the cell, otherwise FALSE.
 */
_Success_(return)
static BOOLEAN PhpOptionsGetCellRect(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type,
    _In_ ULONG Row,
    _In_ ULONG Column,
    _In_ HDC Hdc,
    _Out_ PRECT Rect,
    _Out_ PULONG Format
    )
{
    *Format = DT_LEFT | DT_VCENTER | DT_SINGLELINE;

    switch (Type)
    {
    case OptionsControlTypeListView:
        if (Column == 0)
        {
            if (!ListView_GetItemRect(WindowHandle, Row, Rect, LVIR_LABEL))
                return FALSE;

            Rect->left += 2;
        }
        else
        {
            if (!ListView_GetSubItemRect(WindowHandle, Row, Column, LVIR_LABEL, Rect))
                return FALSE;

            Rect->left += 6;
            Rect->right -= 6;
        }
        return TRUE;
    case OptionsControlTypeTreeNew:
        {
            PH_TREENEW_COLUMN column;
            PPH_TREENEW_COLUMN firstColumn;
            PH_TREENEW_GET_CELL_PARTS cellParts;

            memset(&cellParts, 0, sizeof(PH_TREENEW_GET_CELL_PARTS));

            if (!TreeNew_GetVisibleColumn(WindowHandle, Column, &column))
                return FALSE;

            // Custom drawn columns highlight their text themselves.
            if (column.CustomDraw)
                return FALSE;

            // The control only adds the space for the indentation and the icon to its own first column.
            firstColumn = TreeNew_GetFirstColumn(WindowHandle);

            cellParts.Flags = TN_MEASURE_TEXT;
            cellParts.Node = TreeNew_GetFlatNode(WindowHandle, Row);
            cellParts.Column = firstColumn && firstColumn->Id == column.Id ? firstColumn : &column;

            if (!TreeNew_GetCellParts(WindowHandle, &cellParts) || !(cellParts.Parts.Flags & TN_PART_TEXT))
                return FALSE;

            Rect->left = cellParts.Parts.TextRect.left;
            Rect->top = cellParts.Parts.CellRect.top;
            Rect->right = min(cellParts.Parts.TextRect.right, cellParts.Parts.ContentRect.right);
            Rect->bottom = cellParts.Parts.CellRect.bottom;

            SelectFont(Hdc, cellParts.Parts.Font);
        }
        return TRUE;
    default:
        if (!PhGetClientRect(WindowHandle, Rect))
            return FALSE;

        *Format = PhpOptionsGetLabelRect(WindowHandle, Type, Hdc, Rect);
        return TRUE;
    }
}

static VOID PhpOptionsHighlightControl(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type,
    _In_ HRGN UpdateRegion
    )
{
    ULONG firstRow = 0;
    ULONG rowCount = PhpOptionsGetRowCount(WindowHandle, Type);
    ULONG columnCount = PhpOptionsGetColumnCount(WindowHandle, Type);
    HFONT oldFont;
    HDC hdc;

    if (!(hdc = GetDCEx(WindowHandle, NULL, DCX_CACHE | DCX_CLIPCHILDREN | DCX_CLIPSIBLINGS)))
        return;

    if (Type == OptionsControlTypeTreeNew)
    {
        PH_TREENEW_VIEW_PARTS viewParts;

        TreeNew_GetViewParts(WindowHandle, &viewParts);
        firstRow = viewParts.VScrollPosition;
        rowCount = min(rowCount, firstRow + viewParts.ClientRect.bottom / viewParts.RowHeight + 1);
    }
    else if (
        Type == OptionsControlTypeListView &&
        (PhGetWindowStyle(WindowHandle) & LVS_TYPEMASK) == LVS_REPORT &&
        !ListView_IsGroupViewEnabled(WindowHandle)
        )
    {
        firstRow = ListView_GetTopIndex(WindowHandle);
        rowCount = min(rowCount, firstRow + ListView_GetCountPerPage(WindowHandle) + 1);
    }

    SelectClipRgn(hdc, UpdateRegion);
    oldFont = SelectFont(hdc, GetWindowFont(WindowHandle));

    for (ULONG column = 0; column < columnCount; column++)
    {
        for (ULONG row = firstRow; row < rowCount; row++)
        {
            PPH_STRING text;
            RECT rect;
            ULONG format;

            if (!PhpOptionsGetCellRect(WindowHandle, Type, row, column, hdc, &rect, &format) || !RectVisible(hdc, &rect))
                continue;

            if (text = PhpOptionsGetCellText(WindowHandle, Type, row, column))
            {
                PhOptionsHighlightSearchText(hdc, &text->sr, &rect, format);
                PhDereferenceObject(text);
            }
        }
    }

    SelectFont(hdc, oldFont);
    PhReleaseDC(WindowHandle, hdc);
}

static LRESULT CALLBACK PhpOptionsControlSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_OPTIONS_CONTROL_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, PHP_OPTIONS_CONTROL_CONTEXT_TAG)))
        return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);

    oldWndProc = context->DefaultWindowProc;

    switch (WindowMessage)
    {
    case WM_NCDESTROY:
        {
            PhSetWindowProcedure(WindowHandle, oldWndProc);
            PhRemoveWindowContext(WindowHandle, PHP_OPTIONS_CONTROL_CONTEXT_TAG);
            PhFree(context);
        }
        break;
    case WM_PAINT:
        {
            LRESULT result;
            HRGN updateRegion;

            if (!PhOptionsSearchMatchHandle)
                break;

            // Highlight only what the control draws now, so that a tint isn't taken for the background
            // of a row.
            updateRegion = CreateRectRgn(0, 0, 0, 0);
            GetUpdateRgn(WindowHandle, updateRegion, FALSE);
            result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);
            PhpOptionsHighlightControl(WindowHandle, context->Type, updateRegion);
            DeleteRgn(updateRegion);

            return result;
        }
    }

    return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);
}

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
static BOOLEAN CALLBACK PhpOptionsInitializeSearchCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PPHP_OPTIONS_CONTROL_CONTEXT context;
    PHP_OPTIONS_CONTROL_TYPE type;

    if ((type = PhpOptionsGetControlType(WindowHandle)) != OptionsControlTypeNone)
    {
        context = PhAllocateZero(sizeof(PHP_OPTIONS_CONTROL_CONTEXT));
        context->DefaultWindowProc = PhGetWindowProcedure(WindowHandle);
        context->Type = type;
        PhSetWindowContext(WindowHandle, PHP_OPTIONS_CONTROL_CONTEXT_TAG, context);
        PhSetWindowProcedure(WindowHandle, PhpOptionsControlSubclassProc);
    }

    return TRUE;
}

/**
 * Prepares the controls of an options page for highlighting the matches of a search.
 *
 * \param DialogHandle A handle to the page.
 */
VOID PhOptionsInitializeSearch(
    _In_ HWND DialogHandle
    )
{
    PhEnumChildWindows(DialogHandle, PhpOptionsInitializeSearchCallback, NULL);
}

static VOID PhpOptionsEnsureCellVisible(
    _In_ HWND WindowHandle,
    _In_ PHP_OPTIONS_CONTROL_TYPE Type,
    _In_ ULONG Row,
    _In_ ULONG Column
    )
{
    if (Type == OptionsControlTypeListView)
    {
        ListView_EnsureVisible(WindowHandle, Row, FALSE);
    }
    else if (Type == OptionsControlTypeTreeNew)
    {
        PH_TREENEW_COLUMN column;
        PH_TREENEW_VIEW_PARTS viewParts;
        LONG left;
        LONG right;

        TreeNew_EnsureVisibleIndex(WindowHandle, Row);

        if (!TreeNew_GetVisibleColumn(WindowHandle, Column, &column))
            return;

        TreeNew_GetViewParts(WindowHandle, &viewParts);
        left = column.s.ViewX - viewParts.HScrollPosition;
        right = left + column.Width - (viewParts.ClientRect.right - viewParts.NormalLeft - (LONG)viewParts.VScrollWidth);

        if (left < 0 || right > 0)
            TreeNew_Scroll(WindowHandle, 0, left < 0 ? left : min(left, right));
    }
}

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
static BOOLEAN CALLBACK PhpOptionsUpdateSearchCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PPHP_OPTIONS_CONTROL_CONTEXT context;
    BOOLEAN wasHighlighted;
    ULONG row;
    ULONG column;

    if (!(context = PhGetWindowContext(WindowHandle, PHP_OPTIONS_CONTROL_CONTEXT_TAG)))
        return TRUE;

    wasHighlighted = context->Highlighted;
    context->Highlighted = PhOptionsSearchMatchHandle && PhpOptionsFindMatchingCell(WindowHandle, context->Type, &row, &column);

    if (context->Highlighted)
        PhpOptionsEnsureCellVisible(WindowHandle, context->Type, row, column);

    // Controls can also have changed their text during the search, so redraw all of them at the end.
    if (PhOptionsSearchMatchHandle && !context->Highlighted && !wasHighlighted)
        return TRUE;

    if (context->Type == OptionsControlTypeListView || context->Type == OptionsControlTypeTreeNew)
    {
        PhInvalidateRect(WindowHandle, NULL, FALSE);
    }
    else
    {
        HWND parentWindowHandle = GetParent(WindowHandle);
        RECT rect;

        // Labels and group boxes don't erase their background, the page does.
        if (PhGetWindowRect(WindowHandle, &rect))
        {
            MapWindowRect(HWND_DESKTOP, parentWindowHandle, &rect);
            RedrawWindow(parentWindowHandle, &rect, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
        }
    }

    return TRUE;
}

/**
 * Updates the highlighted matches of an options page and scrolls the first match of each list
 * into view.
 *
 * \param DialogHandle A handle to the page.
 */
VOID PhOptionsUpdateSearch(
    _In_ HWND DialogHandle
    )
{
    PhEnumChildWindows(DialogHandle, PhpOptionsUpdateSearchCallback, NULL);
}

/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     jxy-s   2026
 *
 */

#include <phapp.h>
#include <phplug.h>
#include <phsettings.h>
#include <settings.h>
#include <colmgr.h>
#include <cpysave.h>
#include <emenu.h>
#include <devprv.h>
#include <hwprv.h>
#include <procprv.h>
#include <sysinfo.h>
#include <sysinfop.h>

#define WM_PH_HW_SENSORS_UPDATE (WM_APP + 1)
#define WM_PH_HW_SENSORS_HISTORY (WM_APP + 2)
#define PHP_HW_COLLAPSE_PROCESSOR_COUNT 16
#define PHP_HW_SENSORS_SCROLL_TIMER_ID 1
#define PHP_HW_SENSORS_GRAPH_STEP 2

typedef enum _PHP_HW_SENSORS_COLUMN
{
    PhpHwSensorsColumnName,
    PhpHwSensorsColumnValue,
    PhpHwSensorsColumnMinimum,
    PhpHwSensorsColumnMaximum,
    PhpHwSensorsColumnHistory,
    PhpHwSensorsColumnMaximumId
} PHP_HW_SENSORS_COLUMN;

typedef enum _PHP_HW_NODE_TYPE
{
    PhpHwNodeComponent,
    PhpHwNodeGroup,
    PhpHwNodeSensor
} PHP_HW_NODE_TYPE;

typedef struct _PHP_HW_NODE
{
    PH_TREENEW_NODE Node;
    PHP_HW_NODE_TYPE Type;
    ULONG64 Key; // order among siblings
    PPH_STRING Name;
    PPH_LIST Children; // component: groups with sensors; group: all sensors ordered by key

    union
    {
        struct
        {
            struct _PHP_HW_NODE *Groups[PhHwGroupMaximum];
            PH_HW_COMPONENT_KIND Kind;
            BOOLEAN HasClass;
            GUID Class; // the device setup class of its icon
        } Component;
        struct
        {
            struct _PHP_HW_NODE *Group;
            PH_HW_SENSOR_UNIT Unit;
            ULONG Capability; // core sensors: removed when the capability is lost
            BOOLEAN History;
            BOOLEAN ScalesToCpuLimit;
            BOOLEAN Listed; // source and named sensors: removed when no longer listed by the provider
            BOOLEAN Current;
            BOOLEAN RangeValid;
            BOOLEAN ValueChanged; // since ValueText was formatted
            BOOLEAN RangeChanged; // since MinimumText and MaximumText were formatted
            FLOAT Value;
            FLOAT Minimum;
            FLOAT Maximum;
            ULONG ThrottleFlags;
            PPH_STRING ValueText;
            PPH_STRING MinimumText;
            PPH_STRING MaximumText;
            ULONG64 ComponentKey;
            ULONG HistoryCount; // samples copied from the history store into GraphBuffers
            PH_GRAPH_BUFFERS GraphBuffers;
        } Sensor;
    };
} PHP_HW_NODE, *PPHP_HW_NODE;

typedef struct _PHP_HW_SENSORS_CONTEXT
{
    HWND WindowHandle;
    HWND TreeNewHandle;
    HWND SearchWindowHandle;
    ULONG_PTR SearchMatchHandle;
    PCPH_STRINGREF EmptyText;
    PH_LAYOUT_MANAGER LayoutManager;
    PH_CALLBACK_REGISTRATION ProviderUpdatedRegistration;
    PH_CALLBACK_REGISTRATION HistoryUpdatedRegistration;
    PPH_LIST ComponentList; // all components ordered by key
    PPH_LIST RootList; // components with sensors
    PPH_LIST SensorList; // all sensors, unordered
    ULONG IconCount;
    struct { GUID Class; HICON Icon; } Icons[16]; // the component icons loaded at the window's DPI; NULL when none loads
    ULONG ProcessorCount;
    BOOLEAN StructureChanged;
    BOOLEAN NamesNeeded; // a nameless enumeration met a node to create
    ULONG TemperatureUnit; // PhCsTemperatureUnitFahrenheit when the texts were formatted

    HDC GraphContext;
    HBITMAP GraphBitmap;
    HBITMAP GraphOldBitmap;
    PVOID GraphBits;
    LONG GraphWidth;
    LONG GraphHeight;
    PH_GRAPH_SCROLL_STATE GraphScroll;
} PHP_HW_SENSORS_CONTEXT, *PPHP_HW_SENSORS_CONTEXT;

static HWND PhpHwSensorsWindowHandle = NULL;

INT_PTR CALLBACK PhpHwSensorsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

/**
 * Determines whether the hardware sensors window can show sensors: the provider gate is open or a
 * sensor source reports sensors.
 */
BOOLEAN PhHwSensorsWindowAvailable(
    VOID
    )
{
    return PhHwSensorsEnabled() || PhHwSourceSensorsPresent() || PhHwCounterSensorsPresent();
}

VOID PhShowHardwareSensorsWindow(
    _In_ HWND ParentWindowHandle
    )
{
    if (!PhpHwSensorsWindowHandle)
    {
        HWND parentWindowHandle = ParentWindowHandle;

        if (PhCsForceNoParent)
            parentWindowHandle = NULL;

        PhpHwSensorsWindowHandle = PhCreateDialog(
            NtCurrentImageBase(),
            MAKEINTRESOURCE(IDD_HWSENSORS),
            parentWindowHandle,
            PhpHwSensorsDlgProc,
            NULL
            );
        PhRegisterDialog(PhpHwSensorsWindowHandle);
        ShowWindow(PhpHwSensorsWindowHandle, SW_SHOW);
    }

    if (IsMinimized(PhpHwSensorsWindowHandle))
        ShowWindow(PhpHwSensorsWindowHandle, SW_RESTORE);
    else
        SetForegroundWindow(PhpHwSensorsWindowHandle);
}

_Function_class_(PH_CALLBACK_FUNCTION)
static VOID NTAPI PhpHwSensorsProviderUpdatedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPHP_HW_SENSORS_CONTEXT context = Context;

    if (context)
        PostMessage(context->WindowHandle, WM_PH_HW_SENSORS_UPDATE, 0, 0);
}

// The histories are appended on the process provider thread, so the graphs scroll on its update.
_Function_class_(PH_CALLBACK_FUNCTION)
static VOID NTAPI PhpHwSensorsHistoryUpdatedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPHP_HW_SENSORS_CONTEXT context = Context;

    if (context)
        PostMessage(context->WindowHandle, WM_PH_HW_SENSORS_HISTORY, 0, 0);
}

static PPHP_HW_NODE PhpHwCreateNode(
    _In_ PHP_HW_NODE_TYPE Type,
    _In_ ULONG64 Key,
    _In_ _Assume_refs_(1) PPH_STRING Name
    )
{
    PPHP_HW_NODE node;

    node = PhAllocateZero(sizeof(PHP_HW_NODE));
    PhInitializeTreeNewNode(&node->Node);
    node->Type = Type;
    node->Key = Key;
    node->Name = Name;

    if (Type != PhpHwNodeSensor)
        node->Children = PhCreateList(8);

    return node;
}

static VOID PhpHwDestroyNode(
    _In_ _Post_invalid_ PPHP_HW_NODE Node
    )
{
    if (Node->Type == PhpHwNodeSensor)
    {
        PhClearReference(&Node->Sensor.ValueText);
        PhClearReference(&Node->Sensor.MinimumText);
        PhClearReference(&Node->Sensor.MaximumText);
        PhDeleteGraphBuffers(&Node->Sensor.GraphBuffers);
    }

    if (Node->Children)
        PhDereferenceObject(Node->Children);

    PhClearReference(&Node->Name);
    PhFree(Node);
}

// Position receives the node's position, or the insertion point when not found.
static PPHP_HW_NODE PhpHwFindNode(
    _In_ PPH_LIST List,
    _In_ ULONG64 Key,
    _Out_ PULONG Position
    )
{
    ULONG low = 0;
    ULONG high = List->Count;

    while (low < high)
    {
        ULONG middle = low + (high - low) / 2;
        PPHP_HW_NODE node = List->Items[middle];

        if (node->Key == Key)
        {
            *Position = middle;
            return node;
        }

        if (node->Key < Key)
            low = middle + 1;
        else
            high = middle;
    }

    *Position = low;
    return NULL;
}

// The device setup classes of the built-in components' icons.
static CONST GUID PhpHwClassProcessor = { 0x50127dc3, 0x0f36, 0x415e, { 0xa6, 0xcc, 0x4c, 0xb3, 0xbe, 0x91, 0x0b, 0x65 } };
static CONST GUID PhpHwClassMemory = { 0x5099944a, 0xf6b9, 0x4057, { 0xa0, 0x56, 0x8c, 0x55, 0x02, 0x28, 0x54, 0x4c } };
static CONST GUID PhpHwClassSystem = { 0x4d36e97d, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static CONST GUID PhpHwClassComputer = { 0x4d36e966, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };

/**
 * Sets a component's icon class: a source's own, else the class of its kind.
 */
static VOID PhpHwSetComponentClass(
    _Inout_ PPHP_HW_NODE Component,
    _In_ PCPH_HW_SENSOR_ENTRY Entry
    )
{
    const GUID* class = Entry->ComponentClass;

    if (!class)
    {
        switch (Entry->ComponentKind)
        {
        case PhHwComponentCpu:
            class = &PhpHwClassProcessor;
            break;
        case PhHwComponentMemory:
            class = &PhpHwClassMemory;
            break;
        case PhHwComponentChipset:
        case PhHwComponentSystem:
            class = &PhpHwClassSystem;
            break;
        case PhHwComponentWindows:
            class = &PhpHwClassComputer;
            break;
        }
    }

    if (class)
    {
        Component->Component.Class = *class;
        Component->Component.HasClass = TRUE;
    }
}

// Ordered by kind, source registration, then index.
static PPHP_HW_NODE PhpHwGetComponent(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ PCPH_HW_SENSOR_ENTRY Entry
    )
{
    PPHP_HW_NODE component;
    ULONG position;

    component = PhpHwFindNode(Context->ComponentList, Entry->ComponentKey, &position);

    if (component)
    {
        if (!component->Component.HasClass)
            PhpHwSetComponentClass(component, Entry);

        return component;
    }

    if (!Entry->ComponentName)
        return NULL;

    component = PhpHwCreateNode(PhpHwNodeComponent, Entry->ComponentKey, PhReferenceObject(Entry->ComponentName));
    component->Component.Kind = Entry->ComponentKind;
    PhpHwSetComponentClass(component, Entry);
    PhInsertItemList(Context->ComponentList, position, component);

    return component;
}

static PPHP_HW_NODE PhpHwGetGroup(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ PPHP_HW_NODE Component,
    _In_ PH_HW_SENSOR_GROUP Group
    )
{
    PPHP_HW_NODE group;

    group = Component->Component.Groups[Group];

    if (group)
        return group;

    group = PhpHwCreateNode(PhpHwNodeGroup, Group, PhCreateString(PhHwGetSensorGroupName(Group)));
    group->Node.Expanded = !(
        PhHwIsSensorGroupPerProcessor(Group) &&
        Component->Component.Kind == PhHwComponentCpu &&
        Context->ProcessorCount > PHP_HW_COLLAPSE_PROCESSOR_COUNT
        );
    Component->Component.Groups[Group] = group;

    return group;
}

static PPHP_HW_NODE PhpHwInsertSensor(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ PPHP_HW_NODE Group,
    _In_ ULONG Position,
    _In_ PCPH_HW_SENSOR_ENTRY Entry
    )
{
    PPHP_HW_NODE sensor;

    sensor = PhpHwCreateNode(PhpHwNodeSensor, Entry->SensorKey, PhReferenceObject(Entry->SensorName));
    sensor->Sensor.Group = Group;
    sensor->Sensor.Unit = Entry->Unit;
    sensor->Sensor.Capability = Entry->Capability;
    sensor->Sensor.History = Entry->History;
    sensor->Sensor.ScalesToCpuLimit = PhHwSensorScalesToCpuLimit(Entry);
    sensor->Sensor.ComponentKey = Entry->ComponentKey;
    PhInitializeGraphBuffers(&sensor->Sensor.GraphBuffers);

    PhInsertItemList(Group->Children, Position, sensor);
    PhAddItemList(Context->SensorList, sensor);
    Context->StructureChanged = TRUE;

    return sensor;
}

static VOID PhpHwSensorUpdateValue(
    _Inout_ PPHP_HW_NODE Sensor,
    _In_ FLOAT Value
    )
{
    if (Value != Sensor->Sensor.Value)
        Sensor->Sensor.ValueChanged = TRUE;

    Sensor->Sensor.Current = TRUE;
    Sensor->Sensor.Value = Value;

    if (!Sensor->Sensor.RangeValid)
    {
        Sensor->Sensor.Minimum = Value;
        Sensor->Sensor.Maximum = Value;
        Sensor->Sensor.RangeValid = TRUE;
        Sensor->Sensor.RangeChanged = TRUE;
    }
    else
    {
        if (Value < Sensor->Sensor.Minimum)
        {
            Sensor->Sensor.Minimum = Value;
            Sensor->Sensor.RangeChanged = TRUE;
        }

        if (Value > Sensor->Sensor.Maximum)
        {
            Sensor->Sensor.Maximum = Value;
            Sensor->Sensor.RangeChanged = TRUE;
        }
    }
}

// A source sensor node appears on its first listing, any other sensor node on its first current value.
_Function_class_(PH_HW_SENSOR_ENUM_CALLBACK)
static VOID NTAPI PhpHwCollectSensor(
    _In_ PCPH_HW_SENSOR_ENTRY Entry,
    _In_opt_ PVOID Context
    )
{
    PPHP_HW_SENSORS_CONTEXT context = Context;
    PPHP_HW_NODE component;
    PPHP_HW_NODE group;
    PPHP_HW_NODE sensor;
    ULONG position;

    if (!context || Entry->Group >= PhHwGroupMaximum)
        return;

    if (Entry->Current || Entry->ComponentKind == PhHwComponentSource)
    {
        if (!(component = PhpHwGetComponent(context, Entry)))
        {
            context->NamesNeeded = TRUE;
            return;
        }

        group = PhpHwGetGroup(context, component, Entry->Group);
    }
    else
    {
        if (!(component = PhpHwFindNode(context->ComponentList, Entry->ComponentKey, &position)))
            return;
        if (!(group = component->Component.Groups[Entry->Group]))
            return;
    }

    sensor = PhpHwFindNode(group->Children, Entry->SensorKey, &position);

    if (!sensor)
    {
        if (!Entry->Current && Entry->ComponentKind != PhHwComponentSource)
            return;

        if (!Entry->SensorName)
        {
            context->NamesNeeded = TRUE;
            return;
        }

        sensor = PhpHwInsertSensor(context, group, position, Entry);
    }

    sensor->Sensor.Listed = TRUE;

    if (!Entry->Current)
        return;

    if (Entry->Unit == PhHwUnitThrottle)
    {
        sensor->Sensor.Current = TRUE;
        sensor->Sensor.ThrottleFlags = Entry->ThrottleFlags;
    }
    else
    {
        PhpHwSensorUpdateValue(sensor, Entry->Value);
    }
}

static VOID PhpHwSensorUpdateText(
    _In_ PPHP_HW_NODE Sensor
    )
{
    if (Sensor->Sensor.Unit == PhHwUnitThrottle)
    {
        if (Sensor->Sensor.Current)
            PhMoveReference(&Sensor->Sensor.ValueText, PhHwFormatThrottleFlags(Sensor->Sensor.ThrottleFlags));
        else
            PhClearReference(&Sensor->Sensor.ValueText);

        return;
    }

    if (!Sensor->Sensor.Current)
        PhClearReference(&Sensor->Sensor.ValueText);
    else if (Sensor->Sensor.ValueChanged || !Sensor->Sensor.ValueText)
        PhMoveReference(&Sensor->Sensor.ValueText, PhHwFormatSensorValue(Sensor->Sensor.Unit, Sensor->Sensor.Value));

    // Gears (a mode), states (yes or no) and totals have no range.
    if (Sensor->Sensor.RangeValid && Sensor->Sensor.Unit != PhHwUnitGear && Sensor->Sensor.Unit != PhHwUnitState &&
        Sensor->Sensor.Unit != PhHwUnitDuration && Sensor->Sensor.Unit != PhHwUnitEnergy)
    {
        if (Sensor->Sensor.RangeChanged || !Sensor->Sensor.MinimumText)
        {
            PhMoveReference(&Sensor->Sensor.MinimumText, PhHwFormatSensorValue(Sensor->Sensor.Unit, Sensor->Sensor.Minimum));
            PhMoveReference(&Sensor->Sensor.MaximumText, PhHwFormatSensorValue(Sensor->Sensor.Unit, Sensor->Sensor.Maximum));
        }
    }
    else
    {
        PhClearReference(&Sensor->Sensor.MinimumText);
        PhClearReference(&Sensor->Sensor.MaximumText);
    }

    Sensor->Sensor.ValueChanged = FALSE;
    Sensor->Sensor.RangeChanged = FALSE;
}

// A source that unregisters leaves empty groups and components behind.
static VOID PhpHwSensorsRemoveEmptySourceComponents(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->ComponentList->Count; )
    {
        PPHP_HW_NODE component = Context->ComponentList->Items[i];
        BOOLEAN empty = TRUE;

        if (component->Component.Kind != PhHwComponentSource)
        {
            i++;
            continue;
        }

        for (ULONG group = 0; group < PhHwGroupMaximum; group++)
        {
            if (!component->Component.Groups[group])
                continue;

            if (component->Component.Groups[group]->Children->Count)
            {
                empty = FALSE;
                continue;
            }

            PhpHwDestroyNode(component->Component.Groups[group]);
            component->Component.Groups[group] = NULL;
        }

        if (empty)
        {
            PhRemoveItemList(Context->ComponentList, i);
            PhpHwDestroyNode(component);
            continue;
        }

        i++;
    }
}

static BOOLEAN PhpHwSensorsMatch(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ PPHP_HW_NODE Node
    )
{
    return Node->Name && PhSearchControlMatch(Context->SearchMatchHandle, &Node->Name->sr);
}

// A match on a component or group covers everything under it, whether matches are shown or
// excluded. A node with children is shown while any of them is, so excluding leaves no empty parent.
static VOID PhpHwSensorsApplySearch(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->RootList->Count; i++)
    {
        PPHP_HW_NODE component = Context->RootList->Items[i];
        BOOLEAN componentMatch = PhpHwSensorsMatch(Context, component);

        component->Node.Visible = !component->Children->Count && PhSearchControlMatchResult(Context->SearchMatchHandle, componentMatch);

        for (ULONG j = 0; j < component->Children->Count; j++)
        {
            PPHP_HW_NODE group = component->Children->Items[j];
            BOOLEAN groupMatch = componentMatch || PhpHwSensorsMatch(Context, group);

            group->Node.Visible = !group->Children->Count && PhSearchControlMatchResult(Context->SearchMatchHandle, groupMatch);

            for (ULONG k = 0; k < group->Children->Count; k++)
            {
                PPHP_HW_NODE sensor = group->Children->Items[k];
                BOOLEAN sensorMatch = groupMatch || PhpHwSensorsMatch(Context, sensor);

                sensor->Node.Visible = PhSearchControlMatchResult(Context->SearchMatchHandle, sensorMatch);

                if (sensor->Node.Visible)
                    group->Node.Visible = TRUE;
            }

            if (group->Node.Visible)
                component->Node.Visible = TRUE;
        }
    }
}

static VOID PhpHwSensorsUpdateEmptyText(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    static CONST PH_STRINGREF noMatch = PH_STRINGREF_INIT(L"No sensors match the search.");
    static CONST PH_STRINGREF unavailable = PH_STRINGREF_INIT(L"Hardware sensors are unavailable.");
    static CONST PH_STRINGREF unsupported = PH_STRINGREF_INIT(L"No supported hardware sensors were found. Use Save... to create a hardware report and attach it to a new issue to request support.");
    static CONST PH_STRINGREF waiting = PH_STRINGREF_INIT(L"Waiting for sensor readings...");
    PCPH_STRINGREF text;

    if (Context->RootList->Count)
        text = &noMatch;
    else if (!PhHwSensorsEnabled())
        text = &unavailable;
    else if (PhHwSensorsProbed() && !PhHwSensorsAvailable() && !PhHwSourceSensorsPresent())
        text = &unsupported;
    else
        text = &waiting;

    if (text == Context->EmptyText)
        return;

    Context->EmptyText = text;
    TreeNew_SetEmptyText(Context->TreeNewHandle, text, 0);
}

static VOID PhpHwSensorsRestructure(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    PhpHwSensorsRemoveEmptySourceComponents(Context);
    PhClearList(Context->RootList);

    for (ULONG i = 0; i < Context->ComponentList->Count; i++)
    {
        PPHP_HW_NODE component = Context->ComponentList->Items[i];

        PhClearList(component->Children);

        for (ULONG group = 0; group < PhHwGroupMaximum; group++)
        {
            if (component->Component.Groups[group] && component->Component.Groups[group]->Children->Count)
                PhAddItemList(component->Children, component->Component.Groups[group]);
        }

        if (component->Children->Count)
            PhAddItemList(Context->RootList, component);
    }

    PhpHwSensorsApplySearch(Context);
    TreeNew_NodesStructured(Context->TreeNewHandle);
}

// Sensors appear on their first current value and show an empty value while stale.
static VOID PhpHwSensorsUpdate(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    ULONG capabilities;
    BOOLEAN unitChanged;

    unitChanged = Context->TemperatureUnit != PhCsTemperatureUnitFahrenheit;
    Context->TemperatureUnit = PhCsTemperatureUnitFahrenheit;

    for (ULONG i = 0; i < Context->SensorList->Count; i++)
    {
        PPHP_HW_NODE sensor = Context->SensorList->Items[i];

        sensor->Sensor.Current = FALSE;
        sensor->Sensor.Listed = FALSE;

        if (unitChanged)
        {
            sensor->Sensor.ValueChanged = TRUE;
            sensor->Sensor.RangeChanged = TRUE;
        }
    }

    // Names are taken only when a node is created.
    Context->NamesNeeded = FALSE;
    PhpHwEnumerateSensorsEx(PhpHwCollectSensor, Context, PHP_HW_ENUM_NO_NAMES);

    if (Context->NamesNeeded)
        PhHwEnumerateSensors(PhpHwCollectSensor, Context);

    capabilities = PhHwGetCapabilities();

    for (ULONG i = 0; i < Context->SensorList->Count; )
    {
        PPHP_HW_NODE sensor = Context->SensorList->Items[i];
        BOOLEAN available;

        if (!sensor->Sensor.Capability)
            available = sensor->Sensor.Listed;
        else
            available = !!(capabilities & sensor->Sensor.Capability);

        if (!available)
        {
            PPH_LIST siblings = sensor->Sensor.Group->Children;
            ULONG position = PhFindItemList(siblings, sensor);

            if (position != ULONG_MAX)
                PhRemoveItemList(siblings, position);

            PhRemoveItemList(Context->SensorList, i);
            PhpHwDestroyNode(sensor);
            Context->StructureChanged = TRUE;
            continue;
        }

        PhpHwSensorUpdateText(sensor);
        i++;
    }

    if (Context->StructureChanged)
    {
        Context->StructureChanged = FALSE;
        PhpHwSensorsRestructure(Context);
    }
    else
    {
        InvalidateRect(Context->TreeNewHandle, NULL, FALSE);
    }

    PhpHwSensorsUpdateEmptyText(Context);
}

static VOID PhpHwSensorsResetRange(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->SensorList->Count; i++)
    {
        PPHP_HW_NODE sensor = Context->SensorList->Items[i];

        sensor->Sensor.RangeValid = sensor->Sensor.Current;
        sensor->Sensor.Minimum = sensor->Sensor.Value;
        sensor->Sensor.Maximum = sensor->Sensor.Value;
        sensor->Sensor.RangeChanged = TRUE;

        PhpHwSensorUpdateText(sensor);
    }

    InvalidateRect(Context->TreeNewHandle, NULL, FALSE);
}

static VOID PhpHwSensorsInvalidateGraphs(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->SensorList->Count; i++)
    {
        PPHP_HW_NODE sensor = Context->SensorList->Items[i];

        sensor->Sensor.GraphBuffers.Valid = FALSE;
    }
}

static VOID PhpHwSensorsDeleteGraphContext(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    if (Context->GraphContext)
    {
        if (Context->GraphOldBitmap)
        {
            SelectBitmap(Context->GraphContext, Context->GraphOldBitmap);
            Context->GraphOldBitmap = NULL;
        }

        if (Context->GraphBitmap)
        {
            DeleteBitmap(Context->GraphBitmap);
            Context->GraphBitmap = NULL;
        }

        DeleteDC(Context->GraphContext);
        Context->GraphContext = NULL;
    }

    Context->GraphBits = NULL;
    Context->GraphWidth = 0;
    Context->GraphHeight = 0;
}

static VOID PhpHwSensorsNeedGraphContext(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ HDC hdc,
    _In_ LONG Width,
    _In_ LONG Height
    )
{
    if (Context->GraphContext && Context->GraphWidth == Width && Context->GraphHeight == Height)
        return;

    PhpHwSensorsDeleteGraphContext(Context);

    Context->GraphContext = CreateCompatibleDC(hdc);

    if (!Context->GraphContext)
        return;

    Context->GraphBitmap = PhCreateDIBSection(hdc, PHBF_DIB, Width, Height, &Context->GraphBits);

    if (!Context->GraphBitmap)
    {
        DeleteDC(Context->GraphContext);
        Context->GraphContext = NULL;
        Context->GraphBits = NULL;
        return;
    }

    Context->GraphOldBitmap = SelectBitmap(Context->GraphContext, Context->GraphBitmap);
    Context->GraphWidth = Width;
    Context->GraphHeight = Height;
}

static COLORREF PhpHwSensorGraphColor(
    _In_ PH_HW_SENSOR_UNIT Unit
    )
{
    switch (Unit)
    {
    case PhHwUnitTemperature:
        return PhCsColorTemperature;
    case PhHwUnitClock:
        return PhCsColorClock;
    case PhHwUnitMultiplier:
    case PhHwUnitRatio:
        return PhCsColorMultiplier;
    case PhHwUnitVoltage:
        return PhCsColorVoltage;
    case PhHwUnitCurrent:
        return PhCsColorCurrent;
    case PhHwUnitFan:
    case PhHwUnitFlow:
        return PhCsColorFanRpm;
    case PhHwUnitBandwidth:
        return PhCsColorBandwidth;
    case PhHwUnitPercent:
        return PhCsColorPercentage;
    }

    return PhCsColorPowerUsage;
}

// The smallest full scale of a graph scaled to its maximum, so that a near-zero history stays near the bottom.
static FLOAT PhpHwSensorGraphMinimumScale(
    _In_ PH_HW_SENSOR_UNIT Unit
    )
{
    switch (Unit)
    {
    case PhHwUnitClock:
    case PhHwUnitFlow:
        return 100.0f;
    case PhHwUnitMultiplier:
    case PhHwUnitRatio:
    case PhHwUnitVoltage:
    case PhHwUnitCurrent:
    case PhHwUnitPressure:
        return 1.0f;
    }

    return 10.0f;
}

static VOID PhpHwSensorsDrawHistory(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ PPH_TREENEW_CUSTOM_DRAW CustomDraw
    )
{
    PPHP_HW_NODE node = (PPHP_HW_NODE)CustomDraw->Node;
    RECT rect = CustomDraw->CellRect;
    PH_GRAPH_DRAW_INFO drawInfo;
    BOOLEAN transparentBack;
    FLOAT offset;

    if (node->Type != PhpHwNodeSensor)
        return;
    if (!node->Sensor.History)
        return;
    if (rect.right - rect.left <= 1 || rect.bottom - rect.top <= 1)
        return;

    memset(&drawInfo, 0, sizeof(PH_GRAPH_DRAW_INFO));
    drawInfo.Width = rect.right - rect.left - 1; // leave a small gap
    drawInfo.Height = rect.bottom - rect.top - 1; // leave a small gap
    drawInfo.Step = PHP_HW_SENSORS_GRAPH_STEP;
    transparentBack = PhSiSetGraphStyleColors(&drawInfo, PhpHwSensorGraphColor(node->Sensor.Unit), 0, PhGraphSurfaceCell);

    // One more sample scrolls in from the left edge.
    drawInfo.Width += drawInfo.Step;
    PhGetDrawInfoGraphBuffers(&node->Sensor.GraphBuffers, &drawInfo, PhStatisticsSampleCount);
    drawInfo.Width -= drawInfo.Step;

    if (!node->Sensor.GraphBuffers.Valid)
    {
        PFLOAT data = node->Sensor.GraphBuffers.Data1;
        ULONG count;
        FLOAT scale;

        if (!PhHwCopySensorHistory(
            node->Sensor.ComponentKey,
            (PH_HW_SENSOR_GROUP)node->Sensor.Group->Key,
            node->Key,
            drawInfo.LineDataCount,
            data,
            NULL,
            &count,
            NULL
            ))
        {
            count = 0;
        }

        for (ULONG i = 0; i < count; i++)
        {
            if (isnan(data[i]))
                data[i] = 0.0f;
        }

        node->Sensor.HistoryCount = count;

        if (node->Sensor.ScalesToCpuLimit)
        {
            scale = PhHwGetCpuTemperatureLimit();
        }
        else if (node->Sensor.Unit == PhHwUnitTemperature)
        {
            // A source, chipset, zone or DIMM temperature is not bounded by the CPU TjMax.
            scale = max(PhMaxMemorySingles(data, count), 100.0f);
        }
        else if (node->Sensor.Unit == PhHwUnitPercent)
        {
            scale = 100.0f;
        }
        else
        {
            scale = max(PhMaxMemorySingles(data, count), PhpHwSensorGraphMinimumScale(node->Sensor.Unit));
        }

        PhDivideSinglesBySingle(data, scale, count);
        node->Sensor.GraphBuffers.Valid = TRUE;
    }

    drawInfo.LineDataCount = min(node->Sensor.HistoryCount, drawInfo.LineDataCount);

    if (!drawInfo.LineDataCount)
        return;

    PhpHwSensorsNeedGraphContext(Context, CustomDraw->Dc, drawInfo.Width, drawInfo.Height);

    // A transparent background draws on the row color the tree already painted.
    if (transparentBack)
    {
        COLORREF rowColor = GetPixel(CustomDraw->Dc, rect.left, rect.top + 1);

        if (rowColor == CLR_INVALID)
            rowColor = PhEnableThemeSupport ? PhThemeWindowBackgroundColor : GetSysColor(COLOR_WINDOW);

        drawInfo.BackColor = rowColor;
        drawInfo.LineBackColor1 = PhGsDeriveFillColor(drawInfo.LineColor1, rowColor, FALSE);
    }

    if (Context->GraphBits)
    {
        PhGetGraphScrollOffset(&Context->GraphScroll, drawInfo.Step, &offset);
        PhDrawGraphDirectEx(Context->GraphContext, Context->GraphBits, &drawInfo, offset);
        BitBlt(
            CustomDraw->Dc,
            rect.left,
            rect.top + 1, // + 1 for small gap
            drawInfo.Width,
            drawInfo.Height,
            Context->GraphContext,
            0,
            0,
            SRCCOPY
            );
    }
}

static VOID PhpHwSensorsCopy(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    PPH_STRING text;

    text = PhGetTreeNewText(Context->TreeNewHandle, 0);
    PhSetClipboardString(Context->TreeNewHandle, &text->sr);
    PhDereferenceObject(text);
}

// Every sensor, regardless of the search and collapsed nodes.
static PPH_STRING PhpHwSensorsGetText(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    PH_STRING_BUILDER builder;

    PhInitializeStringBuilder(&builder, 0x1000);

    for (ULONG i = 0; i < Context->RootList->Count; i++)
    {
        PPHP_HW_NODE component = Context->RootList->Items[i];

        PhAppendFormatStringBuilder(&builder, L"%s\n", PhGetStringOrEmpty(component->Name));

        for (ULONG j = 0; j < component->Children->Count; j++)
        {
            PPHP_HW_NODE group = component->Children->Items[j];

            PhAppendFormatStringBuilder(&builder, L"  %s\n", PhGetStringOrEmpty(group->Name));

            for (ULONG k = 0; k < group->Children->Count; k++)
            {
                PPHP_HW_NODE sensor = group->Children->Items[k];

                PhAppendFormatStringBuilder(
                    &builder,
                    L"    %s: %s (min %s, max %s)\n",
                    PhGetStringOrEmpty(sensor->Name),
                    PhGetStringOrEmpty(sensor->Sensor.ValueText),
                    PhGetStringOrEmpty(sensor->Sensor.MinimumText),
                    PhGetStringOrEmpty(sensor->Sensor.MaximumText)
                    );
            }
        }
    }

    return PhFinalStringBuilderString(&builder);
}

static VOID PhpHwSensorsSave(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    static PH_FILETYPE_FILTER filters[] =
    {
        { L"Text files (*.txt)", L"*.txt" },
        { L"All files (*.*)", L"*.*" }
    };
    PVOID fileDialog;

    fileDialog = PhCreateSaveFileDialog();
    PhSetFileDialogFilter(fileDialog, filters, RTL_NUMBER_OF(filters));
    PhSetFileDialogFileName(fileDialog, L"Hardware.txt");

    if (PhShowFileDialog(Context->WindowHandle, fileDialog))
    {
        NTSTATUS status;
        PPH_STRING fileName;
        PPH_FILE_STREAM fileStream;
        PPH_STRING sensors;
        PPH_STRING report;

        fileName = PH_AUTO(PhGetFileDialogFileName(fileDialog));
        sensors = PhpHwSensorsGetText(Context);
        report = PhHwCreateReport(&sensors->sr);

        if (NT_SUCCESS(status = PhCreateFileStream(
            &fileStream,
            fileName->Buffer,
            FILE_GENERIC_WRITE,
            FILE_SHARE_READ,
            FILE_OVERWRITE_IF,
            0
            )))
        {
            PhWriteStringAsUtf8FileStream(fileStream, (PPH_STRINGREF)&PhUnicodeByteOrderMark);
            PhWriteStringAsUtf8FileStream(fileStream, &report->sr);
            PhDereferenceObject(fileStream);
        }

        if (!NT_SUCCESS(status))
            PhShowStatus(Context->WindowHandle, L"Unable to create the file", status, 0);

        PhDereferenceObject(report);
        PhDereferenceObject(sensors);
    }

    PhFreeFileDialog(fileDialog);
}

_Function_class_(PH_SEARCHCONTROL_CALLBACK)
static VOID NTAPI PhpHwSensorsSearchControlCallback(
    _In_ ULONG_PTR MatchHandle,
    _In_opt_ PVOID Context
    )
{
    PPHP_HW_SENSORS_CONTEXT context = Context;

    if (!context)
        return;

    context->SearchMatchHandle = MatchHandle;
    PhpHwSensorsApplySearch(context);
    TreeNew_NodesStructured(context->TreeNewHandle);
}

static VOID PhpHwSensorsShowContextMenu(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ PPH_TREENEW_CONTEXT_MENU ContextMenu
    )
{
    PPH_EMENU menu;
    PPH_EMENU_ITEM item;

    menu = PhCreateEMenu();
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, IDC_RESET, L"&Reset min/max", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, IDC_COPY, L"&Copy", NULL, NULL), ULONG_MAX);
    PhInsertCopyCellEMenuItem(menu, IDC_COPY, Context->TreeNewHandle, ContextMenu->Column);

    item = PhShowEMenu(
        menu,
        Context->WindowHandle,
        PH_EMENU_SHOW_LEFTRIGHT,
        PH_ALIGN_LEFT | PH_ALIGN_TOP,
        ContextMenu->Location.x,
        ContextMenu->Location.y
        );

    if (item && !PhHandleCopyCellEMenuItem(item))
    {
        switch (item->Id)
        {
        case IDC_RESET:
            PhpHwSensorsResetRange(Context);
            break;
        case IDC_COPY:
            PhpHwSensorsCopy(Context);
            break;
        }
    }

    PhDestroyEMenu(menu);
}

/**
 * Finds a component's icon: its class's, loaded once at the window's DPI, else the application icon.
 */
static HICON PhpHwSensorsComponentIcon(
    _In_ PPHP_HW_SENSORS_CONTEXT Context,
    _In_ PPHP_HW_NODE Component
    )
{
    HICON icon = NULL;

    if (Component->Component.HasClass)
    {
        ULONG i;

        for (i = 0; i < Context->IconCount; i++)
        {
            if (IsEqualGUID(&Context->Icons[i].Class, &Component->Component.Class))
                break;
        }

        if (i < Context->IconCount)
        {
            icon = Context->Icons[i].Icon;
        }
        else if (Context->IconCount < RTL_NUMBER_OF(Context->Icons))
        {
            LONG dpi = PhGetWindowDpi(Context->TreeNewHandle);
            PH_INTEGER_PAIR size = { PhGetSystemMetrics(SM_CXSMICON, dpi), PhGetSystemMetrics(SM_CYSMICON, dpi) };

            icon = PhGetDeviceClassIcon(&Component->Component.Class, &size);
            Context->Icons[Context->IconCount].Class = Component->Component.Class;
            Context->Icons[Context->IconCount].Icon = icon;
            Context->IconCount++;
        }
    }

    if (!icon)
        icon = PhGetApplicationIcon(TRUE, PhGetWindowDpi(Context->TreeNewHandle));

    return icon;
}

/**
 * Destroys the component icons, as when the window's DPI changes.
 */
static VOID PhpHwSensorsClearIcons(
    _Inout_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->IconCount; i++)
    {
        if (Context->Icons[i].Icon)
            DestroyIcon(Context->Icons[i].Icon);
    }

    Context->IconCount = 0;
}

_Function_class_(PH_TREENEW_CALLBACK)
static BOOLEAN NTAPI PhpHwSensorsTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PPHP_HW_SENSORS_CONTEXT context = Context;
    PPHP_HW_NODE node;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;
            node = (PPHP_HW_NODE)getChildren->Node;

            if (!node)
            {
                getChildren->Children = (PPH_TREENEW_NODE *)context->RootList->Items;
                getChildren->NumberOfChildren = context->RootList->Count;
            }
            else if (node->Children)
            {
                getChildren->Children = (PPH_TREENEW_NODE *)node->Children->Items;
                getChildren->NumberOfChildren = node->Children->Count;
            }
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = Parameter1;
            node = (PPHP_HW_NODE)isLeaf->Node;

            isLeaf->IsLeaf = node->Type == PhpHwNodeSensor;
        }
        return TRUE;
    case TreeNewGetNodeIcon:
        {
            PPH_TREENEW_GET_NODE_ICON getNodeIcon = Parameter1;
            node = (PPHP_HW_NODE)getNodeIcon->Node;

            // Components only; the icons follow the DPI, so they are not cached.
            if (node->Type != PhpHwNodeComponent)
                return FALSE;

            getNodeIcon->Icon = PhpHwSensorsComponentIcon(context, node);
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = Parameter1;
            node = (PPHP_HW_NODE)getCellText->Node;

            switch (getCellText->Id)
            {
            case PhpHwSensorsColumnName:
                getCellText->Text = PhGetStringRef(node->Name);
                break;
            case PhpHwSensorsColumnValue:
                if (node->Type == PhpHwNodeSensor)
                    getCellText->Text = PhGetStringRef(node->Sensor.ValueText);
                break;
            case PhpHwSensorsColumnMinimum:
                if (node->Type == PhpHwNodeSensor)
                    getCellText->Text = PhGetStringRef(node->Sensor.MinimumText);
                break;
            case PhpHwSensorsColumnMaximum:
                if (node->Type == PhpHwNodeSensor)
                    getCellText->Text = PhGetStringRef(node->Sensor.MaximumText);
                break;
            default:
                return FALSE;
            }
        }
        return TRUE;
    case TreeNewGetNodeColor:
        {
            PPH_TREENEW_GET_NODE_COLOR getNodeColor = Parameter1;

            getNodeColor->Flags = TN_CACHE | TN_AUTO_FORECOLOR;
        }
        return TRUE;
    case TreeNewCustomDraw:
        {
            PPH_TREENEW_CUSTOM_DRAW customDraw = Parameter1;

            if (customDraw->Column->Id == PhpHwSensorsColumnHistory)
                PhpHwSensorsDrawHistory(context, customDraw);
        }
        return TRUE;
    case TreeNewColumnResized:
        {
            PPH_TREENEW_COLUMN column = Parameter1;

            if (column->Id == PhpHwSensorsColumnHistory)
                PhpHwSensorsInvalidateGraphs(context);
        }
        return TRUE;
    case TreeNewKeyDown:
        {
            PPH_TREENEW_KEY_EVENT keyEvent = Parameter1;

            switch (keyEvent->VirtualKey)
            {
            case 'C':
                if (GetKeyState(VK_CONTROL) < 0)
                    PhpHwSensorsCopy(context);
                break;
            case 'A':
                if (GetKeyState(VK_CONTROL) < 0)
                    TreeNew_SelectRange(WindowHandle, 0, -1);
                break;
            }
        }
        return TRUE;
    case TreeNewContextMenu:
        {
            PhpHwSensorsShowContextMenu(context, Parameter1);
        }
        return TRUE;
    case TreeNewHeaderRightClick:
        {
            PH_TN_COLUMN_MENU_DATA data;

            data.TreeNewHandle = WindowHandle;
            data.MouseEvent = Parameter1;
            data.DefaultSortColumn = 0;
            data.DefaultSortOrder = NoSortOrder;
            PhInitializeTreeNewColumnMenu(&data);

            data.Selection = PhShowEMenu(data.Menu, WindowHandle, PH_EMENU_SHOW_LEFTRIGHT,
                PH_ALIGN_LEFT | PH_ALIGN_TOP, data.MouseEvent->ScreenLocation.x, data.MouseEvent->ScreenLocation.y);
            PhHandleTreeNewColumnMenu(&data);
            PhDeleteTreeNewColumnMenu(&data);
        }
        return TRUE;
    }

    return FALSE;
}

static VOID PhpHwSensorsInitializeTree(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    PPH_STRING settings;

    PhSetControlTheme(Context->TreeNewHandle, L"explorer");

    TreeNew_SetCallback(Context->TreeNewHandle, PhpHwSensorsTreeNewCallback, Context);
    TreeNew_SetExtendedFlags(Context->TreeNewHandle, TN_FLAG_ITEM_DRAG_SELECT, TN_FLAG_ITEM_DRAG_SELECT);

    TreeNew_SetRedraw(Context->TreeNewHandle, FALSE);

    PhAddTreeNewColumn(Context->TreeNewHandle, PhpHwSensorsColumnName, TRUE, L"Sensor", 280, PH_ALIGN_LEFT, 0, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PhpHwSensorsColumnValue, TRUE, L"Value", 90, PH_ALIGN_RIGHT, 1, DT_RIGHT);
    PhAddTreeNewColumn(Context->TreeNewHandle, PhpHwSensorsColumnMinimum, TRUE, L"Min", 90, PH_ALIGN_RIGHT, 2, DT_RIGHT);
    PhAddTreeNewColumn(Context->TreeNewHandle, PhpHwSensorsColumnMaximum, TRUE, L"Max", 90, PH_ALIGN_RIGHT, 3, DT_RIGHT);
    PhAddTreeNewColumnEx2(Context->TreeNewHandle, PhpHwSensorsColumnHistory, TRUE, L"History", 140, PH_ALIGN_LEFT, 4, 0, TN_COLUMN_FLAG_CUSTOMDRAW);

    TreeNew_SetRedraw(Context->TreeNewHandle, TRUE);

    settings = PhGetStringSetting(SETTING_HW_SENSORS_TREE_LIST_COLUMNS);
    PhCmLoadSettings(Context->TreeNewHandle, &settings->sr);
    PhDereferenceObject(settings);
}

static VOID PhpHwSensorsDeleteTree(
    _In_ PPHP_HW_SENSORS_CONTEXT Context
    )
{
    PPH_STRING settings;

    settings = PhCmSaveSettings(Context->TreeNewHandle);
    PhSetStringSetting2(SETTING_HW_SENSORS_TREE_LIST_COLUMNS, &settings->sr);
    PhDereferenceObject(settings);

    for (ULONG i = 0; i < Context->SensorList->Count; i++)
        PhpHwDestroyNode(Context->SensorList->Items[i]);

    for (ULONG i = 0; i < Context->ComponentList->Count; i++)
    {
        PPHP_HW_NODE component = Context->ComponentList->Items[i];

        for (ULONG group = 0; group < PhHwGroupMaximum; group++)
        {
            if (component->Component.Groups[group])
                PhpHwDestroyNode(component->Component.Groups[group]);
        }

        PhpHwDestroyNode(component);
    }

    PhDereferenceObject(Context->SensorList);
    PhDereferenceObject(Context->RootList);
    PhDereferenceObject(Context->ComponentList);

    PhpHwSensorsClearIcons(Context);
    PhpHwSensorsDeleteGraphContext(Context);
}

INT_PTR CALLBACK PhpHwSensorsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_HW_SENSORS_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PHP_HW_SENSORS_CONTEXT));
        context->WindowHandle = hwndDlg;

        PhSetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT, context);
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
            context->TreeNewHandle = GetDlgItem(hwndDlg, IDC_TREELIST);
            context->SearchWindowHandle = GetDlgItem(hwndDlg, IDC_FILTER);
            context->ComponentList = PhCreateList(2);
            context->RootList = PhCreateList(2);
            context->SensorList = PhCreateList(64);
            context->ProcessorCount = PhSystemProcessorInformation.NumberOfProcessors;

            PhSetApplicationWindowIcon(hwndDlg);

            PhCreateSearchControl2(
                hwndDlg,
                context->SearchWindowHandle,
                L"Search Hardware Sensors",
                SETTING_SEARCH_HW_SENSORS_REGEX,
                SETTING_SEARCH_HW_SENSORS_CASE_SENSITIVE,
                PhpHwSensorsSearchControlCallback,
                context
                );

            PhpHwSensorsInitializeTree(context);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->SearchWindowHandle, NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, context->TreeNewHandle, NULL, PH_ANCHOR_ALL);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_RESET), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_SAVE), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDOK), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);

            PhpHwSensorsUpdate(context);

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackHardwareProviderUpdatedEvent),
                PhpHwSensorsProviderUpdatedHandler,
                context,
                &context->ProviderUpdatedRegistration
                );
            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
                PhpHwSensorsHistoryUpdatedHandler,
                context,
                &context->HistoryUpdatedRegistration
                );

            if (PhValidWindowPlacementFromSetting(SETTING_HW_SENSORS_WINDOW_POSITION))
                PhLoadWindowPlacementFromSetting(SETTING_HW_SENSORS_WINDOW_POSITION, SETTING_HW_SENSORS_WINDOW_SIZE, hwndDlg);
            else
                PhCenterWindow(hwndDlg, GetParent(hwndDlg));

            PhSetDialogFocus(hwndDlg, context->TreeNewHandle);

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            KillTimer(hwndDlg, PHP_HW_SENSORS_SCROLL_TIMER_ID);

            PhUnregisterCallback(
                PhGetGeneralCallback(GeneralCallbackHardwareProviderUpdatedEvent),
                &context->ProviderUpdatedRegistration
                );
            PhUnregisterCallback(
                PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
                &context->HistoryUpdatedRegistration
                );

            PhSaveWindowPlacementToSetting(SETTING_HW_SENSORS_WINDOW_POSITION, SETTING_HW_SENSORS_WINDOW_SIZE, hwndDlg);

            PhUnregisterDialog(PhpHwSensorsWindowHandle);
            PhpHwSensorsWindowHandle = NULL;

            PhRemoveWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);

            PhpHwSensorsDeleteTree(context);
            PhDeleteLayoutManager(&context->LayoutManager);
            PhFree(context);
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDCANCEL:
            case IDOK:
                DestroyWindow(hwndDlg);
                break;
            case IDC_RESET:
                PhpHwSensorsResetRange(context);
                break;
            case IDC_SAVE:
                PhpHwSensorsSave(context);
                break;
            }
        }
        break;
    case WM_PH_HW_SENSORS_UPDATE:
        {
            PhpHwSensorsUpdate(context);
        }
        break;
    case WM_PH_HW_SENSORS_HISTORY:
        {
            ULONG interval;

            PhpHwSensorsInvalidateGraphs(context);

            if (PhInvalidateTreeNewColumn(context->TreeNewHandle, PhpHwSensorsColumnHistory) && !IsIconic(hwndDlg) &&
                (interval = PhStartGraphScroll(&context->GraphScroll)))
            {
                SetTimer(hwndDlg, PHP_HW_SENSORS_SCROLL_TIMER_ID, interval, NULL);
            }
            else
            {
                context->GraphScroll.StartTime = 0;
                KillTimer(hwndDlg, PHP_HW_SENSORS_SCROLL_TIMER_ID);
            }
        }
        break;
    case WM_TIMER:
        {
            if (wParam == PHP_HW_SENSORS_SCROLL_TIMER_ID)
            {
                FLOAT offset;

                // The last frame is drawn at offset 0.
                if (!PhGetGraphScrollOffset(&context->GraphScroll, PHP_HW_SENSORS_GRAPH_STEP, &offset))
                    KillTimer(hwndDlg, PHP_HW_SENSORS_SCROLL_TIMER_ID);

                PhInvalidateTreeNewColumn(context->TreeNewHandle, PhpHwSensorsColumnHistory);
            }
        }
        break;
    case WM_DPICHANGED:
        {
            PhLayoutManagerUpdate(&context->LayoutManager, LOWORD(wParam));
            PhLayoutManagerLayout(&context->LayoutManager);
            PhpHwSensorsClearIcons(context);
            InvalidateRect(context->TreeNewHandle, NULL, FALSE);
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_CTLCOLORBTN:
        return HANDLE_WM_CTLCOLORBTN(hwndDlg, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORDLG:
        return HANDLE_WM_CTLCOLORDLG(hwndDlg, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORSTATIC:
        return HANDLE_WM_CTLCOLORSTATIC(hwndDlg, wParam, lParam, PhWindowThemeControlColor);
    }

    return FALSE;
}

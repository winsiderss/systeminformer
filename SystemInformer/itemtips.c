/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2015
 *     dmex    2017-2023
 *
 */

#include <phapp.h>

#include <settings.h>
#include <svcsup.h>
#include <verify.h>

#include <phplug.h>
#include <phsettings.h>
#include <procprv.h>
#include <srvprv.h>

#include <taskschd.h>

VOID PhpFillUmdfDrivers(
    _In_ PPH_PROCESS_ITEM Process,
    _Inout_ PPH_STRING_BUILDER Drivers
    );

VOID PhpFillRunningTasks(
    _In_ PPH_PROCESS_ITEM Process,
    _Inout_ PPH_STRING_BUILDER Tasks
    );

VOID PhpFillWmiProviderHost(
    _In_ PPH_PROCESS_ITEM Process,
    _Inout_ PPH_STRING_BUILDER Providers
    );

extern PPH_STRING PhQueryWmiHostProcessString( // prpgwmi.c
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _Inout_ PPH_STRING_BUILDER Providers
    );
extern BOOLEAN PhpShouldShowImageCoherency(
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ BOOLEAN CheckThreshold
    );

static CONST PH_STRINGREF StandardIndent = PH_STRINGREF_INIT(L"    ");

VOID PhpAppendStringWithLineBreaks(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ PPH_STRINGREF String,
    _In_ ULONG CharactersPerLine,
    _In_opt_ PPH_STRINGREF IndentAfterFirstLine
    )
{
    PH_STRINGREF line;
    SIZE_T bytesPerLine;
    BOOLEAN afterFirstLine;
    SIZE_T bytesToAppend;

    line = *String;
    bytesPerLine = CharactersPerLine * sizeof(WCHAR);
    afterFirstLine = FALSE;

    while (line.Length != 0)
    {
        bytesToAppend = line.Length;

        if (bytesToAppend > bytesPerLine)
            bytesToAppend = bytesPerLine;

        if (afterFirstLine)
        {
            PhAppendCharStringBuilder(StringBuilder, L'\n');

            if (IndentAfterFirstLine)
                PhAppendStringBuilder(StringBuilder, IndentAfterFirstLine);
        }

        PhAppendStringBuilderEx(StringBuilder, line.Buffer, bytesToAppend);
        afterFirstLine = TRUE;
        PhSkipStringRef(&line, bytesToAppend);
    }
}

static int __cdecl ServiceForTooltipCompare(
    _In_ const void *elem1,
    _In_ const void *elem2
    )
{
    PPH_SERVICE_ITEM serviceItem1 = *(PPH_SERVICE_ITEM *)elem1;
    PPH_SERVICE_ITEM serviceItem2 = *(PPH_SERVICE_ITEM *)elem2;

    return PhCompareString(serviceItem1->Name, serviceItem2->Name, TRUE);
}

PPH_STRING PhGetProcessTooltipText(
    _In_ PPH_PROCESS_ITEM Process,
    _Out_opt_ PULONG64 ValidToTickCount
    )
{
    PH_STRING_BUILDER stringBuilder;
    ULONG validForMs = 60 * 60 * 1000; // 1 hour
    PPH_STRING tempString;
    PPH_STRING fileName;

    PhInitializeStringBuilder(&stringBuilder, 200);

    // Command line

    if (PhGetIntegerSetting(SETTING_ENABLE_COMMAND_LINE_TOOLTIPS) && Process->CommandLine)
    {
        tempString = PhEllipsisString(Process->CommandLine, 100 * 10);

        // This is necessary because the tooltip control seems to use some kind of O(n^9999) word-wrapping
        // algorithm.
        PhpAppendStringWithLineBreaks(&stringBuilder, &tempString->sr, 100, NULL);
        PhAppendCharStringBuilder(&stringBuilder, L'\n');

        PhDereferenceObject(tempString);
    }

    // File information

    fileName = Process->FileName ? PhGetFileName(Process->FileName) : NULL;

    if (fileName)
    {
        tempString = PhFormatImageVersionInfo(
            fileName,
            &Process->VersionInfo,
            &StandardIndent,
            0
            );

        if (!PhIsNullOrEmptyString(tempString))
        {
            PhAppendStringBuilder2(&stringBuilder, L"File:\n");
            PhAppendStringBuilder(&stringBuilder, &tempString->sr);
            PhAppendCharStringBuilder(&stringBuilder, L'\n');
        }

        if (tempString)
            PhDereferenceObject(tempString);
        PhDereferenceObject(fileName);
    }

    // Known command line information

    if (Process->CommandLine && Process->QueryHandle)
    {
        PH_KNOWN_PROCESS_COMMAND_LINE knownCommandLine;

        if (Process->KnownProcessType != UnknownProcessType && PhaGetProcessKnownCommandLine(
            Process->CommandLine,
            Process->KnownProcessType,
            &knownCommandLine
            ))
        {
            switch (Process->KnownProcessType & KnownProcessTypeMask)
            {
            case ServiceHostProcessType:
                PhAppendStringBuilder2(&stringBuilder, L"Service group name:\n    ");
                PhAppendStringBuilder(&stringBuilder, &knownCommandLine.ServiceHost.GroupName->sr);
                PhAppendCharStringBuilder(&stringBuilder, L'\n');
                break;
            case RunDllAsAppProcessType:
                {
                    PH_IMAGE_VERSION_INFO versionInfo;

                    if (NT_SUCCESS(PhInitializeImageVersionInfo(
                        &versionInfo,
                        knownCommandLine.RunDllAsApp.FileName->Buffer
                        )))
                    {
                        tempString = PhFormatImageVersionInfo(
                            knownCommandLine.RunDllAsApp.FileName,
                            &versionInfo,
                            &StandardIndent,
                            0
                            );

                        if (!PhIsNullOrEmptyString(tempString))
                        {
                            PhAppendStringBuilder2(&stringBuilder, L"Run DLL target file:\n");
                            PhAppendStringBuilder(&stringBuilder, &tempString->sr);
                            PhAppendCharStringBuilder(&stringBuilder, L'\n');
                        }

                        if (tempString)
                            PhDereferenceObject(tempString);

                        PhDeleteImageVersionInfo(&versionInfo);
                    }
                }
                break;
            case ComSurrogateProcessType:
                {
                    PH_IMAGE_VERSION_INFO versionInfo;
                    PPH_STRING guidString;

                    PhAppendStringBuilder2(&stringBuilder, L"COM target:\n");

                    if (knownCommandLine.ComSurrogate.Name)
                    {
                        PhAppendStringBuilder(&stringBuilder, &StandardIndent);
                        PhAppendStringBuilder(&stringBuilder, &knownCommandLine.ComSurrogate.Name->sr);
                        PhAppendCharStringBuilder(&stringBuilder, L'\n');
                    }

                    if (guidString = PhFormatGuid(&knownCommandLine.ComSurrogate.Guid))
                    {
                        PhAppendStringBuilder(&stringBuilder, &StandardIndent);
                        PhAppendStringBuilder(&stringBuilder, &guidString->sr);
                        PhDereferenceObject(guidString);
                        PhAppendCharStringBuilder(&stringBuilder, L'\n');
                    }

                    if (knownCommandLine.ComSurrogate.FileName && NT_SUCCESS(PhInitializeImageVersionInfo(
                        &versionInfo,
                        knownCommandLine.ComSurrogate.FileName->Buffer
                        )))
                    {
                        tempString = PhFormatImageVersionInfo(
                            knownCommandLine.ComSurrogate.FileName,
                            &versionInfo,
                            &StandardIndent,
                            0
                            );

                        if (!PhIsNullOrEmptyString(tempString))
                        {
                            PhAppendStringBuilder2(&stringBuilder, L"COM target file:\n");
                            PhAppendStringBuilder(&stringBuilder, &tempString->sr);
                            PhAppendCharStringBuilder(&stringBuilder, L'\n');
                        }

                        if (tempString)
                            PhDereferenceObject(tempString);

                        PhDeleteImageVersionInfo(&versionInfo);
                    }
                }
                break;
            }
        }
    }

    // Services

    if (Process->ServiceList && Process->ServiceList->Count != 0)
    {
        ULONG enumerationKey = 0;
        PPH_SERVICE_ITEM serviceItem;
        PPH_LIST serviceList;
        ULONG i;

        // Copy the service list into our own list so we can sort it.

        serviceList = PhCreateList(Process->ServiceList->Count);

        PhAcquireQueuedLockShared(&Process->ServiceListLock);

        while (PhEnumPointerList(
            Process->ServiceList,
            &enumerationKey,
            &serviceItem
            ))
        {
            PhReferenceObject(serviceItem);
            PhAddItemList(serviceList, serviceItem);
        }

        PhReleaseQueuedLockShared(&Process->ServiceListLock);

        qsort(serviceList->Items, serviceList->Count, sizeof(PPH_SERVICE_ITEM), ServiceForTooltipCompare);

        PhAppendStringBuilder2(&stringBuilder, L"Services:\n");

        // Add the services.
        for (i = 0; i < serviceList->Count; i++)
        {
            serviceItem = serviceList->Items[i];

            PhAppendStringBuilder(&stringBuilder, &StandardIndent);
            PhAppendStringBuilder(&stringBuilder, &serviceItem->Name->sr);
            PhAppendStringBuilder2(&stringBuilder, L" (");
            PhAppendStringBuilder(&stringBuilder, &serviceItem->DisplayName->sr);
            PhAppendStringBuilder2(&stringBuilder, L")\n");
        }

        PhDereferenceObjects(serviceList->Items, serviceList->Count);
        PhDereferenceObject(serviceList);
    }

    // Tasks, Drivers
    switch (Process->KnownProcessType & KnownProcessTypeMask)
    {
    case TaskHostProcessType:
        {
            PH_STRING_BUILDER tasks;

            PhInitializeStringBuilder(&tasks, 40);

            PhpFillRunningTasks(Process, &tasks);

            if (tasks.String->Length != 0)
            {
                PhAppendStringBuilder2(&stringBuilder, L"Tasks:\n");
                PhAppendStringBuilder(&stringBuilder, &tasks.String->sr);
            }

            PhDeleteStringBuilder(&tasks);
        }
        break;
    case UmdfHostProcessType:
        {
            PH_STRING_BUILDER drivers;

            PhInitializeStringBuilder(&drivers, 40);

            PhpFillUmdfDrivers(Process, &drivers);

            if (drivers.String->Length != 0)
            {
                PhAppendStringBuilder2(&stringBuilder, L"Drivers:\n");
                PhAppendStringBuilder(&stringBuilder, &drivers.String->sr);
            }

            PhDeleteStringBuilder(&drivers);

            validForMs = 10 * 1000; // 10 seconds
        }
        break;
    //case EdgeProcessType:
    //    {
    //        PH_STRING_BUILDER container;
    //
    //        PhInitializeStringBuilder(&container, 40);
    //
    //        PhpFillMicrosoftEdge(Process, &container);
    //
    //        if (container.String->Length != 0)
    //        {
    //            PhAppendStringBuilder2(&stringBuilder, L"Edge:\n");
    //            PhAppendStringBuilder(&stringBuilder, &container.String->sr);
    //        }
    //
    //        PhDeleteStringBuilder(&container);
    //    }
    //    break;
    case WmiProviderHostType:
        {
            PH_STRING_BUILDER provider;

            PhInitializeStringBuilder(&provider, 40);

            PhpFillWmiProviderHost(Process, &provider);

            if (provider.String->Length != 0)
            {
                PhAppendStringBuilder2(&stringBuilder, L"WMI Providers:\n");
                PhAppendStringBuilder(&stringBuilder, &provider.String->sr);
            }

            PhDeleteStringBuilder(&provider);

            validForMs = 10 * 1000; // 10 seconds
        }
        break;
    }

    // Plugin
    if (PhPluginsEnabled)
    {
        PH_PLUGIN_GET_TOOLTIP_TEXT getTooltipText;

        getTooltipText.Parameter = Process;
        getTooltipText.StringBuilder = &stringBuilder;
        getTooltipText.ValidForMs = validForMs;

        PhInvokeCallback(PhGetGeneralCallback(GeneralCallbackGetProcessTooltipText), &getTooltipText);
        validForMs = getTooltipText.ValidForMs;
    }

    // Notes

    {
        PH_STRING_BUILDER notes;

        PhInitializeStringBuilder(&notes, 40);

        if (Process->FileName)
        {
            if (Process->VerifyResult == VrTrusted)
            {
                if (!PhIsNullOrEmptyString(Process->VerifySignerName))
                    PhAppendFormatStringBuilder(&notes, L"    Signer: %s\n", Process->VerifySignerName->Buffer);
                else
                    PhAppendStringBuilder2(&notes, L"    Signed.\n");
            }
            else if (Process->VerifyResult == VrUnknown)
            {
                // Nothing
            }
            else if (Process->VerifyResult != VrNoSignature)
            {
                PhAppendStringBuilder2(&notes, L"    Signature invalid.\n");
            }
        }

        if (Process->IsPacked)
        {
            PhAppendFormatStringBuilder(
                &notes,
                L"    Image is probably packed (%lu %ls over %lu %ls).\n",
                Process->ImportFunctions,
                Process->ImportFunctions == 1 ? L"import" : L"imports",
                Process->ImportModules,
                Process->ImportModules == 1 ? L"module" : L"modules"
                );
        }

        if (PhEnableImageCoherencySupport && PhpShouldShowImageCoherency(Process, TRUE))
        {
            PhAppendFormatStringBuilder(
                &notes,
                L"    Low image coherency: %.2f%%\n",
                (Process->ImageCoherency * 100.0f)
                );
        }

        if ((ULONG_PTR)Process->ConsoleHostProcessId & ~3)
        {
            CLIENT_ID clientId;
            PWSTR description;
            PPH_STRING clientIdString;

            clientId.UniqueProcess = (HANDLE)((ULONG_PTR)Process->ConsoleHostProcessId & ~3);
            clientId.UniqueThread = NULL;

            if ((ULONG_PTR)Process->ConsoleHostProcessId & 2)
                description = L"Console application";
            else
                description = L"Console host";

            clientIdString = PhGetClientIdName(&clientId);
            PhAppendFormatStringBuilder(&notes, L"    %s: %s\n", description, clientIdString->Buffer);
            PhDereferenceObject(clientIdString);
        }

        if (Process->PackageFullName)
        {
            PhAppendFormatStringBuilder(&notes, L"    Package name: %s\n", Process->PackageFullName->Buffer);
        }

        if (notes.String->Length != 0)
        {
            PhAppendStringBuilder2(&stringBuilder, L"Notes:\n");
            PhAppendStringBuilder(&stringBuilder, &notes.String->sr);
        }

        PhDeleteStringBuilder(&notes);
        PhInitializeStringBuilder(&notes, 40);

        if (Process->IsSystemProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a system process (TCB).\n");
        if (Process->IsBeingDebugged)
            PhAppendStringBuilder2(&notes, L"    Process is being debugged.\n");
        if (Process->IsSuspended)
            PhAppendStringBuilder2(&notes, L"    Process is suspended.\n");
        if (Process->IsFrozenProcess)
            PhAppendStringBuilder2(&notes, L"    Process is in deep freeze (suspended).\n");
        if (Process->IsDotNet)
            PhAppendStringBuilder2(&notes, L"    Process is managed (.NET).\n");
        if (Process->IsElevated)
        {
            if (Process->ElevationType == TokenElevationTypeDefault)
                PhAppendStringBuilder2(&notes, L"    Process is default elevated.\n");
            else if (Process->ElevationType == TokenElevationTypeFull)
                PhAppendStringBuilder2(&notes, L"    Process is full elevated.\n");
            else if (Process->ElevationType == TokenElevationTypeLimited)
                PhAppendStringBuilder2(&notes, L"    Process is limited elevated.\n");
            else
                PhAppendStringBuilder2(&notes, L"    Process is elevated.\n");
        }
        if (Process->IsUIAccessEnabled)
            PhAppendStringBuilder2(&notes, L"    Process is UIAccess.\n");
        if (Process->IsImmersive)
            PhAppendStringBuilder2(&notes, L"    Process is a Modern UI app.\n");
        if (Process->IsInJob)
            PhAppendStringBuilder2(&notes, L"    Process is in a job.\n");
        if (Process->IsWow64Process)
            PhAppendStringBuilder2(&notes, L"    Process is 32-bit (WOW64).\n");
        if (Process->IsProtectedProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a protected process (PP/PPL).\n");
        if (Process->IsTamperProtected)
            PhAppendStringBuilder2(&notes, L"    Process is anti-tamper protected.\n");
        if (Process->IsSecureProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a secure isolated process (IUM).\n");
        if (Process->IsSecureProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a secure virtualization process (HVCI).\n");
        if (Process->IsSubsystemProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a subsystem process.\n");
        if (Process->IsPackagedProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a packaged process.\n");
        if (Process->IsBackgroundProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a background process.\n");
        if (Process->IsCrossSessionProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a cross session process.\n");
        //
        // TODO(jxy-s) Find a way to identify reflected processes maybe initial
        // thread start address (RtlpProcessReflectionStartup)?
        //
        //if (Process->IsReflectedProcess)
        //    PhAppendStringBuilder2(&notes, L"    Process is a reflected process.\n");
        //
        // TODO(jxy-s) Find a way to identify cloned processes. This is distinct
        // from snapshot process since it is created with an initial thread. The
        // PEB address and some initial TEB content is likely to be the same as
        // the process it originated from.
        //
        //if (Process->IsClonedProcess)
        //    PhAppendStringBuilder2(&notes, L"    Process is a cloned process.\n");
        if (Process->IsSnapshotProcess)
            PhAppendStringBuilder2(&notes, L"    Process is a snapshot process.\n");
        if (Process->IsPowerThrottling)
            PhAppendStringBuilder2(&notes, L"    Process is power throttling (efficiency).\n");

        if (notes.String->Length != 0)
        {
            PhAppendStringBuilder2(&stringBuilder, L"Flags:\n");
            PhAppendStringBuilder(&stringBuilder, &notes.String->sr);
        }

        PhDeleteStringBuilder(&notes);
    }

    if (ValidToTickCount)
        *ValidToTickCount = NtGetTickCount64() + validForMs;

    // Remove the trailing newline.
    if (stringBuilder.String->Length != 0)
        PhRemoveEndStringBuilder(&stringBuilder, 1);

    return PhFinalStringBuilderString(&stringBuilder);
}

VOID PhpFillUmdfDrivers(
    _In_ PPH_PROCESS_ITEM Process,
    _Inout_ PPH_STRING_BUILDER Drivers
    )
{
    static CONST PH_STRINGREF activeDevices = PH_STRINGREF_INIT(L"ACTIVE_DEVICES");
    static CONST PH_STRINGREF currentControlSetEnum = PH_STRINGREF_INIT(L"System\\CurrentControlSet\\Enum\\");
    HANDLE processHandle;
    PVOID environment;
    ULONG environmentLength;
    ULONG enumerationKey;
    PH_ENVIRONMENT_VARIABLE variable;

    if (!NT_SUCCESS(PhOpenProcess(
        &processHandle,
        PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,
        Process->ProcessId
        )))
        return;

    if (NT_SUCCESS(PhGetProcessEnvironment(
        processHandle,
        !!Process->IsWow64Process,
        &environment,
        &environmentLength
        )))
    {
        enumerationKey = 0;

        while (NT_SUCCESS(PhEnumProcessEnvironmentVariables(
            environment,
            environmentLength,
            &enumerationKey,
            &variable
            )))
        {
            PH_STRINGREF part;
            PH_STRINGREF remainingPart;

            if (!PhEqualStringRef(&variable.Name, &activeDevices, TRUE))
                continue;

            remainingPart = variable.Value;

            while (remainingPart.Length != 0)
            {
                PhSplitStringRefAtChar(&remainingPart, L';', &part, &remainingPart);

                if (part.Length != 0)
                {
                    HANDLE driverKeyHandle;
                    PPH_STRING driverKeyPath;

                    driverKeyPath = PhConcatStringRef2(&currentControlSetEnum, &part);

                    if (NT_SUCCESS(PhOpenKey(
                        &driverKeyHandle,
                        KEY_READ,
                        PH_KEY_LOCAL_MACHINE,
                        &driverKeyPath->sr,
                        0
                        )))
                    {
                        PPH_STRING deviceDesc;
                        PH_STRINGREF deviceName;
                        PPH_STRING hardwareId;

                        if (deviceDesc = PhQueryRegistryStringZ(driverKeyHandle, L"DeviceDesc"))
                        {
                            PH_STRINGREF firstPart;
                            PH_STRINGREF secondPart;

                            if (PhSplitStringRefAtLastChar(&deviceDesc->sr, L';', &firstPart, &secondPart))
                                deviceName = secondPart;
                            else
                                deviceName = deviceDesc->sr;
                        }
                        else
                        {
                            PhInitializeStringRef(&deviceName, L"Unknown Device");
                        }

                        PhAppendStringBuilder(Drivers, &StandardIndent);
                        PhAppendStringBuilder(Drivers, &deviceName);

                        if (hardwareId = PhQueryRegistryStringZ(driverKeyHandle, L"HardwareID"))
                        {
                            PhTrimToNullTerminatorString(hardwareId);

                            if (hardwareId->Length != 0)
                            {
                                PhAppendStringBuilder2(Drivers, L" (");
                                PhAppendStringBuilder(Drivers, &hardwareId->sr);
                                PhAppendCharStringBuilder(Drivers, L')');
                            }
                        }

                        PhAppendCharStringBuilder(Drivers, L'\n');

                        PhClearReference(&hardwareId);
                        PhClearReference(&deviceDesc);
                        NtClose(driverKeyHandle);
                    }

                    PhDereferenceObject(driverKeyPath);
                }
            }

            break;
        }

        PhFreePage(environment);
    }

    NtClose(processHandle);
}

VOID PhpFillRunningTasks(
    _In_ PPH_PROCESS_ITEM Process,
    _Inout_ PPH_STRING_BUILDER Tasks
    )
{
    ITaskService *taskService = NULL;

    if (SUCCEEDED(PhGetClassObject(
        L"taskschd.dll",
        &CLSID_TaskScheduler,
        &IID_ITaskService,
        &taskService
        )))
    {
        VARIANT empty = { 0 };

        if (SUCCEEDED(ITaskService_Connect(taskService, empty, empty, empty, empty)))
        {
            IRunningTaskCollection *runningTasks;

            if (SUCCEEDED(ITaskService_GetRunningTasks(
                taskService,
                TASK_ENUM_HIDDEN,
                &runningTasks
                )))
            {
                LONG count;
                LONG i;
                VARIANT index;

                if (SUCCEEDED(IRunningTaskCollection_get_Count(runningTasks, &count)))
                {
                    for (i = 1; i <= count; i++) // collections are 1-based
                    {
                        IRunningTask *runningTask;

                        V_VT(&index) = VT_INT;
                        V_I4(&index) = i;

                        if (SUCCEEDED(IRunningTaskCollection_get_Item(runningTasks, index, &runningTask)))
                        {
                            ULONG pid;
                            BSTR action = NULL;
                            BSTR path = NULL;

                            if (
                                SUCCEEDED(IRunningTask_get_EnginePID(runningTask, &pid)) &&
                                pid == HandleToUlong(Process->ProcessId)
                                )
                            {
                                IRunningTask_get_CurrentAction(runningTask, &action);
                                IRunningTask_get_Path(runningTask, &path);

                                PhAppendStringBuilder(Tasks, &StandardIndent);
                                PhAppendStringBuilder2(Tasks, action ? action : L"Unknown action");
                                PhAppendStringBuilder2(Tasks, L" (");
                                PhAppendStringBuilder2(Tasks, path ? path : L"Unknown path");
                                PhAppendStringBuilder2(Tasks, L")\n");

                                if (action)
                                    SysFreeString(action);
                                if (path)
                                    SysFreeString(path);
                            }

                            IRunningTask_Release(runningTask);
                        }
                    }
                }

                IRunningTaskCollection_Release(runningTasks);
            }
        }

        ITaskService_Release(taskService);
    }
}

//VOID PhpFillMicrosoftEdge(
//    _In_ PPH_PROCESS_ITEM Process,
//    _Inout_ PPH_STRING_BUILDER Containers
//    )
//{
//    HANDLE tokenHandle;
//    PSID appContainerInfo;
//    PPH_STRING appContainerSid = NULL;
//
//    if (NT_SUCCESS(PhOpenProcessToken(
//        Process->QueryHandle,
//        TOKEN_QUERY,
//        &tokenHandle
//        )))
//    {
//        if (NT_SUCCESS(PhGetTokenAppContainerSid(tokenHandle, &appContainerInfo)))
//        {
//            appContainerSid = PhSidToStringSid(appContainerInfo);
//            PhFree(appContainerInfo);
//        }
//    }
//
//    if (appContainerSid)
//    {
//        static PH_STRINGREF managerSid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194");
//        static PH_STRINGREF extensionsSid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194-1206159417-1570029349-2913729690-1184509225");
//        static PH_STRINGREF serviceUiSid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194-3513710562-3729412521-1863153555-1462103995");
//        static PH_STRINGREF chakraJitSid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194-1821068571-1793888307-623627345-1529106238");
//        static PH_STRINGREF flashSid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194-3859068477-1314311106-1651661491-1685393560");
//        static PH_STRINGREF backgroundTabPool1Sid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194-4256926629-1688279915-2739229046-3928706915");
//        static PH_STRINGREF backgroundTabPool2Sid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194-2385269614-3243675-834220592-3047885450");
//        static PH_STRINGREF backgroundTabPool3Sid = PH_STRINGREF_INIT(L"S-1-15-2-3624051433-2125758914-1423191267-1740899205-1073925389-3782572162-737981194-355265979-2879959831-980936148-1241729999");
//
//        if (PhEqualStringRef(&appContainerSid->sr, &managerSid, FALSE))
//        {
//            PhAppendStringBuilder2(Containers, L"    Microsoft Edge Manager\n");
//        }
//        else if (PhEqualStringRef(&appContainerSid->sr, &extensionsSid, FALSE))
//        {
//            PhAppendStringBuilder2(Containers, L"    Browser Extensions\n");
//        }
//        else if (PhEqualStringRef(&appContainerSid->sr, &serviceUiSid, FALSE))
//        {
//            PhAppendStringBuilder2(Containers, L"    User Interface Service\n");
//        }
//        else if (PhEqualStringRef(&appContainerSid->sr, &chakraJitSid, FALSE))
//        {
//            PhAppendStringBuilder2(Containers, L"    Chakra Jit Compiler\n");
//        }
//        else if (PhEqualStringRef(&appContainerSid->sr, &flashSid, FALSE))
//        {
//            PhAppendStringBuilder2(Containers, L"    Adobe Flash Player\n");
//        }
//        else if (
//            PhEqualStringRef(&appContainerSid->sr, &backgroundTabPool1Sid, FALSE) ||
//            PhEqualStringRef(&appContainerSid->sr, &backgroundTabPool2Sid, FALSE) ||
//            PhEqualStringRef(&appContainerSid->sr, &backgroundTabPool3Sid, FALSE)
//            )
//        {
//            PhAppendStringBuilder2(Containers, L"    Background Tab Pool\n");
//        }
//
//        PhDereferenceObject(appContainerSid);
//    }
//}

VOID PhpFillWmiProviderHost(
    _In_ PPH_PROCESS_ITEM Process,
    _Inout_ PPH_STRING_BUILDER Providers
    )
{
    if (PhGetIntegerSetting(SETTING_WMI_PROVIDER_ENABLE_TOOLTIP_SUPPORT))
    {
        PhQueryWmiHostProcessString(Process, Providers);
    }
}

PPH_STRING PhGetServiceTooltipText(
    _In_ PPH_SERVICE_ITEM Service
    )
{
    PH_STRING_BUILDER stringBuilder;
    SC_HANDLE serviceHandle;

    PhInitializeStringBuilder(&stringBuilder, 200);

    if (NT_SUCCESS(PhOpenService(&serviceHandle, SERVICE_QUERY_CONFIG, PhGetString(Service->Name))))
    {
        PPH_STRING fileName;
        PPH_STRING description;

        // File information

        if (NT_SUCCESS(PhGetServiceHandleFileName(serviceHandle, &Service->Name->sr, &fileName)))
        {
            PH_IMAGE_VERSION_INFO versionInfo;
            PPH_STRING versionInfoText;

            if (NT_SUCCESS(PhInitializeImageVersionInfo(
                &versionInfo,
                fileName->Buffer
                )))
            {
                versionInfoText = PhFormatImageVersionInfo(
                    fileName,
                    &versionInfo,
                    &StandardIndent,
                    0
                    );

                if (!PhIsNullOrEmptyString(versionInfoText))
                {
                    PhAppendStringBuilder2(&stringBuilder, L"File:\n");
                    PhAppendStringBuilder(&stringBuilder, &versionInfoText->sr);
                    PhAppendCharStringBuilder(&stringBuilder, L'\n');
                }

                PhClearReference(&versionInfoText);
                PhDeleteImageVersionInfo(&versionInfo);
            }

            PhDereferenceObject(fileName);
        }

        // Description

        if (description = PhGetServiceDescription(serviceHandle))
        {
            PhAppendStringBuilder2(&stringBuilder, L"Description:\n    ");
            PhAppendStringBuilder(&stringBuilder, &description->sr);
            PhAppendCharStringBuilder(&stringBuilder, L'\n');
            PhDereferenceObject(description);
        }

        PhCloseServiceHandle(serviceHandle);
    }

    // Remove the trailing newline.
    if (stringBuilder.String->Length != 0)
        PhRemoveEndStringBuilder(&stringBuilder, 1);

    return PhFinalStringBuilderString(&stringBuilder);
}

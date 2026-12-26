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

#include <ph.h>
#include <kphhw.h>
#include <cpusensor.h>
#include <mapldr.h>
#include <sistatus.h>

typedef struct _KPH_HW_SCRIPT
{
    PH_QUEUED_LOCK Lock;
    HANDLE Handle;
    ULONG Flags;
    PCPH_STRINGREF FileName;
    NTSTATUS MissingStatus;
} KPH_HW_SCRIPT, *PKPH_HW_SCRIPT;

static CONST PH_STRINGREF KphpHwCpuFileName = PH_STRINGREF_INIT(L"scripts\\cpu.bin");
static CONST PH_STRINGREF KphpHwSuperIoFileName = PH_STRINGREF_INIT(L"scripts\\superio.bin");
static CONST PH_STRINGREF KphpHwAcpiFileName = PH_STRINGREF_INIT(L"scripts\\acpi.bin");
static CONST PH_STRINGREF KphpHwSmnFileName = PH_STRINGREF_INIT(L"scripts\\smn.bin");
static CONST PH_STRINGREF KphpHwSmuFileName = PH_STRINGREF_INIT(L"scripts\\smu.bin");
static CONST PH_STRINGREF KphpHwSmbusFileName = PH_STRINGREF_INIT(L"scripts\\smbus.bin");
static CONST PH_STRINGREF KphpHwPciMmioFileName = PH_STRINGREF_INIT(L"scripts\\pcimmio.bin");
static CONST PH_STRINGREF KphpHwHsmpFileName = PH_STRINGREF_INIT(L"scripts\\hsmp.bin");
static CONST PH_STRINGREF KphpHwPlatformFileName = PH_STRINGREF_INIT(L"scripts\\platform.bin");
static CONST PH_STRINGREF KphpHwPciConfigFileName = PH_STRINGREF_INIT(L"scripts\\pciconfig.bin");
static CONST PH_STRINGREF KphpHwCrosEcFileName = PH_STRINGREF_INIT(L"scripts\\crosec.bin");
static CONST PH_STRINGREF KphpHwVsecFileName = PH_STRINGREF_INIT(L"scripts\\vsec.bin");
static CONST PH_STRINGREF KphpHwEcFileName = PH_STRINGREF_INIT(L"scripts\\ec.bin");
static CONST PH_STRINGREF KphpHwTsensFileName = PH_STRINGREF_INIT(L"scripts\\tsens.bin");
static CONST PH_STRINGREF KphpHwSpbmFileName = PH_STRINGREF_INIT(L"scripts\\spbm.bin");
static CONST PH_STRINGREF KphpHwGpdFileName = PH_STRINGREF_INIT(L"scripts\\gpd.bin");
static CONST PH_STRINGREF KphpHwLenovoWsFileName = PH_STRINGREF_INIT(L"scripts\\lenovows.bin");
static CONST PH_STRINGREF KphpHwLenovoShmFileName = PH_STRINGREF_INIT(L"scripts\\lenovoshm.bin");
static CONST PH_STRINGREF KphpHwDellFileName = PH_STRINGREF_INIT(L"scripts\\dell.bin");
static CONST PH_STRINGREF KphpHwAsusWmiFileName = PH_STRINGREF_INIT(L"scripts\\asuswmi.bin");
static CONST PH_STRINGREF KphpHwGigabyteFileName = PH_STRINGREF_INIT(L"scripts\\gigabytewmi.bin");
static CONST PH_STRINGREF KphpHwAlienwareFileName = PH_STRINGREF_INIT(L"scripts\\alienware.bin");
static CONST PH_STRINGREF KphpHwHpFileName = PH_STRINGREF_INIT(L"scripts\\hpwmi.bin");
static CONST PH_STRINGREF KphpHwProm21FileName = PH_STRINGREF_INIT(L"scripts\\prom21.bin");
static CONST PH_STRINGREF KphpHwOcMailboxFileName = PH_STRINGREF_INIT(L"scripts\\ocmailbox.bin");
static CONST PH_STRINGREF KphpHwPcuFileName = PH_STRINGREF_INIT(L"scripts\\pcu.bin");
static CONST PH_STRINGREF KphpHwUsbDiskFileName = PH_STRINGREF_INIT(L"scripts\\usbdisk.bin");
static CONST PH_STRINGREF KphpHwHidFileName = PH_STRINGREF_INIT(L"scripts\\hid.bin");
static CONST PH_STRINGREF KphpHwAxiFileName = PH_STRINGREF_INIT(L"scripts\\axi.bin");
static CONST PH_STRINGREF KphpHwAqtionFileName = PH_STRINGREF_INIT(L"scripts\\aqtion.bin");
static CONST PH_STRINGREF KphpHwIpmiFileName = PH_STRINGREF_INIT(L"scripts\\ipmi.bin");

static KPH_HW_SCRIPT KphpHwCpuScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwCpuFileName };
static KPH_HW_SCRIPT KphpHwSuperIoScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwSuperIoFileName };
static KPH_HW_SCRIPT KphpHwAcpiScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwAcpiFileName };
static KPH_HW_SCRIPT KphpHwSmnScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwSmnFileName };
static KPH_HW_SCRIPT KphpHwSmuScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwSmuFileName };
static KPH_HW_SCRIPT KphpHwSmbusScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwSmbusFileName };
static KPH_HW_SCRIPT KphpHwPciMmioScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwPciMmioFileName };
static KPH_HW_SCRIPT KphpHwHsmpScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwHsmpFileName };
static KPH_HW_SCRIPT KphpHwPlatformScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwPlatformFileName };
static KPH_HW_SCRIPT KphpHwPciConfigScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwPciConfigFileName };
static KPH_HW_SCRIPT KphpHwCrosEcScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwCrosEcFileName };
static KPH_HW_SCRIPT KphpHwVsecScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwVsecFileName };
static KPH_HW_SCRIPT KphpHwEcScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwEcFileName };
static KPH_HW_SCRIPT KphpHwTsensScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwTsensFileName };
static KPH_HW_SCRIPT KphpHwSpbmScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwSpbmFileName };
static KPH_HW_SCRIPT KphpHwGpdScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwGpdFileName };
static KPH_HW_SCRIPT KphpHwLenovoWsScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwLenovoWsFileName };
static KPH_HW_SCRIPT KphpHwLenovoShmScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwLenovoShmFileName };
static KPH_HW_SCRIPT KphpHwDellScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwDellFileName };
static KPH_HW_SCRIPT KphpHwAsusWmiScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwAsusWmiFileName };
static KPH_HW_SCRIPT KphpHwGigabyteScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwGigabyteFileName };
static KPH_HW_SCRIPT KphpHwAlienwareScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwAlienwareFileName };
static KPH_HW_SCRIPT KphpHwHpScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwHpFileName };
static KPH_HW_SCRIPT KphpHwProm21Script = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwProm21FileName };
static KPH_HW_SCRIPT KphpHwOcMailboxScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwOcMailboxFileName };
static KPH_HW_SCRIPT KphpHwPcuScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwPcuFileName };
static KPH_HW_SCRIPT KphpHwUsbDiskScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwUsbDiskFileName };
static KPH_HW_SCRIPT KphpHwHidScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwHidFileName };
static KPH_HW_SCRIPT KphpHwAxiScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwAxiFileName };
static KPH_HW_SCRIPT KphpHwAqtionScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwAqtionFileName };
static KPH_HW_SCRIPT KphpHwIpmiScript = { PH_QUEUED_LOCK_INIT, NULL, KPH_SCRIPT_NON_VOLATILE, &KphpHwIpmiFileName };

/**
 * Retrieves the handle of a script, loading the script on first use.
 *
 * \param Script The script.
 * \param ScriptHandle Receives the handle. The script is held shared while the
 * handle is in use; release it with PhReleaseQueuedLockShared.
 * \return Successful or errant status.
 */
static NTSTATUS KphpHwAcquireScript(
    _Inout_ PKPH_HW_SCRIPT Script,
    _Out_ PHANDLE ScriptHandle
    )
{
    NTSTATUS status;
    PPH_STRING fileName;

    *ScriptHandle = NULL;

    for (;;)
    {
        PhAcquireQueuedLockShared(&Script->Lock);

        if (Script->Handle)
        {
            *ScriptHandle = Script->Handle;
            return STATUS_SUCCESS;
        }

        status = Script->MissingStatus;

        PhReleaseQueuedLockShared(&Script->Lock);

        if (!NT_SUCCESS(status))
            return status;

        PhAcquireQueuedLockExclusive(&Script->Lock);

        if (Script->Handle)
        {
            status = STATUS_SUCCESS;
        }
        else if (!NT_SUCCESS(Script->MissingStatus))
        {
            status = Script->MissingStatus;
        }
        else if (!(fileName = PhGetApplicationDirectoryFileName(Script->FileName, TRUE)))
        {
            status = STATUS_NO_SUCH_FILE;
        }
        else
        {
            status = KphLoadScript(&Script->Handle, &fileName->sr, Script->Flags);
            PhDereferenceObject(fileName);

            if (status == STATUS_OBJECT_NAME_NOT_FOUND || status == STATUS_OBJECT_PATH_NOT_FOUND)
                Script->MissingStatus = status;
        }

        PhReleaseQueuedLockExclusive(&Script->Lock);

        if (!NT_SUCCESS(status))
            return status;
    }
}

/**
 * Closes the handle of a script if it is still the given one.
 *
 * \param Script The script.
 * \param ScriptHandle The handle a call failed with.
 */
static VOID KphpHwCloseScript(
    _Inout_ PKPH_HW_SCRIPT Script,
    _In_ HANDLE ScriptHandle
    )
{
    PhAcquireQueuedLockExclusive(&Script->Lock);

    if (Script->Handle == ScriptHandle)
    {
        KphClose(Script->Handle);
        Script->Handle = NULL;
    }

    PhReleaseQueuedLockExclusive(&Script->Lock);
}

/**
 * Allocates a buffer of at least one byte.
 *
 * \param Length The length of the buffer.
 * \return The buffer.
 */
static PVOID KphpHwAllocate(
    _In_ ULONG Length
    )
{
    if (Length == 0)
        Length = 1;

    return PhAllocate(Length);
}

static NTSTATUS KphpHwScriptCall(
    _Inout_ PKPH_HW_SCRIPT Script,
    _In_ PCANSI_STRING Routine,
    _In_reads_bytes_opt_(InputLength) PVOID Input,
    _In_ ULONG InputLength,
    _Out_writes_bytes_opt_(OutputLength) PVOID Output,
    _In_ ULONG OutputLength,
    _Out_ PULONG ReturnLength
    )
{
    NTSTATUS status;
    HANDLE scriptHandle;

    *ReturnLength = 0;

    for (ULONG attempt = 0; attempt < 2; attempt++)
    {
        if (!NT_SUCCESS(status = KphpHwAcquireScript(Script, &scriptHandle)))
            return status;

        status = KphScriptCall(
            scriptHandle,
            Routine,
            Input,
            InputLength,
            Output,
            OutputLength,
            ReturnLength
            );

        PhReleaseQueuedLockShared(&Script->Lock);

        if (status != STATUS_SI_SCRIPT_FAULTED && status != STATUS_INVALID_HANDLE)
            break;

        KphpHwCloseScript(Script, scriptHandle);
    }

    return status;
}

/**
 * Chooses the mode scripts are loaded in from now on, and closes the scripts
 * that are loaded.
 *
 * \param Flags KPH_SCRIPT_VOLATILE or KPH_SCRIPT_NON_VOLATILE.
 */
VOID KphHwSetScriptMode(
    _In_ ULONG Flags
    )
{
    PKPH_HW_SCRIPT scripts[] =
    {
        &KphpHwCpuScript,
        &KphpHwSuperIoScript,
        &KphpHwAcpiScript,
        &KphpHwSmnScript,
        &KphpHwSmuScript,
        &KphpHwSmbusScript,
        &KphpHwPciMmioScript,
        &KphpHwHsmpScript,
        &KphpHwPlatformScript,
        &KphpHwPciConfigScript,
        &KphpHwCrosEcScript,
        &KphpHwEcScript,
        &KphpHwVsecScript,
        &KphpHwTsensScript,
        &KphpHwSpbmScript,
        &KphpHwGpdScript,
        &KphpHwLenovoWsScript,
        &KphpHwLenovoShmScript,
        &KphpHwDellScript,
        &KphpHwAsusWmiScript,
        &KphpHwGigabyteScript,
        &KphpHwAlienwareScript,
        &KphpHwHpScript,
        &KphpHwProm21Script,
        &KphpHwOcMailboxScript,
        &KphpHwPcuScript,
        &KphpHwUsbDiskScript,
        &KphpHwHidScript,
        &KphpHwAxiScript,
        &KphpHwAqtionScript,
        &KphpHwIpmiScript,
    };

    for (ULONG i = 0; i < RTL_NUMBER_OF(scripts); i++)
    {
        PhAcquireQueuedLockExclusive(&scripts[i]->Lock);

        scripts[i]->Flags = Flags;

        if (scripts[i]->Handle)
        {
            KphClose(scripts[i]->Handle);
            scripts[i]->Handle = NULL;
        }

        PhReleaseQueuedLockExclusive(&scripts[i]->Lock);
    }
}

/**
 * Identifies a processor, on that processor.
 *
 * \param Group The processor group.
 * \param Number The processor number within the group.
 * \param Identity Receives the identity. On ARM64 the signature is the
 * processor's MIDR and the other fields are zero.
 * \return Successful or errant status.
 */
NTSTATUS KphHwCpuIdentify(
    _In_ USHORT Group,
    _In_ USHORT Number,
    _Out_ PKPH_HW_CPU_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    USHORT processor[2];
    KPH_HW_CPU_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_CPU_IDENTITY));

    processor[0] = Group;
    processor[1] = Number;

    status = KphpHwScriptCall(
        &KphpHwCpuScript,
        &routine,
        processor,
        sizeof(processor),
        &identity,
        sizeof(identity),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(identity))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Calls a register routine of the processor script.
 *
 * \param Routine The routine.
 * \param Items The registers to read.
 * \param Count The number of items.
 * \param Values Receives a status and a value per item, in the order of the
 * items.
 * \return Successful or errant status.
 */
static NTSTATUS KphpHwCpuCall(
    _In_ PCANSI_STRING Routine,
    _In_reads_(Count) PCKPH_HW_CPU_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE64 Values
    )
{
    NTSTATUS status;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PKPH_HW_VALUE64 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_CPU_ITEM), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE64), &outputLength)))
        return status;

    values = KphpHwAllocate(outputLength);

    status = KphpHwScriptCall(
        &KphpHwCpuScript,
        Routine,
        (PVOID)Items,
        inputLength,
        values,
        outputLength,
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != outputLength)
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        RtlCopyMemory(Values, values, outputLength);

    PhFree(values);

    return status;
}

/**
 * Reads model-specific registers, each on the processor its item names.
 *
 * \param Items The registers to read.
 * \param Count The number of items.
 * \param Values Receives a status and a value per item, in the order of the
 * items.
 * \return Successful or errant status.
 */
NTSTATUS KphHwCpuRead(
    _In_reads_(Count) PCKPH_HW_CPU_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE64 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");

    return KphpHwCpuCall(&routine, Items, Count, Values);
}

/**
 * Reads model-specific registers as KphHwCpuRead does, then clears the log
 * bits the script saw set in the registers that have them.
 *
 * \details Only the amd64 processor script has the routine.
 *
 * \param Items The registers to read.
 * \param Count The number of items.
 * \param Values Receives a status and a value per item, in the order of the
 * items: the values as read, before the clear.
 * \return Successful or errant status.
 */
NTSTATUS KphHwCpuSample(
    _In_reads_(Count) PCKPH_HW_CPU_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE64 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("sample");

    return KphpHwCpuCall(&routine, Items, Count, Values);
}

typedef enum _KPH_HW_BUS
{
    KphHwBusPci,
    KphHwBusIsa,
    KphHwBusSmbus,
    KphHwBusIntelOcMailbox,
    KphHwBusEc,
    KphHwBusDimm,
    KphHwBusJMicronSmart,
    KphHwBusCorsair,
    KphHwBusIntelOsMailbox,
    KphHwBusIpmi,
    KphHwBusMaximum
} KPH_HW_BUS;

#define KPH_HW_BUS_TIMEOUT 100

static CONST PH_STRINGREF KphpHwBusNames[KphHwBusMaximum] =
{
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_PCI"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_ISABUS.HTP.Method"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_SMBUS.HTP.Method"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_Intel_OC_Mailbox"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_EC"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_DIMM"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_JMicron_SMART"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\CorsairLinkReadWriteGuardMutex"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_Intel_OS_Mailbox"),
    PH_STRINGREF_INIT(L"\\BaseNamedObjects\\Access_IPMI"),
};
// Published once and never closed; read elsewhere only after an acquire of its bus succeeded.
static HANDLE KphpHwBusHandles[KphHwBusMaximum] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

/**
 * Creates or opens a mutant hardware monitors share to serialize a bus.
 *
 * \details A created mutant grants SYSTEM and Administrators full access and
 * Everyone only the rights to wait on and query it.
 *
 * \param MutantHandle Receives the handle.
 * \param ObjectName The full name of the mutant.
 * \return Successful or errant status.
 */
static NTSTATUS KphpHwCreateBusMutant(
    _Out_ PHANDLE MutantHandle,
    _In_ PCPH_STRINGREF ObjectName
    )
{
    UCHAR securityDescriptorBuffer[SECURITY_DESCRIPTOR_MIN_LENGTH + sizeof(ACL) + (3 * (sizeof(ACCESS_ALLOWED_ACE) + SECURITY_MAX_SID_SIZE))];
    PSECURITY_DESCRIPTOR securityDescriptor = (PSECURITY_DESCRIPTOR)securityDescriptorBuffer;
    PACL dacl = (PACL)PTR_ADD_OFFSET(securityDescriptor, SECURITY_DESCRIPTOR_MIN_LENGTH);
    UNICODE_STRING objectName;
    OBJECT_ATTRIBUTES objectAttributes;
    HANDLE mutantHandle;
    NTSTATUS status;

    *MutantHandle = NULL;

    if (!PhStringRefToUnicodeString(ObjectName, &objectName))
        return STATUS_NAME_TOO_LONG;

    if (!NT_SUCCESS(status = PhCreateSecurityDescriptor(securityDescriptor, SECURITY_DESCRIPTOR_REVISION)))
        return status;
    if (!NT_SUCCESS(status = PhCreateAcl(dacl, sizeof(ACL) + (3 * (sizeof(ACCESS_ALLOWED_ACE) + SECURITY_MAX_SID_SIZE)), ACL_REVISION)))
        return status;
    if (!NT_SUCCESS(status = PhAddAccessAllowedAce(dacl, ACL_REVISION, MUTANT_ALL_ACCESS, (PSID)&PhSeLocalSystemSid)))
        return status;
    if (!NT_SUCCESS(status = PhAddAccessAllowedAce(dacl, ACL_REVISION, MUTANT_ALL_ACCESS, PhSeAdministratorsSid())))
        return status;
    if (!NT_SUCCESS(status = PhAddAccessAllowedAce(dacl, ACL_REVISION, SYNCHRONIZE | READ_CONTROL | MUTANT_QUERY_STATE, (PSID)&PhSeEveryoneSid)))
        return status;
    if (!NT_SUCCESS(status = PhSetDaclSecurityDescriptor(securityDescriptor, TRUE, dacl, FALSE)))
        return status;

    InitializeObjectAttributes(
        &objectAttributes,
        &objectName,
        OBJ_OPENIF | OBJ_DONT_REPARSE,
        NULL,
        securityDescriptor
        );

    status = NtCreateMutant(
        &mutantHandle,
        SYNCHRONIZE | MUTANT_QUERY_STATE,
        &objectAttributes,
        FALSE
        );

    // A tool that created the mutant with a narrower DACL may still grant SYNCHRONIZE.
    if (status == STATUS_ACCESS_DENIED)
        status = NtOpenMutant(&mutantHandle, SYNCHRONIZE, &objectAttributes);

    if (NT_SUCCESS(status))
        *MutantHandle = mutantHandle;

    return status;
}

/**
 * Acquires the mutant hardware monitors share to serialize a bus.
 *
 * \details The mutant is created or opened by the first acquire that succeeds
 * in doing so; a failure is not kept. An abandoned mutant counts as acquired.
 *
 * \param Bus The bus.
 * \param Milliseconds The longest time to wait.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus past the time.
 */
static NTSTATUS KphpHwAcquireBus(
    _In_ KPH_HW_BUS Bus,
    _In_ ULONG Milliseconds
    )
{
    LARGE_INTEGER timeout;
    HANDLE mutantHandle;
    HANDLE publishedHandle;
    NTSTATUS status;

    mutantHandle = ReadPointerAcquire(&KphpHwBusHandles[Bus]);

    if (!mutantHandle)
    {
        if (!NT_SUCCESS(status = KphpHwCreateBusMutant(&mutantHandle, &KphpHwBusNames[Bus])))
            return status;

        publishedHandle = InterlockedCompareExchangePointer(&KphpHwBusHandles[Bus], mutantHandle, NULL);

        if (publishedHandle)
        {
            NtClose(mutantHandle);
            mutantHandle = publishedHandle;
        }
    }

    status = NtWaitForSingleObject(mutantHandle, FALSE, PhTimeoutFromMilliseconds(&timeout, Milliseconds));

    if (status == STATUS_WAIT_0 || status == STATUS_ABANDONED_WAIT_0)
        return STATUS_SUCCESS;
    if (status == STATUS_TIMEOUT)
        return STATUS_RETRY;

    return NT_SUCCESS(status) ? STATUS_UNSUCCESSFUL : status;
}

/**
 * Releases a bus acquired with KphpHwAcquireBus.
 *
 * \param Bus The bus.
 */
static VOID KphpHwReleaseBus(
    _In_ KPH_HW_BUS Bus
    )
{
    NT_VERIFY(NT_SUCCESS(NtReleaseMutant(KphpHwBusHandles[Bus], NULL)));
}

/**
 * Acquires the SMBus for an exchange that does not go through the driver.
 *
 * \param Milliseconds The time to wait.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus past the time.
 * \remarks Release it with KphHwReleaseSmbus on the same thread.
 */
NTSTATUS KphHwAcquireSmbus(
    _In_ ULONG Milliseconds
    )
{
    return KphpHwAcquireBus(KphHwBusSmbus, Milliseconds);
}

/**
 * Releases the SMBus acquired with KphHwAcquireSmbus.
 */
VOID KphHwReleaseSmbus(
    VOID
    )
{
    KphpHwReleaseBus(KphHwBusSmbus);
}

/**
 * Acquires the buses an embedded controller is reached through: the ISA bus,
 * then the EC.
 *
 * \return Successful or errant status; STATUS_RETRY when another tool holds a
 * bus.
 */
static NTSTATUS KphpHwAcquireEc(
    VOID
    )
{
    NTSTATUS status;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIsa, KPH_HW_BUS_TIMEOUT)))
        return status;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusEc, KPH_HW_BUS_TIMEOUT)))
    {
        KphpHwReleaseBus(KphHwBusIsa);
        return status;
    }

    return STATUS_SUCCESS;
}

/**
 * Releases the buses acquired with KphpHwAcquireEc.
 */
static VOID KphpHwReleaseEc(
    VOID
    )
{
    KphpHwReleaseBus(KphHwBusEc);
    KphpHwReleaseBus(KphHwBusIsa);
}

/**
 * Acquires the buses a Super I/O chip's SMBus host is reached through: the
 * SMBus, then the ISA bus.
 *
 * \return Successful or errant status; STATUS_RETRY when another tool holds a
 * bus.
 */
static NTSTATUS KphpHwAcquireSuperIoBus(
    VOID
    )
{
    NTSTATUS status;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusSmbus, KPH_HW_BUS_TIMEOUT)))
        return status;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIsa, KPH_HW_BUS_TIMEOUT)))
    {
        KphpHwReleaseBus(KphHwBusSmbus);
        return status;
    }

    return STATUS_SUCCESS;
}

/**
 * Releases the buses acquired with KphpHwAcquireSuperIoBus.
 */
static VOID KphpHwReleaseSuperIoBus(
    VOID
    )
{
    KphpHwReleaseBus(KphHwBusIsa);
    KphpHwReleaseBus(KphHwBusSmbus);
}

/**
 * Identifies the Super I/O chip at a configuration port.
 *
 * \param Slot The configuration port: 0 for 2Eh, 1 for 4Eh.
 * \param Chip Receives the family, chip, customer and configuration.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSuperIoIdentify(
    _In_ ULONG Slot,
    _Out_ PKPH_HW_SUPERIO_CHIP Chip
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_SUPERIO_CHIP chip;
    ULONG returnLength;

    memset(Chip, 0, sizeof(KPH_HW_SUPERIO_CHIP));

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIsa, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwSuperIoScript,
        &routine,
        &Slot,
        sizeof(Slot),
        &chip,
        sizeof(chip),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIsa);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(chip))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Chip = chip;

    return status;
}

/**
 * Reads hardware monitor registers of the Super I/O chip at a configuration
 * port.
 *
 * \param Slot The configuration port: 0 for 2Eh, 1 for 4Eh.
 * \param Registers The registers to read.
 * \param Count The number of registers.
 * \param Values Receives a status and a value per register, in the order of
 * the registers.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSuperIoRead(
    _In_ ULONG Slot,
    _In_reads_(Count) PCULONG Registers,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG registersLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE32 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(ULONG), &registersLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(registersLength, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE32), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Slot;
    RtlCopyMemory(&input[1], Registers, registersLength);

    values = KphpHwAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIsa, KPH_HW_BUS_TIMEOUT)))
    {
        status = KphpHwScriptCall(
            &KphpHwSuperIoScript,
            &routine,
            input,
            inputLength,
            values,
            outputLength,
            &returnLength
            );

        KphpHwReleaseBus(KphHwBusIsa);

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Values, values, outputLength);
    }

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Identifies the SMBus host of the Super I/O chip at a configuration port
 * and the devices the board lists on it.
 *
 * \param Slot The configuration port: 0 for 2Eh, 1 for 4Eh.
 * \param Bus Receives the host's kind, the chip, the host's base and the
 * device addresses.
 * \return Successful or errant status; STATUS_RETRY when another tool holds a
 * bus.
 */
NTSTATUS KphHwSuperIoBusIdentify(
    _In_ ULONG Slot,
    _Out_ PKPH_HW_SUPERIO_BUS Bus
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("bus_identify");
    NTSTATUS status;
    KPH_HW_SUPERIO_BUS bus;
    ULONG returnLength;

    memset(Bus, 0, sizeof(KPH_HW_SUPERIO_BUS));

    if (!NT_SUCCESS(status = KphpHwAcquireSuperIoBus()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwSuperIoScript,
        &routine,
        &Slot,
        sizeof(Slot),
        &bus,
        sizeof(bus),
        &returnLength
        );

    KphpHwReleaseSuperIoBus();

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(bus))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Bus = bus;

    return status;
}

/**
 * Reads bytes and words from devices on the SMBus host of the Super I/O chip
 * at a configuration port.
 *
 * \param Slot The configuration port: 0 for 2Eh, 1 for 4Eh.
 * \param Items The reads: address, command, protocol (KPH_HW_SMBUS_BYTE, WORD,
 * PAGED_WORD or PAGED_BYTE) and the page of a paged read, else 0.
 * \param Count The number of reads.
 * \param Values Receives a status and a value per read, in the order of the
 * reads.
 * \return Successful or errant status; STATUS_RETRY when another tool holds a
 * bus.
 */
NTSTATUS KphHwSuperIoBusRead(
    _In_ ULONG Slot,
    _In_reads_(Count) PCKPH_HW_SMBUS_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("bus_read");
    NTSTATUS status;
    ULONG itemsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE32 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_SMBUS_ITEM), &itemsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(itemsLength, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE32), &outputLength)))
        return status;

    memset(Values, 0, outputLength);

    input = PhAllocate(inputLength);
    input[0] = Slot;
    RtlCopyMemory(&input[1], Items, itemsLength);

    values = KphpHwAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireSuperIoBus()))
    {
        status = KphpHwScriptCall(
            &KphpHwSuperIoScript,
            &routine,
            input,
            inputLength,
            values,
            outputLength,
            &returnLength
            );

        KphpHwReleaseSuperIoBus();

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Values, values, outputLength);
    }

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Identifies the root complex at a PCI location and the processor.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Identity Receives the root complex's vendor and device and the
 * processor's family, model and stepping.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSmnIdentify(
    _In_ ULONG Locator,
    _Out_ PKPH_HW_SMN_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_SMN_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_SMN_IDENTITY));

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwSmnScript,
        &routine,
        &Locator,
        sizeof(Locator),
        &identity,
        sizeof(identity),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(identity))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Reads registers of the system management network through the root complex
 * at a PCI location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Addresses The addresses to read.
 * \param Count The number of addresses.
 * \param Values Receives a status and a value per address, in the order of the
 * addresses.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSmnRead(
    _In_ ULONG Locator,
    _In_reads_(Count) PCULONG Addresses,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG addressesLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE32 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(ULONG), &addressesLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(addressesLength, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE32), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Locator;
    RtlCopyMemory(&input[1], Addresses, addressesLength);

    values = KphpHwAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
    {
        status = KphpHwScriptCall(
            &KphpHwSmnScript,
            &routine,
            input,
            inputLength,
            values,
            outputLength,
            &returnLength
            );

        KphpHwReleaseBus(KphHwBusPci);

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Values, values, outputLength);
    }

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Identifies the firmware mailbox behind the root complex at a PCI location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Identity Receives the firmware version, and the version and length of
 * the power-management table (0 when the row has none; the length 0 when the
 * row does not list the version).
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSmuIdentify(
    _In_ ULONG Locator,
    _Out_ PKPH_HW_SMU_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_SMU_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_SMU_IDENTITY));

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwSmuScript,
        &routine,
        &Locator,
        sizeof(Locator),
        &identity,
        sizeof(identity),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(identity))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Copies the power-management table of the firmware mailbox behind the root
 * complex at a PCI location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Header Receives the table's version and length.
 * \param Table Receives the table.
 * \param Length The length of Table.
 * \param ReturnLength Receives the length of the table, also when Table is too
 * small.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus; STATUS_BUFFER_TOO_SMALL when Table does
 * not hold the table.
 */
NTSTATUS KphHwSmuReadTable(
    _In_ ULONG Locator,
    _Out_ PKPH_HW_SMU_TABLE Header,
    _Out_writes_bytes_to_(Length, *ReturnLength) PVOID Table,
    _In_ ULONG Length,
    _Out_ PULONG ReturnLength
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("metrics");
    NTSTATUS status;
    ULONG outputLength;
    ULONG returnLength;
    PKPH_HW_SMU_TABLE output;

    memset(Header, 0, sizeof(KPH_HW_SMU_TABLE));
    *ReturnLength = 0;

    if (!NT_SUCCESS(status = RtlULongAdd(Length, sizeof(KPH_HW_SMU_TABLE), &outputLength)))
        return status;

    output = PhAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
    {
        status = KphpHwScriptCall(
            &KphpHwSmuScript,
            &routine,
            &Locator,
            sizeof(Locator),
            output,
            outputLength,
            &returnLength
            );

        KphpHwReleaseBus(KphHwBusPci);

        if ((NT_SUCCESS(status) || status == STATUS_BUFFER_TOO_SMALL) &&
            returnLength < sizeof(KPH_HW_SMU_TABLE))
        {
            status = STATUS_INFO_LENGTH_MISMATCH;
        }

        if (NT_SUCCESS(status) && output->Length != returnLength - sizeof(KPH_HW_SMU_TABLE))
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (status == STATUS_BUFFER_TOO_SMALL)
            *ReturnLength = returnLength - sizeof(KPH_HW_SMU_TABLE);

        if (NT_SUCCESS(status))
        {
            *Header = *output;
            RtlCopyMemory(Table, PTR_ADD_OFFSET(output, sizeof(KPH_HW_SMU_TABLE)), output->Length);
            *ReturnLength = output->Length;
        }
    }

    PhFree(output);

    return status;
}

/**
 * Sends commands to the firmware mailbox behind the root complex at a PCI
 * location; only the commands the script's row permits are sent.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Commands The commands.
 * \param Count The number of commands.
 * \param Results Receives a status, the mailbox's response and the result words
 * per command, in the order of the commands.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSmuCommand(
    _In_ ULONG Locator,
    _In_reads_(Count) PCKPH_HW_SMU_COMMAND Commands,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_SMU_RESULT Results
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("command");
    NTSTATUS status;
    ULONG commandsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_SMU_RESULT results;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_SMU_COMMAND), &commandsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(commandsLength, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_SMU_RESULT), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Locator;
    RtlCopyMemory(&input[1], Commands, commandsLength);

    results = KphpHwAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
    {
        status = KphpHwScriptCall(
            &KphpHwSmuScript,
            &routine,
            input,
            inputLength,
            results,
            outputLength,
            &returnLength
            );

        KphpHwReleaseBus(KphHwBusPci);

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Results, results, outputLength);
    }

    PhFree(results);
    PhFree(input);

    return status;
}

/**
 * Identifies the HSMP mailbox of a socket: in the memory window of the
 * socket's AMDI0097 device when it has one, otherwise behind the root complex
 * at a PCI location.
 *
 * \param Locator The location of the socket's root complex: (segment << 16) |
 * (bus << 8) | (device << 3) | function.
 * \param Socket The socket, as its AMDI0097 device's _UID names it.
 * \param Identity Receives the mailbox's version.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwHsmpIdentify(
    _In_ ULONG Locator,
    _In_ ULONG Socket,
    _Out_ PKPH_HW_HSMP_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    ULONG input[2];
    KPH_HW_HSMP_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_HSMP_IDENTITY));

    input[0] = Locator;
    input[1] = Socket;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwHsmpScript,
        &routine,
        input,
        sizeof(input),
        &identity,
        sizeof(identity),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(identity))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Sends commands to the HSMP mailbox of a socket: in the memory window of the
 * socket's AMDI0097 device when it has one, otherwise behind the root complex
 * at a PCI location. Only the commands the script's row permits are sent.
 *
 * \param Locator The location of the socket's root complex: (segment << 16) |
 * (bus << 8) | (device << 3) | function.
 * \param Socket The socket, as its AMDI0097 device's _UID names it.
 * \param Commands The commands.
 * \param Count The number of commands.
 * \param Results Receives a status, the mailbox's response and the result words
 * per command, in the order of the commands.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwHsmpCommand(
    _In_ ULONG Locator,
    _In_ ULONG Socket,
    _In_reads_(Count) PCKPH_HW_HSMP_COMMAND Commands,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_HSMP_RESULT Results
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("command");
    NTSTATUS status;
    ULONG commandsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_HSMP_RESULT results;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_HSMP_COMMAND), &commandsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(commandsLength, sizeof(ULONG) * 2, &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_HSMP_RESULT), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Locator;
    input[1] = Socket;
    RtlCopyMemory(&input[2], Commands, commandsLength);

    results = KphpHwAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
    {
        status = KphpHwScriptCall(
            &KphpHwHsmpScript,
            &routine,
            input,
            inputLength,
            results,
            outputLength,
            &returnLength
            );

        KphpHwReleaseBus(KphHwBusPci);

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Results, results, outputLength);
    }

    PhFree(results);
    PhFree(input);

    return status;
}

/**
 * Reads the metrics table of a client processor's socket (family 1Ah models
 * 80h to 8Fh and E0h to E3h) through its AMDI0097 device, after the firmware
 * writes it.
 *
 * \param Socket The socket, as its AMDI0097 device's _UID names it.
 * \param Table Receives the table.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a processor
 * or table size the script does not list, or without an AMDI0097 device;
 * STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwHsmpReadMetrics(
    _In_ ULONG Socket,
    _Out_writes_bytes_(KPH_HW_HSMP_METRICS_SIZE) PVOID Table
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("metrics");
    NTSTATUS status;
    PVOID buffer;
    ULONG returnLength = 0;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    buffer = PhAllocate(KPH_HW_HSMP_METRICS_SIZE);

    status = KphpHwScriptCall(
        &KphpHwHsmpScript,
        &routine,
        &Socket,
        sizeof(ULONG),
        buffer,
        KPH_HW_HSMP_METRICS_SIZE,
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (NT_SUCCESS(status) && returnLength != KPH_HW_HSMP_METRICS_SIZE)
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        memcpy(Table, buffer, KPH_HW_HSMP_METRICS_SIZE);

    PhFree(buffer);

    return status;
}

/**
 * Acquires the buses an SMBus host is reached through.
 *
 * \details The host of a processor that is not Intel's is reached through the
 * chipset's power management index and data port pair, which other tools
 * serialize on the PCI bus, so the ISA and PCI buses are held as well.
 *
 * \param Dimm Whether the memory modules' devices are reached; the DIMM bus is
 * then held inside the others.
 * \param Isa Receives whether the ISA and PCI buses are held.
 * \return Successful or errant status; STATUS_RETRY when another tool holds a
 * bus.
 */
static NTSTATUS KphpHwAcquireSmbus(
    _In_ BOOLEAN Dimm,
    _Out_ PBOOLEAN Isa
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOLEAN isa = FALSE;
    NTSTATUS status;

    *Isa = FALSE;

    if (PhBeginInitOnce(&initOnce))
    {
        PH_CPU_IDENTITY identity;

        if (PhGetCpuIdentity(&identity))
            isa = !PhCpuIdentityIsIntel(&identity);

        PhEndInitOnce(&initOnce);
    }

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusSmbus, KPH_HW_BUS_TIMEOUT)))
        return status;

    if (isa)
    {
        if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIsa, KPH_HW_BUS_TIMEOUT)))
        {
            KphpHwReleaseBus(KphHwBusSmbus);
            return status;
        }

        if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        {
            KphpHwReleaseBus(KphHwBusIsa);
            KphpHwReleaseBus(KphHwBusSmbus);
            return status;
        }

        *Isa = TRUE;
    }

    if (Dimm && !NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusDimm, KPH_HW_BUS_TIMEOUT)))
    {
        if (*Isa)
        {
            KphpHwReleaseBus(KphHwBusPci);
            KphpHwReleaseBus(KphHwBusIsa);
        }

        KphpHwReleaseBus(KphHwBusSmbus);
        *Isa = FALSE;
        return status;
    }

    return STATUS_SUCCESS;
}

/**
 * Releases the buses acquired with KphpHwAcquireSmbus.
 *
 * \param Dimm Whether the DIMM bus is held.
 * \param Isa Whether the ISA and PCI buses are held.
 */
static VOID KphpHwReleaseSmbus(
    _In_ BOOLEAN Dimm,
    _In_ BOOLEAN Isa
    )
{
    if (Dimm)
        KphpHwReleaseBus(KphHwBusDimm);

    if (Isa)
    {
        KphpHwReleaseBus(KphHwBusPci);
        KphpHwReleaseBus(KphHwBusIsa);
    }

    KphpHwReleaseBus(KphHwBusSmbus);
}

/**
 * Identifies the SMBus host at a PCI location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Host Receives the host's vendor, device and revision, its kind (1 for
 * the AMD FCH, 2 for the Intel host), its SMBus base and the number of groups
 * of eight module sockets behind a bus switch on port 0 (0 without one).
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSmbusIdentify(
    _In_ ULONG Locator,
    _Out_ PKPH_HW_SMBUS_HOST Host
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_SMBUS_HOST host;
    ULONG returnLength;
    BOOLEAN isa;

    memset(Host, 0, sizeof(KPH_HW_SMBUS_HOST));

    if (!NT_SUCCESS(status = KphpHwAcquireSmbus(FALSE, &isa)))
        return status;

    // Identify may switch the host on through its configuration space.
    if (!isa && !NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
    {
        KphpHwReleaseSmbus(FALSE, isa);
        return status;
    }

    status = KphpHwScriptCall(
        &KphpHwSmbusScript,
        &routine,
        &Locator,
        sizeof(Locator),
        &host,
        sizeof(host),
        &returnLength
        );

    if (!isa)
        KphpHwReleaseBus(KphHwBusPci);

    KphpHwReleaseSmbus(FALSE, isa);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(host))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Host = host;

    return status;
}

/**
 * Reads bytes and words from devices on a port of the SMBus host at a PCI
 * location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Port The host's port in bits 7:0 and, from KPH_HW_SMBUS_PORT_GROUP, a
 * group (1 to the host's Groups) in bits 15:8: the bus switch is set to that
 * group's sockets for the reads, which are then limited to module addresses,
 * and put back. Group 0 reads the bus as it stands.
 * \param Items The reads: address, command, protocol (KPH_HW_SMBUS_BYTE, WORD,
 * PAGED_WORD, PAGED_BYTE or HUB_PAGE) and the page of a paged read, else 0.
 * HUB_PAGE, at 50h-57h with command 0Bh, reads a DDR5 hub's MR11 and writes a
 * hub found off page 0 back to page 0; its value is MR11 at the end in bits
 * 7:0, MR11 as found in bits 15:8, and bit 16 set when the hub was moved and
 * its type read after.
 * \param Count The number of reads.
 * \param Values Receives a status and a value per read, in the order of the
 * reads.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwSmbusRead(
    _In_ ULONG Locator,
    _In_ ULONG Port,
    _In_reads_(Count) PCKPH_HW_SMBUS_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG itemsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE32 values;
    BOOLEAN isa;
    BOOLEAN dimm = FALSE;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_SMBUS_ITEM), &itemsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(itemsLength, sizeof(ULONG) * 2, &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE32), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Locator;
    input[1] = Port;
    RtlCopyMemory(&input[2], Items, itemsLength);

    values = KphpHwAllocate(outputLength);

    // A memory module's sensors (10h-1Fh, 30h-37h), PMIC (48h-4Fh) or SPD hub
    // (50h-57h).
    for (ULONG i = 0; i < Count; i++)
    {
        UCHAR address = Items[i].Address;

        if ((address >= 0x18 && address <= 0x1F) || (address >= 0x48 && address <= 0x57) ||
            (address >= 0x10 && address <= 0x17) || (address >= 0x30 && address <= 0x37))
        {
            dimm = TRUE;
        }
    }

    if (NT_SUCCESS(status = KphpHwAcquireSmbus(dimm, &isa)))
    {
        status = KphpHwScriptCall(
            &KphpHwSmbusScript,
            &routine,
            input,
            inputLength,
            values,
            outputLength,
            &returnLength
            );

        KphpHwReleaseSmbus(dimm, isa);

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Values, values, outputLength);
    }

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Reads a PMBus controller's revision and its MFR_ID, MFR_MODEL and
 * IC_DEVICE_ID blocks.
 *
 * \param Locator The SMBus host's location.
 * \param Port The host's port.
 * \param Address The device's 7-bit address.
 * \param Identity Receives the revision and the blocks read (a block not read
 * has length 0).
 * \return Successful or errant status; STATUS_NO_SUCH_DEVICE when nothing
 * answers; STATUS_ACCESS_DENIED for an address the script does not permit.
 */
NTSTATUS KphHwPmbusIdentify(
    _In_ ULONG Locator,
    _In_ ULONG Port,
    _In_ UCHAR Address,
    _Out_ PKPH_HW_PMBUS_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    static const UCHAR commands[4] = { 0x98, 0x99, 0x9A, 0xAD };
    NTSTATUS status;
    struct
    {
        ULONG Locator;
        ULONG Port;
        KPH_HW_SMBUS_ITEM Items[4];
    } input;
    UCHAR output[4 * sizeof(KPH_HW_VALUE32) + 3 * KPH_HW_PMBUS_BLOCK];
    KPH_HW_VALUE32 records[4];
    KPH_HW_PMBUS_IDENTITY identity;
    PUCHAR blocks[3];
    PUCHAR lengths[3];
    ULONG returnLength = 0;
    ULONG at = sizeof(records);
    BOOLEAN isa;

    memset(Identity, 0, sizeof(KPH_HW_PMBUS_IDENTITY));

    input.Locator = Locator;
    input.Port = Port;

    for (ULONG i = 0; i < 4; i++)
    {
        input.Items[i].Address = Address;
        input.Items[i].Command = commands[i];
        input.Items[i].Protocol = i ? KPH_HW_SMBUS_BLOCK : KPH_HW_SMBUS_BYTE;
        input.Items[i].Page = 0;
    }

    if (!NT_SUCCESS(status = KphpHwAcquireSmbus(FALSE, &isa)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwSmbusScript,
        &routine,
        &input,
        sizeof(input),
        output,
        sizeof(output),
        &returnLength
        );

    KphpHwReleaseSmbus(FALSE, isa);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength < sizeof(records))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(records, output, sizeof(records));

    if (!NT_SUCCESS(records[0].Status))
        return records[0].Status;

    memset(&identity, 0, sizeof(identity));
    identity.Revision = (UCHAR)records[0].Value;
    blocks[0] = identity.MfrId;
    blocks[1] = identity.Model;
    blocks[2] = identity.DeviceId;
    lengths[0] = &identity.MfrIdLength;
    lengths[1] = &identity.ModelLength;
    lengths[2] = &identity.DeviceIdLength;

    for (ULONG i = 0; i < 3; i++)
    {
        ULONG length;

        // A block the device did not answer, or answered malformed, is absent;
        // after any other failure, what the device is, is not known.
        if (records[i + 1].Status == STATUS_NO_SUCH_DEVICE ||
            records[i + 1].Status == STATUS_DEVICE_DATA_ERROR)
            continue;

        if (!NT_SUCCESS(records[i + 1].Status))
            return records[i + 1].Status;

        length = records[i + 1].Value;

        if (length == 0 || length > KPH_HW_PMBUS_BLOCK || returnLength - at < length)
            return STATUS_INFO_LENGTH_MISMATCH;

        memcpy(blocks[i], output + at, length);
        *lengths[i] = (UCHAR)length;
        at += length;
    }

    if (at != returnLength)
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Reads the revision and the MFR_ID, MFR_MODEL and IC_DEVICE_ID blocks of a
 * PMBus controller on the SMBus host of the Super I/O chip at a configuration
 * port. Only a host that has block reads answers; on the other kind the script
 * refuses the blocks with STATUS_ACCESS_DENIED.
 *
 * \param Slot The configuration port: 0 for 2Eh, 1 for 4Eh.
 * \param Address The device's 7-bit address.
 * \param Identity Receives the revision and the blocks read (a block not read
 * has length 0).
 * \return Successful or errant status; STATUS_RETRY when another tool holds a
 * bus; STATUS_ACCESS_DENIED for an address the script does not permit.
 */
NTSTATUS KphHwSuperIoBusPmbusIdentify(
    _In_ ULONG Slot,
    _In_ UCHAR Address,
    _Out_ PKPH_HW_PMBUS_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("bus_read");
    static const UCHAR commands[4] = { 0x98, 0x99, 0x9A, 0xAD };
    NTSTATUS status;
    struct
    {
        ULONG Slot;
        KPH_HW_SMBUS_ITEM Items[4];
    } input;
    UCHAR output[4 * sizeof(KPH_HW_VALUE32) + 3 * KPH_HW_PMBUS_BLOCK];
    KPH_HW_VALUE32 records[4];
    KPH_HW_PMBUS_IDENTITY identity;
    PUCHAR blocks[3];
    PUCHAR lengths[3];
    ULONG returnLength = 0;
    ULONG at = sizeof(records);

    memset(Identity, 0, sizeof(KPH_HW_PMBUS_IDENTITY));

    input.Slot = Slot;

    for (ULONG i = 0; i < 4; i++)
    {
        input.Items[i].Address = Address;
        input.Items[i].Command = commands[i];
        input.Items[i].Protocol = i ? KPH_HW_SMBUS_BLOCK : KPH_HW_SMBUS_BYTE;
        input.Items[i].Page = 0;
    }

    if (!NT_SUCCESS(status = KphpHwAcquireSuperIoBus()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwSuperIoScript,
        &routine,
        &input,
        sizeof(input),
        output,
        sizeof(output),
        &returnLength
        );

    KphpHwReleaseSuperIoBus();

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength < sizeof(records))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(records, output, sizeof(records));

    if (!NT_SUCCESS(records[0].Status))
        return records[0].Status;

    memset(&identity, 0, sizeof(identity));
    identity.Revision = (UCHAR)records[0].Value;
    blocks[0] = identity.MfrId;
    blocks[1] = identity.Model;
    blocks[2] = identity.DeviceId;
    lengths[0] = &identity.MfrIdLength;
    lengths[1] = &identity.ModelLength;
    lengths[2] = &identity.DeviceIdLength;

    for (ULONG i = 0; i < 3; i++)
    {
        ULONG length;

        // A block the device did not answer, or answered malformed, is absent;
        // after any other failure, what the device is, is not known.
        if (records[i + 1].Status == STATUS_NO_SUCH_DEVICE ||
            records[i + 1].Status == STATUS_DEVICE_DATA_ERROR)
            continue;

        if (!NT_SUCCESS(records[i + 1].Status))
            return records[i + 1].Status;

        length = records[i + 1].Value;

        if (length == 0 || length > KPH_HW_PMBUS_BLOCK || returnLength - at < length)
            return STATUS_INFO_LENGTH_MISMATCH;

        memcpy(blocks[i], output + at, length);
        *lengths[i] = (UCHAR)length;
        at += length;
    }

    if (at != returnLength)
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Identifies the PCI function at a location and the memory windows it has.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Device Receives the vendor and device IDs and a mask of the windows:
 * bit (KPH_HW_WINDOW_MCHBAR - 1) and bit (KPH_HW_WINDOW_BAR0 - 1).
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwPciMmioIdentify(
    _In_ ULONG Locator,
    _Out_ PKPH_HW_PCI_MMIO Device
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_PCI_MMIO device;
    ULONG returnLength;

    memset(Device, 0, sizeof(KPH_HW_PCI_MMIO));

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwPciMmioScript,
        &routine,
        &Locator,
        sizeof(Locator),
        &device,
        sizeof(device),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(device))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Device = device;

    return status;
}

/**
 * Reads registers of a memory window of the PCI function at a location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Window KPH_HW_WINDOW_MCHBAR or KPH_HW_WINDOW_BAR0.
 * \param Items The reads: offset in the window and width (1, 2, 4 or 8).
 * \param Count The number of reads.
 * \param Values Receives a status and a value per read, in the order of the
 * reads.
 * \return Successful or errant status.
 */
NTSTATUS KphHwPciMmioRead(
    _In_ ULONG Locator,
    _In_ ULONG Window,
    _In_reads_(Count) PCKPH_HW_WINDOW_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE64 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG itemsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE64 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_WINDOW_ITEM), &itemsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(itemsLength, sizeof(ULONG) * 2, &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE64), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Locator;
    input[1] = Window;
    RtlCopyMemory(&input[2], Items, itemsLength);

    values = KphpHwAllocate(outputLength);

    status = KphpHwScriptCall(
        &KphpHwPciMmioScript,
        &routine,
        input,
        inputLength,
        values,
        outputLength,
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != outputLength)
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        RtlCopyMemory(Values, values, outputLength);

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Identifies the PCI function at a location whose configuration space may be
 * read.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Device Receives the vendor and device IDs and the number of ranges
 * that may be read.
 * \return Successful or errant status.
 */
NTSTATUS KphHwPciConfigIdentify(
    _In_ ULONG Locator,
    _Out_ PKPH_HW_PCI_CONFIG Device
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_PCI_CONFIG device;
    ULONG returnLength;

    memset(Device, 0, sizeof(KPH_HW_PCI_CONFIG));

    status = KphpHwScriptCall(
        &KphpHwPciConfigScript,
        &routine,
        &Locator,
        sizeof(Locator),
        &device,
        sizeof(device),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(device))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Device = device;

    return status;
}

/**
 * Reads registers of the configuration space of the PCI function at a
 * location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Items The reads: offset in configuration space and width (1, 2 or 4).
 * \param Count The number of reads.
 * \param Values Receives a status and a value per read, in the order of the
 * reads.
 * \return Successful or errant status.
 */
NTSTATUS KphHwPciConfigRead(
    _In_ ULONG Locator,
    _In_reads_(Count) PCKPH_HW_WINDOW_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG itemsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE32 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_WINDOW_ITEM), &itemsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(itemsLength, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE32), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Locator;
    RtlCopyMemory(&input[1], Items, itemsLength);

    values = KphpHwAllocate(outputLength);

    status = KphpHwScriptCall(
        &KphpHwPciConfigScript,
        &routine,
        input,
        inputLength,
        values,
        outputLength,
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != outputLength)
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        RtlCopyMemory(Values, values, outputLength);

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Reads a range of the configuration space of the PCI function at a location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Offset The offset of the range in configuration space.
 * \param Buffer Receives the range.
 * \param Length The length of the range and of Buffer.
 * \return Successful or errant status.
 */
NTSTATUS KphHwPciConfigReadBlock(
    _In_ ULONG Locator,
    _In_ ULONG Offset,
    _Out_writes_bytes_(Length) PVOID Buffer,
    _In_ ULONG Length
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read_block");
    NTSTATUS status;
    ULONG input[3];
    ULONG returnLength;
    PVOID output;

    input[0] = Locator;
    input[1] = Offset;
    input[2] = Length;

    output = KphpHwAllocate(Length);

    status = KphpHwScriptCall(
        &KphpHwPciConfigScript,
        &routine,
        input,
        sizeof(input),
        output,
        Length,
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != Length)
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        RtlCopyMemory(Buffer, output, Length);

    PhFree(output);

    return status;
}

/**
 * Identifies the memory map of the Chrome EC embedded controller of the board.
 *
 * \param Identity Receives the map's signature and the version and flag bytes
 * after it.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwCrosEcIdentify(
    _Out_ PKPH_HW_CROSEC_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_CROSEC_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_CROSEC_IDENTITY));

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwCrosEcScript,
        &routine,
        NULL,
        0,
        &identity,
        sizeof(identity),
        &returnLength
        );

    KphpHwReleaseEc();

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(identity))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Reads bytes of the memory map of the Chrome EC embedded controller of the
 * board.
 *
 * \param Offsets The offsets in the map to read.
 * \param Count The number of offsets.
 * \param Values Receives a status and a byte per offset, in the order of the
 * offsets.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwCrosEcRead(
    _In_reads_(Count) PCULONG Offsets,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE32 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE32), &outputLength)))
        return status;

    input = KphpHwAllocate(inputLength);
    RtlCopyMemory(input, Offsets, inputLength);

    values = KphpHwAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireEc()))
    {
        status = KphpHwScriptCall(
            &KphpHwCrosEcScript,
            &routine,
            input,
            inputLength,
            values,
            outputLength,
            &returnLength
            );

        KphpHwReleaseEc();

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Values, values, outputLength);
    }

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Identifies an ACPI embedded controller.
 *
 * \param Ordinal The controller, an ordinal of the PNP0C09 devices.
 * \param Identity Receives its data and command ports and KPH_HW_EC_* flags.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwEcIdentify(
    _In_ ULONG Ordinal,
    _Out_ PKPH_HW_EC_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_EC_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_EC_IDENTITY));

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwEcScript,
        &routine,
        &Ordinal,
        sizeof(Ordinal),
        &identity,
        sizeof(identity),
        &returnLength
        );

    KphpHwReleaseEc();

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(identity))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Lists the sensors of the board's embedded controller.
 *
 * \param Sensors Receives the sensors.
 * \param Capacity The number of elements in Sensors.
 * \param Count Receives the number of sensors.
 * \return Successful or errant status; STATUS_NOT_FOUND on a board the script
 * has no row for; STATUS_BUFFER_TOO_SMALL when the board has more sensors than
 * Capacity; STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwEcSensors(
    _Out_writes_to_(Capacity, *Count) PKPH_HW_EC_SENSOR Sensors,
    _In_ ULONG Capacity,
    _Out_ PULONG Count
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("sensors");
    NTSTATUS status;
    UCHAR output[0x1000];
    ULONG returnLength;
    ULONG count = 0;

    *Count = 0;

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwEcScript,
        &routine,
        NULL,
        0,
        output,
        sizeof(output),
        &returnLength
        );

    KphpHwReleaseEc();

    if (!NT_SUCCESS(status))
        return status;

    for (ULONG at = 0; at < returnLength; count++)
    {
        if (returnLength - at < 8 || returnLength - at - 8 < output[at + 7] || output[at + 7] >= KPH_HW_EC_LABEL_LENGTH)
            return STATUS_INFO_LENGTH_MISMATCH;

        at += 8 + output[at + 7];
    }

    if (count > Capacity)
        return STATUS_BUFFER_TOO_SMALL;

    for (ULONG i = 0, at = 0; i < count; i++)
    {
        Sensors[i].Kind = output[at];
        Sensors[i].Size = output[at + 1];
        Sensors[i].Bank = output[at + 2];
        Sensors[i].Register = output[at + 3];
        Sensors[i].Form = output[at + 4];
        Sensors[i].Place = output[at + 5];
        Sensors[i].Selector = output[at + 6];
        RtlZeroMemory(Sensors[i].Label, sizeof(Sensors[i].Label));
        RtlCopyMemory(Sensors[i].Label, &output[at + 8], output[at + 7]);
        at += 8 + output[at + 7];
    }

    *Count = count;

    return status;
}

/**
 * Clears what the board's embedded controller was set to while its sensors
 * were listed; the end of a sensor session.
 *
 * \return Successful or errant status; STATUS_NOT_FOUND on a board the script
 * has no row for; STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwEcFinish(
    VOID
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("finish");
    NTSTATUS status;
    ULONG returnLength;

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwEcScript,
        &routine,
        NULL,
        0,
        NULL,
        0,
        &returnLength
        );

    KphpHwReleaseEc();

    return status;
}

/**
 * Lists the fans and temperature sensors of an Alienware or Dell G machine
 * through its firmware's WMI method.
 *
 * \param Identity Receives the counts and the ids.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a machine the
 * script does not list; STATUS_NOT_FOUND when no device lists the method;
 * STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwAlienwareIdentify(
    _Out_ PKPH_HW_ALIENWARE_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    UCHAR output[2 + 2 * KPH_HW_ALIENWARE_RESOURCES];
    KPH_HW_ALIENWARE_IDENTITY identity;
    ULONG returnLength = 0;

    memset(Identity, 0, sizeof(KPH_HW_ALIENWARE_IDENTITY));

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusEc, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwAlienwareScript,
        &routine,
        NULL,
        0,
        output,
        sizeof(output),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusEc);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength < 2 ||
        output[0] > KPH_HW_ALIENWARE_RESOURCES ||
        output[1] > KPH_HW_ALIENWARE_RESOURCES ||
        returnLength != 2UL + output[0] + output[1])
    {
        return STATUS_INFO_LENGTH_MISMATCH;
    }

    memset(&identity, 0, sizeof(identity));
    identity.FanCount = output[0];
    identity.TemperatureCount = output[1];
    memcpy(identity.Fans, output + 2, output[0]);
    memcpy(identity.Temperatures, output + 2 + output[0], output[1]);
    *Identity = identity;

    return status;
}

/**
 * Reads temperatures and fan speeds of an Alienware or Dell G machine through
 * its firmware's WMI method.
 *
 * \param Sensors Each sensor's kind and id.
 * \param Count The number of sensors.
 * \param Values Receives a status and the value (degrees C or RPM) per sensor.
 * \return Successful or errant status; STATUS_RETRY when another tool holds the
 * bus.
 */
NTSTATUS KphHwAlienwareRead(
    _In_reads_(Count) PCKPH_HW_ALIENWARE_SENSOR Sensors,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_VALUE32 values[2 * KPH_HW_ALIENWARE_RESOURCES];
    ULONG returnLength = 0;

    if (Count == 0 || Count > RTL_NUMBER_OF(values))
        return STATUS_INVALID_PARAMETER;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusEc, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwAlienwareScript,
        &routine,
        (PVOID)Sensors,
        Count * sizeof(KPH_HW_ALIENWARE_SENSOR),
        values,
        Count * sizeof(KPH_HW_VALUE32),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusEc);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != Count * sizeof(KPH_HW_VALUE32))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Values, values, Count * sizeof(KPH_HW_VALUE32));

    return status;
}

/**
 * Lists the numeric sensors of an HP machine's firmware data block that are a
 * temperature, voltage, current or fan.
 *
 * \param Sensors Receives each sensor's kind, instance and name.
 * \param Capacity The number of elements in Sensors.
 * \param Count Receives the number of sensors.
 * \return Successful or errant status; STATUS_NOT_FOUND when no device lists
 * the block; STATUS_NOT_SUPPORTED when it has none of those sensors.
 */
NTSTATUS KphHwHpIdentify(
    _Out_writes_to_(Capacity, *Count) PKPH_HW_HP_SENSOR Sensors,
    _In_ ULONG Capacity,
    _Out_ PULONG Count
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_HP_SENSOR sensors[KPH_HW_HP_SENSORS];
    ULONG returnLength = 0;
    ULONG count;

    *Count = 0;

    status = KphpHwScriptCall(
        &KphpHwHpScript,
        &routine,
        NULL,
        0,
        sensors,
        sizeof(sensors),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength % sizeof(KPH_HW_HP_SENSOR) != 0)
        return STATUS_INFO_LENGTH_MISMATCH;

    count = returnLength / sizeof(KPH_HW_HP_SENSOR);

    for (ULONG i = 0; i < count; i++)
    {
        if (!memchr(sensors[i].Name, 0, sizeof(sensors[i].Name)))
            return STATUS_INFO_LENGTH_MISMATCH;
    }

    if (count > Capacity)
        return STATUS_BUFFER_TOO_SMALL;

    memcpy(Sensors, sensors, count * sizeof(KPH_HW_HP_SENSOR));
    *Count = count;

    return status;
}

/**
 * Reads numeric sensors of an HP machine's firmware data block.
 *
 * \param Items Each sensor's kind and instance.
 * \param Count The number of sensors.
 * \param Values Receives a status and the signed value per sensor in its kind's
 * unit.
 * \return Successful or errant status.
 */
NTSTATUS KphHwHpRead(
    _In_reads_(Count) PCKPH_HW_HP_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_VALUE32 values[KPH_HW_HP_SENSORS];
    ULONG returnLength = 0;

    if (Count == 0 || Count > RTL_NUMBER_OF(values))
        return STATUS_INVALID_PARAMETER;

    status = KphpHwScriptCall(
        &KphpHwHpScript,
        &routine,
        (PVOID)Items,
        Count * sizeof(KPH_HW_HP_ITEM),
        values,
        Count * sizeof(KPH_HW_VALUE32),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != Count * sizeof(KPH_HW_VALUE32))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Values, values, Count * sizeof(KPH_HW_VALUE32));

    return status;
}

/**
 * Reads the die temperature of AMD Promontory 21 chipsets through their USB
 * controllers.
 *
 * \param Locators Each controller's location: (segment << 16) | (bus << 8) |
 * (device << 3) | function.
 * \param Count The number of controllers.
 * \param Values Receives a status and the raw byte per controller; 0 is no
 * reading.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwProm21Read(
    _In_reads_(Count) PCULONG Locators,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_VALUE32 values[KPH_HW_PROM21_DIES];
    ULONG returnLength = 0;

    if (Count == 0 || Count > RTL_NUMBER_OF(values))
        return STATUS_INVALID_PARAMETER;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwProm21Script,
        &routine,
        (PVOID)Locators,
        Count * sizeof(ULONG),
        values,
        Count * sizeof(KPH_HW_VALUE32),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != Count * sizeof(KPH_HW_VALUE32))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Values, values, Count * sizeof(KPH_HW_VALUE32));

    return status;
}

/**
 * Calls a script routine that fills a record per device.
 *
 * \param Script The script.
 * \param Routine The routine.
 * \param Bus The bus to hold, or KphHwBusMaximum for none.
 * \param Devices Receives a record per device.
 * \param Count Receives the number of records.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
static NTSTATUS KphpHwHidCall(
    _In_ PKPH_HW_SCRIPT Script,
    _In_ PCANSI_STRING Routine,
    _In_ KPH_HW_BUS Bus,
    _Out_writes_to_(KPH_HW_HID_DEVICES, *Count) PKPH_HW_HID_DEVICE Devices,
    _Out_ PULONG Count
    )
{
    NTSTATUS status;
    PKPH_HW_HID_DEVICE devices;
    ULONG returnLength = 0;

    *Count = 0;

    devices = PhAllocate(KPH_HW_HID_DEVICES * sizeof(KPH_HW_HID_DEVICE));

    if (Bus == KphHwBusMaximum || NT_SUCCESS(status = KphpHwAcquireBus(Bus, KPH_HW_BUS_TIMEOUT)))
    {
        status = KphpHwScriptCall(
            Script,
            Routine,
            NULL,
            0,
            devices,
            KPH_HW_HID_DEVICES * sizeof(KPH_HW_HID_DEVICE),
            &returnLength
            );

        if (Bus != KphHwBusMaximum)
            KphpHwReleaseBus(Bus);

        if (NT_SUCCESS(status) && returnLength % sizeof(KPH_HW_HID_DEVICE))
            status = STATUS_INFO_LENGTH_MISMATCH;
    }

    if (NT_SUCCESS(status))
    {
        memcpy(Devices, devices, returnLength);
        *Count = returnLength / sizeof(KPH_HW_HID_DEVICE);
    }

    PhFree(devices);

    return status;
}

/**
 * Reads the coolers that push their status as HID input reports; each waits
 * for its next report.
 *
 * \param Devices Receives a record per device.
 * \param Count Receives the number of records.
 * \return Successful or errant status.
 */
NTSTATUS KphHwHidRead(
    _Out_writes_to_(KPH_HW_HID_DEVICES, *Count) PKPH_HW_HID_DEVICE Devices,
    _Out_ PULONG Count
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");

    *Count = 0;

    return KphpHwHidCall(&KphpHwHidScript, &routine, KphHwBusMaximum, Devices, Count);
}

/**
 * Reads the fan controllers and power supplies that answer HID requests.
 *
 * \param Devices Receives a record per device.
 * \param Count Receives the number of records.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the devices.
 */
NTSTATUS KphHwCorsairRead(
    _Out_writes_to_(KPH_HW_HID_DEVICES, *Count) PKPH_HW_HID_DEVICE Devices,
    _Out_ PULONG Count
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("corsair");

    *Count = 0;

    return KphpHwHidCall(&KphpHwHidScript, &routine, KphHwBusCorsair, Devices, Count);
}

/**
 * Reads the power supplies behind their USB serial dongle.
 *
 * \param Devices Receives a record per supply.
 * \param Count Receives the number of records.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the supplies.
 */
NTSTATUS KphHwAxiRead(
    _Out_writes_to_(KPH_HW_HID_DEVICES, *Count) PKPH_HW_HID_DEVICE Devices,
    _Out_ PULONG Count
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");

    *Count = 0;

    return KphpHwHidCall(&KphpHwAxiScript, &routine, KphHwBusCorsair, Devices, Count);
}

/**
 * Reads the SMART data of the drives behind USB bridges.
 *
 * \param Disks Receives a record per disk of the USB storage drivers.
 * \param Count Receives the number of records.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bridges.
 */
NTSTATUS KphHwUsbDiskRead(
    _Out_writes_to_(KPH_HW_USB_DISKS, *Count) PKPH_HW_USB_DISK Disks,
    _Out_ PULONG Count
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    PKPH_HW_USB_DISK disks;
    ULONG returnLength = 0;

    *Count = 0;

    disks = PhAllocate(KPH_HW_USB_DISKS * sizeof(KPH_HW_USB_DISK));

    if (NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusJMicronSmart, KPH_HW_BUS_TIMEOUT)))
    {
        status = KphpHwScriptCall(
            &KphpHwUsbDiskScript,
            &routine,
            NULL,
            0,
            disks,
            KPH_HW_USB_DISKS * sizeof(KPH_HW_USB_DISK),
            &returnLength
            );

        KphpHwReleaseBus(KphHwBusJMicronSmart);

        if (NT_SUCCESS(status) && returnLength % sizeof(KPH_HW_USB_DISK))
            status = STATUS_INFO_LENGTH_MISMATCH;
    }

    if (NT_SUCCESS(status))
    {
        memcpy(Disks, disks, returnLength);
        *Count = returnLength / sizeof(KPH_HW_USB_DISK);
    }

    PhFree(disks);

    return status;
}

/**
 * Reads the temperature of AQtion network controllers through their firmware.
 *
 * \param Locators Each controller's location: (segment << 16) | (bus << 8) |
 * (device << 3) | function.
 * \param Count The number of controllers.
 * \param Values Receives a status and the temperature in millidegrees C (signed)
 * per controller and sensor: entry i * KPH_HW_AQTION_SENSORS the PHY, the next
 * the MAC.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwAqtionRead(
    _In_reads_(Count) PCULONG Locators,
    _In_ ULONG Count,
    _Out_writes_(Count * KPH_HW_AQTION_SENSORS) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_VALUE32 values[KPH_HW_AQTION_CONTROLLERS * KPH_HW_AQTION_SENSORS];
    ULONG returnLength = 0;

    if (Count == 0 || Count > KPH_HW_AQTION_CONTROLLERS)
        return STATUS_INVALID_PARAMETER;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwAqtionScript,
        &routine,
        (PVOID)Locators,
        Count * sizeof(ULONG),
        values,
        Count * KPH_HW_AQTION_SENSORS * sizeof(KPH_HW_VALUE32),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != Count * KPH_HW_AQTION_SENSORS * sizeof(KPH_HW_VALUE32))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Values, values, Count * KPH_HW_AQTION_SENSORS * sizeof(KPH_HW_VALUE32));

    return status;
}

/**
 * Reads the six temperatures of a Gigabyte board through its firmware's WMI
 * method.
 *
 * \param Values Receives a status and the method's integer per sensor; its
 * low byte is signed degrees C, 0 a sensor that is not there.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a board that is
 * not Gigabyte's; STATUS_NOT_FOUND when no device lists the method.
 */
NTSTATUS KphHwGigabyteRead(
    _Out_writes_(KPH_HW_GIGABYTE_SENSORS) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_VALUE32 values[KPH_HW_GIGABYTE_SENSORS];
    ULONG returnLength = 0;

    status = KphpHwScriptCall(
        &KphpHwGigabyteScript,
        &routine,
        NULL,
        0,
        values,
        sizeof(values),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(values))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Values, values, sizeof(values));

    return status;
}

/**
 * Reads registers of an ACPI embedded controller.
 *
 * \param Ordinal The controller, an ordinal of the PNP0C09 devices.
 * \param Registers The bank and register of each byte to read.
 * \param Count The number of registers.
 * \param Values Receives a status and a byte per register, in their order.
 * \return Successful or errant status; STATUS_DEVICE_BUSY when the controller
 * holds a byte of another transaction; STATUS_RETRY when another tool holds the
 * bus.
 */
NTSTATUS KphHwEcRead(
    _In_ ULONG Ordinal,
    _In_reads_(Count) PCKPH_HW_EC_REGISTER Registers,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PUCHAR input;
    PKPH_HW_VALUE32 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_EC_REGISTER), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(inputLength, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE32), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    RtlCopyMemory(input, &Ordinal, sizeof(ULONG));
    RtlCopyMemory(input + sizeof(ULONG), Registers, inputLength - sizeof(ULONG));

    values = KphpHwAllocate(outputLength);

    if (NT_SUCCESS(status = KphpHwAcquireEc()))
    {
        status = KphpHwScriptCall(
            &KphpHwEcScript,
            &routine,
            input,
            inputLength,
            values,
            outputLength,
            &returnLength
            );

        KphpHwReleaseEc();

        if (NT_SUCCESS(status) && returnLength != outputLength)
            status = STATUS_INFO_LENGTH_MISMATCH;

        if (NT_SUCCESS(status))
            RtlCopyMemory(Values, values, outputLength);
    }

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Reads the fan speed of a GPD handheld from its embedded controller.
 *
 * \param Rpm Receives the speed in RPM.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a machine the
 * script does not list; STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwGpdReadFan(
    _Out_ PULONG Rpm
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG rpm;
    ULONG returnLength;

    *Rpm = 0;

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwGpdScript,
        &routine,
        NULL,
        0,
        &rpm,
        sizeof(rpm),
        &returnLength
        );

    KphpHwReleaseEc();

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(rpm))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Rpm = rpm;

    return status;
}

/**
 * Reads the temperatures and fan speeds of a Lenovo ThinkStation from its
 * embedded controller.
 *
 * \param Buffer Receives the model number (4 bytes), each of the model's
 * temperatures in degrees C (4 bytes, signed; -1 for none) and each of its fan
 * speeds in RPM (4 bytes).
 * \param Length The size of Buffer.
 * \param ReturnLength Receives the number of bytes written.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a machine the
 * script does not list; STATUS_DEVICE_BUSY when another agent holds the
 * controller's window; STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwLenovoWsRead(
    _Out_writes_bytes_to_(Length, *ReturnLength) PVOID Buffer,
    _In_ ULONG Length,
    _Out_ PULONG ReturnLength
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG returnLength = 0;

    *ReturnLength = 0;

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwLenovoWsScript,
        &routine,
        NULL,
        0,
        Buffer,
        Length,
        &returnLength
        );

    KphpHwReleaseEc();

    if (NT_SUCCESS(status))
        *ReturnLength = returnLength;

    return status;
}

/**
 * Reads the temperatures and fan speeds of a Lenovo ThinkStation from the
 * sensor window its embedded controller publishes in shared memory.
 *
 * \param Buffer Receives the model number (4 bytes), five temperatures in
 * degrees C (4 bytes each, signed; -1 for none) and ten fan speeds in RPM (4
 * bytes each, -1 for none).
 * \param Length The size of Buffer.
 * \param ReturnLength Receives the number of bytes written.
 * \return Successful or errant status; STATUS_NOT_FOUND on a machine the
 * script does not list or without a plausible window; STATUS_DEVICE_BUSY when
 * the firmware reads the window; STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwLenovoShmRead(
    _Out_writes_bytes_to_(Length, *ReturnLength) PVOID Buffer,
    _In_ ULONG Length,
    _Out_ PULONG ReturnLength
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG returnLength = 0;

    *ReturnLength = 0;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIsa, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwLenovoShmScript,
        &routine,
        NULL,
        0,
        Buffer,
        Length,
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIsa);

    if (NT_SUCCESS(status))
        *ReturnLength = returnLength;

    return status;
}

/**
 * Identifies the fans and temperature sensors of a Dell machine through its
 * firmware's SMM interface.
 *
 * \param Identity Receives the fan speed multiplier, each fan's type, each
 * sensor's type (FFh for none) and whether the AC adapter's rating can be read.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a machine the
 * script does not list; STATUS_IO_TIMEOUT once a command was too slow.
 */
NTSTATUS KphHwDellIdentify(
    _Out_ PKPH_HW_DELL_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_DELL_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_DELL_IDENTITY));

    status = KphpHwScriptCall(
        &KphpHwDellScript,
        &routine,
        NULL,
        0,
        &identity,
        sizeof(identity),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(identity))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Identity = identity;

    return status;
}

/**
 * Reads fans and temperature sensors of a Dell machine through its firmware's
 * SMM interface.
 *
 * \param FanMask The fans to read, a bit each.
 * \param TempMask The temperature sensors to read, a bit each.
 * \param Adapter Whether to read the AC adapter's rating.
 * \param Values Receives each fan's speed before the multiplier, then each
 * sensor's degrees C, then the adapter's rating in watts; -1 for one not read or
 * without a reading.
 * \return Successful or errant status; STATUS_IO_TIMEOUT once a command was too
 * slow.
 */
NTSTATUS KphHwDellRead(
    _In_ ULONG FanMask,
    _In_ ULONG TempMask,
    _In_ BOOLEAN Adapter,
    _Out_writes_(KPH_HW_DELL_VALUES) PLONG Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG input[3];
    LONG values[KPH_HW_DELL_VALUES];
    ULONG returnLength;

    input[0] = FanMask;
    input[1] = TempMask;
    input[2] = Adapter;

    status = KphpHwScriptCall(
        &KphpHwDellScript,
        &routine,
        input,
        sizeof(input),
        values,
        sizeof(values),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(values))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Values, values, sizeof(values));

    return status;
}

/**
 * Identifies the hardware monitor sensors of an ASUS board through its
 * firmware's WMI method.
 *
 * \param Identity Receives the interface version, the sensor count and each
 * sensor's name and enums.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a board the
 * script does not list or an interface version below 2; STATUS_RETRY when
 * another tool holds the bus.
 */
NTSTATUS KphHwAsusWmiIdentify(
    _Out_ PKPH_HW_ASUSWMI_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_ASUSWMI_IDENTITY identity;
    ULONG returnLength = 0;

    memset(Identity, 0, sizeof(KPH_HW_ASUSWMI_IDENTITY));

    memset(&identity, 0, sizeof(KPH_HW_ASUSWMI_IDENTITY));

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwAsusWmiScript,
        &routine,
        NULL,
        0,
        &identity,
        sizeof(KPH_HW_ASUSWMI_IDENTITY),
        &returnLength
        );

    KphpHwReleaseEc();

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength < RTL_SIZEOF_THROUGH_FIELD(KPH_HW_ASUSWMI_IDENTITY, Count) ||
        identity.Count > KPH_HW_ASUSWMI_SENSORS ||
        returnLength != UFIELD_OFFSET(KPH_HW_ASUSWMI_IDENTITY, Sensors[identity.Count]))
    {
        return STATUS_INFO_LENGTH_MISMATCH;
    }

    *Identity = identity;

    return status;
}

/**
 * Reads the hardware monitor sensors of an ASUS board through its firmware's
 * WMI method.
 *
 * \param Sources Each sensor's source (1 Super I/O, 2 embedded controller),
 * sensor 0 first.
 * \param Count The number of sensors.
 * \param Values Receives a status and the raw value per sensor.
 * \return Successful or errant status; STATUS_RETRY when another tool holds the
 * bus.
 */
NTSTATUS KphHwAsusWmiRead(
    _In_reads_(Count) PCUCHAR Sources,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE32 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_VALUE32 values[KPH_HW_ASUSWMI_SENSORS];
    ULONG returnLength = 0;

    if (Count == 0 || Count > KPH_HW_ASUSWMI_SENSORS)
        return STATUS_INVALID_PARAMETER;

    if (!NT_SUCCESS(status = KphpHwAcquireEc()))
        return status;

    status = KphpHwScriptCall(
        &KphpHwAsusWmiScript,
        &routine,
        (PVOID)Sources,
        Count,
        values,
        Count * sizeof(KPH_HW_VALUE32),
        &returnLength
        );

    KphpHwReleaseEc();

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != Count * sizeof(KPH_HW_VALUE32))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Values, values, Count * sizeof(KPH_HW_VALUE32));

    return status;
}

/**
 * Reads the Intel overclocking mailbox: a record for each exchange, in the order sent.
 *
 * \param Replies Receives the records (command, plane, point, status, completion code, data) into an array of
 * KPH_HW_OC_MAX_REPLIES; only the first Count are valid.
 * \param Count Receives the number of records; 0 on failure.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a processor the script does not list,
 * STATUS_RETRY when another tool holds the mailbox.
 */
NTSTATUS KphHwOcMailboxRead(
    _Out_writes_to_(KPH_HW_OC_MAX_REPLIES, *Count) PKPH_HW_OC_REPLY Replies,
    _Out_ PULONG Count
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG returnLength = 0;

    *Count = 0;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIntelOcMailbox, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwOcMailboxScript,
        &routine,
        NULL,
        0,
        Replies,
        KPH_HW_OC_MAX_REPLIES * sizeof(KPH_HW_OC_REPLY),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIntelOcMailbox);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength % sizeof(KPH_HW_OC_REPLY))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Count = returnLength / sizeof(KPH_HW_OC_REPLY);

    return status;
}

/**
 * Reads the favoured core ratio of processors through the Intel overclocking mailbox: one exchange on each
 * processor, in the order given.
 *
 * \param Processors The processors, by group and number.
 * \param Count The number of processors, 1 to KPH_HW_OC_FAVORED_PROCESSORS.
 * \param Replies Receives a record (command, plane, point, status, completion code, data) for each processor
 * exchanged, in order; only the first Returned are valid.
 * \param Returned Receives the number of records; 0 on failure. Fewer than Count when an exchange ended
 * without a reply.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a processor the script does not list,
 * STATUS_RETRY when another tool holds the mailbox.
 */
NTSTATUS KphHwOcMailboxFavoredRead(
    _In_reads_(Count) PKPH_HW_OC_PROCESSOR Processors,
    _In_ ULONG Count,
    _Out_writes_to_(Count, *Returned) PKPH_HW_OC_REPLY Replies,
    _Out_ PULONG Returned
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("favored");
    NTSTATUS status;
    ULONG returnLength = 0;

    *Returned = 0;

    if (Count == 0 || Count > KPH_HW_OC_FAVORED_PROCESSORS)
        return STATUS_INVALID_PARAMETER;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIntelOcMailbox, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwOcMailboxScript,
        &routine,
        Processors,
        Count * sizeof(KPH_HW_OC_PROCESSOR),
        Replies,
        Count * sizeof(KPH_HW_OC_REPLY),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIntelOcMailbox);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength % sizeof(KPH_HW_OC_REPLY))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Returned = returnLength / sizeof(KPH_HW_OC_REPLY);

    return status;
}

/**
 * Reads replies of the Intel PCU mailbox, one command per bit of a mask.
 *
 * \param Mask The commands, a bit per KPH_HW_PCU_COMMAND.
 * \param Replies Receives per command a status, the completion code and the data. A command not asked, or
 * every command when the call fails, is STATUS_NOT_SUPPORTED.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a processor the script does not list,
 * STATUS_RETRY when another tool holds the mailbox.
 */
NTSTATUS KphHwPcuMailboxRead(
    _In_ ULONG Mask,
    _Out_writes_(MaxKphHwPcuCommand) PKPH_HW_PCU_REPLY Replies
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_PCU_REPLY replies[MaxKphHwPcuCommand];
    ULONG count = 0;
    ULONG returnLength = 0;

    memset(Replies, 0, sizeof(KPH_HW_PCU_REPLY) * MaxKphHwPcuCommand);

    for (ULONG i = 0; i < MaxKphHwPcuCommand; i++)
    {
        Replies[i].Status = STATUS_NOT_SUPPORTED;

        if (Mask & (1 << i))
            count++;
    }

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIntelOsMailbox, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwPcuScript,
        &routine,
        &Mask,
        sizeof(Mask),
        replies,
        sizeof(replies),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIntelOsMailbox);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != count * sizeof(KPH_HW_PCU_REPLY))
        return STATUS_INFO_LENGTH_MISMATCH;

    for (ULONG i = 0, j = 0; i < MaxKphHwPcuCommand; i++)
    {
        if (Mask & (1 << i))
            Replies[i] = replies[j++];
    }

    return status;
}

/**
 * Reads registers of the SVID regulator at address 0 through the Intel PCU
 * mailbox. The script holds the list of registers it permits.
 *
 * \param Registers The registers, in the order the replies are wanted.
 * \param Count The number of registers, at most KPH_HW_PCU_SVID_REGISTERS.
 * \param Replies Receives per register a status, the completion code and the
 * reply. Every reply is STATUS_NOT_SUPPORTED when the call fails.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a processor the
 * script does not list, STATUS_RETRY when another tool holds the mailbox.
 */
NTSTATUS KphHwPcuSvidRead(
    _In_reads_(Count) PCUCHAR Registers,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_PCU_REPLY Replies
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("svid");
    NTSTATUS status;
    KPH_HW_PCU_REPLY replies[KPH_HW_PCU_SVID_REGISTERS];
    ULONG returnLength = 0;

    memset(Replies, 0, sizeof(KPH_HW_PCU_REPLY) * Count);

    for (ULONG i = 0; i < Count; i++)
        Replies[i].Status = STATUS_NOT_SUPPORTED;

    if (Count == 0 || Count > RTL_NUMBER_OF(replies))
        return STATUS_INVALID_PARAMETER;

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIntelOsMailbox, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwPcuScript,
        &routine,
        (PVOID)Registers,
        Count,
        replies,
        Count * sizeof(KPH_HW_PCU_REPLY),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIntelOsMailbox);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != Count * sizeof(KPH_HW_PCU_REPLY))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Replies, replies, Count * sizeof(KPH_HW_PCU_REPLY));

    return status;
}

/**
 * Reads registers of SVID regulators of a server processor's package through
 * the mailbox of the package's power control unit, in one call. The script
 * holds the models, their addresses and the registers it permits.
 *
 * \param Group The processor group of a processor of the package.
 * \param Number The number of that processor in its group.
 * \param Requests Per regulator, each given once: a byte its address, a byte
 * the number of its registers, at most KPH_HW_PCU_SVID_REGISTERS, then the
 * registers, in the order the replies are wanted.
 * \param Length The length of the requests, at most that of
 * KPH_HW_PCU_SVID_REGULATORS regulators.
 * \param Count The number of registers of all the requests.
 * \param Replies Receives per register a status, the completion code and the
 * reply. Every reply is STATUS_NOT_SUPPORTED when the call fails.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED on a processor or
 * an address the script does not list, STATUS_RETRY when another tool holds
 * the mailbox.
 */
NTSTATUS KphHwPcuServerSvidRead(
    _In_ USHORT Group,
    _In_ USHORT Number,
    _In_reads_bytes_(Length) PCUCHAR Requests,
    _In_ ULONG Length,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_PCU_REPLY Replies
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("server");
    NTSTATUS status;
    UCHAR input[sizeof(USHORT) * 2 + KPH_HW_PCU_SVID_REGULATORS * (sizeof(UCHAR) * 2 + KPH_HW_PCU_SVID_REGISTERS)];
    KPH_HW_PCU_REPLY replies[KPH_HW_PCU_SVID_REGULATORS * KPH_HW_PCU_SVID_REGISTERS];
    ULONG returnLength = 0;

    memset(Replies, 0, sizeof(KPH_HW_PCU_REPLY) * Count);

    for (ULONG i = 0; i < Count; i++)
        Replies[i].Status = STATUS_NOT_SUPPORTED;

    if (Count == 0 || Count > RTL_NUMBER_OF(replies) || Length > sizeof(input) - sizeof(USHORT) * 2)
        return STATUS_INVALID_PARAMETER;

    memcpy(input, &Group, sizeof(USHORT));
    memcpy(input + sizeof(USHORT), &Number, sizeof(USHORT));
    memcpy(input + sizeof(USHORT) * 2, Requests, Length);

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIntelOsMailbox, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwPcuScript,
        &routine,
        input,
        sizeof(USHORT) * 2 + Length,
        replies,
        Count * sizeof(KPH_HW_PCU_REPLY),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIntelOsMailbox);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != Count * sizeof(KPH_HW_PCU_REPLY))
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(Replies, replies, Count * sizeof(KPH_HW_PCU_REPLY));

    return status;
}


/**
 * Identifies the PCI function at a location whose Intel telemetry regions may
 * be read.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Device Receives the vendor and device IDs and the number of
 * operations of the function.
 * \return Successful or errant status.
 */
NTSTATUS KphHwVsecIdentify(
    _In_ ULONG Locator,
    _Out_ PKPH_HW_VSEC Device
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_VSEC device;
    ULONG returnLength;

    memset(Device, 0, sizeof(KPH_HW_VSEC));

    status = KphpHwScriptCall(
        &KphpHwVsecScript,
        &routine,
        &Locator,
        sizeof(Locator),
        &device,
        sizeof(device),
        &returnLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(device))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Device = device;

    return status;
}

/**
 * Lists the Intel telemetry regions of every operation of the PCI function at
 * a location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Regions Receives an operation, discovery kind, index, ID, size and
 * position per region.
 * \param Count The number of entries Regions holds.
 * \param ReturnCount Receives the number of regions, also when Regions is too
 * small.
 * \return Successful or errant status; STATUS_BUFFER_TOO_SMALL when Regions
 * does not hold every region.
 */
NTSTATUS KphHwVsecRegions(
    _In_ ULONG Locator,
    _Out_writes_to_opt_(Count, *ReturnCount) PKPH_HW_VSEC_REGION Regions,
    _In_ ULONG Count,
    _Out_ PULONG ReturnCount
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("regions");
    NTSTATUS status;
    ULONG outputLength;
    ULONG returnLength;
    PKPH_HW_VSEC_REGION regions;
    PVOID outputBuffer;

    *ReturnCount = 0;

    if (!Regions)
        Count = 0;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VSEC_REGION), &outputLength)))
        return status;

    regions = KphpHwAllocate(outputLength);
    outputBuffer = NULL;

    if (outputLength)
        outputBuffer = regions;

    status = KphpHwScriptCall(
        &KphpHwVsecScript,
        &routine,
        &Locator,
        sizeof(Locator),
        outputBuffer,
        outputLength,
        &returnLength
        );

    if ((NT_SUCCESS(status) || status == STATUS_BUFFER_TOO_SMALL) &&
        (returnLength % sizeof(KPH_HW_VSEC_REGION)) != 0)
    {
        status = STATUS_INFO_LENGTH_MISMATCH;
    }

    if (NT_SUCCESS(status) || status == STATUS_BUFFER_TOO_SMALL)
        *ReturnCount = returnLength / sizeof(KPH_HW_VSEC_REGION);

    if (NT_SUCCESS(status))
        RtlCopyMemory(Regions, regions, returnLength);

    PhFree(regions);

    return status;
}

/**
 * Reads registers of an Intel telemetry region of the PCI function at a
 * location.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Operation The operation of the region, as KphHwVsecRegions lists it.
 * \param Position The position of the region, as KphHwVsecRegions lists it.
 * \param Id The ID of the region, as KphHwVsecRegions lists it.
 * \param Items The reads: offset in the region and width (4 or 8).
 * \param Count The number of reads.
 * \param Values Receives a status and a value per read, in the order of the
 * reads.
 * \return Successful or errant status.
 */
NTSTATUS KphHwVsecRead(
    _In_ ULONG Locator,
    _In_ ULONG Operation,
    _In_ ULONG Position,
    _In_ ULONG Id,
    _In_reads_(Count) PCKPH_HW_WINDOW_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE64 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG itemsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE64 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_WINDOW_ITEM), &itemsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(itemsLength, sizeof(ULONG) * 4, &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE64), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Locator;
    input[1] = Operation;
    input[2] = Position;
    input[3] = Id;
    RtlCopyMemory(&input[4], Items, itemsLength);

    values = KphpHwAllocate(outputLength);

    status = KphpHwScriptCall(
        &KphpHwVsecScript,
        &routine,
        input,
        inputLength,
        values,
        outputLength,
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != outputLength)
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        RtlCopyMemory(Values, values, outputLength);

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Clears bits of a register of an Intel telemetry region of the PCI function
 * at a location: the register is written with those bits 0 and every other
 * bit as read. The script decides which registers and bits may be cleared.
 *
 * \param Locator The location: (segment << 16) | (bus << 8) | (device << 3) |
 * function.
 * \param Operation The operation of the region, as KphHwVsecRegions lists it.
 * \param Position The position of the region, as KphHwVsecRegions lists it.
 * \param Id The ID of the region, as KphHwVsecRegions lists it.
 * \param Offset The offset of the register in the region.
 * \param Width The width of the register in bytes.
 * \param Bits The bits to clear.
 * \param Value Receives the value read before the write.
 * \return Successful or errant status; STATUS_RETRY when another tool holds
 * the bus.
 */
NTSTATUS KphHwVsecClear(
    _In_ ULONG Locator,
    _In_ ULONG Operation,
    _In_ ULONG Position,
    _In_ ULONG Id,
    _In_ ULONG Offset,
    _In_ ULONG Width,
    _In_ ULONG64 Bits,
    _Out_ PULONG64 Value
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("clear");
    NTSTATUS status;
    ULONG input[8];
    ULONG64 value;
    ULONG returnLength;

    *Value = 0;

    input[0] = Locator;
    input[1] = Operation;
    input[2] = Position;
    input[3] = Id;
    input[4] = Offset;
    input[5] = Width;
    RtlCopyMemory(&input[6], &Bits, sizeof(ULONG64));

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusPci, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwVsecScript,
        &routine,
        input,
        sizeof(input),
        &value,
        sizeof(value),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusPci);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(value))
        return STATUS_INFO_LENGTH_MISMATCH;

    *Value = value;

    return status;
}

/**
 * Reads registers of an Intel platform window found through the ACPI low power
 * idle table.
 *
 * \param Window KPH_HW_PLATFORM_LPIT or KPH_HW_PLATFORM_PWRM.
 * \param Items The reads: offset in the window and width (1, 2, 4 or 8).
 * \param Count The number of reads.
 * \param Values Receives a status and a value per read, in the order of the
 * reads.
 * \return Successful or errant status.
 */
NTSTATUS KphHwPlatformRead(
    _In_ ULONG Window,
    _In_reads_(Count) PCKPH_HW_WINDOW_ITEM Items,
    _In_ ULONG Count,
    _Out_writes_(Count) PKPH_HW_VALUE64 Values
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG itemsLength;
    ULONG inputLength;
    ULONG outputLength;
    ULONG returnLength;
    PULONG input;
    PKPH_HW_VALUE64 values;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_WINDOW_ITEM), &itemsLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongAdd(itemsLength, sizeof(ULONG), &inputLength)))
        return status;
    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_VALUE64), &outputLength)))
        return status;

    input = PhAllocate(inputLength);
    input[0] = Window;
    RtlCopyMemory(&input[1], Items, itemsLength);

    values = KphpHwAllocate(outputLength);

    status = KphpHwScriptCall(
        &KphpHwPlatformScript,
        &routine,
        input,
        inputLength,
        values,
        outputLength,
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != outputLength)
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        RtlCopyMemory(Values, values, outputLength);

    PhFree(values);
    PhFree(input);

    return status;
}

/**
 * Lists the ACPI devices the acpi script's rows cover.
 *
 * \param Devices Receives a row, ordinal, matching ID and namespace path per
 * device.
 * \param Count The number of entries Devices holds.
 * \param ReturnCount Receives the number of devices, also when Devices is too
 * small.
 * \return Successful or errant status; STATUS_BUFFER_TOO_SMALL when Devices
 * does not hold every device.
 */
NTSTATUS KphHwAcpiIdentify(
    _Out_writes_to_opt_(Count, *ReturnCount) PKPH_HW_ACPI_DEVICE Devices,
    _In_ ULONG Count,
    _Out_ PULONG ReturnCount
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    ULONG outputLength;
    ULONG returnLength;
    PKPH_HW_ACPI_DEVICE devices;
    PVOID outputBuffer;

    *ReturnCount = 0;

    if (!Devices)
        Count = 0;

    if (!NT_SUCCESS(status = RtlULongMult(Count, sizeof(KPH_HW_ACPI_DEVICE), &outputLength)))
        return status;

    devices = KphpHwAllocate(outputLength);
    outputBuffer = NULL;

    if (outputLength)
        outputBuffer = devices;

    status = KphpHwScriptCall(
        &KphpHwAcpiScript,
        &routine,
        NULL,
        0,
        outputBuffer,
        outputLength,
        &returnLength
        );

    if ((NT_SUCCESS(status) || status == STATUS_BUFFER_TOO_SMALL) &&
        (returnLength % sizeof(KPH_HW_ACPI_DEVICE)) != 0)
    {
        status = STATUS_INFO_LENGTH_MISMATCH;
    }

    if (NT_SUCCESS(status) || status == STATUS_BUFFER_TOO_SMALL)
        *ReturnCount = returnLength / sizeof(KPH_HW_ACPI_DEVICE);

    if (NT_SUCCESS(status))
        RtlCopyMemory(Devices, devices, returnLength);

    PhFree(devices);

    return status;
}

/**
 * Evaluates ACPI methods the acpi script's rows permit.
 *
 * \param Milliseconds The time each evaluation may take.
 * \param Evals The records, built with KphHwAcpiAppendEval.
 * \param EvalsLength The length of the records.
 * \param Output Receives a status, a length and the raw output buffer per
 * record, each padded to a multiple of 8 bytes.
 * \param Length The length of Output.
 * \param ReturnLength Receives the length of the output, also when Output is
 * too small.
 * \return Successful or errant status; STATUS_BUFFER_TOO_SMALL when Output
 * does not hold every record.
 */
NTSTATUS KphHwAcpiEval(
    _In_ ULONG Milliseconds,
    _In_reads_bytes_(EvalsLength) PCVOID Evals,
    _In_ ULONG EvalsLength,
    _Out_writes_bytes_to_(Length, *ReturnLength) PVOID Output,
    _In_ ULONG Length,
    _Out_ PULONG ReturnLength
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("eval");
    NTSTATUS status;
    ULONG inputLength;
    ULONG returnLength;
    PUCHAR input;
    PVOID output;
    PVOID outputBuffer;

    *ReturnLength = 0;

    if (!NT_SUCCESS(status = RtlULongAdd(EvalsLength, sizeof(ULONG), &inputLength)))
        return status;

    input = PhAllocate(inputLength);
    RtlCopyMemory(input, &Milliseconds, sizeof(ULONG));
    RtlCopyMemory(input + sizeof(ULONG), Evals, EvalsLength);

    output = KphpHwAllocate(Length);
    outputBuffer = NULL;

    if (Length)
        outputBuffer = output;

    status = KphpHwScriptCall(
        &KphpHwAcpiScript,
        &routine,
        input,
        inputLength,
        outputBuffer,
        Length,
        &returnLength
        );

    if (NT_SUCCESS(status) || status == STATUS_BUFFER_TOO_SMALL)
        *ReturnLength = returnLength;

    if (NT_SUCCESS(status))
        RtlCopyMemory(Output, output, returnLength);

    PhFree(output);
    PhFree(input);

    return status;
}

/**
 * Identifies the Qualcomm TSENS controllers of the part: each controller's
 * version and control words and the role of each of its sensors.
 *
 * \param Identity Receives the controllers.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED when the script
 * has no row for the part.
 */
NTSTATUS KphHwTsensIdentify(
    _Out_ PKPH_HW_TSENS_IDENTITY Identity
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    KPH_HW_TSENS_IDENTITY identity;
    ULONG returnLength;

    memset(Identity, 0, sizeof(KPH_HW_TSENS_IDENTITY));

    status = KphpHwScriptCall(
        &KphpHwTsensScript,
        &routine,
        NULL,
        0,
        &identity,
        sizeof(identity),
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != sizeof(identity))
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status) && identity.Count > KPH_HW_TSENS_CONTROLLERS)
        status = STATUS_DEVICE_PROTOCOL_ERROR;

    if (NT_SUCCESS(status))
        *Identity = identity;

    return status;
}

/**
 * Reads the status registers of the Qualcomm TSENS sensors of the part.
 *
 * \param Count The number of controllers KphHwTsensIdentify gave.
 * \param Status Receives KPH_HW_TSENS_SENSORS status registers per controller,
 * 0 for a sensor not enabled.
 * \return Successful or errant status.
 */
NTSTATUS KphHwTsensRead(
    _In_ ULONG Count,
    _Out_writes_(Count * KPH_HW_TSENS_SENSORS) PULONG Status
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    ULONG length;
    ULONG returnLength;

    if (Count > KPH_HW_TSENS_CONTROLLERS)
        return STATUS_INVALID_PARAMETER;

    length = Count * KPH_HW_TSENS_SENSORS * sizeof(ULONG);

    status = KphpHwScriptCall(
        &KphpHwTsensScript,
        &routine,
        NULL,
        0,
        Status,
        length,
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != length)
        status = STATUS_INFO_LENGTH_MISMATCH;

    return status;
}

/**
 * Reads the NVIDIA N1X power budget page.
 *
 * \param Sample Receives the sample.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED when the script
 * has no row for the part.
 */
NTSTATUS KphHwSpbmRead(
    _Out_ PKPH_HW_SPBM_SAMPLE Sample
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("read");
    NTSTATUS status;
    KPH_HW_SPBM_SAMPLE sample;
    ULONG returnLength;

    memset(Sample, 0, sizeof(KPH_HW_SPBM_SAMPLE));

    status = KphpHwScriptCall(
        &KphpHwSpbmScript,
        &routine,
        NULL,
        0,
        &sample,
        sizeof(sample),
        &returnLength
        );

    if (NT_SUCCESS(status) && returnLength != sizeof(sample))
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
        *Sample = sample;

    return status;
}

// The system IPMI driver's request and response data block.
static CONST GUID KphpHwIpmiGuid = { 0x4116F60B, 0x25B3, 0x4662, { 0xB7, 0x32, 0x99, 0xA6, 0x11, 0x1E, 0xDC, 0x0B } };
static typeof(&WmiOpenBlock) WmiOpenBlock_I = NULL;
static typeof(&WmiQueryAllDataW) WmiQueryAllDataW_I = NULL;
static typeof(&WmiExecuteMethodW) WmiExecuteMethodW_I = NULL;
static typeof(&WmiCloseBlock) WmiCloseBlock_I = NULL;
// Vendor IPMI drivers' devices, tried in this order, and their request control.
static CONST PH_STRINGREF KphpHwIpmiVendorNames[] =
{
    PH_STRINGREF_INIT(L"\\??\\Imb"),
    PH_STRINGREF_INIT(L"\\??\\superbmc"),
};
#define KPH_HW_IPMI_VENDOR_CONTROL 0x80102208
#define KPH_HW_IPMI_VENDOR_TIMEOUT 3000000
#define KPH_HW_IPMI_VENDOR_ANSWER 64 // the completion code and the data

static BOOLEAN KphpHwIpmiImports(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;

    if (PhBeginInitOnce(&initOnce))
    {
        WmiOpenBlock_I = PhGetDllProcedureAddressZ(L"advapi32.dll", "WmiOpenBlock", 0);
        WmiQueryAllDataW_I = PhGetDllProcedureAddressZ(L"advapi32.dll", "WmiQueryAllDataW", 0);
        WmiExecuteMethodW_I = PhGetDllProcedureAddressZ(L"advapi32.dll", "WmiExecuteMethodW", 0);
        WmiCloseBlock_I = PhGetDllProcedureAddressZ(L"advapi32.dll", "WmiCloseBlock", 0);
        PhEndInitOnce(&initOnce);
    }

    return WmiOpenBlock_I && WmiQueryAllDataW_I && WmiExecuteMethodW_I && WmiCloseBlock_I;
}

/**
 * Opens the system IPMI driver's request method.
 *
 * \param Ipmi Receives the method's block and instance; zeroed on failure.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED when no driver
 * provides the block or it has no instance.
 */
static NTSTATUS KphpHwIpmiOpenWindows(
    _Out_ PKPH_HW_IPMI Ipmi
    )
{
    NTSTATUS status;
    ULONG wmiStatus;
    HANDLE block = NULL;
    ULONG bufferLength = 0x200;
    PWNODE_ALL_DATA allData;
    ULONG nameOffset;
    USHORT nameLength;

    memset(Ipmi, 0, sizeof(KPH_HW_IPMI));

    if (!KphpHwIpmiImports())
        return STATUS_PROCEDURE_NOT_FOUND;

    wmiStatus = WmiOpenBlock_I(&KphpHwIpmiGuid, WMIGUID_QUERY | WMIGUID_EXECUTE, &block);

    if (wmiStatus == ERROR_WMI_GUID_NOT_FOUND)
        return STATUS_NOT_SUPPORTED;
    if (wmiStatus != ERROR_SUCCESS)
        return PhDosErrorToNtStatus(wmiStatus);

    allData = PhAllocate(bufferLength);

    while ((wmiStatus = WmiQueryAllDataW_I(block, &bufferLength, allData)) == ERROR_INSUFFICIENT_BUFFER)
    {
        PhFree(allData);
        allData = PhAllocate(bufferLength);
    }

    if (wmiStatus == ERROR_WMI_INSTANCE_NOT_FOUND)
    {
        status = STATUS_NOT_SUPPORTED;
        goto CleanupExit;
    }

    if (wmiStatus != ERROR_SUCCESS)
    {
        status = PhDosErrorToNtStatus(wmiStatus);
        goto CleanupExit;
    }

    if (allData->InstanceCount == 0)
    {
        status = STATUS_NOT_SUPPORTED;
        goto CleanupExit;
    }

    if (allData->OffsetInstanceNameOffsets > bufferLength - sizeof(ULONG))
    {
        status = STATUS_INFO_LENGTH_MISMATCH;
        goto CleanupExit;
    }

    nameOffset = *(PULONG)PTR_ADD_OFFSET(allData, allData->OffsetInstanceNameOffsets);

    if (nameOffset > bufferLength - sizeof(USHORT))
    {
        status = STATUS_INFO_LENGTH_MISMATCH;
        goto CleanupExit;
    }

    nameLength = *(PUSHORT)PTR_ADD_OFFSET(allData, nameOffset);

    if (nameLength > bufferLength - sizeof(USHORT) - nameOffset)
    {
        status = STATUS_INFO_LENGTH_MISMATCH;
        goto CleanupExit;
    }

    Ipmi->Instance = PhCreateStringEx(PTR_ADD_OFFSET(allData, nameOffset + sizeof(USHORT)), nameLength);
    Ipmi->Block = block;
    block = NULL;
    status = STATUS_SUCCESS;

CleanupExit:
    PhFree(allData);

    if (block)
        WmiCloseBlock_I(block);

    return status;
}

/**
 * Opens a route to the BMC: the system IPMI driver's request method; where no
 * driver provides it, a vendor IPMI driver's device; where neither is there,
 * the script on the KCS ports the script identifies.
 *
 * \param Ipmi Receives the route; zeroed on failure. Close it with
 * KphHwIpmiClose.
 * \return Successful or errant status; STATUS_NOT_SUPPORTED when the script
 * finds no interface it may use; STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwIpmiOpen(
    _Out_ PKPH_HW_IPMI Ipmi
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("identify");
    NTSTATUS status;
    HANDLE deviceHandle;
    USHORT ports[2];
    ULONG returnLength;

    status = KphpHwIpmiOpenWindows(Ipmi);

    if (status != STATUS_NOT_SUPPORTED)
        return status;

    for (ULONG i = 0; i < RTL_NUMBER_OF(KphpHwIpmiVendorNames); i++)
    {
        status = PhCreateFile(
            &deviceHandle,
            &KphpHwIpmiVendorNames[i],
            FILE_GENERIC_READ | FILE_GENERIC_WRITE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );

        if (NT_SUCCESS(status))
        {
            Ipmi->Route = KphHwIpmiRouteVendor;
            Ipmi->Device = deviceHandle;
            return status;
        }

        // A device that is there but would not open keeps the script off the
        // ports under its driver.
        if (status != STATUS_OBJECT_NAME_NOT_FOUND && status != STATUS_OBJECT_PATH_NOT_FOUND)
            return status;
    }

    if (!NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIpmi, KPH_HW_BUS_TIMEOUT)))
        return status;

    status = KphpHwScriptCall(
        &KphpHwIpmiScript,
        &routine,
        NULL,
        0,
        ports,
        sizeof(ports),
        &returnLength
        );

    KphpHwReleaseBus(KphHwBusIpmi);

    if (!NT_SUCCESS(status))
        return status;

    if (returnLength != sizeof(ports))
        return STATUS_INFO_LENGTH_MISMATCH;

    Ipmi->Route = KphHwIpmiRouteScript;
    Ipmi->DataPort = ports[0];
    Ipmi->CommandPort = ports[1];

    return status;
}

/**
 * Closes a route from KphHwIpmiOpen.
 *
 * \param Ipmi The route; zeroed.
 */
VOID KphHwIpmiClose(
    _Inout_ PKPH_HW_IPMI Ipmi
    )
{
    if (Ipmi->Block)
        WmiCloseBlock_I(Ipmi->Block);

    if (Ipmi->Device)
        NtClose(Ipmi->Device);

    PhClearReference(&Ipmi->Instance);
    memset(Ipmi, 0, sizeof(KPH_HW_IPMI));
}

/**
 * Sends a request to the BMC by a route.
 *
 * \param Ipmi The route from KphHwIpmiOpen.
 * \param NetFn The network function.
 * \param Lun The logical unit.
 * \param Command The command.
 * \param Data The request data.
 * \param DataLength The bytes of Data, at most KPH_HW_IPMI_DATA_MAX.
 * \param CompletionCode Receives the completion code; FFh when no answer came.
 * \param Answer Receives the answer's data after the completion code, cut to
 * Capacity.
 * \param Capacity The bytes of Answer.
 * \param Length Receives the bytes written to Answer.
 * \return Successful or errant status; STATUS_IO_DEVICE_ERROR when the route
 * got no answer from the BMC; STATUS_RETRY when another tool holds the bus.
 */
NTSTATUS KphHwIpmiRequest(
    _In_ PKPH_HW_IPMI Ipmi,
    _In_ UCHAR NetFn,
    _In_ UCHAR Lun,
    _In_ UCHAR Command,
    _In_reads_bytes_opt_(DataLength) PCUCHAR Data,
    _In_ ULONG DataLength,
    _Out_ PUCHAR CompletionCode,
    _Out_writes_bytes_to_(Capacity, *Length) PUCHAR Answer,
    _In_ ULONG Capacity,
    _Out_ PULONG Length
    )
{
    static const ANSI_STRING routine = RTL_CONSTANT_STRING("request");
    NTSTATUS status;
    ULONG wmiStatus;
    UCHAR input[13 + KPH_HW_IPMI_DATA_MAX];
    UCHAR output[8 + KPH_HW_IPMI_ANSWER_MAX];
    ULONG outputLength = sizeof(output);
    ULONG answerLength;
    ULONG returnLength = 0;

    *CompletionCode = 0xFF;
    *Length = 0;

    if (DataLength > KPH_HW_IPMI_DATA_MAX)
        return STATUS_INVALID_PARAMETER;

    if (Ipmi->Route != KphHwIpmiRouteWindows)
    {
        if (Ipmi->Route == KphHwIpmiRouteVendor)
        {
            ULONG flags = 0;
            ULONG timeout = KPH_HW_IPMI_VENDOR_TIMEOUT;

            memcpy(&input[0], &flags, sizeof(ULONG));
            memcpy(&input[4], &timeout, sizeof(ULONG));
            input[8] = 0x20;
            input[9] = Command;
            input[10] = NetFn;
            input[11] = Lun;
            input[12] = (UCHAR)DataLength;

            if (DataLength)
                memcpy(&input[13], Data, DataLength);

            status = PhDeviceIoControlFile(
                Ipmi->Device,
                KPH_HW_IPMI_VENDOR_CONTROL,
                input,
                13 + DataLength,
                output,
                KPH_HW_IPMI_VENDOR_ANSWER,
                &returnLength
                );
        }
        else
        {
            input[0] = NetFn;
            input[1] = Lun;
            input[2] = Command;
            input[3] = (UCHAR)DataLength;

            if (DataLength)
                memcpy(&input[4], Data, DataLength);

            if (NT_SUCCESS(status = KphpHwAcquireBus(KphHwBusIpmi, KPH_HW_BUS_TIMEOUT)))
            {
                status = KphpHwScriptCall(
                    &KphpHwIpmiScript,
                    &routine,
                    input,
                    4 + DataLength,
                    output,
                    sizeof(output),
                    &returnLength
                    );

                KphpHwReleaseBus(KphHwBusIpmi);
            }
        }

        if (!NT_SUCCESS(status))
            return status;

        if (returnLength < 1)
            return STATUS_INFO_LENGTH_MISMATCH;

        *CompletionCode = output[0];
        *Length = min(returnLength - 1, Capacity);
        memcpy(Answer, &output[1], *Length);

        return status;
    }

    input[0] = NetFn;
    input[1] = Lun;
    input[2] = 0x20;
    input[3] = Command;
    memcpy(&input[4], &DataLength, sizeof(ULONG));

    if (DataLength)
        memcpy(&input[8], Data, DataLength);

    wmiStatus = WmiExecuteMethodW_I(
        Ipmi->Block,
        Ipmi->Instance->Buffer,
        1,
        8 + DataLength,
        input,
        &outputLength,
        output
        );

    if (wmiStatus != ERROR_SUCCESS)
        return PhDosErrorToNtStatus(wmiStatus);

    if (outputLength < 8)
        return STATUS_INFO_LENGTH_MISMATCH;

    memcpy(&answerLength, &output[4], sizeof(ULONG));

    if (answerLength > KPH_HW_IPMI_ANSWER_MAX || 8 + answerLength > outputLength)
        return STATUS_INFO_LENGTH_MISMATCH;

    *CompletionCode = output[0];

    if (output[0] == 0xFF && answerLength <= 1)
        return STATUS_IO_DEVICE_ERROR;

    if (answerLength > 1)
    {
        *Length = min(answerLength - 1, Capacity);
        memcpy(Answer, &output[9], *Length);
    }

    return STATUS_SUCCESS;
}

/**
 * Appends an evaluation record for KphHwAcpiEval.
 *
 * \param Evals The records.
 * \param Row The row, a KPH_HW_ACPI_ROW_* value.
 * \param Ordinal The device among the devices of the row, as
 * KphHwAcpiIdentify numbers them.
 * \param Name The method name or a path relative to the device.
 * \param Arguments The argument records as the ACPI driver takes them.
 */
VOID KphHwAcpiAppendEval(
    _Inout_ PPH_BYTES_BUILDER Evals,
    _In_ ULONG Row,
    _In_ ULONG Ordinal,
    _In_ PCPH_BYTESREF Name,
    _In_opt_ PCPH_BYTESREF Arguments
    )
{
    static CONST UCHAR padding[8] = { 0 };
    ULONG header[4];
    SIZE_T length;

    header[0] = Row;
    header[1] = Ordinal;
    header[2] = (ULONG)Name->Length;
    header[3] = Arguments ? (ULONG)Arguments->Length : 0;

    PhAppendBytesBuilderEx(Evals, header, sizeof(header), 0, NULL);
    PhAppendBytesBuilderEx(Evals, Name->Buffer, Name->Length, 0, NULL);

    if (Arguments && Arguments->Length)
        PhAppendBytesBuilderEx(Evals, Arguments->Buffer, Arguments->Length, 0, NULL);

    length = sizeof(header) + Name->Length + header[3];

    if (length % sizeof(padding))
        PhAppendBytesBuilderEx(Evals, (PVOID)padding, sizeof(padding) - (length % sizeof(padding)), 0, NULL);
}


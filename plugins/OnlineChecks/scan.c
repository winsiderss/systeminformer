/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     jxy-s    2026
 *
 */

#include "onlnchk.h"
#include <kphuser.h>
#include <mapldr.h>
#include <bcrypt.h>
#include <phcrypt.h>

#include <winsqlite/winsqlite3.h>

typedef struct _SCAN_FILE_ID
{
    GUID VolumeGuid;
    FILE_ID_128 FileId;
} SCAN_FILE_ID, *PSCAN_FILE_ID;

typedef struct _SCAN_HASH
{
    SCAN_FILE_ID FileId;
    PPH_STRING FileName;
    PH_QUEUED_LOCK Lock;
    NTSTATUS Status;
    PPH_STRING Sha256;
    BOOLEAN SubmitGate;
    BOOLEAN Submitted;
} SCAN_HASH, *PSCAN_HASH;

typedef struct _SCAN_ITEM
{
    SLIST_ENTRY Entry;
    SCAN_TYPE Type;
    BOOLEAN Abort;
    ULONG Flags;
    PH_QUEUED_LOCK Lock;
    LARGE_INTEGER Expiry;
    PSCAN_HASH FileHash;
    PPH_STRING Result;
    PPH_STRING PreviousResult;
    PSCAN_COMPLETE_CALLBACK Callback;
    PVOID CallbackContext;
} SCAN_ITEM, *PSCAN_ITEM;

static PPH_OBJECT_TYPE ScanItemObjectType;
static PPH_OBJECT_TYPE ScanHashObjectType;
static PH_WORK_QUEUE ScanItemWorkQueue;
static PH_WORK_QUEUE ScanItemWorkPriorityQueue;
static PH_WORK_QUEUE ScanItemSubmitWorkQueue;
static SLIST_HEADER ScanItemQueueListHead;
static SLIST_HEADER ScanItemPriorityQueueListHead;
static SLIST_HEADER ScanItemSubmitQueueListHead;
static PH_QUEUED_LOCK ScanHashHashtableLock = PH_QUEUED_LOCK_INIT;
static PPH_HASHTABLE ScanHashHashtable = NULL;
static PPH_STRING ScanVirusTotalPAT = NULL;
static PPH_STRING ScanHybridAnalysisPAT = NULL;
static PPH_STRING ScanScanningString = NULL;
static PPH_STRING ScanUnauthorizedString = NULL;
static PPH_STRING ScanCleanString = NULL;
static PPH_STRING ScanRateLimitedString = NULL;
static PPH_STRING ScanUnknownString = NULL;
static PPH_STRING ScanFileTooLarge = NULL;
static PPH_STRING ScanSubmittingString = NULL;
static PPH_STRING ScanAnalyzingString = NULL;
static PPH_STRING ScanSubmittedString = NULL;
static const LONG64 ScanOKExpMin = (21LL * 24 * 60 * 60 * 10000000); // 21 days
static const LONG64 ScanOKExpMax = (30LL * 24 * 60 * 60 * 10000000); // 30 days
static const LONG64 ScanRateLmtExpMin = (4LL * 60 * 60 * 10000000); // 4 hours
static const LONG64 ScanRateLmtExpMax = (12LL * 60 * 60 * 10000000); // 12 hours
static const LONG64 ScanRateLmtJitterMax = (60LL * 60 * 10000000); // 1 hour
static const LONG64 ScanNoResponseExpMin = (5LL * 24 * 60 * 60 * 10000000); // 5 days
static const LONG64 ScanNoResponseExpMax = (7LL * 24 * 60 * 60 * 10000000); // 7 days
static const LONG64 ScanSubmittedExpMin = (30LL * 60 * 10000000); // 30 minutes
static const LONG64 ScanSubmittedExpMax = (2LL * 60 * 60 * 10000000); // 2 hours
static const ULONG ScanSubmitCheckDelays[] = { 6 * 1000, 12 * 1000, 24 * 1000, 48 * 1000, 96 * 1000 }; // 186 seconds total
static LONG ScanVirusTotalUnauthorized = 0;
static LONG ScanHybridAnalysisUnauthorized = 0;
static LONG64 ScanVirusTotalRateLimitedUntil = 0;
static LONG64 ScanHybridAnalysisRateLimitedUntil = 0;
static BOOLEAN ScanVirusTotalBatchDisabled = FALSE;
static BOOLEAN ScanHybridAnalysisBatchDisabled = FALSE;

static typeof(&BCryptOpenAlgorithmProvider) BCryptOpenAlgorithmProvider_I = NULL;
static typeof(&BCryptCloseAlgorithmProvider) BCryptCloseAlgorithmProvider_I = NULL;
static typeof(&BCryptDestroyHash) BCryptDestroyHash_I = NULL;
static typeof(&BCryptCreateMultiHash) BCryptCreateMultiHash_I = NULL;
static typeof(&BCryptProcessMultiOperations) BCryptProcessMultiOperations_I = NULL;

static sqlite3* ScanDB = NULL;
static PH_QUEUED_LOCK ScanDBLock = PH_QUEUED_LOCK_INIT;
static sqlite3_stmt* ScanDBInsertVirusTotal = NULL;
static sqlite3_stmt* ScanDBQueryVirusTotal = NULL;
static sqlite3_stmt* ScanDBInsertHybridAnalysis = NULL;
static sqlite3_stmt* ScanDBQueryHybridAnalysis = NULL;
static typeof(&sqlite3_open_v2) sqlite3_open_v2_I = NULL;
static typeof(&sqlite3_close_v2) sqlite3_close_v2_I = NULL;
static typeof(&sqlite3_exec) sqlite3_exec_I = NULL;
static typeof(&sqlite3_prepare_v2) sqlite3_prepare_v2_I = NULL;
static typeof(&sqlite3_finalize) sqlite3_finalize_I = NULL;
static typeof(&sqlite3_bind_int64) sqlite3_bind_int64_I = NULL;
static typeof(&sqlite3_bind_text16) sqlite3_bind_text16_I = NULL;
static typeof(&sqlite3_step) sqlite3_step_I = NULL;
static typeof(&sqlite3_reset) sqlite3_reset_I = NULL;
static typeof(&sqlite3_column_int64) sqlite3_column_int64_I = NULL;
static typeof(&sqlite3_column_text16) sqlite3_column_text16_I = NULL;

typedef struct _SQL_STMT
{
    sqlite3_stmt** Smt;
    const char* Sql;
} SQL_STMT, *PSQL_STMT;

const char* ScanDBSQL =
"PRAGMA encoding=\"UTF-16le\";"
"PRAGMA journal_mode=WAL;"
"PRAGMA busy_timeout=2000;"
"CREATE TABLE IF NOT EXISTS virus_total("
"    sha256 TEXT PRIMARY KEY,"
"    http_status INTEGER,"
"    expiry INTEGER,"
"    expiry_iso TEXT,"
"    malicious INTEGER,"
"    undetected INTEGER"
");"
"CREATE TABLE IF NOT EXISTS hybrid_analysis("
"    sha256 TEXT PRIMARY KEY,"
"    http_status INTEGER,"
"    expiry INTEGER,"
"    expiry_iso TEXT,"
"    multiscan_result INTEGER,"
"    vx_family INTEGER"
");"
;

const char* ScanDBVersion[] =
{
    // version 1
    "ALTER TABLE hybrid_analysis ADD COLUMN threat_score INTEGER; "
    "ALTER TABLE hybrid_analysis ADD COLUMN verdict TEXT;",
};

static const SQL_STMT ScanDBSQLSmts[] =
{
    {
        &ScanDBInsertVirusTotal,
        "INSERT OR REPLACE INTO virus_total("
        "    sha256,"
        "    http_status,"
        "    expiry,"
        "    expiry_iso,"
        "    malicious,"
        "    undetected"
        ") "
        "VALUES(?, ?, ?, ?, ?, ?);"
    },
    {
        &ScanDBQueryVirusTotal,
        "SELECT http_status, expiry, malicious, undetected "
        "FROM virus_total "
        "WHERE sha256 = ?;"
    },
    {
        &ScanDBInsertHybridAnalysis,
        "INSERT OR REPLACE INTO hybrid_analysis("
        "    sha256,"
        "    http_status,"
        "    expiry,"
        "    expiry_iso,"
        "    multiscan_result,"
        "    vx_family,"
        "    threat_score,"
        "    verdict"
        ") "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?);"
    },
    {
        &ScanDBQueryHybridAnalysis,
        "SELECT http_status, expiry, multiscan_result, vx_family "
        "FROM hybrid_analysis "
        "WHERE sha256 = ?;"
    }
};

VOID
ProcessScanItemsList(
    _In_ PSLIST_ENTRY First
    );

VOID
ProcessScanItemsSubmitList(
    _In_ PSLIST_ENTRY First
    );

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS ScanItemWorkerRoutine(
    _In_ PVOID Parameter
    )
{
    PSLIST_ENTRY first;
    KPRIORITY threadPriority;
    IO_PRIORITY_HINT ioPriority;
    ULONG pagePriority = ULONG_MAX;

    PhGetThreadBasePriority(NtCurrentThread(), &threadPriority);
    PhGetThreadIoPriority(NtCurrentThread(), &ioPriority);
    PhGetThreadPagePriority(NtCurrentThread(), &pagePriority);

    PhSetThreadBasePriority(NtCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    PhSetThreadIoPriority(NtCurrentThread(), IoPriorityLow);
    PhSetThreadPagePriority(NtCurrentThread(), MEMORY_PRIORITY_LOW);

    //
    // Coalesce window. Trades up to ~250ms first-item latency on the
    // non-priority queue for larger natural batches downstream. The
    // priority and submit workers are not delayed.
    //
    PhDelayExecution(250);

    first = RtlInterlockedFlushSList(&ScanItemQueueListHead);
    if (first)
        ProcessScanItemsList(first);

    PhSetThreadPagePriority(NtCurrentThread(), pagePriority);
    PhSetThreadIoPriority(NtCurrentThread(), ioPriority);
    PhSetThreadBasePriority(NtCurrentThread(), threadPriority);

    return STATUS_SUCCESS;
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS ScanItemPriorityWorkerRoutine(
    _In_ PVOID Parameter
    )
{
    PSLIST_ENTRY first;

    first = RtlInterlockedFlushSList(&ScanItemPriorityQueueListHead);
    if (first)
        ProcessScanItemsList(first);

    return STATUS_SUCCESS;
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS ScanItemSubmitWorkerRoutine(
    _In_ PVOID Parameter
    )
{
    PSLIST_ENTRY first;
    KPRIORITY threadPriority;
    IO_PRIORITY_HINT ioPriority;
    ULONG pagePriority = ULONG_MAX;

    PhGetThreadBasePriority(NtCurrentThread(), &threadPriority);
    PhGetThreadIoPriority(NtCurrentThread(), &ioPriority);
    PhGetThreadPagePriority(NtCurrentThread(), &pagePriority);

    PhSetThreadBasePriority(NtCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    PhSetThreadIoPriority(NtCurrentThread(), IoPriorityLow);
    PhSetThreadPagePriority(NtCurrentThread(), MEMORY_PRIORITY_LOW);

    first = RtlInterlockedFlushSList(&ScanItemSubmitQueueListHead);
    if (first)
        ProcessScanItemsSubmitList(first);

    PhSetThreadPagePriority(NtCurrentThread(), pagePriority);
    PhSetThreadIoPriority(NtCurrentThread(), ioPriority);
    PhSetThreadBasePriority(NtCurrentThread(), threadPriority);

    return STATUS_SUCCESS;
}

LONG64 MakeExpiry(
    _In_ PLARGE_INTEGER SystemTime,
    _In_ LONG64 Min,
    _In_ LONG64 Max
    )
{
    ULONG64 rand;
    LONG64 expiry;

    NT_ASSERT(Min < Max);

    rand = PhGenerateRandomNumber64();
    expiry = SystemTime->QuadPart + Min + (rand % (Max - Min));

    return expiry;
}

VOID AdvanceRateLimitCutoff(
    _Inout_ PLONG64 Target,
    _In_ LONG64 New
    )
{
    LONG64 prev;

    do
    {
        prev = ReadNoFence64(Target);
        if (prev >= New)
            return;
    } while (InterlockedCompareExchange64(Target, New, prev) != prev);
}

VOID ScanNoteVirusTotalHttpStatus(
    _In_ ULONG HttpStatus
    )
{
    LARGE_INTEGER systemTime;

    if (HttpStatus == 429)
    {
        PhQuerySystemTime(&systemTime);
        AdvanceRateLimitCutoff(&ScanVirusTotalRateLimitedUntil,
            MakeExpiry(&systemTime, ScanRateLmtExpMin, ScanRateLmtExpMax));
    }
    else if (HttpStatus == 401 || HttpStatus == 403)
    {
        WriteRelease(&ScanVirusTotalUnauthorized, 1);
    }
}

VOID ScanNoteHybridAnalysisHttpStatus(
    _In_ ULONG HttpStatus
    )
{
    LARGE_INTEGER systemTime;

    if (HttpStatus == 429)
    {
        PhQuerySystemTime(&systemTime);
        AdvanceRateLimitCutoff(&ScanHybridAnalysisRateLimitedUntil,
            MakeExpiry(&systemTime, ScanRateLmtExpMin, ScanRateLmtExpMax));
    }
    else if (HttpStatus == 401 || HttpStatus == 403)
    {
        WriteRelease(&ScanHybridAnalysisUnauthorized, 1);
    }
}

VOID SetScanResult(
    _In_ PSCAN_ITEM Item,
    _In_ PPH_STRING Result
    )
{
    PhAcquireQueuedLockExclusive(&Item->Lock);
    PhMoveReference(&Item->Result, Result);
    PhReleaseQueuedLockExclusive(&Item->Lock);
}

PPH_STRING ReferenceScanResult(
    _In_ PSCAN_CONTEXT Context,
    _In_ SCAN_TYPE Type
    )
{
    PPH_STRING result;

    if (!Context->ScanItems[Type])
        return PhReferenceEmptyString();

    PhAcquireQueuedLockShared(&Context->ScanItems[Type]->Lock);
    result = PhReferenceObject(Context->ScanItems[Type]->Result);
    PhReleaseQueuedLockShared(&Context->ScanItems[Type]->Lock);

    return result;
}

BOOLEAN QueryDBVirusTotal(
    _In_ PPH_STRING Hash,
    _Out_ PULONG HttpStatus,
    _Out_ PLARGE_INTEGER Expiry,
    _Out_ PULONG64 Malicious,
    _Out_ PULONG64 Undetected
    )
{
    BOOLEAN result = FALSE;

    *HttpStatus = 0;
    Expiry->QuadPart = 0;
    *Malicious = 0;
    *Undetected = 0;

    PhAcquireQueuedLockExclusive(&ScanDBLock);
    if (ScanDBQueryVirusTotal)
    {
        sqlite3_bind_text16_I(ScanDBQueryVirusTotal, 1, Hash->Buffer, (int)Hash->Length, SQLITE_TRANSIENT);
        if (sqlite3_step_I(ScanDBQueryVirusTotal) == SQLITE_ROW)
        {
            *HttpStatus = (ULONG)sqlite3_column_int64_I(ScanDBQueryVirusTotal, 0);
            Expiry->QuadPart = sqlite3_column_int64_I(ScanDBQueryVirusTotal, 1);
            *Malicious = (ULONG64)sqlite3_column_int64_I(ScanDBQueryVirusTotal, 2);
            *Undetected = (ULONG64)sqlite3_column_int64_I(ScanDBQueryVirusTotal, 3);
            result = TRUE;
        }
        sqlite3_step_I(ScanDBQueryVirusTotal);
        sqlite3_reset_I(ScanDBQueryVirusTotal);
    }
    PhReleaseQueuedLockExclusive(&ScanDBLock);

    return result;
}

VOID UpdateDBVirusTotal(
    _In_ PPH_STRING Hash,
    _In_ ULONG HttpStatus,
    _In_ PLARGE_INTEGER Expiry,
    _In_ ULONG64 Malicious,
    _In_ ULONG64 Undetected
    )
{
    SYSTEMTIME systemTime;
    PPH_STRING iso;

    PhLargeIntegerToLocalSystemTime(&systemTime, Expiry);
    iso = PhFormatLocalSystemTimeISO(&systemTime);

    PhAcquireQueuedLockExclusive(&ScanDBLock);
    if (ScanDBInsertVirusTotal)
    {
        sqlite3_bind_text16_I(ScanDBInsertVirusTotal, 1, Hash->Buffer, (int)Hash->Length, SQLITE_TRANSIENT);
        sqlite3_bind_int64_I(ScanDBInsertVirusTotal, 2, HttpStatus);
        sqlite3_bind_int64_I(ScanDBInsertVirusTotal, 3, Expiry->QuadPart);
        sqlite3_bind_text16_I(ScanDBInsertVirusTotal, 4, iso->Buffer, (int)iso->Length, SQLITE_TRANSIENT);
        sqlite3_bind_int64_I(ScanDBInsertVirusTotal, 5, Malicious);
        sqlite3_bind_int64_I(ScanDBInsertVirusTotal, 6, Undetected);
        sqlite3_step_I(ScanDBInsertVirusTotal);
        sqlite3_reset_I(ScanDBInsertVirusTotal);
    }
    PhReleaseQueuedLockExclusive(&ScanDBLock);

    PhDereferenceObject(iso);
}

BOOLEAN TryApplyVirusTotalCacheHit(
    _In_ PSCAN_ITEM Item,
    _In_ PLARGE_INTEGER SystemTime
    )
{
    ULONG httpStatus;
    LARGE_INTEGER expiry;
    ULONG64 malicious;
    ULONG64 undetected;

    if (FlagOn(Item->Flags, SCAN_FLAG_RESCAN))
        return FALSE;
    if (!QueryDBVirusTotal(Item->FileHash->Sha256, &httpStatus, &expiry, &malicious, &undetected))
        return FALSE;
    if (expiry.QuadPart <= SystemTime->QuadPart)
        return FALSE;

    WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);

    if (httpStatus == 200)
        SetScanResult(Item, PhFormatString(L"%llu/%llu", malicious, (malicious + undetected)));
    else if (httpStatus == 429)
        SetScanResult(Item, PhReferenceObject(ScanRateLimitedString));
    else
        SetScanResult(Item, PhReferenceObject(ScanUnknownString));

    return TRUE;
}

VOID ApplyVirusTotalReport(
    _In_ PSCAN_ITEM Item,
    _In_ ULONG HttpStatus,
    _In_ ULONG64 Malicious,
    _In_ ULONG64 Undetected,
    _In_ PLARGE_INTEGER SystemTime,
    _In_ PLARGE_INTEGER LimitedUntil
    )
{
    LARGE_INTEGER expiry;

    if (HttpStatus == 200) // OK
    {
        expiry.QuadPart = MakeExpiry(SystemTime, ScanOKExpMin, ScanOKExpMax);

        WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
        SetScanResult(Item, PhFormatString(L"%llu/%llu", Malicious, (Malicious + Undetected)));

        UpdateDBVirusTotal(Item->FileHash->Sha256, HttpStatus, &expiry, Malicious, Undetected);
    }
    else if (HttpStatus == 429) // Too many requests
    {
        if (LimitedUntil->QuadPart > SystemTime->QuadPart)
        {
            expiry.QuadPart = MakeExpiry(LimitedUntil, 0, ScanRateLmtJitterMax);
        }
        else
        {
            expiry.QuadPart = MakeExpiry(SystemTime, ScanRateLmtExpMin, ScanRateLmtExpMax);
            AdvanceRateLimitCutoff(&ScanVirusTotalRateLimitedUntil, expiry.QuadPart);
        }

        WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
        SetScanResult(Item, PhReferenceObject(ScanRateLimitedString));

        UpdateDBVirusTotal(Item->FileHash->Sha256, HttpStatus, &expiry, 0, 0);
    }
    else if (HttpStatus == 401 || HttpStatus == 403) // Unauthorized/Forbidden
    {
        WriteRelease(&ScanVirusTotalUnauthorized, 1);
        WriteNoFence64(&Item->Expiry.QuadPart, LONG64_MAX);
        SetScanResult(Item, PhReferenceObject(ScanUnauthorizedString));
    }
    else if (HttpStatus == 0) // No determinate answer
    {
        WriteNoFence64(&Item->Expiry.QuadPart, LONG64_MAX);
        SetScanResult(Item, PhReferenceObject(ScanUnknownString));
    }
    else
    {
        expiry.QuadPart = MakeExpiry(SystemTime, ScanNoResponseExpMin, ScanNoResponseExpMax);

        WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
        SetScanResult(Item, PhReferenceObject(ScanUnknownString));

        UpdateDBVirusTotal(Item->FileHash->Sha256, HttpStatus, &expiry, 0, 0);
    }
}

VOID ProcessVirusTotal(
    _In_ PSCAN_ITEM Item
    )
{
    LARGE_INTEGER systemTime;
    ULONG httpStatus;
    LARGE_INTEGER expiry;
    ULONG64 malicious;
    ULONG64 undetected;
    PVIRUSTOTAL_FILE_REPORT report = NULL;
    LARGE_INTEGER limitedUntil;

    PhQuerySystemTime(&systemTime);

    if (!FlagOn(Item->Flags, SCAN_FLAG_RESCAN))
    {
        if (QueryDBVirusTotal(Item->FileHash->Sha256, &httpStatus, &expiry, &malicious, &undetected) &&
            expiry.QuadPart > systemTime.QuadPart)
        {
            if (httpStatus == 200) // OK
            {
                WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
                SetScanResult(Item, PhFormatString(L"%llu/%llu", malicious, (malicious + undetected)));
            }
            else if (httpStatus == 429) // Too many requests
            {
                WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
                SetScanResult(Item, PhReferenceObject(ScanRateLimitedString));
            }
            else
            {
                WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
                SetScanResult(Item, PhReferenceObject(ScanUnknownString));
            }

            goto CleanupExit;
        }
    }

    if (FlagOn(Item->Flags, SCAN_FLAG_LOCAL_ONLY))
        goto CleanupExit;

    if (ReadAcquire(&ScanVirusTotalUnauthorized))
    {
        WriteNoFence64(&Item->Expiry.QuadPart, LONG64_MAX);
        SetScanResult(Item, PhReferenceObject(ScanUnauthorizedString));
        goto CleanupExit;
    }

    limitedUntil.QuadPart = ReadNoFence64(&ScanVirusTotalRateLimitedUntil);
    if (limitedUntil.QuadPart > systemTime.QuadPart && !FlagOn(Item->Flags, SCAN_FLAG_RESCAN))
    {
        httpStatus = 429;
        malicious = 0;
        undetected = 0;
    }
    else
    {
        if (!NT_SUCCESS(VirusTotalRequestFileReport(Item->FileHash->Sha256, ScanVirusTotalPAT, &report)))
            goto CleanupExit;

        httpStatus = report->HttpStatus;
        malicious = (httpStatus == 200) ? report->Malicious : 0;
        undetected = (httpStatus == 200) ? report->Undetected : 0;
    }

    ApplyVirusTotalReport(Item, httpStatus, malicious, undetected, &systemTime, &limitedUntil);

CleanupExit:

    if (report)
        VirusTotalFreeFileReport(report);
}

BOOLEAN QueryDBHybridAnalysis(
    _In_ PPH_STRING Hash,
    _Out_ PULONG HttpStatus,
    _Out_ PLARGE_INTEGER Expiry,
    _Out_ PULONG64 MultiscanResult,
    _Out_ PPH_STRING* VxFamily
    )
{
    BOOLEAN result = FALSE;

    *HttpStatus = 0;
    Expiry->QuadPart = 0;
    *MultiscanResult = 0;
    *VxFamily = NULL;

    PhAcquireQueuedLockExclusive(&ScanDBLock);
    if (ScanDBQueryHybridAnalysis)
    {
        sqlite3_bind_text16_I(ScanDBQueryHybridAnalysis, 1, Hash->Buffer, (int)Hash->Length, SQLITE_TRANSIENT);
        if (sqlite3_step_I(ScanDBQueryHybridAnalysis) == SQLITE_ROW)
        {
            *HttpStatus = (ULONG)sqlite3_column_int64_I(ScanDBQueryHybridAnalysis, 0);
            Expiry->QuadPart = sqlite3_column_int64_I(ScanDBQueryHybridAnalysis, 1);
            *MultiscanResult = (ULONG64)sqlite3_column_int64_I(ScanDBQueryHybridAnalysis, 2);
            *VxFamily = PhCreateString(sqlite3_column_text16_I(ScanDBQueryHybridAnalysis, 3));
            result = TRUE;
        }
        sqlite3_step_I(ScanDBQueryHybridAnalysis);
        sqlite3_reset_I(ScanDBQueryHybridAnalysis);
    }
    PhReleaseQueuedLockExclusive(&ScanDBLock);

    return result;
}

VOID UpdateDBHybridAnalysis(
    _In_ PPH_STRING Hash,
    _In_ ULONG HttpStatus,
    _In_ PLARGE_INTEGER Expiry,
    _In_ ULONG64 MultiscanResult,
    _In_ PPH_STRING VxFamily,
    _In_ ULONG64 ThreatScore,
    _In_ PPH_STRING Verdict
    )
{
    SYSTEMTIME systemTime;
    PPH_STRING iso;

    PhLargeIntegerToLocalSystemTime(&systemTime, Expiry);
    iso = PhFormatLocalSystemTimeISO(&systemTime);

    PhAcquireQueuedLockExclusive(&ScanDBLock);
    if (ScanDBInsertHybridAnalysis)
    {
        sqlite3_bind_text16_I(ScanDBInsertHybridAnalysis, 1, Hash->Buffer, (int)Hash->Length, SQLITE_TRANSIENT);
        sqlite3_bind_int64_I(ScanDBInsertHybridAnalysis, 2, HttpStatus);
        sqlite3_bind_int64_I(ScanDBInsertHybridAnalysis, 3, Expiry->QuadPart);
        sqlite3_bind_text16_I(ScanDBInsertHybridAnalysis, 4, iso->Buffer, (int)iso->Length, SQLITE_TRANSIENT);
        sqlite3_bind_int64_I(ScanDBInsertHybridAnalysis, 5, MultiscanResult);
        sqlite3_bind_text16_I(ScanDBInsertHybridAnalysis, 6, VxFamily->Buffer, (int)VxFamily->Length, SQLITE_TRANSIENT);
        sqlite3_bind_int64_I(ScanDBInsertHybridAnalysis, 7, ThreatScore);
        sqlite3_bind_text16_I(ScanDBInsertHybridAnalysis, 8, Verdict->Buffer, (int)Verdict->Length, SQLITE_TRANSIENT);
        sqlite3_step_I(ScanDBInsertHybridAnalysis);
        sqlite3_reset_I(ScanDBInsertHybridAnalysis);
    }
    PhReleaseQueuedLockExclusive(&ScanDBLock);

    PhDereferenceObject(iso);
}

VOID CacheVirusTotalReport(
    _In_ PPH_STRING Hash,
    _In_ ULONG HttpStatus,
    _In_ ULONG64 Malicious,
    _In_ ULONG64 Undetected
    )
{
    LARGE_INTEGER systemTime;
    LARGE_INTEGER expiry;

    if (HttpStatus == 429 || HttpStatus == 401 || HttpStatus == 403)
        return;

    PhQuerySystemTime(&systemTime);

    if (HttpStatus == 200)
    {
        expiry.QuadPart = MakeExpiry(&systemTime, ScanOKExpMin, ScanOKExpMax);
        UpdateDBVirusTotal(Hash, HttpStatus, &expiry, Malicious, Undetected);
    }
    else
    {
        expiry.QuadPart = MakeExpiry(&systemTime, ScanNoResponseExpMin, ScanNoResponseExpMax);
        UpdateDBVirusTotal(Hash, HttpStatus, &expiry, 0, 0);
    }
}

VOID CacheHybridAnalysisReport(
    _In_ PPH_STRING Hash,
    _In_ ULONG HttpStatus,
    _In_ ULONG64 MultiscanResult,
    _In_opt_ PPH_STRING VxFamily,
    _In_ ULONG64 ThreatScore,
    _In_opt_ PPH_STRING Verdict
    )
{
    LARGE_INTEGER systemTime;
    LARGE_INTEGER expiry;
    PPH_STRING vxFamily;
    PPH_STRING verdict;

    if (HttpStatus == 429 || HttpStatus == 401 || HttpStatus == 403)
        return;

    PhQuerySystemTime(&systemTime);

    // UpdateDBHybridAnalysis binds both strings unconditionally.
    vxFamily = VxFamily ? PhReferenceObject(VxFamily) : PhReferenceEmptyString();
    verdict = Verdict ? PhReferenceObject(Verdict) : PhReferenceEmptyString();

    if (HttpStatus == 200)
    {
        expiry.QuadPart = MakeExpiry(&systemTime, ScanOKExpMin, ScanOKExpMax);
        UpdateDBHybridAnalysis(Hash, HttpStatus, &expiry, MultiscanResult, vxFamily, ThreatScore, verdict);
    }
    else
    {
        expiry.QuadPart = MakeExpiry(&systemTime, ScanNoResponseExpMin, ScanNoResponseExpMax);
        UpdateDBHybridAnalysis(Hash, HttpStatus, &expiry, 0, vxFamily, 0, verdict);
    }

    PhDereferenceObject(vxFamily);
    PhDereferenceObject(verdict);
}

BOOLEAN TryApplyHybridAnalysisCacheHit(
    _In_ PSCAN_ITEM Item,
    _In_ PLARGE_INTEGER SystemTime
    )
{
    ULONG httpStatus;
    LARGE_INTEGER expiry;
    ULONG64 multiscanResult;
    PPH_STRING vxFamily = NULL;
    BOOLEAN cached = FALSE;

    if (FlagOn(Item->Flags, SCAN_FLAG_RESCAN))
        return FALSE;
    if (!QueryDBHybridAnalysis(Item->FileHash->Sha256, &httpStatus, &expiry, &multiscanResult, &vxFamily))
        goto CleanupExit;
    if (expiry.QuadPart <= SystemTime->QuadPart)
        goto CleanupExit;

    WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);

    if (httpStatus == 200)
    {
        if (!vxFamily || vxFamily->Length == 0)
            SetScanResult(Item, PhReferenceObject(ScanCleanString));
        else
            SetScanResult(Item, PhFormatString(L"%llu%% %ls", multiscanResult, PhGetString(vxFamily)));
    }
    else if (httpStatus == 429)
    {
        SetScanResult(Item, PhReferenceObject(ScanRateLimitedString));
    }
    else if (httpStatus == 202)
    {
        SetScanResult(Item, PhReferenceObject(ScanSubmittedString));
    }
    else
    {
        SetScanResult(Item, PhReferenceObject(ScanUnknownString));
    }

    cached = TRUE;

CleanupExit:
    PhClearReference(&vxFamily);
    return cached;
}

VOID ApplyHybridAnalysisReport(
    _In_ PSCAN_ITEM Item,
    _In_ ULONG HttpStatus,
    _In_ ULONG64 MultiscanResult,
    _In_ PPH_STRING VxFamily,
    _In_ ULONG64 ThreatScore,
    _In_ PPH_STRING Verdict,
    _In_ PLARGE_INTEGER SystemTime,
    _In_ PLARGE_INTEGER LimitedUntil
    )
{
    LARGE_INTEGER expiry;

    if (HttpStatus == 200) // OK
    {
        expiry.QuadPart = MakeExpiry(SystemTime, ScanOKExpMin, ScanOKExpMax);

        WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
        if (VxFamily->Length == 0)
            SetScanResult(Item, PhReferenceObject(ScanCleanString));
        else
            SetScanResult(Item, PhFormatString(L"%llu%% %ls", MultiscanResult, PhGetString(VxFamily)));

        UpdateDBHybridAnalysis(
            Item->FileHash->Sha256,
            HttpStatus,
            &expiry,
            MultiscanResult,
            VxFamily,
            ThreatScore,
            Verdict
            );
    }
    else if (HttpStatus == 429) // Too many requests
    {
        PPH_STRING empty1 = PhReferenceEmptyString();
        PPH_STRING empty2 = PhReferenceEmptyString();

        if (LimitedUntil->QuadPart > SystemTime->QuadPart)
        {
            expiry.QuadPart = MakeExpiry(LimitedUntil, 0, ScanRateLmtJitterMax);
        }
        else
        {
            expiry.QuadPart = MakeExpiry(SystemTime, ScanRateLmtExpMin, ScanRateLmtExpMax);
            AdvanceRateLimitCutoff(&ScanHybridAnalysisRateLimitedUntil, expiry.QuadPart);
        }

        WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
        SetScanResult(Item, PhReferenceObject(ScanRateLimitedString));

        UpdateDBHybridAnalysis(Item->FileHash->Sha256, HttpStatus, &expiry, 0, empty1, 0, empty2);

        PhDereferenceObject(empty1);
        PhDereferenceObject(empty2);
    }
    else if (HttpStatus == 401 || HttpStatus == 403) // Unauthorized/Forbidden
    {
        WriteRelease(&ScanHybridAnalysisUnauthorized, 1);
        WriteNoFence64(&Item->Expiry.QuadPart, LONG64_MAX);
        SetScanResult(Item, PhReferenceObject(ScanUnauthorizedString));
    }
    else if (HttpStatus == 0) // No determinate answer
    {
        WriteNoFence64(&Item->Expiry.QuadPart, LONG64_MAX);
        SetScanResult(Item, PhReferenceObject(ScanUnknownString));
    }
    else if (HttpStatus == 404 &&
             FlagOn(Item->Flags, SCAN_FLAG_SUBMIT) &&
             (FlagOn(Item->Flags, SCAN_FLAG_RESCAN) ||
              !ReadAcquire8(&Item->FileHash->Submitted)))
    {
        SetScanResult(Item, PhReferenceObject(ScanSubmittingString));
        PhReferenceObject(Item);
        if (!RtlInterlockedPushEntrySList(&ScanItemSubmitQueueListHead, &Item->Entry))
            PhQueueItemWorkQueue(&ScanItemSubmitWorkQueue, ScanItemSubmitWorkerRoutine, NULL);
    }
    else if (HttpStatus == 404 && FlagOn(Item->Flags, SCAN_FLAG_SUBMITTED))
    {
        PPH_STRING empty1 = PhReferenceEmptyString();
        PPH_STRING empty2 = PhReferenceEmptyString();

        expiry.QuadPart = MakeExpiry(SystemTime, ScanSubmittedExpMin, ScanSubmittedExpMax);

        WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
        SetScanResult(Item, PhReferenceObject(ScanSubmittedString));

        UpdateDBHybridAnalysis(Item->FileHash->Sha256, 202, &expiry, 0, empty1, 0, empty2);

        PhDereferenceObject(empty1);
        PhDereferenceObject(empty2);
    }
    else
    {
        PPH_STRING empty1 = PhReferenceEmptyString();
        PPH_STRING empty2 = PhReferenceEmptyString();

        expiry.QuadPart = MakeExpiry(SystemTime, ScanNoResponseExpMin, ScanNoResponseExpMax);

        WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
        SetScanResult(Item, PhReferenceObject(ScanUnknownString));

        UpdateDBHybridAnalysis(Item->FileHash->Sha256, HttpStatus, &expiry, 0, empty1, 0, empty2);

        PhDereferenceObject(empty1);
        PhDereferenceObject(empty2);
    }
}

VOID ProcessHybridAnalysis(
    _In_ PSCAN_ITEM Item
    )
{
    LARGE_INTEGER systemTime;
    ULONG httpStatus;
    LARGE_INTEGER expiry;
    ULONG64 multiscanResult;
    PPH_STRING vxFamily = NULL;
    ULONG64 threatScore;
    PPH_STRING verdict = NULL;
    PHYBRIDANALYSIS_FILE_REPORT report = NULL;
    LARGE_INTEGER limitedUntil;

    PhQuerySystemTime(&systemTime);

    if (!FlagOn(Item->Flags, SCAN_FLAG_RESCAN))
    {
        if (QueryDBHybridAnalysis(Item->FileHash->Sha256, &httpStatus, &expiry, &multiscanResult, &vxFamily) &&
            expiry.QuadPart > systemTime.QuadPart)
        {
            if (httpStatus == 200) // OK
            {
                WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
                if (vxFamily->Length == 0)
                    SetScanResult(Item, PhReferenceObject(ScanCleanString));
                else
                    SetScanResult(Item, PhFormatString(L"%llu%% %ls", multiscanResult, PhGetString(vxFamily)));
            }
            else if (httpStatus == 429) // Too many requests
            {
                WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
                SetScanResult(Item, PhReferenceObject(ScanRateLimitedString));
            }
            else if (httpStatus == 202) // Accepted
            {
                WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
                SetScanResult(Item, PhReferenceObject(ScanSubmittedString));
            }
            else
            {
                WriteNoFence64(&Item->Expiry.QuadPart, expiry.QuadPart);
                SetScanResult(Item, PhReferenceObject(ScanUnknownString));
            }

            goto CleanupExit;
        }
    }

    if (FlagOn(Item->Flags, SCAN_FLAG_LOCAL_ONLY))
        goto CleanupExit;

    PhClearReference(&vxFamily);

    if (ReadAcquire(&ScanHybridAnalysisUnauthorized))
    {
        WriteNoFence64(&Item->Expiry.QuadPart, LONG64_MAX);
        SetScanResult(Item, PhReferenceObject(ScanUnauthorizedString));
        goto CleanupExit;
    }

    limitedUntil.QuadPart = ReadNoFence64(&ScanHybridAnalysisRateLimitedUntil);
    if (limitedUntil.QuadPart > systemTime.QuadPart && !FlagOn(Item->Flags, SCAN_FLAG_RESCAN))
    {
        httpStatus = 429;
        multiscanResult = 0;
        threatScore = 0;
        vxFamily = PhReferenceEmptyString();
        verdict = PhReferenceEmptyString();
    }
    else
    {
        if (!NT_SUCCESS(HybridAnalysisRequestFileReport(Item->FileHash->Sha256, ScanHybridAnalysisPAT, &report)))
            goto CleanupExit;

        httpStatus = report->HttpStatus;
        if (httpStatus == 200)
        {
            multiscanResult = report->MultiscanResult;
            threatScore = report->ThreatScore;
            vxFamily = PhReferenceObject(report->VxFamily);
            verdict = PhReferenceObject(report->Verdict);
        }
        else
        {
            multiscanResult = 0;
            threatScore = 0;
            vxFamily = PhReferenceEmptyString();
            verdict = PhReferenceEmptyString();
        }
    }

    ApplyHybridAnalysisReport(Item, httpStatus, multiscanResult, vxFamily, threatScore, verdict, &systemTime, &limitedUntil);

CleanupExit:

    PhClearReference(&vxFamily);
    PhClearReference(&verdict);
    if (report)
        HybridAnalysisFreeFileReport(report);
}

#define SCAN_BATCH_MAX_HASHES 50

VOID DispatchVirusTotalBatch(
    _In_count_(Count) PSCAN_ITEM* Items,
    _In_ ULONG Count,
    _In_ PLARGE_INTEGER SystemTime,
    _In_ PLARGE_INTEGER LimitedUntil
    )
{
    PULONG itemStatus;
    PULONG64 itemMalicious;
    PULONG64 itemUndetected;
    PBOOLEAN itemProcessed;
    PPH_STRING uniqueHashes[SCAN_BATCH_MAX_HASHES];
    PULONG itemsInChunk;
    BOOLEAN downgrade = FALSE;

    if (Count == 0)
        return;

    itemStatus = PhAllocateZero(sizeof(ULONG) * Count);
    itemMalicious = PhAllocateZero(sizeof(ULONG64) * Count);
    itemUndetected = PhAllocateZero(sizeof(ULONG64) * Count);
    itemProcessed = PhAllocateZero(sizeof(BOOLEAN) * Count);
    itemsInChunk = PhAllocate(sizeof(ULONG) * Count);

    for (;;)
    {
        PVIRUSTOTAL_FILE_REPORT_BATCH batch = NULL;
        ULONG uniqueCount = 0;
        ULONG chunkItemCount = 0;
        NTSTATUS status;

        for (ULONG i = 0; i < Count && uniqueCount < SCAN_BATCH_MAX_HASHES; i++)
        {
            BOOLEAN found = FALSE;

            if (itemProcessed[i])
                continue;
            if (!Items[i]->FileHash->Sha256)
                continue;

            for (ULONG j = 0; j < uniqueCount; j++)
            {
                if (PhEqualString(Items[i]->FileHash->Sha256, uniqueHashes[j], TRUE))
                {
                    found = TRUE;
                    break;
                }
            }
            if (!found)
                uniqueHashes[uniqueCount++] = Items[i]->FileHash->Sha256;

            itemsInChunk[chunkItemCount++] = i;
            itemProcessed[i] = TRUE;
        }

        if (chunkItemCount == 0)
            break;

        status = VirusTotalRequestFileReportBatch(uniqueHashes, uniqueCount, &batch);

        if (!NT_SUCCESS(status) || !batch)
        {
            // Transport failure — leave itemStatus = 0 for this chunk (no-response path)
        }
        else if (batch->HttpStatus == 200)
        {
            for (ULONG k = 0; k < chunkItemCount; k++)
            {
                ULONG i = itemsInChunk[k];
                for (ULONG j = 0; j < batch->Count; j++)
                {
                    if (batch->Entries[j].Sha256 &&
                        PhEqualString(Items[i]->FileHash->Sha256, batch->Entries[j].Sha256, TRUE))
                    {
                        itemStatus[i] = batch->Entries[j].HttpStatus;
                        itemMalicious[i] = batch->Entries[j].Malicious;
                        itemUndetected[i] = batch->Entries[j].Undetected;
                        break;
                    }
                }
            }
        }
        else if (batch->HttpStatus == 429)
        {
            for (ULONG k = 0; k < chunkItemCount; k++)
                itemStatus[itemsInChunk[k]] = 429;
        }
        else if (batch->HttpStatus == 401 || batch->HttpStatus == 403)
        {
            for (ULONG k = 0; k < chunkItemCount; k++)
                itemStatus[itemsInChunk[k]] = batch->HttpStatus;
            VirusTotalFreeFileReportBatch(batch);
            break;
        }
        else if (batch->HttpStatus == 404)
        {
            ScanVirusTotalBatchDisabled = TRUE;
            downgrade = TRUE;
            for (ULONG k = 0; k < chunkItemCount; k++)
                itemProcessed[itemsInChunk[k]] = FALSE;
            VirusTotalFreeFileReportBatch(batch);
            break;
        }
        // else 5xx / unknown — leave itemStatus = 0 (no-response path)

        if (batch)
            VirusTotalFreeFileReportBatch(batch);
    }

    for (ULONG i = 0; i < Count; i++)
    {
        if (downgrade && !itemProcessed[i])
            ProcessVirusTotal(Items[i]);
        else
            ApplyVirusTotalReport(Items[i], itemStatus[i], itemMalicious[i], itemUndetected[i], SystemTime, LimitedUntil);
    }

    PhFree(itemsInChunk);
    PhFree(itemProcessed);
    PhFree(itemUndetected);
    PhFree(itemMalicious);
    PhFree(itemStatus);
}

VOID DispatchHybridAnalysisBatch(
    _In_count_(Count) PSCAN_ITEM* Items,
    _In_ ULONG Count,
    _In_ PLARGE_INTEGER SystemTime,
    _In_ PLARGE_INTEGER LimitedUntil
    )
{
    PULONG itemStatus;
    PULONG64 itemMultiscan;
    PULONG64 itemThreatScore;
    PPH_STRING* itemVxFamily;
    PPH_STRING* itemVerdict;
    PBOOLEAN itemProcessed;
    PPH_STRING uniqueHashes[SCAN_BATCH_MAX_HASHES];
    PULONG itemsInChunk;
    BOOLEAN downgrade = FALSE;

    if (Count == 0)
        return;

    itemStatus = PhAllocateZero(sizeof(ULONG) * Count);
    itemMultiscan = PhAllocateZero(sizeof(ULONG64) * Count);
    itemThreatScore = PhAllocateZero(sizeof(ULONG64) * Count);
    itemVxFamily = PhAllocateZero(sizeof(PPH_STRING) * Count);
    itemVerdict = PhAllocateZero(sizeof(PPH_STRING) * Count);
    itemProcessed = PhAllocateZero(sizeof(BOOLEAN) * Count);
    itemsInChunk = PhAllocate(sizeof(ULONG) * Count);

    for (;;)
    {
        PHYBRIDANALYSIS_FILE_REPORT_BATCH batch = NULL;
        ULONG uniqueCount = 0;
        ULONG chunkItemCount = 0;
        NTSTATUS status;

        for (ULONG i = 0; i < Count && uniqueCount < SCAN_BATCH_MAX_HASHES; i++)
        {
            BOOLEAN found = FALSE;

            if (itemProcessed[i])
                continue;
            if (!Items[i]->FileHash->Sha256)
                continue;

            for (ULONG j = 0; j < uniqueCount; j++)
            {
                if (PhEqualString(Items[i]->FileHash->Sha256, uniqueHashes[j], TRUE))
                {
                    found = TRUE;
                    break;
                }
            }
            if (!found)
                uniqueHashes[uniqueCount++] = Items[i]->FileHash->Sha256;

            itemsInChunk[chunkItemCount++] = i;
            itemProcessed[i] = TRUE;
        }

        if (chunkItemCount == 0)
            break;

        status = HybridAnalysisRequestFileReportBatch(uniqueHashes, uniqueCount, &batch);

        if (!NT_SUCCESS(status) || !batch)
        {
            // Transport failure — leave itemStatus = 0 for this chunk (no-response path)
        }
        else if (batch->HttpStatus == 200)
        {
            for (ULONG k = 0; k < chunkItemCount; k++)
            {
                ULONG i = itemsInChunk[k];
                for (ULONG j = 0; j < batch->Count; j++)
                {
                    if (batch->Entries[j].Sha256 &&
                        PhEqualString(Items[i]->FileHash->Sha256, batch->Entries[j].Sha256, TRUE))
                    {
                        itemStatus[i] = batch->Entries[j].HttpStatus;
                        itemMultiscan[i] = batch->Entries[j].MultiscanResult;
                        itemThreatScore[i] = batch->Entries[j].ThreatScore;
                        if (batch->Entries[j].VxFamily)
                            PhSetReference(&itemVxFamily[i], batch->Entries[j].VxFamily);
                        if (batch->Entries[j].Verdict)
                            PhSetReference(&itemVerdict[i], batch->Entries[j].Verdict);
                        break;
                    }
                }
            }
        }
        else if (batch->HttpStatus == 429)
        {
            for (ULONG k = 0; k < chunkItemCount; k++)
                itemStatus[itemsInChunk[k]] = 429;
        }
        else if (batch->HttpStatus == 401 || batch->HttpStatus == 403)
        {
            for (ULONG k = 0; k < chunkItemCount; k++)
                itemStatus[itemsInChunk[k]] = batch->HttpStatus;
            HybridAnalysisFreeFileReportBatch(batch);
            break;
        }
        else if (batch->HttpStatus == 404)
        {
            ScanHybridAnalysisBatchDisabled = TRUE;
            downgrade = TRUE;
            for (ULONG k = 0; k < chunkItemCount; k++)
                itemProcessed[itemsInChunk[k]] = FALSE;
            HybridAnalysisFreeFileReportBatch(batch);
            break;
        }
        // else 5xx / unknown — leave itemStatus = 0 (no-response path)

        if (batch)
            HybridAnalysisFreeFileReportBatch(batch);
    }

    for (ULONG i = 0; i < Count; i++)
    {
        if (downgrade && !itemProcessed[i])
        {
            ProcessHybridAnalysis(Items[i]);
        }
        else
        {
            PPH_STRING vx = itemVxFamily[i] ? PhReferenceObject(itemVxFamily[i]) : PhReferenceEmptyString();
            PPH_STRING vd = itemVerdict[i] ? PhReferenceObject(itemVerdict[i]) : PhReferenceEmptyString();

            ApplyHybridAnalysisReport(Items[i], itemStatus[i], itemMultiscan[i], vx, itemThreatScore[i], vd, SystemTime, LimitedUntil);

            PhDereferenceObject(vx);
            PhDereferenceObject(vd);
        }

        PhClearReference(&itemVxFamily[i]);
        PhClearReference(&itemVerdict[i]);
    }

    PhFree(itemsInChunk);
    PhFree(itemProcessed);
    PhFree(itemVerdict);
    PhFree(itemVxFamily);
    PhFree(itemThreatScore);
    PhFree(itemMultiscan);
    PhFree(itemStatus);
}

VOID ProcessScanItems(
    _In_count_(Count) PSCAN_ITEM* Items,
    _In_ ULONG Count
    )
{
    NTSTATUS status;
    LARGE_INTEGER systemTime;
    LARGE_INTEGER vtLimitedUntil;
    LARGE_INTEGER haLimitedUntil;
    PSCAN_ITEM* singletons;
    PSCAN_ITEM* vtBatch;
    PSCAN_ITEM* haBatch;
    ULONG singletonCount = 0;
    ULONG vtBatchCount = 0;
    ULONG haBatchCount = 0;
    BOOLEAN vtAuthFlag;
    BOOLEAN haAuthFlag;

    if (Count == 0)
        return;

    singletons = PhAllocate(sizeof(PSCAN_ITEM) * Count);
    vtBatch = PhAllocate(sizeof(PSCAN_ITEM) * Count);
    haBatch = PhAllocate(sizeof(PSCAN_ITEM) * Count);

    PhQuerySystemTime(&systemTime);
    vtLimitedUntil.QuadPart = ReadNoFence64(&ScanVirusTotalRateLimitedUntil);
    haLimitedUntil.QuadPart = ReadNoFence64(&ScanHybridAnalysisRateLimitedUntil);
    vtAuthFlag = (BOOLEAN)ReadAcquire(&ScanVirusTotalUnauthorized);
    haAuthFlag = (BOOLEAN)ReadAcquire(&ScanHybridAnalysisUnauthorized);

    for (ULONG i = 0; i < Count; i++)
    {
        PSCAN_ITEM item = Items[i];

        if (ReadAcquire8(&item->Abort))
            continue;

        PhAcquireQueuedLockShared(&item->FileHash->Lock);
        status = item->FileHash->Status;
        PhReleaseQueuedLockShared(&item->FileHash->Lock);

        if (status == STATUS_FILE_TOO_LARGE)
        {
            SetScanResult(item, PhReferenceObject(ScanFileTooLarge));
            continue;
        }
        if (!NT_SUCCESS(status))
            continue;

        if (item->Type == SCAN_TYPE_VIRUSTOTAL)
        {
            if (TryApplyVirusTotalCacheHit(item, &systemTime))
                continue;
            if (FlagOn(item->Flags, SCAN_FLAG_LOCAL_ONLY))
                continue;
            if (vtAuthFlag)
            {
                WriteNoFence64(&item->Expiry.QuadPart, LONG64_MAX);
                SetScanResult(item, PhReferenceObject(ScanUnauthorizedString));
                continue;
            }

            if (!PhIsNullOrEmptyString(ScanVirusTotalPAT) || ScanVirusTotalBatchDisabled)
                singletons[singletonCount++] = item;
            else
                vtBatch[vtBatchCount++] = item;
        }
        else if (item->Type == SCAN_TYPE_HYBRIDANALYSIS)
        {
            if (TryApplyHybridAnalysisCacheHit(item, &systemTime))
                continue;
            if (FlagOn(item->Flags, SCAN_FLAG_LOCAL_ONLY))
                continue;
            if (haAuthFlag)
            {
                WriteNoFence64(&item->Expiry.QuadPart, LONG64_MAX);
                SetScanResult(item, PhReferenceObject(ScanUnauthorizedString));
                continue;
            }

            if (!PhIsNullOrEmptyString(ScanHybridAnalysisPAT) || ScanHybridAnalysisBatchDisabled)
                singletons[singletonCount++] = item;
            else
                haBatch[haBatchCount++] = item;
        }
    }

    for (ULONG i = 0; i < singletonCount; i++)
    {
        if (singletons[i]->Type == SCAN_TYPE_VIRUSTOTAL)
            ProcessVirusTotal(singletons[i]);
        else if (singletons[i]->Type == SCAN_TYPE_HYBRIDANALYSIS)
            ProcessHybridAnalysis(singletons[i]);
    }

    if (vtBatchCount > 0)
        DispatchVirusTotalBatch(vtBatch, vtBatchCount, &systemTime, &vtLimitedUntil);
    if (haBatchCount > 0)
        DispatchHybridAnalysisBatch(haBatch, haBatchCount, &systemTime, &haLimitedUntil);

    for (ULONG i = 0; i < Count; i++)
    {
        PSCAN_ITEM item = Items[i];

        if (ReadAcquire8(&item->Abort))
            continue;

        if (item->Result == ScanScanningString)
        {
            if (item->PreviousResult)
                SetScanResult(item, PhReferenceObject(item->PreviousResult));
            else
                SetScanResult(item, PhReferenceEmptyString());
        }

        if (item->Callback)
        {
            item->Callback(
                item->Type,
                item->FileHash->FileName,
                item->FileHash,
                item->Result,
                item->CallbackContext
                );
        }
    }

    PhFree(haBatch);
    PhFree(vtBatch);
    PhFree(singletons);
}

VOID ProcessScanItemsSubmit(
    _In_count_(Count) PSCAN_ITEM* Items,
    _In_ ULONG Count
    )
{
    PPH_STRING* ids = PhAllocateZero(sizeof(PPH_STRING) * Count);
    PBOOLEAN gated = PhAllocateZero(sizeof(BOOLEAN) * Count);

    for (ULONG i = 0; i < Count; i++)
    {
        PSCAN_ITEM item = Items[i];
        PPH_STRING id = NULL;
        BOOLEAN finished = FALSE;

        //
        // Only support Hybrid Analysis submissions for now.
        //
        NT_ASSERT(item->Type == SCAN_TYPE_HYBRIDANALYSIS);

        if (ReadAcquire8(&item->Abort))
            continue;

        if (InterlockedExchange8(&item->FileHash->SubmitGate, TRUE))
            continue;

        gated[i] = TRUE;

        if (NT_SUCCESS(HybridAnalysisSubmitFile(
            item->FileHash->FileName,
            ScanHybridAnalysisPAT,
            &id,
            &finished
            )))
        {
            if (!finished)
            {
                ids[i] = PhReferenceObject(id);
                SetScanResult(item, PhReferenceObject(ScanAnalyzingString));
            }
        }

        PhClearReference(&id);
    }

    for (ULONG check = 0; check < RTL_NUMBER_OF(ScanSubmitCheckDelays); check++)
    {
        BOOLEAN pending = FALSE;

        for (ULONG i = 0; i < Count; i++)
        {
            if (ids[i])
                pending = TRUE;
        }

        if (!pending)
            break;

        PhDelayExecution(ScanSubmitCheckDelays[check]);

        for (ULONG i = 0; i < Count; i++)
        {
            BOOLEAN finished;

            if (!ids[i])
                continue;

            if (ReadAcquire8(&Items[i]->Abort))
            {
                PhClearReference(&ids[i]);
                continue;
            }

            if (NT_SUCCESS(HybridAnalysisSubmitFinished(
                ids[i],
                ScanHybridAnalysisPAT,
                &finished
                )))
            {
                if (!finished)
                    continue;
            }

            PhClearReference(&ids[i]);
        }
    }

    for (ULONG i = 0; i < Count; i++)
    {
        PSCAN_ITEM item = Items[i];

        if (gated[i])
            WriteRelease8(&item->FileHash->SubmitGate, FALSE);

        if (ReadAcquire8(&item->Abort))
            continue;

        ClearFlag(item->Flags, SCAN_FLAG_SUBMIT);
        SetFlag(item->Flags, SCAN_FLAG_SUBMITTED);
        WriteRelease8(&item->FileHash->Submitted, TRUE);
        PhReferenceObject(item);
        if (!RtlInterlockedPushEntrySList(&ScanItemQueueListHead, &item->Entry))
            PhQueueItemWorkQueue(&ScanItemWorkQueue, ScanItemWorkerRoutine, NULL);
    }

    for (ULONG i = 0; i < Count; i++)
        PhClearReference(&ids[i]);

    PhFree(gated);
    PhFree(ids);
}

int _cdecl CompareScanHashPointers(
    _In_opt_ void* Context,
    _In_ const void* Lhs,
    _In_ const void* Rhs
    )
{
    PSCAN_HASH hashLhs = *(PSCAN_HASH*)Lhs;
    PSCAN_HASH hashRhs = *(PSCAN_HASH*)Rhs;

    UNREFERENCED_PARAMETER(Context);

    return uintptrcmp((ULONG_PTR)hashLhs, (ULONG_PTR)hashRhs);
}

typedef enum _SCAN_READ_STATE
{
    ScanReadIdle,
    ScanReadPending,
    ScanReadComplete,
} SCAN_READ_STATE, *PSCAN_READ_STATE;

#define SCAN_READ_BUFFER_SIZE (16 * 1024)

typedef struct _PROCESS_SCAN_HASH_CONTEXT
{
    PSCAN_HASH ScanHash;
    HANDLE FileHandle;
    ULONG ActiveIndex;
    LONG ReadState;
    LARGE_INTEGER ReadOffset;
    IO_STATUS_BLOCK IoStatusBlock;
    BOOLEAN HashFinished;
    BYTE HashBuffer[256 / 8];
    PBYTE ReadBuffer;
} PROCESS_SCAN_HASH_CONTEXT, *PPROCESS_SCAN_HASH_CONTEXT;

VOID CreateProcessScanHashContexts(
    _In_count_(Count) PSCAN_HASH* Hashes,
    _In_ ULONG Count,
    _Outptr_result_buffer_all_(*ContextsCount) PPROCESS_SCAN_HASH_CONTEXT* Contexts,
    _Out_ PULONG ContextsCount
    )
{
    PPROCESS_SCAN_HASH_CONTEXT contexts = NULL;
    ULONG contextsCount = 0;
    PSCAN_HASH lastScanHash = NULL;

    NT_ASSERT(Count > 0);

    //
    // N.B. Scan hash objects are shared between items. Sort the array of
    // pointers to ensure that same items are adjacent, which allows for
    // deduplication based on the pointer. Then return a deduplicated array of
    // contexts.
    //
    qsort_s(Hashes, Count, sizeof(PSCAN_HASH), CompareScanHashPointers, NULL);

    contexts = PhAllocateZero(Count * sizeof(PROCESS_SCAN_HASH_CONTEXT));

    for (ULONG i = 0; i < Count; i++)
    {
        contexts[i].ActiveIndex = ULONG_MAX;

        if (Hashes[i] != lastScanHash)
        {
            contexts[contextsCount].ScanHash = Hashes[i];
            lastScanHash = Hashes[i];
            contextsCount++;
        }
    }

    *Contexts = contexts;
    *ContextsCount = contextsCount;
}

_Function_class_(IO_APC_ROUTINE)
static VOID NTAPI ProcessScanHashApcRoutine(
    _In_ PVOID ApcContext,
    _In_ PIO_STATUS_BLOCK IoStatusBlock,
    _In_ ULONG Reserved
    )
{
    PPROCESS_SCAN_HASH_CONTEXT context = (PPROCESS_SCAN_HASH_CONTEXT)ApcContext;

    WriteRelease(&context->ReadState, ScanReadComplete);
}

VOID ProcessScanHashes(
    _In_count_(Count) PSCAN_HASH* Hashes,
    _In_ ULONG Count
    )
{
    NTSTATUS status;
    PPROCESS_SCAN_HASH_CONTEXT contexts;
    ULONG count;
    BCRYPT_ALG_HANDLE algorithmHandle;
    ULONG activeCount;
    BCRYPT_HASH_HANDLE multiHashHandle = NULL;
    BCRYPT_MULTI_HASH_OPERATION* hashOps = NULL;

    CreateProcessScanHashContexts(Hashes, Count, &contexts, &count);

    if (!NT_SUCCESS(status = BCryptOpenAlgorithmProvider_I(
        &algorithmHandle,
        BCRYPT_SHA256_ALGORITHM,
        NULL,
        BCRYPT_MULTI_FLAG
        )))
    {
        algorithmHandle = NULL;
    }

    activeCount = 0;
    for (ULONG i = 0; i < count; i++)
    {
        PPROCESS_SCAN_HASH_CONTEXT context = &contexts[i];
        HANDLE fileHandle;
        LARGE_INTEGER fileSize;

        //
        // N.B. Hashes are intentionally locked sequentially to avoid duplicate
        // work. They are released when we're finished. This is to avoid doing
        // the same expensive hash calculation multiple times for the same file.
        //
        _Analysis_assume_lock_not_held_(&context->ScanHash->Lock);
        PhAcquireQueuedLockExclusive(&context->ScanHash->Lock);
        if (context->ScanHash->Status != STATUS_PENDING)
        {
            PhReleaseQueuedLockExclusive(&context->ScanHash->Lock);
            continue;
        }

        if (!NT_SUCCESS(status = PhCreateFileWin32(
            &fileHandle,
            PhGetString(context->ScanHash->FileName),
            FILE_READ_DATA | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SEQUENTIAL_ONLY
            )))
        {
            context->ScanHash->Status = status;
            PhReleaseQueuedLockExclusive(&context->ScanHash->Lock);
            continue;
        }

        if (!NT_SUCCESS(status = PhGetFileSize(fileHandle, &fileSize)))
        {
            context->ScanHash->Status = status;
            PhReleaseQueuedLockExclusive(&context->ScanHash->Lock);
            NtClose(fileHandle);
            continue;
        }

        if (fileSize.QuadPart > ScanMaxFileSize)
        {
            context->ScanHash->Status = STATUS_FILE_TOO_LARGE;
            PhReleaseQueuedLockExclusive(&context->ScanHash->Lock);
            NtClose(fileHandle);
            continue;
        }

        //
        // Fast-path through the driver. The kernel driver caches file hashes in
        // kernel purge extended attributes. This means that the hash of the
        // file does not need recalculated every time. A cache-hit here
        // significantly reduces the time taken and required I/O.
        //
        if (KsiLevel() == KphLevelMax)
        {
            KPH_HASH_INFORMATION hashInfo;

            hashInfo.Algorithm = KphHashAlgorithmSha256;

            if (NT_SUCCESS(status = KsiQueryHashInformationFile(fileHandle, &hashInfo, sizeof(hashInfo))))
            {
                context->ScanHash->Sha256 = PhBufferToHexString(hashInfo.Hash, hashInfo.Length);;
                context->ScanHash->Status = STATUS_SUCCESS;
                PhReleaseQueuedLockExclusive(&context->ScanHash->Lock);
                NtClose(fileHandle);
                continue;
            }
        }

        if (!algorithmHandle)
        {
            context->ScanHash->Status = STATUS_UNSUCCESSFUL;
            PhReleaseQueuedLockExclusive(&context->ScanHash->Lock);
            NtClose(fileHandle);
            continue;
        }

        //
        // Keep the hash item locked while we go batch hash.
        //
        context->FileHandle = fileHandle;
        context->ActiveIndex = activeCount;
        context->ReadBuffer = PhAllocate(SCAN_READ_BUFFER_SIZE);
        activeCount++;
    }

    if (activeCount == 0)
        goto CleanupExit;

    if (!NT_SUCCESS(status = BCryptCreateMultiHash_I(
        algorithmHandle,
        &multiHashHandle,
        activeCount,
        NULL,
        0,
        NULL,
        0,
        0
        )))
    {
        goto CleanupExit;
    }

    hashOps = PhAllocate(activeCount * sizeof(BCRYPT_MULTI_HASH_OPERATION));

    for (;;)
    {
        ULONG countOps = 0;
        ULONG finishedCount = 0;
        ULONG pendingCount = 0;

        for (ULONG i = 0; i < count; i++)
        {
            PPROCESS_SCAN_HASH_CONTEXT context = &contexts[i];

            if (context->ActiveIndex == ULONG_MAX || context->HashFinished)
                continue;

            NT_ASSERT(context->FileHandle);

            if (InterlockedCompareExchange(
                &context->ReadState,
                ScanReadPending,
                ScanReadIdle
                ) == ScanReadIdle)
            {
                status = NtReadFile(
                    context->FileHandle,
                    NULL,
                    ProcessScanHashApcRoutine,
                    context,
                    &context->IoStatusBlock,
                    context->ReadBuffer,
                    SCAN_READ_BUFFER_SIZE,
                    &context->ReadOffset,
                    NULL
                    );
                if (!NT_VERIFY(status == STATUS_PENDING))
                {
                    context->IoStatusBlock.Status = status;
                    WriteNoFence(&context->ReadState, ScanReadComplete);
                }
            }
        }

        for (ULONG i = 0; i < count; i++)
        {
            PPROCESS_SCAN_HASH_CONTEXT context = &contexts[i];
            SCAN_READ_STATE readState;

            if (context->ActiveIndex == ULONG_MAX)
                continue;

            NT_ASSERT(context->FileHandle);

            if (context->HashFinished)
            {
                finishedCount++;
                continue;
            }

            readState = ReadAcquire(&context->ReadState);

            if (readState == ScanReadPending)
            {
                pendingCount++;
                continue;
            }

            NT_ASSERT(readState == ScanReadComplete);

            if (!NT_SUCCESS(context->IoStatusBlock.Status) || context->IoStatusBlock.Information == 0)
            {
                context->HashFinished = TRUE;
                finishedCount++;

                hashOps[countOps].iHash = context->ActiveIndex;
                hashOps[countOps].hashOperation = BCRYPT_HASH_OPERATION_FINISH_HASH;
                hashOps[countOps].pbBuffer = context->HashBuffer;
                hashOps[countOps].cbBuffer = sizeof(context->HashBuffer);
                countOps++;
            }
            else
            {
                WriteNoFence(&context->ReadState, ScanReadIdle);
                context->ReadOffset.QuadPart += context->IoStatusBlock.Information;

                hashOps[countOps].iHash = context->ActiveIndex;
                hashOps[countOps].hashOperation = BCRYPT_HASH_OPERATION_HASH_DATA;
                hashOps[countOps].pbBuffer = context->ReadBuffer;
                hashOps[countOps].cbBuffer = (ULONG)context->IoStatusBlock.Information;
                countOps++;
            }
        }

        if (countOps > 0)
        {
            NT_VERIFY(NT_SUCCESS(BCryptProcessMultiOperations_I(
                multiHashHandle,
                BCRYPT_OPERATION_TYPE_HASH,
                hashOps,
                countOps * sizeof(BCRYPT_MULTI_HASH_OPERATION),
                0
                )));
        }

        if (finishedCount >= activeCount)
            break;

        if (pendingCount > 0)
        {
            LARGE_INTEGER timeout;

            //
            // N.B. Alertable wait to drain I/O completion APCs.
            //
            PhDelayExecutionEx(TRUE, PhTimeoutFromMilliseconds(&timeout, 100));
        }
    }

CleanupExit:

    for (ULONG i = count; i > 0; i--)
    {
        PPROCESS_SCAN_HASH_CONTEXT context = &contexts[i - 1];

        if (context->ReadBuffer)
        {
            PhFree(context->ReadBuffer);
            context->ReadBuffer = NULL;
        }

        if (!context->FileHandle)
            continue;

        if (context->HashFinished)
        {
            context->ScanHash->Sha256 = PhBufferToHexString(context->HashBuffer, sizeof(context->HashBuffer));
            context->ScanHash->Status = STATUS_SUCCESS;
        }
        else if (context->ScanHash->Status == STATUS_PENDING)
        {
            context->ScanHash->Status = STATUS_UNSUCCESSFUL;
        }

        _Analysis_assume_lock_acquired_(&context->ScanHash->Lock);
        PhReleaseQueuedLockExclusive(&context->ScanHash->Lock);

        NtClose(context->FileHandle);
        context->FileHandle = NULL;
    }

    if (hashOps)
        PhFree(hashOps);

    if (multiHashHandle)
        BCryptDestroyHash_I(multiHashHandle);

    if (algorithmHandle)
        BCryptCloseAlgorithmProvider_I(algorithmHandle, 0);

    PhFree(contexts);
}

VOID ProcessScanItemsList(
    _In_ PSLIST_ENTRY First
    )
{
    ULONG count;
    PSCAN_ITEM* scanItems;
    PSCAN_HASH* scanHashes;

    count = 0;
    for (PSLIST_ENTRY entry = First; entry; entry = entry->Next)
        count++;

    scanItems = PhAllocate(count * sizeof(PSCAN_ITEM));
    scanHashes = PhAllocate(count * sizeof(PSCAN_HASH));
    count = 0;
    for (PSLIST_ENTRY entry = First; entry; entry = entry->Next)
    {
        scanItems[count] = CONTAINING_RECORD(entry, SCAN_ITEM, Entry);
        scanHashes[count] = scanItems[count]->FileHash;
        count++;
    }

    ProcessScanHashes(scanHashes, count);
    ProcessScanItems(scanItems, count);

    for (ULONG i = 0 ; i < count; i++)
        PhDereferenceObject(scanItems[i]);

    PhFree(scanHashes);
    PhFree(scanItems);
}

VOID ProcessScanItemsSubmitList(
    _In_ PSLIST_ENTRY First
    )
{
    ULONG count;
    PSCAN_ITEM* scanItems;

    count = 0;
    for (PSLIST_ENTRY entry = First; entry; entry = entry->Next)
        count++;

    scanItems = PhAllocate(count * sizeof(PSCAN_ITEM));
    count = 0;
    for (PSLIST_ENTRY entry = First; entry; entry = entry->Next)
    {
        scanItems[count] = CONTAINING_RECORD(entry, SCAN_ITEM, Entry);
        count++;
    }

    ProcessScanItemsSubmit(scanItems, count);

    for (ULONG i = 0; i < count; i++)
        PhDereferenceObject(scanItems[i]);

    PhFree(scanItems);
}

PSCAN_ITEM CreateAndEnqueueScanItem(
    _In_ PSCAN_CONTEXT Context,
    _In_ SCAN_TYPE Type,
    _In_ ULONG Flags,
    _In_ BOOLEAN PriorityQueue,
    _In_opt_ PPH_STRING PreviousResult,
    _In_opt_ PSCAN_COMPLETE_CALLBACK Callback,
    _In_opt_ PVOID CallbackContext
    )
{
    PSCAN_ITEM item;

    item = PhCreateObject(sizeof(SCAN_ITEM), ScanItemObjectType);
    RtlZeroMemory(item, sizeof(SCAN_ITEM));

    PhInitializeQueuedLock(&item->Lock);
    item->Type = Type;
    item->Flags = Flags;
    item->FileHash = PhReferenceObject(Context->FileHash);
    item->Result = PhReferenceObject(ScanScanningString);
    if (PreviousResult)
        item->PreviousResult = PhReferenceObject(PreviousResult);
    item->Callback = Callback;
    item->CallbackContext = CallbackContext;
    item->Expiry.QuadPart = LONG64_MAX;

    PhReferenceObject(item);
    if (PriorityQueue)
    {
        if (!RtlInterlockedPushEntrySList(&ScanItemPriorityQueueListHead, &item->Entry))
            PhQueueItemWorkQueue(&ScanItemWorkPriorityQueue, ScanItemPriorityWorkerRoutine, NULL);
    }
    else
    {
        if (!RtlInterlockedPushEntrySList(&ScanItemQueueListHead, &item->Entry))
            PhQueueItemWorkQueue(&ScanItemWorkQueue, ScanItemWorkerRoutine, NULL);
    }

    return item;
}

NTSTATUS GetScanFileId(
    _In_ PPH_STRING FileName,
    _Out_ PSCAN_FILE_ID FileId
    )
{
    static const PH_STRINGREF volumePrefix = PH_STRINGREF_INIT(L"Volume{");
    NTSTATUS status;
    WCHAR volumePathName[MAX_PATH];
    WCHAR mountPoint[MAX_PATH];
    PH_STRINGREF mountPointRef;
    PH_STRINGREF firstPart;
    PH_STRINGREF secondPart;
    UNICODE_STRING volumeGuidString;
    HANDLE fileHandle;
    FILE_ID_INFORMATION fileIdInfo;
    GUID volumeGuid;

    memset(FileId, 0, sizeof(SCAN_FILE_ID));

    if (NT_SUCCESS(status = PhCreateFileWin32(
        &fileHandle,
        PhGetString(FileName),
        FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
        )))
    {
        status = PhGetFileId(fileHandle, &fileIdInfo);
        NtClose(fileHandle);
    }

    if (!NT_SUCCESS(status))
        return status;

    if (!GetVolumePathNameW(PhGetString(FileName), volumePathName, RTL_NUMBER_OF(volumePathName)))
        return STATUS_UNSUCCESSFUL;
    if (!GetVolumeNameForVolumeMountPointW(volumePathName, mountPoint, RTL_NUMBER_OF(mountPoint)))
        return STATUS_UNSUCCESSFUL;
    PhInitializeStringRef(&mountPointRef, mountPoint);
    if (!PhSplitStringRefAtString(&mountPointRef, &volumePrefix, FALSE, &firstPart, &secondPart))
        return STATUS_UNSUCCESSFUL;
    if (!PhSplitStringRefAtChar(&secondPart, L'}', &firstPart, &secondPart))
        return STATUS_UNSUCCESSFUL;
    firstPart.Buffer -= 1;
    firstPart.Length += (sizeof(WCHAR) * 2);
    if (!PhStringRefToUnicodeString(&firstPart, &volumeGuidString))
        return STATUS_UNSUCCESSFUL;
    if (!NT_SUCCESS(status = RtlGUIDFromString(&volumeGuidString, &volumeGuid)))
        return status;

    memcpy(&FileId->VolumeGuid, &volumeGuid, sizeof(GUID));
    memcpy(&FileId->FileId, &fileIdInfo.FileId, sizeof(FILE_ID_128));

    return status;
}

_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
BOOLEAN NTAPI ScanHashHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PSCAN_HASH hash1 = *((PSCAN_HASH*)Entry1);
    PSCAN_HASH hash2 = *((PSCAN_HASH*)Entry2);

    return (memcmp(&hash1->FileId, &hash2->FileId, sizeof(SCAN_FILE_ID)) == 0);
}

_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
ULONG NTAPI ScanHashHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    PSCAN_HASH hash = *((PSCAN_HASH*)Entry);

    return PhHashBytes((PUCHAR)&hash->FileId, sizeof(SCAN_FILE_ID));
}

PSCAN_HASH GetScanHash(
    _In_ PPH_STRING FileName
    )
{
    PSCAN_HASH scanHash;
    BOOLEAN haveFileId = FALSE;
    SCAN_FILE_ID fileId;

    if (NT_SUCCESS(GetScanFileId(FileName, &fileId)))
        haveFileId = TRUE;

    PhAcquireQueuedLockExclusive(&ScanHashHashtableLock);

    if (haveFileId)
    {
        PSCAN_HASH* entry;
        C_ASSERT(FIELD_OFFSET(SCAN_HASH, FileId) == 0);
        scanHash = (PSCAN_HASH)&fileId;
        entry = PhFindEntryHashtable(ScanHashHashtable, &scanHash);
        if (entry)
        {
            scanHash = *entry;
            PhReferenceObject(scanHash);
            goto CleanupExit;
        }
    }

    scanHash = PhCreateObject(sizeof(SCAN_HASH), ScanHashObjectType);
    RtlZeroMemory(scanHash, sizeof(SCAN_HASH));
    PhInitializeQueuedLock(&scanHash->Lock);
    scanHash->FileName = PhReferenceObject(FileName);
    scanHash->Status = STATUS_PENDING;

    if (haveFileId)
    {
        memcpy(&scanHash->FileId, &fileId, sizeof(SCAN_FILE_ID));
        PhReferenceObject(scanHash);
        PhAddEntryHashtable(ScanHashHashtable, &scanHash);
    }

CleanupExit:

    PhReleaseQueuedLockExclusive(&ScanHashHashtableLock);

    return scanHash;
}

VOID ReapScanHashCache(
    VOID
    )
{
    PSCAN_HASH* scanHash;
    ULONG enumerationKey = 0;
    PPH_LIST reapList = PhCreateList(10);

    PhAcquireQueuedLockExclusive(&ScanHashHashtableLock);

    while (PhEnumHashtable(ScanHashHashtable, (PVOID*)&scanHash, &enumerationKey))
    {
        if (PhGetObjectRefCount(*scanHash) == 1)
            PhAddItemList(reapList, *scanHash);
    }

    for (ULONG i = 0; i < reapList->Count; i++)
        PhRemoveEntryHashtable(ScanHashHashtable, &reapList->Items[i]);

    PhReleaseQueuedLockExclusive(&ScanHashHashtableLock);

    for (ULONG i = 0; i < reapList->Count; i++)
        PhDereferenceObject(reapList->Items[i]);

    PhDereferenceObject(reapList);
}

VOID InitializeScanContext(
    _Out_ PSCAN_CONTEXT Context
    )
{
    RtlZeroMemory(Context, sizeof(SCAN_CONTEXT));
}

VOID EnqueueScanInternal(
    _In_ PSCAN_CONTEXT Context,
    _In_ SCAN_TYPE Type,
    _In_ PPH_STRING FileName,
    _In_ ULONG Flags,
    _In_ BOOLEAN PriorityQueue,
    _In_opt_ PSCAN_COMPLETE_CALLBACK Callback,
    _In_opt_ PVOID CallbackContext
    )
{
    PPH_STRING previousResult = NULL;
    PSCAN_ITEM item;

    if (!Context->FileHash)
        Context->FileHash = GetScanHash(FileName);

    if (Context->ScanItems[Type])
    {
        WriteRelease8(&Context->ScanItems[Type]->Abort, TRUE);

        if (Context->ScanItems[Type]->Result)
        {
            PhAcquireQueuedLockShared(&Context->ScanItems[Type]->Lock);
            previousResult = PhReferenceObject(Context->ScanItems[Type]->Result);
            PhReleaseQueuedLockShared(&Context->ScanItems[Type]->Lock);
        }
    }

    item = CreateAndEnqueueScanItem(
        Context,
        Type,
        Flags,
        PriorityQueue,
        previousResult,
        Callback,
        CallbackContext
        );

    PhMoveReference(&Context->ScanItems[Type], item);

    PhClearReference(&previousResult);
}

VOID EnqueueScan(
    _In_ PSCAN_CONTEXT Context,
    _In_ SCAN_TYPE Type,
    _In_ PPH_STRING FileName,
    _In_ ULONG Flags,
    _In_opt_ PSCAN_COMPLETE_CALLBACK Callback,
    _In_opt_ PVOID CallbackContext
    )
{
    EnqueueScanInternal(
        Context,
        Type,
        FileName,
        Flags,
        TRUE,
        Callback,
        CallbackContext
        );
}

BOOLEAN ScanHashEqual(
    _In_ PSCAN_HASH Hash1,
    _In_ PSCAN_HASH Hash2
    )
{
    BOOLEAN equal = FALSE;

    PhAcquireQueuedLockShared(&Hash1->Lock);
    PhAcquireQueuedLockShared(&Hash2->Lock);

    if (Hash1->Sha256 && Hash2->Sha256)
        equal = PhEqualString(Hash1->Sha256, Hash2->Sha256, FALSE);

    PhReleaseQueuedLockShared(&Hash2->Lock);
    PhReleaseQueuedLockShared(&Hash1->Lock);

    return equal;
}

VOID EvaluateScanContext(
    _In_ PLARGE_INTEGER SystemTime,
    _Inout_ PSCAN_CONTEXT Context,
    _In_ PPH_STRING FileName,
    _In_reads_(SCAN_TYPE_MAX) PULONG Flags
    )
{
    if (ScanIsFileExcluded(FileName))
        return;

    for (ULONG i = 0; i < RTL_NUMBER_OF(Context->ScanItems); i++)
    {
        if (!Context->ScanItems[i] || Context->ScanItems[i]->Expiry.QuadPart <= SystemTime->QuadPart)
        {
            EnqueueScanInternal(Context, i, FileName, Flags[i], FALSE, NULL, NULL);
        }
    }
}

VOID DeleteScanContext(
    _In_ PSCAN_CONTEXT Context
    )
{
    for (ULONG i = 0; i < RTL_NUMBER_OF(Context->ScanItems); i++)
    {
        if (Context->ScanItems[i])
        {
            WriteRelease8(&Context->ScanItems[i]->Abort, TRUE);
            PhDereferenceObject(Context->ScanItems[i]);
        }
    }

    PhClearReference(&Context->FileHash);
}

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID NTAPI ScanItemDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PSCAN_ITEM item = Object;

    PhClearReference(&item->FileHash);
    PhClearReference(&item->Result);
    PhClearReference(&item->PreviousResult);
}

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID NTAPI ScanHashDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PSCAN_HASH item = Object;

    PhClearReference(&item->FileName);
    PhClearReference(&item->Sha256);
}

BOOLEAN LoadBCrypt(
    VOID
    )
{
    PVOID baseAddress;

    if (baseAddress = PhLoadLibrary(L"bcrypt.dll"))
    {
        BCryptOpenAlgorithmProvider_I = PhGetProcedureAddress(baseAddress, "BCryptOpenAlgorithmProvider", 0);
        BCryptCloseAlgorithmProvider_I = PhGetProcedureAddress(baseAddress, "BCryptCloseAlgorithmProvider", 0);
        BCryptDestroyHash_I = PhGetProcedureAddress(baseAddress, "BCryptDestroyHash", 0);
        BCryptCreateMultiHash_I = PhGetProcedureAddress(baseAddress, "BCryptCreateMultiHash", 0);
        BCryptProcessMultiOperations_I = PhGetProcedureAddress(baseAddress, "BCryptProcessMultiOperations", 0);
    }

    return (
        BCryptOpenAlgorithmProvider_I &&
        BCryptCloseAlgorithmProvider_I &&
        BCryptDestroyHash_I &&
        BCryptCreateMultiHash_I &&
        BCryptProcessMultiOperations_I
        );
}

BOOLEAN LoadSQLite(
    VOID
    )
{
    PVOID baseAddress;

    if (baseAddress = PhLoadLibrary(L"winsqlite3.dll"))
    {
        sqlite3_open_v2_I = PhGetProcedureAddress(baseAddress, "sqlite3_open_v2", 0);
        sqlite3_close_v2_I = PhGetProcedureAddress(baseAddress, "sqlite3_close_v2", 0);
        sqlite3_exec_I = PhGetProcedureAddress(baseAddress, "sqlite3_exec", 0);
        sqlite3_prepare_v2_I = PhGetProcedureAddress(baseAddress, "sqlite3_prepare_v2", 0);
        sqlite3_finalize_I = PhGetProcedureAddress(baseAddress, "sqlite3_finalize", 0);
        sqlite3_bind_int64_I = PhGetProcedureAddress(baseAddress, "sqlite3_bind_int64", 0);
        sqlite3_bind_text16_I = PhGetProcedureAddress(baseAddress, "sqlite3_bind_text16", 0);
        sqlite3_step_I = PhGetProcedureAddress(baseAddress, "sqlite3_step", 0);
        sqlite3_reset_I = PhGetProcedureAddress(baseAddress, "sqlite3_reset", 0);
        sqlite3_column_int64_I = PhGetProcedureAddress(baseAddress, "sqlite3_column_int64", 0);
        sqlite3_column_text16_I = PhGetProcedureAddress(baseAddress, "sqlite3_column_text16", 0);
    }

    return (
        sqlite3_open_v2_I &&
        sqlite3_close_v2_I &&
        sqlite3_exec_I &&
        sqlite3_prepare_v2_I &&
        sqlite3_finalize_I &&
        sqlite3_bind_int64_I &&
        sqlite3_bind_text16_I &&
        sqlite3_step_I &&
        sqlite3_reset_I &&
        sqlite3_column_int64_I &&
        sqlite3_column_text16_I
        );
}

BOOLEAN InitializeScanning(
    VOID
    )
{
    static const PH_STRINGREF databaseFileName = PH_STRINGREF_INIT(L"scan.db");
    BOOLEAN result;
    PPH_STRING fileName;
    PPH_BYTES fileNameUTF8;
    ULONG version = 0;
    sqlite3_stmt* stmt;

    ScanVirusTotalPAT = PhGetStringSetting(SETTING_NAME_VIRUSTOTAL_DEFAULT_PAT);
    ScanHybridAnalysisPAT = PhGetStringSetting(SETTING_NAME_HYBRIDANALYSIS_DEFAULT_PAT);

    ScanScanningString = PhCreateString(L"Scanning...");
    ScanUnauthorizedString = PhCreateString(L"Unauthorized");
    ScanCleanString = PhCreateString(L"Clean");
    ScanUnknownString = PhCreateString(L"Unknown");
    ScanRateLimitedString = PhCreateString(L"Rate limited...");
    ScanFileTooLarge = PhCreateString(L"File too large");
    ScanSubmittingString = PhCreateString(L"Submitting...");
    ScanAnalyzingString = PhCreateString(L"Analyzing...");
    ScanSubmittedString = PhCreateString(L"Submitted");

    result = FALSE;
    if (!!SystemInformer_IsPortableMode())
        fileName = PhGetApplicationDirectoryFileName(&databaseFileName, FALSE);
    else
        fileName = PhGetRoamingAppDataDirectory(&databaseFileName, FALSE);
    fileNameUTF8 = PhConvertStringRefToUtf8(&fileName->sr);

    ScanItemObjectType = PhCreateObjectType(L"ScanItem", 0, ScanItemDeleteProcedure);
    ScanHashObjectType = PhCreateObjectType(L"ScanHash", 0, ScanHashDeleteProcedure);
    PhInitializeWorkQueue(&ScanItemWorkQueue, 0, 3, 500);
    PhInitializeWorkQueue(&ScanItemWorkPriorityQueue, 0, 3, 500);
    PhInitializeWorkQueue(&ScanItemSubmitWorkQueue, 0, 3, 500);
    RtlInitializeSListHead(&ScanItemQueueListHead);
    RtlInitializeSListHead(&ScanItemPriorityQueueListHead);
    RtlInitializeSListHead(&ScanItemSubmitQueueListHead);
    ScanHashHashtable = PhCreateHashtable(
        sizeof(PSCAN_HASH),
        ScanHashHashtableEqualFunction,
        ScanHashHashtableHashFunction,
        100
        );

    if (!LoadSQLite() || !LoadBCrypt())
        goto CleanupExit;

    const char* fn = fileNameUTF8->Buffer;
    int flags = SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOMUTEX;
    if (sqlite3_open_v2_I(fn, &ScanDB, flags, NULL) != SQLITE_OK)
        goto CleanupExit;

    if (sqlite3_exec_I(ScanDB, ScanDBSQL, NULL, NULL, NULL) != SQLITE_OK)
        goto CleanupExit;

    if (sqlite3_prepare_v2_I(ScanDB, "PRAGMA user_version;", -1, &stmt, NULL) == SQLITE_OK)
    {
        if (sqlite3_step_I(stmt) == SQLITE_ROW)
            version = (ULONG)sqlite3_column_int64_I(stmt, 0);
        sqlite3_finalize_I(stmt);
    }

    sqlite3_exec_I(ScanDB, "BEGIN TRANSACTION;", NULL, NULL, NULL);

    for (ULONG i = 0; i < RTL_NUMBER_OF(ScanDBVersion); i++)
    {
        CHAR pragma[64];

        if ((i + 1) > version)
        {
            if (sqlite3_exec_I(ScanDB, ScanDBVersion[i], NULL, NULL, NULL) != SQLITE_OK)
                goto CleanupExit;

            snprintf(pragma, sizeof(pragma), "PRAGMA user_version = %lu;", i + 1);
            if (sqlite3_exec_I(ScanDB, pragma, NULL, NULL, NULL) != SQLITE_OK)
                goto CleanupExit;
        }
    }

    if (sqlite3_exec_I(ScanDB, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK)
    {
        sqlite3_exec_I(ScanDB, "ROLLBACK;", NULL, NULL, NULL);
        goto CleanupExit;
    }

    result = TRUE;
    for (ULONG i = 0; i < RTL_NUMBER_OF(ScanDBSQLSmts); i++)
    {
        if (sqlite3_prepare_v2_I(
            ScanDB,
            ScanDBSQLSmts[i].Sql,
            -1,
            ScanDBSQLSmts[i].Smt,
            NULL
            ) != SQLITE_OK)
        {
            result = FALSE;
            break;
        }
    }

CleanupExit:

    PhDereferenceObject(fileName);
    PhDereferenceObject(fileNameUTF8);

    return result;
}

VOID CleanupScanning(
    VOID
    )
{
    PhAcquireQueuedLockExclusive(&ScanDBLock);

    for (ULONG i = 0; i < RTL_NUMBER_OF(ScanDBSQLSmts); i++)
    {
        if (*ScanDBSQLSmts[i].Smt)
        {
            sqlite3_finalize_I(*ScanDBSQLSmts[i].Smt);
            *ScanDBSQLSmts[i].Smt = NULL;
        }
    }

    if (ScanDB)
    {
        sqlite3_close_v2_I(ScanDB);
        ScanDB = NULL;
    }

    PhReleaseQueuedLockExclusive(&ScanDBLock);
}

/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2009-2013
 *     dmex    2016-2026
 *
 */

#define PH_ENABLE_VERIFY_CACHE
#include <ph.h>
#include <appresolver.h>
#include <mapldr.h>

#define CERT_CHAIN_PARA_HAS_EXTRA_FIELDS
#include <wintrust.h>
#include <softpub.h>

#include <verify.h>
#include <verifyp.h>

_CryptCATAdminCalcHashFromFileHandle CryptCATAdminCalcHashFromFileHandle;
_CryptCATAdminCalcHashFromFileHandle2 CryptCATAdminCalcHashFromFileHandle2;
_CryptCATAdminAcquireContext CryptCATAdminAcquireContext;
_CryptCATAdminAcquireContext2 CryptCATAdminAcquireContext2;
_CryptCATAdminEnumCatalogFromHash CryptCATAdminEnumCatalogFromHash;
_CryptCATCatalogInfoFromContext CryptCATCatalogInfoFromContext;
_CryptCATAdminReleaseCatalogContext CryptCATAdminReleaseCatalogContext;
_CryptCATAdminReleaseContext CryptCATAdminReleaseContext;
//_WTHelperProvDataFromStateData WTHelperProvDataFromStateData_I;
//_WTHelperGetProvSignerFromChain WTHelperGetProvSignerFromChain_I;
_WinVerifyTrust WinVerifyTrust_I;
typeof(&CertNameToStrW) CertNameToStr_I;
typeof(&CertGetEnhancedKeyUsage) CertGetEnhancedKeyUsage_I;
typeof(&CertDuplicateCertificateContext) CertDuplicateCertificateContext_I;
typeof(&CertFreeCertificateContext) CertFreeCertificateContext_I;

static PH_INITONCE PhpVerifyInitOnce = PH_INITONCE_INIT;
static CONST GUID WinTrustActionGenericVerifyV2 = WINTRUST_ACTION_GENERIC_VERIFY_V2;
static CONST GUID DriverActionVerify = DRIVER_ACTION_VERIFY;
#ifdef PH_ENABLE_VERIFY_CACHE
static PPH_HASHTABLE PhpVerifyCacheHashTable = NULL;
static PH_QUEUED_LOCK PhpVerifyCacheLock = PH_QUEUED_LOCK_INIT;
#endif

#if defined(PH_BUILD_API)
typedef struct _PH_SIGNING_ANCHOR
{
    PH_STRINGREF Organization;
    PH_STRINGREF CommonName;
    // SHA-256 of an issuing authority's public key bits.
    BYTE IssuerKeyHash[PH_HASH_SHA256_LENGTH];
} PH_SIGNING_ANCHOR, *PPH_SIGNING_ANCHOR;

static CONST PH_SIGNING_ANCHOR PhpSigningAnchors[] =
{
    {
        PH_STRINGREF_INIT(L"Winsider Seminars & Solutions Inc."),
        PH_STRINGREF_INIT(L"Winsider Seminars & Solutions Inc."),
        { // DigiCert Trusted Root G4
            0x02, 0x46, 0xFF, 0x50, 0x6D, 0x85, 0xB4, 0x85,
            0x38, 0xF7, 0xBB, 0xF4, 0xF4, 0xF8, 0xCE, 0xBC,
            0x02, 0x2C, 0x48, 0x8F, 0x97, 0x67, 0x60, 0xD2,
            0x16, 0xA4, 0x72, 0x5A, 0xDC, 0x4C, 0xDE, 0x72
        }
    },
};
#endif

static VOID PhpVerifyInitialization(
    VOID
    )
{
    PVOID wintrust;
    PVOID crypt32;

    if (wintrust = PhLoadLibrary(L"wintrust.dll"))
    {
        CryptCATAdminCalcHashFromFileHandle = PhGetDllBaseProcedureAddress(wintrust, "CryptCATAdminCalcHashFromFileHandle", 0);
        CryptCATAdminCalcHashFromFileHandle2 = PhGetDllBaseProcedureAddress(wintrust, "CryptCATAdminCalcHashFromFileHandle2", 0);
        CryptCATAdminAcquireContext = PhGetDllBaseProcedureAddress(wintrust, "CryptCATAdminAcquireContext", 0);
        CryptCATAdminAcquireContext2 = PhGetDllBaseProcedureAddress(wintrust, "CryptCATAdminAcquireContext2", 0);
        CryptCATAdminEnumCatalogFromHash = PhGetDllBaseProcedureAddress(wintrust, "CryptCATAdminEnumCatalogFromHash", 0);
        CryptCATCatalogInfoFromContext = PhGetDllBaseProcedureAddress(wintrust, "CryptCATCatalogInfoFromContext", 0);
        CryptCATAdminReleaseCatalogContext = PhGetDllBaseProcedureAddress(wintrust, "CryptCATAdminReleaseCatalogContext", 0);
        CryptCATAdminReleaseContext = PhGetDllBaseProcedureAddress(wintrust, "CryptCATAdminReleaseContext", 0);
        //WTHelperProvDataFromStateData_I = PhGetDllBaseProcedureAddress(wintrust, "WTHelperProvDataFromStateData", 0);
        //WTHelperGetProvSignerFromChain_I = PhGetDllBaseProcedureAddress(wintrust, "WTHelperGetProvSignerFromChain", 0);
        WinVerifyTrust_I = PhGetDllBaseProcedureAddress(wintrust, "WinVerifyTrust", 0);
    }

    if (crypt32 = PhLoadLibrary(L"crypt32.dll"))
    {
        CertNameToStr_I = PhGetDllBaseProcedureAddress(crypt32, "CertNameToStrW", 0);
        CertGetEnhancedKeyUsage_I = PhGetDllBaseProcedureAddress(crypt32, "CertGetEnhancedKeyUsage", 0);
        CertDuplicateCertificateContext_I = PhGetDllBaseProcedureAddress(crypt32, "CertDuplicateCertificateContext", 0);
        CertFreeCertificateContext_I = PhGetDllBaseProcedureAddress(crypt32, "CertFreeCertificateContext", 0);
    }

    if (
        CryptCATAdminCalcHashFromFileHandle &&
        CryptCATAdminAcquireContext &&
        CryptCATAdminEnumCatalogFromHash &&
        CryptCATCatalogInfoFromContext &&
        CryptCATAdminReleaseCatalogContext &&
        CryptCATAdminReleaseContext &&
        WinVerifyTrust_I &&
        CertNameToStr_I &&
        CertDuplicateCertificateContext_I &&
        CertFreeCertificateContext_I
        )
    {
        PhpVerifyCacheHashTable = PhCreateHashtable(
            sizeof(PH_VERIFY_CACHE_ENTRY),
            PhpVerifyCacheHashtableEqualFunction,
            PhpVerifyCacheHashtableHashFunction,
            100
            );
    }
}

/**
 * Converts a Win32 trust status code to a VERIFY_RESULT value.
 *
 * \param Status The Win32 trust status code.
 * \return A VERIFY_RESULT value.
 */
VERIFY_RESULT PhpStatusToVerifyResult(
    _In_ LONG Status
    )
{
    switch (Status)
    {
    case 0:
        return VrTrusted;
    case TRUST_E_NOSIGNATURE:
        return VrNoSignature;
    case CERT_E_EXPIRED:
        return VrExpired;
    case CERT_E_REVOKED:
        return VrRevoked;
    case TRUST_E_EXPLICIT_DISTRUST:
        return VrDistrust;
    case CRYPT_E_SECURITY_SETTINGS:
        return VrSecuritySettings;
    case TRUST_E_BAD_DIGEST:
        return VrBadSignature;
    default:
        return VrSecuritySettings;
    }
}

// WTHelperProvDataFromStateData (dmex)
/**
 * Gets the crypt provider data from state data.
 *
 * \param StateData The state data handle.
 * \return A pointer to the crypt provider data.
 */
PCRYPT_PROVIDER_DATA PhGetCryptProviderDataFromStateData(
    _In_ HANDLE StateData
    )
{
    return (PCRYPT_PROVIDER_DATA)StateData;
}

// WTHelperGetProvSignerFromChain (dmex)
/**
 * Gets a crypt provider signer from a chain.
 *
 * \param ProvData The crypt provider data.
 * \param SignerIndex The index of the signer.
 * \param CounterSigner Whether the signer is a counter-signer.
 * \param CounterSignerIndex The index of the counter-signer.
 * \return A pointer to the crypt provider signer.
 */
PCRYPT_PROVIDER_SGNR PhGetCryptProviderSignerFromChain(
    _In_ PCRYPT_PROVIDER_DATA ProvData,
    _In_ ULONG SignerIndex,
    _In_ BOOLEAN CounterSigner,
    _In_ ULONG CounterSignerIndex
    )
{
    PCRYPT_PROVIDER_SGNR signer;

    if (!ProvData || SignerIndex >= ProvData->csSigners)
        return NULL;

    signer = &ProvData->pasSigners[SignerIndex];

    if (CounterSigner)
    {
        if (CounterSignerIndex < signer->csCounterSigners)
        {
            return &signer->pasCounterSigners[CounterSignerIndex];
        }
    }

    return signer;
}

// rev from WTHelperIsChainedToMicrosoft (dmex)
BOOLEAN PhIsChainedToMicrosoft(
    _In_ PCCERT_CONTEXT Certificate,
    _In_ HCERTSTORE SiblingStore,
    _In_ BOOLEAN IncludeMicrosoftTestRootCerts
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&CertOpenStore) CertOpenStore_I = NULL;
    static typeof(&CertAddStoreToCollection) CertAddStoreToCollection_I = NULL;
    static typeof(&CertGetCertificateChain) CertGetCertificateChain_I = NULL;
    static typeof(&CertVerifyCertificateChainPolicy) CertVerifyCertificateChainPolicy_I = NULL;
    static typeof(&CertFreeCertificateChain) CertFreeCertificateChain_I = NULL;
    static typeof(&CertCloseStore) CertCloseStore_I = NULL;
    BOOLEAN status = FALSE;
    HCERTSTORE cryptStoreHandle;
    CERT_CHAIN_POLICY_PARA policyPara = { sizeof(CERT_CHAIN_POLICY_PARA) };
    CERT_CHAIN_POLICY_STATUS policyStatus = { sizeof(CERT_CHAIN_POLICY_STATUS) };
    CERT_CHAIN_PARA chainPara = { sizeof(CERT_CHAIN_PARA) };
    PCCERT_CHAIN_CONTEXT chainContext;

    if (!(Certificate && SiblingStore))
        return FALSE;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID crypt32;

        if (crypt32 = PhLoadLibrary(L"crypt32.dll"))
        {
            CertOpenStore_I = PhGetDllBaseProcedureAddress(crypt32, "CertOpenStore", 0);
            CertAddStoreToCollection_I = PhGetDllBaseProcedureAddress(crypt32, "CertAddStoreToCollection", 0);
            CertGetCertificateChain_I = PhGetDllBaseProcedureAddress(crypt32, "CertGetCertificateChain", 0);
            CertVerifyCertificateChainPolicy_I = PhGetDllBaseProcedureAddress(crypt32, "CertVerifyCertificateChainPolicy", 0);
            CertFreeCertificateChain_I = PhGetDllBaseProcedureAddress(crypt32, "CertFreeCertificateChain", 0);
            CertCloseStore_I = PhGetDllBaseProcedureAddress(crypt32, "CertCloseStore", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!(
        CertOpenStore_I &&
        CertAddStoreToCollection_I &&
        CertGetCertificateChain_I &&
        CertVerifyCertificateChainPolicy_I &&
        CertFreeCertificateChain_I &&
        CertCloseStore_I
        ))
    {
        return FALSE;
    }

    if (cryptStoreHandle = CertOpenStore_I(CERT_STORE_PROV_COLLECTION, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, 0, 0))
    {
        if (CertAddStoreToCollection_I(cryptStoreHandle, SiblingStore, 0, 0))
        {
            //if (IncludeMicrosoftTestRootCerts)
            //{
            //    PVOID wintrust = PhGetLoaderEntryDllBaseZ(L"wintrust.dll");
            //    ULONG resourceLength;
            //    PVOID resourceBuffer;
            //
            //    policyPara.dwFlags = MICROSOFT_ROOT_CERT_CHAIN_POLICY_ENABLE_TEST_ROOT_FLAG;
            //
            //    if (PhLoadResource(wintrust, MAKEINTRESOURCE(1), L"MSTESTROOT", &resourceLength, &resourceBuffer))
            //    {
            //        CERT_BLOB certificateBlob = { resourceLength, resourceBuffer };
            //        HCERTSTORE siblingStore = NULL;
            //
            //        if (CryptQueryObject(
            //            CERT_QUERY_OBJECT_BLOB,
            //            &certificateBlob,
            //            CERT_QUERY_CONTENT_FLAG_CERT,
            //            CERT_QUERY_FORMAT_FLAG_ALL,
            //            0, 0, 0, 0,
            //            &siblingStore,
            //            0,
            //            0
            //            ))
            //        {
            //            CertAddStoreToCollection(cryptStoreHandle, siblingStore, 0, 0);
            //        }
            //    }
            //
            //    if (PhLoadResource(wintrust, MAKEINTRESOURCE(2), L"MSTESTROOT", &resourceLength, &resourceBuffer))
            //    {
            //        CERT_BLOB certificateBlob = { resourceLength, resourceBuffer };
            //        HCERTSTORE siblingStore = NULL;
            //
            //        if (CryptQueryObject(
            //            CERT_QUERY_OBJECT_BLOB,
            //            &certificateBlob,
            //            CERT_QUERY_CONTENT_FLAG_CERT,
            //            CERT_QUERY_FORMAT_FLAG_ALL,
            //            0, 0, 0, 0,
            //            &siblingStore,
            //            0,
            //            0
            //            ))
            //        {
            //            CertAddStoreToCollection(cryptStoreHandle, siblingStore, 0, 0);
            //        }
            //    }
            //}

            if (CertGetCertificateChain_I(
                HCCE_CURRENT_USER,
                Certificate,
                0,
                cryptStoreHandle,
                &chainPara,
                0,
                0,
                &chainContext
                ))
            {
                if (CertVerifyCertificateChainPolicy_I(
                    CERT_CHAIN_POLICY_MICROSOFT_ROOT,
                    chainContext,
                    &policyPara,
                    &policyStatus
                    ))
                {
                    status = (policyStatus.dwError == ERROR_SUCCESS);
                }

                CertFreeCertificateChain_I(chainContext);
            }
        }

        CertCloseStore_I(cryptStoreHandle, 0);
    }

    return status;
}

/**
 * Gets the signatures from state data.
 *
 * \param StateData The state data handle.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhpGetSignaturesFromStateData(
    _In_ HANDLE StateData,
    _Out_ PCERT_CONTEXT **Signatures,
    _Out_ PULONG NumberOfSignatures
    )
{
    PCRYPT_PROVIDER_DATA provData;
    PCRYPT_PROVIDER_SGNR sgnr;
    PCERT_CONTEXT *signatures;
    ULONG i;
    ULONG numberOfSignatures;
    ULONG index;

    provData = PhGetCryptProviderDataFromStateData(StateData);

    if (!provData)
    {
        *Signatures = NULL;
        *NumberOfSignatures = 0;
        return STATUS_UNSUCCESSFUL;
    }

    i = 0;
    numberOfSignatures = 0;

    while (sgnr = PhGetCryptProviderSignerFromChain(provData, i, FALSE, 0))
    {
        if (sgnr->csCertChain != 0)
            numberOfSignatures++;

        i++;
    }

    if (numberOfSignatures != 0)
    {
        signatures = PhAllocate(numberOfSignatures * sizeof(PCERT_CONTEXT));
        i = 0;
        index = 0;

        while (sgnr = PhGetCryptProviderSignerFromChain(provData, i, FALSE, 0))
        {
            if (sgnr->csCertChain != 0)
                signatures[index++] = (PCERT_CONTEXT)CertDuplicateCertificateContext_I(sgnr->pasCertChain[0].pCert);

            i++;
        }
    }
    else
    {
        signatures = NULL;
    }

    *Signatures = signatures;
    *NumberOfSignatures = numberOfSignatures;
    return STATUS_SUCCESS;
}

/**
 * Views signer information.
 *
 * \param Information The verify file information.
 * \param StateData The state data handle.
 */
VOID PhpViewSignerInfo(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _In_ HANDLE StateData
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static _CryptUIDlgViewSignerInfo cryptUIDlgViewSignerInfo;

    if (PhBeginInitOnce(&initOnce))
    {
        HMODULE cryptui;

        if (cryptui = PhLoadLibrary(L"cryptui.dll"))
        {
            cryptUIDlgViewSignerInfo = PhGetDllBaseProcedureAddress(cryptui, "CryptUIDlgViewSignerInfoW", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (cryptUIDlgViewSignerInfo)
    {
        CRYPTUI_VIEWSIGNERINFO_STRUCT viewSignerInfo = { sizeof(CRYPTUI_VIEWSIGNERINFO_STRUCT) };
        PCRYPT_PROVIDER_DATA provData;
        PCRYPT_PROVIDER_SGNR sgnr;

        if (!(provData = PhGetCryptProviderDataFromStateData(StateData)))
            return;
        if (!(sgnr = PhGetCryptProviderSignerFromChain(provData, 0, FALSE, 0)))
            return;

        viewSignerInfo.hwndParent = Information->hWnd;
        viewSignerInfo.pSignerInfo = sgnr->psSigner;
        viewSignerInfo.hMsg = provData->hMsg;
        viewSignerInfo.pszOID = szOID_PKIX_KP_CODE_SIGNING;
        cryptUIDlgViewSignerInfo(&viewSignerInfo);
    }
}

/**
 * Gets the error for a file's embedded signature from state data.
 *
 * \param StateData The state data handle.
 * \return TRUST_E_BAD_DIGEST if the file doesn't match its signature, otherwise TRUST_E_NOSIGNATURE.
 * \remarks WTD_SAFER_FLAG returns TRUST_E_NOSIGNATURE for invalid signatures as well as unsigned
 * files, but the original error is still available from the state data.
 */
static LONG PhpGetSignatureErrorFromStateData(
    _In_ HANDLE StateData
    )
{
    PCRYPT_PROVIDER_DATA provData;

    if (!(provData = PhGetCryptProviderDataFromStateData(StateData)))
        return TRUST_E_NOSIGNATURE;

    if (
        provData->padwTrustStepErrors &&
        provData->cdwTrustStepErrors > TRUSTERROR_STEP_FINAL_OBJPROV &&
        provData->padwTrustStepErrors[TRUSTERROR_STEP_FINAL_OBJPROV] == (ULONG)TRUST_E_BAD_DIGEST
        )
    {
        return TRUST_E_BAD_DIGEST;
    }

    return TRUST_E_NOSIGNATURE;
}

/**
 * Verifies a file's digital signature.
 *
 * \param Information The verify file information.
 * \param UnionChoice The union choice.
 * \param UnionData The union data.
 * \param ActionId The action ID.
 * \param PolicyCallbackData Optional policy callback data.
 * \param SignatureSettings Optional settings which select the embedded signature to verify.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return A VERIFY_RESULT value.
 */
VERIFY_RESULT PhpVerifyFile(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _In_ ULONG UnionChoice,
    _In_ PVOID UnionData,
    _In_ PCGUID ActionId,
    _In_opt_ PVOID PolicyCallbackData,
    _Inout_opt_ PWINTRUST_SIGNATURE_SETTINGS SignatureSettings,
    _Out_ PCERT_CONTEXT **Signatures,
    _Out_ PULONG NumberOfSignatures
    )
{
    LONG status;
    WINTRUST_DATA trustData;

    memset(&trustData, 0, sizeof(WINTRUST_DATA));
    trustData.cbStruct = sizeof(WINTRUST_DATA);
    trustData.pPolicyCallbackData = PolicyCallbackData;
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOKE_WHOLECHAIN;
    trustData.dwUnionChoice = UnionChoice;
    trustData.dwStateAction = WTD_STATEACTION_VERIFY;
    trustData.dwProvFlags = WTD_SAFER_FLAG | WTD_DISABLE_MD2_MD4;
    trustData.pSignatureSettings = SignatureSettings;

    trustData.pFile = UnionData;

    if (UnionChoice == WTD_CHOICE_CATALOG)
        trustData.pCatalog = UnionData;

    if (FlagOn(Information->Flags, PH_VERIFY_PREVENT_NETWORK_ACCESS))
    {
        trustData.fdwRevocationChecks = WTD_REVOKE_NONE;
        trustData.dwProvFlags |= WTD_CACHE_ONLY_URL_RETRIEVAL;
    }

    status = WinVerifyTrust_I(INVALID_HANDLE_VALUE, ActionId, &trustData);
    PhpGetSignaturesFromStateData(trustData.hWVTStateData, Signatures, NumberOfSignatures);

    if (status == 0 && (Information->Flags & PH_VERIFY_VIEW_PROPERTIES))
        PhpViewSignerInfo(Information, trustData.hWVTStateData);

    if (status == TRUST_E_NOSIGNATURE && UnionChoice == WTD_CHOICE_FILE)
        status = PhpGetSignatureErrorFromStateData(trustData.hWVTStateData);

    // Close the state data.
    trustData.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust_I(INVALID_HANDLE_VALUE, ActionId, &trustData);

    return PhpStatusToVerifyResult(status);
}

/**
 * Ranks a verification failure by severity.
 *
 * \param VerifyResult The verification result.
 * \return The severity, where a higher value is more serious.
 */
static ULONG PhpVerifyResultSeverity(
    _In_ VERIFY_RESULT VerifyResult
    )
{
    switch (VerifyResult)
    {
    case VrDistrust:
        return 5;
    case VrRevoked:
        return 4;
    case VrSecuritySettings:
        return 3;
    case VrExpired:
        return 2;
    case VrBadSignature:
        return 1;
    default:
        return 0;
    }
}

/**
 * Verifies one of the signatures embedded in a file.
 *
 * \param Information The verify file information.
 * \param Index The index of the signature, where the primary signature is 0.
 * \param NumberOfSecondarySignatures An optional variable which receives the number of signatures
 * in the file, excluding the primary signature.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return A VERIFY_RESULT value.
 */
static VERIFY_RESULT PhpVerifyFileEmbeddedSignature(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _In_ ULONG Index,
    _Out_opt_ PULONG NumberOfSecondarySignatures,
    _Out_ PCERT_CONTEXT **Signatures,
    _Out_ PULONG NumberOfSignatures
    )
{
    VERIFY_RESULT verifyResult;
    WINTRUST_FILE_INFO fileInfo;
    WINTRUST_SIGNATURE_SETTINGS signatureSettings;

    memset(&fileInfo, 0, sizeof(WINTRUST_FILE_INFO));
    fileInfo.cbStruct = sizeof(WINTRUST_FILE_INFO);
    fileInfo.pgKnownSubject = (PGUID)&WINTRUST_KNOWN_SUBJECT_PE_IMAGE;
    fileInfo.hFile = Information->FileHandle;

    memset(&signatureSettings, 0, sizeof(WINTRUST_SIGNATURE_SETTINGS));
    signatureSettings.cbStruct = sizeof(WINTRUST_SIGNATURE_SETTINGS);
    signatureSettings.dwIndex = Index;
    signatureSettings.dwFlags = WSS_VERIFY_SPECIFIC;

    if (NumberOfSecondarySignatures)
        SetFlag(signatureSettings.dwFlags, WSS_GET_SECONDARY_SIG_COUNT);

    verifyResult = PhpVerifyFile(
        Information,
        WTD_CHOICE_FILE,
        &fileInfo,
        &WinTrustActionGenericVerifyV2,
        NULL,
        &signatureSettings,
        Signatures,
        NumberOfSignatures
        );

    if (NumberOfSecondarySignatures)
        *NumberOfSecondarySignatures = signatureSettings.cSecondarySigs;

    return verifyResult;
}

/**
 * Verifies the signatures embedded in a file, stopping at the first valid one.
 *
 * \param Information The verify file information.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return VrTrusted if any signature is valid, otherwise the most serious failure.
 * \remarks A file can have extra signatures that don't chain to an authority on this system, in any
 * position (e.g. NVIDIA, AMD). When no signature is specified, WTD_SAFER_FLAG was observed to return
 * the result of the last one, so each signature is verified separately.
 */
static VERIFY_RESULT PhpVerifyFileEmbedded(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _Out_ PCERT_CONTEXT **Signatures,
    _Out_ PULONG NumberOfSignatures
    )
{
    VERIFY_RESULT verifyResult;
    ULONG numberOfSecondarySignatures;

    verifyResult = PhpVerifyFileEmbeddedSignature(
        Information,
        0,
        &numberOfSecondarySignatures,
        Signatures,
        NumberOfSignatures
        );

    for (ULONG i = 1; i <= numberOfSecondarySignatures && verifyResult != VrTrusted; i++)
    {
        VERIFY_RESULT secondaryResult;
        PCERT_CONTEXT *secondarySignatures;
        ULONG numberOfSignatures;

        secondaryResult = PhpVerifyFileEmbeddedSignature(
            Information,
            i,
            NULL,
            &secondarySignatures,
            &numberOfSignatures
            );

        if (
            secondaryResult == VrTrusted ||
            PhpVerifyResultSeverity(secondaryResult) > PhpVerifyResultSeverity(verifyResult)
            )
        {
            PhFreeVerifySignatures(*Signatures, *NumberOfSignatures);
            verifyResult = secondaryResult;
            *Signatures = secondarySignatures;
            *NumberOfSignatures = numberOfSignatures;
        }
        else
        {
            PhFreeVerifySignatures(secondarySignatures, numberOfSignatures);
        }
    }

    return verifyResult;
}

/**
 * Calculates a file's hash.
 *
 * \param FileHandle The file handle.
 * \param HashAlgorithm Optional hash algorithm OID.
 * \param FileHash A variable which receives a pointer to the file hash.
 * \param FileHashLength A variable which receives the length of the file hash.
 * \param CatAdminHandle A variable which receives the catalog administrator handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhpCalculateFileHash(
    _In_ HANDLE FileHandle,
    _In_opt_ PCWSTR HashAlgorithm,
    _Out_ PUCHAR *FileHash,
    _Out_ PULONG FileHashLength,
    _Out_ HANDLE *CatAdminHandle
    )
{
    NTSTATUS status;
    HANDLE catAdminHandle;
    PUCHAR fileHash;
    ULONG fileHashLength;
    CERT_STRONG_SIGN_PARA strongSigPolicy;

    memset(&strongSigPolicy, 0, sizeof(CERT_STRONG_SIGN_PARA));
    strongSigPolicy.cbSize = sizeof(CERT_STRONG_SIGN_PARA);
    strongSigPolicy.dwInfoChoice = CERT_STRONG_SIGN_OID_INFO_CHOICE;
    strongSigPolicy.pszOID = szOID_CERT_STRONG_SIGN_OS_CURRENT;

    if (CryptCATAdminAcquireContext2)
    {
        if (!CryptCATAdminAcquireContext2(&catAdminHandle, &DriverActionVerify, HashAlgorithm, &strongSigPolicy, 0))
            return PhGetLastWin32ErrorAsNtStatus();
    }
    else
    {
        if (!CryptCATAdminAcquireContext(&catAdminHandle, &DriverActionVerify, 0))
            return PhGetLastWin32ErrorAsNtStatus();
    }

    fileHashLength = 32;
    fileHash = PhAllocate(fileHashLength);

    if (CryptCATAdminCalcHashFromFileHandle2)
    {
        if (!CryptCATAdminCalcHashFromFileHandle2(catAdminHandle, FileHandle, &fileHashLength, fileHash, 0))
        {
            PhFree(fileHash);
            fileHash = PhAllocate(fileHashLength);

            if (!CryptCATAdminCalcHashFromFileHandle2(catAdminHandle, FileHandle, &fileHashLength, fileHash, 0))
            {
                status = PhGetLastWin32ErrorAsNtStatus();
                CryptCATAdminReleaseContext(catAdminHandle, 0);
                PhFree(fileHash);
                return status;
            }
        }
    }
    else
    {
        if (!CryptCATAdminCalcHashFromFileHandle(FileHandle, &fileHashLength, fileHash, 0))
        {
            PhFree(fileHash);
            fileHash = PhAllocate(fileHashLength);

            if (!CryptCATAdminCalcHashFromFileHandle(FileHandle, &fileHashLength, fileHash, 0))
            {
                status = PhGetLastWin32ErrorAsNtStatus();
                CryptCATAdminReleaseContext(catAdminHandle, 0);
                PhFree(fileHash);
                return status;
            }
        }
    }

    *FileHash = fileHash;
    *FileHashLength = fileHashLength;
    *CatAdminHandle = catAdminHandle;
    return STATUS_SUCCESS;
}

/**
 * Calculates a file's hash and returns a tag.
 *
 * \param FileHandle The file handle.
 * \param HashAlgorithm Optional hash algorithm OID.
 * \param HashTagBuffer A buffer which receives the hash tag.
 * \param HashTagLength The length of the hash tag buffer.
 * \param FileHashBuffer A buffer which receives the file hash.
 * \param FileHashLength A variable which receives the length of the file hash.
 * \param CatAdminHandle A variable which receives the catalog administrator handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhpVerifyGetHashFromFileHandle(
    _In_ HANDLE FileHandle,
    _In_opt_ PCWSTR HashAlgorithm,
    _Out_writes_bytes_(HashTagLength) PWSTR HashTagBuffer,
    _In_ ULONG HashTagLength,
    _Out_writes_bytes_to_(*FileHashLength, *FileHashLength) PUCHAR FileHashBuffer,
    _Inout_ PULONG FileHashLength,
    _Out_ HANDLE *CatAdminHandle
    )
{
    NTSTATUS status;
    HANDLE catAdminHandle;
    CERT_STRONG_SIGN_PARA strongSigPolicy;

    memset(&strongSigPolicy, 0, sizeof(CERT_STRONG_SIGN_PARA));
    strongSigPolicy.cbSize = sizeof(CERT_STRONG_SIGN_PARA);
    strongSigPolicy.dwInfoChoice = CERT_STRONG_SIGN_OID_INFO_CHOICE;
    strongSigPolicy.pszOID = szOID_CERT_STRONG_SIGN_OS_CURRENT;

    if (CryptCATAdminAcquireContext2)
    {
        if (!CryptCATAdminAcquireContext2(&catAdminHandle, &DriverActionVerify, HashAlgorithm, &strongSigPolicy, 0))
        {
            if (!CryptCATAdminAcquireContext(&catAdminHandle, &DriverActionVerify, 0))
                return PhGetLastWin32ErrorAsNtStatus();
        }
    }
    else
    {
        if (!CryptCATAdminAcquireContext(&catAdminHandle, &DriverActionVerify, 0))
            return PhGetLastWin32ErrorAsNtStatus();
    }

    if (CryptCATAdminCalcHashFromFileHandle2)
    {
        if (!CryptCATAdminCalcHashFromFileHandle2(catAdminHandle, FileHandle, FileHashLength, FileHashBuffer, 0))
        {
            status = PhGetLastWin32ErrorAsNtStatus();
            CryptCATAdminReleaseContext(catAdminHandle, 0);
            return status;
        }
    }
    else
    {
        if (!CryptCATAdminCalcHashFromFileHandle(FileHandle, FileHashLength, FileHashBuffer, 0))
        {
            status = PhGetLastWin32ErrorAsNtStatus();
            CryptCATAdminReleaseContext(catAdminHandle, 0);
            return status;
        }
    }

    if (!PhBufferToHexStringBuffer(FileHashBuffer, *FileHashLength, TRUE, HashTagBuffer, HashTagLength, NULL))
    {
        CryptCATAdminReleaseContext(catAdminHandle, 0);
        return STATUS_BUFFER_TOO_SMALL;
    }

    *CatAdminHandle = catAdminHandle;
    return STATUS_SUCCESS;
}

/**
 * Verifies a file's digital signature using system catalogs.
 *
 * \param Information The verify file information.
 * \param FileHandle The file handle.
 * \param HashAlgorithm Optional hash algorithm OID.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return A VERIFY_RESULT value.
 */
VERIFY_RESULT PhpVerifyFileFromCatalog(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _In_ HANDLE FileHandle,
    _In_opt_ PCWSTR HashAlgorithm,
    _Out_ PCERT_CONTEXT **Signatures,
    _Out_ PULONG NumberOfSignatures
    )
{
    VERIFY_RESULT verifyResult = VrUnknown;
    PCERT_CONTEXT *signatures;
    ULONG numberOfSignatures;
    WINTRUST_CATALOG_INFO catalogInfo;
    LARGE_INTEGER fileSize;
    ULONG fileSizeLimit;
    ULONG fileHashLength = 32; // bytes
    UCHAR fileHash[32];
    WCHAR fileHashTag[64 + 1];
    HANDLE catAdminHandle;
    HANDLE catInfoHandle;

    *Signatures = NULL;
    *NumberOfSignatures = 0;

    if (!NT_SUCCESS(PhGetFileSize(FileHandle, &fileSize)))
        return VrNoSignature;

    signatures = NULL;
    numberOfSignatures = 0;

    if (Information->FileSizeLimitForHash != ULONG_MAX)
    {
        fileSizeLimit = PH_VERIFY_DEFAULT_SIZE_LIMIT;

        if (Information->FileSizeLimitForHash != 0)
            fileSizeLimit = Information->FileSizeLimitForHash;

        if (fileSize.QuadPart > fileSizeLimit)
            return VrNoSignature;
    }

    if (!NT_SUCCESS(PhpVerifyGetHashFromFileHandle(
        FileHandle,
        HashAlgorithm,
        fileHashTag,
        sizeof(fileHashTag),
        fileHash,
        &fileHashLength,
        &catAdminHandle
        )))
    {
        return VrBadSignature;
    }

    // Search the system catalogs.

    catInfoHandle = CryptCATAdminEnumCatalogFromHash(
        catAdminHandle,
        fileHash,
        fileHashLength,
        0,
        NULL
        );

    if (catInfoHandle)
    {
        CATALOG_INFO ci = { sizeof(CATALOG_INFO) };
        DRIVER_VER_INFO verInfo = { 0 };

        if (CryptCATCatalogInfoFromContext(catInfoHandle, &ci, 0))
        {
            // Disable OS version checking by passing in a DRIVER_VER_INFO structure.
            verInfo.cbStruct = sizeof(DRIVER_VER_INFO);

            memset(&catalogInfo, 0, sizeof(catalogInfo));
            catalogInfo.cbStruct = sizeof(catalogInfo);
            catalogInfo.pcwszCatalogFilePath = ci.wszCatalogFile;
            catalogInfo.pcwszMemberFilePath = NULL; // Information->FileName
            catalogInfo.hMemberFile = FileHandle;
            catalogInfo.pcwszMemberTag = fileHashTag;
            catalogInfo.pbCalculatedFileHash = fileHash;
            catalogInfo.cbCalculatedFileHash = fileHashLength;
            catalogInfo.hCatAdmin = catAdminHandle;
            verifyResult = PhpVerifyFile(Information, WTD_CHOICE_CATALOG, &catalogInfo, &DriverActionVerify, &verInfo, NULL, &signatures, &numberOfSignatures);

            if (verInfo.pcSignerCertContext)
                CertFreeCertificateContext_I(verInfo.pcSignerCertContext);
        }

        CryptCATAdminReleaseCatalogContext(catAdminHandle, catInfoHandle, 0);
    }
    else
    {
        // Search any user-supplied catalogs.

        for (ULONG i = 0; i < Information->NumberOfCatalogFileNames; i++)
        {
            PhFreeVerifySignatures(signatures, numberOfSignatures);

            memset(&catalogInfo, 0, sizeof(catalogInfo));
            catalogInfo.cbStruct = sizeof(catalogInfo);
            catalogInfo.pcwszCatalogFilePath = Information->CatalogFileNames[i];
            catalogInfo.pcwszMemberFilePath = NULL; // Information->FileName
            catalogInfo.hMemberFile = FileHandle;
            catalogInfo.pcwszMemberTag = fileHashTag;
            catalogInfo.pbCalculatedFileHash = fileHash;
            catalogInfo.cbCalculatedFileHash = fileHashLength;
            catalogInfo.hCatAdmin = catAdminHandle;
            verifyResult = PhpVerifyFile(Information, WTD_CHOICE_CATALOG, &catalogInfo, &WinTrustActionGenericVerifyV2, NULL, NULL, &signatures, &numberOfSignatures);

            if (verifyResult == VrTrusted)
                break;
        }
    }

    CryptCATAdminReleaseContext(catAdminHandle, 0);

    *Signatures = signatures;
    *NumberOfSignatures = numberOfSignatures;

    return verifyResult;
}

/**
 * Verifies a file using the catalogs, by its SHA256 hash and then by its SHA1 hash.
 *
 * \param Information The verify file information.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return A VERIFY_RESULT value.
 */
static VERIFY_RESULT PhpVerifyFileFromCatalogs(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _Out_ PCERT_CONTEXT **Signatures,
    _Out_ PULONG NumberOfSignatures
    )
{
    VERIFY_RESULT verifyResult = VrNoSignature;

    *Signatures = NULL;
    *NumberOfSignatures = 0;

    if (CryptCATAdminAcquireContext2 && CryptCATAdminCalcHashFromFileHandle2)
    {
        verifyResult = PhpVerifyFileFromCatalog(
            Information,
            Information->FileHandle,
            BCRYPT_SHA256_ALGORITHM,
            Signatures,
            NumberOfSignatures
            );
    }

    if (verifyResult != VrTrusted)
    {
        PhFreeVerifySignatures(*Signatures, *NumberOfSignatures);

        verifyResult = PhpVerifyFileFromCatalog(
            Information,
            Information->FileHandle,
            BCRYPT_SHA1_ALGORITHM,
            Signatures,
            NumberOfSignatures
            );

        if (verifyResult == VrUnknown)
            verifyResult = VrNoSignature;
    }

    return verifyResult;
}

/**
 * Verifies a file's digital signature.
 *
 * \param Information The verify file information.
 * \param VerifyResult A variable which receives the verification result.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhVerifyFileEx(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _Out_ VERIFY_RESULT *VerifyResult,
    _Out_opt_ PCERT_CONTEXT **Signatures,
    _Out_opt_ PULONG NumberOfSignatures
    )
{
    VERIFY_RESULT verifyResult;
    PCERT_CONTEXT *signatures;
    ULONG numberOfSignatures;

    if (PhBeginInitOnce(&PhpVerifyInitOnce))
    {
        PhpVerifyInitialization();
        PhEndInitOnce(&PhpVerifyInitOnce);
    }

    if (!PhpVerifyCacheHashTable)
        return STATUS_NOT_SUPPORTED;

    verifyResult = PhpVerifyFileEmbedded(
        Information,
        &signatures,
        &numberOfSignatures
        );

    if (verifyResult == VrNoSignature || verifyResult == VrBadSignature)
    {
        VERIFY_RESULT catalogResult;
        PCERT_CONTEXT *catalogSignatures;
        ULONG numberOfCatalogSignatures;

        // A valid catalog signature is enough, even if the embedded ones are invalid.
        catalogResult = PhpVerifyFileFromCatalogs(
            Information,
            &catalogSignatures,
            &numberOfCatalogSignatures
            );

        if (catalogResult == VrTrusted || verifyResult == VrNoSignature)
        {
            PhFreeVerifySignatures(signatures, numberOfSignatures);
            verifyResult = catalogResult;
            signatures = catalogSignatures;
            numberOfSignatures = numberOfCatalogSignatures;
        }
        else
        {
            PhFreeVerifySignatures(catalogSignatures, numberOfCatalogSignatures);
        }
    }

    *VerifyResult = verifyResult;

    if (Signatures)
        *Signatures = signatures;
    else
        PhFreeVerifySignatures(signatures, numberOfSignatures);

    if (NumberOfSignatures)
        *NumberOfSignatures = numberOfSignatures;

    return STATUS_SUCCESS;
}

/**
 * Frees verification signatures.
 *
 * \param Signatures An array of certificate contexts.
 * \param NumberOfSignatures The number of signatures.
 */
VOID PhFreeVerifySignatures(
    _In_opt_ PCERT_CONTEXT *Signatures,
    _In_ ULONG NumberOfSignatures
    )
{
    if (Signatures)
    {
        for (ULONG i = 0; i < NumberOfSignatures; i++)
            CertFreeCertificateContext_I(Signatures[i]);

        PhFree(Signatures);
    }
}

/**
 * Gets a string representation of a certificate name.
 *
 * \param Blob The certificate name blob.
 * \return A pointer to a string containing the certificate name.
 */
PPH_STRING PhpGetCertNameString(
    _In_ PCERT_NAME_BLOB Blob
    )
{
    PPH_STRING string;
    ULONG bufferSize;

    // CertNameToStr doesn't give us the correct buffer size unless we don't provide a buffer at
    // all.
    bufferSize = CertNameToStr_I(
        X509_ASN_ENCODING,
        Blob,
        CERT_X500_NAME_STR,
        NULL,
        0
        );

    string = PhCreateStringEx(NULL, bufferSize * sizeof(WCHAR));
    CertNameToStr_I(
        X509_ASN_ENCODING,
        Blob,
        CERT_X500_NAME_STR,
        string->Buffer,
        bufferSize
        );

    if (string->Length > sizeof(UNICODE_NULL))
        string->Length -= sizeof(UNICODE_NULL);
    // PhTrimToNullTerminatorString(string);

    return string;
}

/**
 * Gets an X.500 value from a string.
 *
 * \param String The X.500 string.
 * \param KeyName The key name.
 * \return A pointer to a string containing the value.
 */
PPH_STRING PhpGetX500Value(
    _In_ PPH_STRINGREF String,
    _In_ PPH_STRINGREF KeyName
    )
{
    WCHAR keyNamePlusEqualsBuffer[10];
    PH_STRINGREF keyNamePlusEquals;
    SIZE_T keyNameLength;
    PH_STRINGREF firstPart;
    PH_STRINGREF remainingPart;

    keyNameLength = KeyName->Length / sizeof(WCHAR);
    assert(!(keyNameLength > sizeof(keyNamePlusEquals) / sizeof(WCHAR) - 1));
    keyNamePlusEquals.Buffer = keyNamePlusEqualsBuffer;
    keyNamePlusEquals.Length = (keyNameLength + 1) * sizeof(WCHAR);

    memcpy(keyNamePlusEquals.Buffer, KeyName->Buffer, KeyName->Length);
    keyNamePlusEquals.Buffer[keyNameLength] = L'=';

    // Find "Key=".

    if (!PhSplitStringRefAtString(String, &keyNamePlusEquals, FALSE, &firstPart, &remainingPart))
        return NULL;
    if (remainingPart.Length == 0)
        return NULL;

    // Is the value quoted? If so, return the part inside the quotes.
    if (remainingPart.Buffer[0] == L'"')
    {
        PhSkipStringRef(&remainingPart, sizeof(WCHAR));

        if (!PhSplitStringRefAtChar(&remainingPart, L'"', &firstPart, &remainingPart))
            return NULL;

        return PhCreateString2(&firstPart);
    }
    else
    {
        PhSplitStringRefAtChar(&remainingPart, L',', &firstPart, &remainingPart);

        return PhCreateString2(&firstPart);
    }
}

/**
 * Gets the signer name from a certificate.
 *
 * \param Certificate The certificate context.
 * \return A pointer to a string containing the signer name.
 */
PPH_STRING PhGetSignerNameFromCertificate(
    _In_ PCERT_CONTEXT Certificate
    )
{
    PCERT_INFO certInfo;
    PH_STRINGREF keyName;
    PPH_STRING name;
    PPH_STRING value;

    // Cert context -> Cert info

    certInfo = Certificate->pCertInfo;

    if (!certInfo)
        return NULL;

    // Cert info subject -> Subject X.500 string

    name = PhpGetCertNameString(&certInfo->Subject);

    // Subject X.500 string -> CN or OU value

    PhInitializeStringRef(&keyName, L"CN");
    value = PhpGetX500Value(&name->sr, &keyName);

    if (!value)
    {
        PhInitializeStringRef(&keyName, L"OU");
        value = PhpGetX500Value(&name->sr, &keyName);
    }

    PhDereferenceObject(name);

    return value;
}

/**
 * Checks if a certificate is a Windows system component certificate.
 *
 * \param Certificate The certificate context.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetSystemComponentFromCertificate(
    _In_ PCERT_CONTEXT Certificate
    )
{
    UCHAR usageBuffer[256];
    ULONG usageLength = sizeof(usageBuffer);
    PCERT_ENHKEY_USAGE usage = (PCERT_ENHKEY_USAGE)usageBuffer;

    if (!CertGetEnhancedKeyUsage_I(Certificate, CERT_FIND_EXT_ONLY_ENHKEY_USAGE_FLAG, usage, &usageLength))
        return PhGetLastWin32ErrorAsNtStatus();

    for (ULONG i = 0; i < usage->cUsageIdentifier; i++)
    {
        if (PhEqualBytesZ(usage->rgpszUsageIdentifier[i], szOID_NT5_CRYPTO, FALSE)) // Windows System Component Verification (dmex)
        {
            return STATUS_SUCCESS;
        }
    }

    return STATUS_NOT_FOUND;
}

/**
 * Converts a VERIFY_RESULT value to a string.
 *
 * \param Result A VERIFY_RESULT value.
 * \return A string representation of the result.
 */
PH_STRINGREF PhVerifyResultToStringRef(
    _In_ VERIFY_RESULT Result
    )
{
    static CONST PH_STRINGREF Results[] =
    {
        { 0, NULL },
        PH_STRINGREF_INIT(L"No signature"),
        PH_STRINGREF_INIT(L"Trusted"),
        PH_STRINGREF_INIT(L"Expired certificate"),
        PH_STRINGREF_INIT(L"Revoked certificate"),
        PH_STRINGREF_INIT(L"Not trusted"),
        PH_STRINGREF_INIT(L"Security policy failure"),
        PH_STRINGREF_INIT(L"Invalid hash"),
    };

    if (Result < RTL_NUMBER_OF(Results))
        return Results[Result];
    else
        return Results[0];
}

/**
 * Verifies a file's digital signature.
 *
 * \param FileName A file name.
 * \param SignerName A variable which receives a pointer to a string containing the signer name. You
 * must free the string using PhDereferenceObject() when you no longer need it. Note that the signer
 * name may be NULL if it is not valid.
 *
 * \return A VERIFY_RESULT value.
 */
VERIFY_RESULT PhVerifyFile(
    _In_ PCWSTR FileName,
    _Out_opt_ PPH_STRING *SignerName
    )
{
    PH_VERIFY_FILE_INFO info = { 0 };
    HANDLE fileHandle;
    VERIFY_RESULT verifyResult;
    PCERT_CONTEXT *signatures;
    ULONG numberOfSignatures;

    if (!NT_SUCCESS(PhCreateFileWin32(
        &fileHandle,
        FileName,
        FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
        )))
    {
        if (SignerName)
            *SignerName = NULL;

        return VrUnknown;
    }

    info.Flags = PH_VERIFY_PREVENT_NETWORK_ACCESS;
    info.FileHandle = fileHandle;

    if (NT_SUCCESS(PhVerifyFileEx(&info, &verifyResult, &signatures, &numberOfSignatures)))
    {
        if (SignerName)
        {
            *SignerName = NULL;

            if (numberOfSignatures != 0)
                *SignerName = PhGetSignerNameFromCertificate(signatures[0]);
        }

        PhFreeVerifySignatures(signatures, numberOfSignatures);

        NtClose(fileHandle);

        return verifyResult;
    }
    else
    {
        if (SignerName)
            *SignerName = NULL;

        NtClose(fileHandle);

        return VrUnknown;
    }
}

/**
 * Determines whether the result of a verification is a valid signature chained to Microsoft.
 *
 * \param VerifyResult The verification result.
 * \param Signatures The array of certificate contexts returned by the verification.
 * \param NumberOfSignatures The number of signatures.
 * \return TRUE if the signature is valid and chained to Microsoft, otherwise FALSE.
 */
static BOOLEAN PhpIsValidSignatureChainedToMicrosoft(
    _In_ VERIFY_RESULT VerifyResult,
    _In_opt_ PCERT_CONTEXT *Signatures,
    _In_ ULONG NumberOfSignatures
    )
{
    if (VerifyResult != VrTrusted || NumberOfSignatures == 0)
        return FALSE;

    return PhIsChainedToMicrosoft(Signatures[0], Signatures[0]->hCertStore, FALSE);
}

/**
 * Determines whether any valid signature embedded in a file is chained to Microsoft.
 *
 * \param Information The verify file information.
 * \return TRUE if a valid signature is chained to Microsoft, otherwise FALSE.
 */
static BOOLEAN PhpVerifyFileEmbeddedIsChainedToMicrosoft(
    _In_ PPH_VERIFY_FILE_INFO Information
    )
{
    BOOLEAN result = FALSE;
    ULONG numberOfSecondarySignatures = 0;

    for (ULONG i = 0; i <= numberOfSecondarySignatures && !result; i++)
    {
        VERIFY_RESULT verifyResult;
        PCERT_CONTEXT *signatures;
        ULONG numberOfSignatures;

        verifyResult = PhpVerifyFileEmbeddedSignature(
            Information,
            i,
            i == 0 ? &numberOfSecondarySignatures : NULL,
            &signatures,
            &numberOfSignatures
            );

        result = PhpIsValidSignatureChainedToMicrosoft(verifyResult, signatures, numberOfSignatures);

        PhFreeVerifySignatures(signatures, numberOfSignatures);
    }

    return result;
}

/**
 * Verifies a file's digital signature and checks if it is chained to Microsoft.
 *
 * \param FileName A file name.
 * \param NativeFileName Specify TRUE if the file name is a native path.
 * \return TRUE if the file's digital signature is verified and chained to Microsoft, FALSE otherwise.
 */
BOOLEAN PhVerifyFileIsChainedToMicrosoft(
    _In_ PCPH_STRINGREF FileName,
    _In_ BOOLEAN NativeFileName
    )
{
    BOOLEAN result = FALSE;
    PH_VERIFY_FILE_INFO info = { 0 };
    HANDLE fileHandle;
    VERIFY_RESULT verifyResult;
    PCERT_CONTEXT *signatures;
    ULONG numberOfSignatures;

    if (NativeFileName)
    {
        if (!NT_SUCCESS(PhCreateFile(
            &fileHandle,
            FileName,
            FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            )))
        {
            return FALSE;
        }
    }
    else
    {
        if (!NT_SUCCESS(PhCreateFileWin32(
            &fileHandle,
            PhGetStringRefZ(FileName),
            FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            )))
        {
            return FALSE;
        }
    }

    info.Flags = PH_VERIFY_PREVENT_NETWORK_ACCESS;
    info.FileHandle = fileHandle;

    if (NT_SUCCESS(PhVerifyFileEx(&info, &verifyResult, &signatures, &numberOfSignatures)))
    {
        if (verifyResult == VrTrusted && numberOfSignatures != 0)
        {
            result = PhpIsValidSignatureChainedToMicrosoft(verifyResult, signatures, numberOfSignatures);

            // The file can have other valid signatures (e.g. signed by both a vendor and Microsoft).
            if (!result)
                result = PhpVerifyFileEmbeddedIsChainedToMicrosoft(&info);
            if (!result)
            {
                PhFreeVerifySignatures(signatures, numberOfSignatures);
                verifyResult = PhpVerifyFileFromCatalogs(&info, &signatures, &numberOfSignatures);
                result = PhpIsValidSignatureChainedToMicrosoft(verifyResult, signatures, numberOfSignatures);
            }
        }

        PhFreeVerifySignatures(signatures, numberOfSignatures);
    }

    NtClose(fileHandle);

    return result;
}

#if defined(PH_BUILD_API)
/**
 * Checks if a signer's certificate was issued under a public key.
 *
 * \param Signer A signer from the state data of a successful verification.
 * \param KeyHash The SHA-256 hash of the subject public key of the authority.
 * \return TRUE if a certificate above the signing certificate in the signer's chain holds the
 * key, FALSE otherwise.
 * \remarks Every link of a verified chain has a valid signature, so the holder of the key issued
 * what is below the certificate carrying it. The key is matched rather than a root certificate
 * because the chain may end at any root the authority is cross-signed under.
 */
BOOLEAN PhpIsSignerIssuedUnderKey(
    _In_ PCRYPT_PROVIDER_SGNR Signer,
    _In_reads_bytes_(PH_HASH_SHA256_LENGTH) CONST BYTE *KeyHash
    )
{
    for (ULONG i = 1; i < Signer->csCertChain; i++)
    {
        PCRYPT_BIT_BLOB publicKey;
        PH_HASH_CONTEXT hashContext;
        BYTE hash[PH_HASH_SHA256_LENGTH];

        publicKey = &Signer->pasCertChain[i].pCert->pCertInfo->SubjectPublicKeyInfo.PublicKey;

        // Hashed here, the hash properties of a certificate context can be set by whoever can
        // write to its store.

        if (!NT_SUCCESS(PhInitializeHash(&hashContext, Sha256HashAlgorithm)))
            return FALSE;
        if (!NT_SUCCESS(PhUpdateHash(&hashContext, publicKey->pbData, publicKey->cbData)))
            return FALSE;
        if (!NT_SUCCESS(PhFinalHash(&hashContext, hash, sizeof(hash), NULL)))
            return FALSE;

        if (RtlEqualMemory(hash, KeyHash, PH_HASH_SHA256_LENGTH))
            return TRUE;
    }

    return FALSE;
}

/**
 * Checks if a signer is one of the System Informer signing certificates.
 *
 * \param Signer A signer from the state data of a successful verification.
 * \return TRUE if the signer matches a pinned signing anchor, FALSE otherwise.
 */
BOOLEAN PhpIsSystemInformerSigner(
    _In_ PCRYPT_PROVIDER_SGNR Signer
    )
{
    BOOLEAN result = FALSE;
    PCERT_INFO certInfo;
    PH_STRINGREF keyName;
    PPH_STRING subject;
    PPH_STRING organization;
    PPH_STRING commonName;

    if (Signer->csCertChain == 0)
        return FALSE;

    if (!(certInfo = Signer->pasCertChain[0].pCert->pCertInfo))
        return FALSE;

    if (!(subject = PhpGetCertNameString(&certInfo->Subject)))
        return FALSE;

    PhInitializeStringRef(&keyName, L"O");
    organization = PhpGetX500Value(&subject->sr, &keyName);

    PhInitializeStringRef(&keyName, L"CN");
    commonName = PhpGetX500Value(&subject->sr, &keyName);

    if (!organization || !commonName)
        goto CleanupExit;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpSigningAnchors); i++)
    {
        CONST PH_SIGNING_ANCHOR *anchor = &PhpSigningAnchors[i];

        if (!PhEqualStringRef(&organization->sr, &anchor->Organization, TRUE))
            continue;
        if (!PhEqualStringRef(&commonName->sr, &anchor->CommonName, TRUE))
            continue;

        if (PhpIsSignerIssuedUnderKey(Signer, anchor->IssuerKeyHash))
        {
            result = TRUE;
            break;
        }
    }

CleanupExit:
    if (commonName)
        PhDereferenceObject(commonName);
    if (organization)
        PhDereferenceObject(organization);

    PhDereferenceObject(subject);

    return result;
}

/**
 * Verifies that a file is signed with a System Informer signing certificate.
 *
 * \param FileHandle A handle to the file. The handle must have FILE_READ_DATA access.
 *
 * \return STATUS_SUCCESS if the file carries a trusted signature from one of the pinned signing
 * anchors, STATUS_INVALID_IMAGE_HASH if the file is unsigned or its signature is not trusted, or
 * STATUS_TRUST_FAILURE if the signature is trusted but was not made by us.
 * \remarks Only a signature embedded in the file is considered and the network is not accessed.
 */
NTSTATUS PhpVerifyFileHandleIsSystemInformer(
    _In_ HANDLE FileHandle
    )
{
    NTSTATUS status;
    WINTRUST_FILE_INFO fileInfo;
    WINTRUST_DATA trustData;
    PCRYPT_PROVIDER_DATA provData;
    PCRYPT_PROVIDER_SGNR sgnr;

    if (PhBeginInitOnce(&PhpVerifyInitOnce))
    {
        PhpVerifyInitialization();
        PhEndInitOnce(&PhpVerifyInitOnce);
    }

    if (!PhpVerifyCacheHashTable)
        return STATUS_NOT_SUPPORTED;

    memset(&fileInfo, 0, sizeof(WINTRUST_FILE_INFO));
    fileInfo.cbStruct = sizeof(WINTRUST_FILE_INFO);
    fileInfo.pgKnownSubject = (PGUID)&WINTRUST_KNOWN_SUBJECT_PE_IMAGE;
    fileInfo.hFile = FileHandle;

    memset(&trustData, 0, sizeof(WINTRUST_DATA));
    trustData.cbStruct = sizeof(WINTRUST_DATA);
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOKE_NONE;
    trustData.dwUnionChoice = WTD_CHOICE_FILE;
    trustData.pFile = &fileInfo;
    trustData.dwStateAction = WTD_STATEACTION_VERIFY;
    trustData.dwProvFlags = WTD_SAFER_FLAG | WTD_DISABLE_MD2_MD4 | WTD_CACHE_ONLY_URL_RETRIEVAL;

    if (WinVerifyTrust_I(INVALID_HANDLE_VALUE, &WinTrustActionGenericVerifyV2, &trustData) == 0)
    {
        status = STATUS_TRUST_FAILURE;
        provData = PhGetCryptProviderDataFromStateData(trustData.hWVTStateData);

        for (ULONG i = 0; sgnr = PhGetCryptProviderSignerFromChain(provData, i, FALSE, 0); i++)
        {
            if (PhpIsSystemInformerSigner(sgnr))
            {
                status = STATUS_SUCCESS;
                break;
            }
        }
    }
    else
    {
        status = STATUS_INVALID_IMAGE_HASH;
    }

    trustData.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust_I(INVALID_HANDLE_VALUE, &WinTrustActionGenericVerifyV2, &trustData);

    return status;
}
#endif

/**
 * Verifies that a file is signed with a System Informer signing certificate.
 *
 * \param FileName A file name.
 * \param NativeFileName Specify TRUE if the file name is a native path.
 *
 * \return TRUE if the file carries a trusted signature from one of the pinned signing
 * anchors, otherwise FALSE. See PhpVerifyFileHandleIsSystemInformer.
 */
BOOLEAN PhVerifyFileIsSystemInformer(
    _In_ PCPH_STRINGREF FileName,
    _In_ BOOLEAN NativeFileName
    )
{
#if !defined(PH_BUILD_API)
    UNREFERENCED_PARAMETER(FileName);
    UNREFERENCED_PARAMETER(NativeFileName);

    return TRUE;
#else
    NTSTATUS status;
    HANDLE fileHandle;

    if (NativeFileName)
    {
        status = PhCreateFile(
            &fileHandle,
            FileName,
            FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );
    }
    else
    {
        status = PhCreateFileWin32(
            &fileHandle,
            PhGetStringRefZ(FileName),
            FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );
    }

    if (!NT_SUCCESS(status))
        return FALSE;

    status = PhpVerifyFileHandleIsSystemInformer(fileHandle);

    NtClose(fileHandle);

    return NT_SUCCESS(status);
#endif
}

/**
 * Checks if two verification cache entries are equal.
 *
 * \param Entry1 The first entry.
 * \param Entry2 The second entry.
 * \return TRUE if the entries are equal, FALSE otherwise.
 */
_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
BOOLEAN PhpVerifyCacheHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPH_VERIFY_CACHE_ENTRY entry1 = Entry1;
    PPH_VERIFY_CACHE_ENTRY entry2 = Entry2;

    return entry1->SequenceNumber == entry2->SequenceNumber &&
        PhEqualString(entry1->FileName, entry2->FileName, FALSE);
}

/**
 * Calculates the hash of a verification cache entry.
 *
 * \param Entry The entry.
 * \return The hash value.
 */
_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
ULONG PhpVerifyCacheHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    PPH_VERIFY_CACHE_ENTRY entry = Entry;

    return PhHashInt64(entry->SequenceNumber) ^
        PhHashStringRefEx(&entry->FileName->sr, FALSE, PH_STRING_HASH_XXH32);
}

/**
 * Flushes the verification cache.
 */
VOID PhFlushVerifyCache(
    VOID
    )
{
    PH_HASHTABLE_ENUM_CONTEXT enumContext;
    PPH_VERIFY_CACHE_ENTRY entry;

    if (!PhpVerifyCacheHashTable)
        return;

    PhAcquireQueuedLockExclusive(&PhpVerifyCacheLock);

    PhBeginEnumHashtable(PhpVerifyCacheHashTable, &enumContext);

    while (entry = PhNextEnumHashtable(&enumContext))
    {
        if (entry->FileName)
            PhDereferenceObject(entry->FileName);
        if (entry->VerifySignerName)
            PhDereferenceObject(entry->VerifySignerName);
    }

    PhDereferenceObject(PhpVerifyCacheHashTable);
    PhpVerifyCacheHashTable = PhCreateHashtable(
        sizeof(PH_VERIFY_CACHE_ENTRY),
        PhpVerifyCacheHashtableEqualFunction,
        PhpVerifyCacheHashtableHashFunction,
        100
        );

    PhReleaseQueuedLockExclusive(&PhpVerifyCacheLock);
}

VERIFY_RESULT PhVerifyFileWithAdditionalCatalog(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _In_opt_ PPH_STRING PackageFullName,
    _Out_opt_ PPH_STRING *SignerName
    )
{
    static CONST PH_STRINGREF codeIntegrityFileName = PH_STRINGREF_INIT(L"\\AppxMetadata\\CodeIntegrity.cat");
    VERIFY_RESULT result;
    PPH_STRING additionalCatalogFileName = NULL;
    PCERT_CONTEXT *signatures;
    ULONG numberOfSignatures;

    if (PackageFullName)
    {
        PPH_STRING packagePath;

        if (packagePath = PhGetPackagePath(PackageFullName))
        {
            additionalCatalogFileName = PhConcatStringRef2(&packagePath->sr, &codeIntegrityFileName);
            PhDereferenceObject(packagePath);
        }
    }

    if (additionalCatalogFileName)
    {
        Information->NumberOfCatalogFileNames = 1;
        Information->CatalogFileNames = &additionalCatalogFileName->Buffer;
    }

    if (!NT_SUCCESS(PhVerifyFileEx(Information, &result, &signatures, &numberOfSignatures)))
    {
        result = VrUnknown;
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

    return result;
}

/**
 * Verifies a file's digital signature, using a cached result if possible.
 *
 * \param FileName A file name.
 * \param PackageFullName An associated package name.
 * \param SignerName A variable which receives a pointer to a string containing the signer name. You
 * must free the string using PhDereferenceObject() when you no longer need it. Note that the signer
 * name may be NULL if it is not valid.
 * \param NativeFileName Specify TRUE if the file name is a native path.
 * \param CachedOnly Specify TRUE to fail the function when no cached result exists.
 *
 * \return A VERIFY_RESULT value.
 */
VERIFY_RESULT PhVerifyFileCached(
    _In_ PPH_STRING FileName,
    _In_opt_ PPH_STRING PackageFullName,
    _Out_opt_ PPH_STRING *SignerName,
    _In_ BOOLEAN NativeFileName,
    _In_ BOOLEAN CachedOnly
    )
{
#ifdef PH_ENABLE_VERIFY_CACHE
    HANDLE fileHandle;
    LONGLONG sequenceNumber = 0;

    if (PhBeginInitOnce(&PhpVerifyInitOnce))
    {
        PhpVerifyInitialization();
        PhEndInitOnce(&PhpVerifyInitOnce);
    }

    if (!PhpVerifyCacheHashTable)
    {
        if (SignerName) *SignerName = NULL;
        return VrUnknown;
    }

    if (NativeFileName)
    {
        if (!NT_SUCCESS(PhCreateFile(
            &fileHandle,
            &FileName->sr,
            FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            )))
        {
            if (SignerName) *SignerName = NULL;
            return VrUnknown;
        }
    }
    else
    {
        if (!NT_SUCCESS(PhCreateFileWin32(
            &fileHandle,
            FileName->Buffer,
            FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            )))
        {
            if (SignerName) *SignerName = NULL;
            return VrUnknown;
        }
    }

    PhSetFileIoPriorityHint(fileHandle, IoPriorityVeryLow);

    // The cache key is (FileName, USN). Without a USN (FAT/exFAT, SMB, NTFS with no active journal)
    // replacing the file would not change the key, so the result is neither looked up nor cached.
    if (!NT_SUCCESS(PhGetFileUsn(fileHandle, &sequenceNumber)))
        sequenceNumber = 0;

    if (sequenceNumber != 0)
    {
        PPH_VERIFY_CACHE_ENTRY entry;
        PH_VERIFY_CACHE_ENTRY lookupEntry;

        lookupEntry.FileName = FileName;
        lookupEntry.SequenceNumber = sequenceNumber;

        PhAcquireQueuedLockShared(&PhpVerifyCacheLock);

        if (entry = PhFindEntryHashtable(PhpVerifyCacheHashTable, &lookupEntry))
        {
            VERIFY_RESULT verifyResult = entry->VerifyResult;

            if (SignerName)
                PhSetReference(SignerName, entry->VerifySignerName);

            PhReleaseQueuedLockShared(&PhpVerifyCacheLock);

            NtClose(fileHandle);

            return verifyResult;
        }

        PhReleaseQueuedLockShared(&PhpVerifyCacheLock);
    }

    {
        VERIFY_RESULT result;
        PPH_STRING signerName;

        if (!CachedOnly)
        {
            PH_VERIFY_FILE_INFO info;

            memset(&info, 0, sizeof(PH_VERIFY_FILE_INFO));
            info.Flags = PH_VERIFY_PREVENT_NETWORK_ACCESS;
            info.FileHandle = fileHandle;
            result = PhVerifyFileWithAdditionalCatalog(&info, PackageFullName, &signerName);

            if (result != VrTrusted)
                PhClearReference(&signerName);
        }
        else
        {
            result = VrUnknown;
            signerName = NULL;
        }

        if (!CachedOnly && sequenceNumber != 0) // if (result != VrUnknown)
        {
            PH_VERIFY_CACHE_ENTRY newEntry;

            newEntry.FileName = FileName;
            newEntry.SequenceNumber = sequenceNumber;
            newEntry.VerifyResult = result;
            newEntry.VerifySignerName = signerName;

            PhAcquireQueuedLockExclusive(&PhpVerifyCacheLock);

            if (PhAddEntryHashtable(PhpVerifyCacheHashTable, &newEntry))
            {
                // We successfully added the cache entry. Add references.
                PhReferenceObject(FileName);

                if (signerName)
                    PhReferenceObject(signerName);
            }

            PhReleaseQueuedLockExclusive(&PhpVerifyCacheLock);
        }

        if (SignerName)
        {
            *SignerName = signerName;
        }
        else
        {
            if (signerName)
                PhDereferenceObject(signerName);
        }

        NtClose(fileHandle);

        return result;
    }
#else
    VERIFY_RESULT result;
    PPH_STRING signerName;
    PH_VERIFY_FILE_INFO info;

    memset(&info, 0, sizeof(PH_VERIFY_FILE_INFO));
    info.FileName = FileName->Buffer;
    info.Flags = PH_VERIFY_PREVENT_NETWORK_ACCESS;
    result = PhVerifyFileWithAdditionalCatalog(&info, PackageFullName, &signerName);

    if (result != VrTrusted)
        PhClearReference(&signerName);

    if (SignerName)
    {
        *SignerName = signerName;
    }
    else
    {
        if (signerName)
            PhDereferenceObject(signerName);
    }

    return result;
#endif
}

#if (PH_VERIFY_FUTURE)
/**
 * Converts a signature state to a VERIFY_RESULT value.
 *
 * \param Status The signature state.
 * \return A VERIFY_RESULT value.
 */
VERIFY_RESULT PhpSignatureStateToVerifyResult(
    _In_ LONG Status
    )
{
    switch (Status)
    {
    case SIGNATURE_STATE_VALID:
    case SIGNATURE_STATE_TRUSTED:
        return VrTrusted;
    case SIGNATURE_STATE_UNSIGNED_MISSING:
        return VrNoSignature; // TRUST_E_NOSIGNATURE
    case SIGNATURE_STATE_UNSIGNED_UNSUPPORTED:
        return VrNoSignature; // TRUST_E_NOSIGNATURE
    case SIGNATURE_STATE_UNSIGNED_POLICY:
        return VrNoSignature; // TRUST_E_NOSIGNATURE
    case SIGNATURE_STATE_INVALID_CORRUPT:
        return VrBadSignature; // TRUST_E_BAD_DIGEST
    case SIGNATURE_STATE_INVALID_POLICY:
        return VrSecuritySettings; // CRYPT_E_BAD_MSG
    case SIGNATURE_STATE_UNTRUSTED:
        return VrDistrust; // TRUST_E_EXPLICIT_DISTRUST
    default:
        return VrSecuritySettings;
    }
}

/**
 * Verifies a file's digital signature using signature information.
 *
 * \param Information The verify file information.
 * \param FileName Optional file name.
 * \param FileHandle Optional file handle.
 * \param Signatures A variable which receives a pointer to an array of certificate contexts.
 * \param NumberOfSignatures A variable which receives the number of signatures.
 * \return A VERIFY_RESULT value.
 */
VERIFY_RESULT PhVerifyFileSignatureInfo(
    _In_ PPH_VERIFY_FILE_INFO Information,
    _In_opt_ PCWSTR FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PCERT_CONTEXT** Signatures,
    _Out_ PULONG NumberOfSignatures
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static _WTGetSignatureInfo WTGetSignatureInfo_I = NULL;
    VERIFY_RESULT verifyResult = VrNoSignature;
    SIGNATURE_INFO signatureInfo = { sizeof(SIGNATURE_INFO) };
    PVOID certificateContext = NULL;
    HANDLE verifyTrustStateData = NULL;
    HRESULT status;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID wintrust;

        if (wintrust = PhLoadLibrary(L"wintrust.dll"))
        {
            WTGetSignatureInfo_I = PhGetDllBaseProcedureAddress(wintrust, "WTGetSignatureInfo", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!WTGetSignatureInfo_I)
    {
        *Signatures = NULL;
        *NumberOfSignatures = 0;
        return VrUnknown;
    }

    status = WTGetSignatureInfo_I(
        FileName,
        FileHandle,
        SIF_AUTHENTICODE_SIGNED | SIF_CATALOG_SIGNED | SIF_BASE_VERIFICATION,
        &signatureInfo,
        &certificateContext,
        &verifyTrustStateData
        );

    if (!SUCCEEDED(status))
    {
        *Signatures = NULL;
        *NumberOfSignatures = 0;
        return VrUnknown;
    }

    verifyResult = PhpSignatureStateToVerifyResult(signatureInfo.nSignatureState);
    PhpGetSignaturesFromStateData(verifyTrustStateData, Signatures, NumberOfSignatures);

    if (status == S_OK && verifyTrustStateData && (Information->Flags & PH_VERIFY_VIEW_PROPERTIES))
        PhpViewSignerInfo(Information, verifyTrustStateData);

    if (verifyTrustStateData && WinVerifyTrust_I)
    {
        WINTRUST_DATA verifyTrustData;

        memset(&verifyTrustData, 0, sizeof(WINTRUST_DATA));
        verifyTrustData.cbStruct = sizeof(WINTRUST_DATA);
        verifyTrustData.dwUIChoice = WTD_UI_NONE;
        verifyTrustData.dwUnionChoice = WTD_CHOICE_BLOB;
        verifyTrustData.dwStateAction = WTD_STATEACTION_CLOSE;
        verifyTrustData.hWVTStateData = verifyTrustStateData;

        WinVerifyTrust_I(INVALID_HANDLE_VALUE, &WinTrustActionGenericVerifyV2, &verifyTrustData);
    }

    if (certificateContext && CertFreeCertificateContext_I)
    {
        CertFreeCertificateContext_I(certificateContext);
    }

    return verifyResult;
}

/**
 * Gets the program name from a crypt message.
 *
 * \param CryptMsgHandle The crypt message handle.
 * \return A pointer to a string containing the program name.
 */
PPH_STRING PhGetProgramNameFromMessage(
    _In_ HCRYPTMSG CryptMsgHandle
    )
{
    PPH_STRING signerName = NULL;
    ULONG signerInfoLength = 0;
    PCMSG_SIGNER_INFO signerInfo;

    if (!CryptMsgGetParam(
        CryptMsgHandle,
        CMSG_SIGNER_INFO_PARAM,
        0,
        NULL,
        &signerInfoLength
        ))
    {
        return NULL;
    }

    signerInfo = PhAllocate(signerInfoLength);

    if (!CryptMsgGetParam(
        CryptMsgHandle,
        CMSG_SIGNER_INFO_PARAM,
        0,
        signerInfo,
        &signerInfoLength
        ))
    {
        PhFree(signerInfo);
        return NULL;
    }

    for (ULONG i = 0; i < signerInfo->AuthAttrs.cAttr; i++)
    {
        if (PhEqualBytesZ(SPC_SP_OPUS_INFO_OBJID, signerInfo->AuthAttrs.rgAttr[i].pszObjId, TRUE))
        {
            ULONG opusInfoLength = 0;
            PSPC_SP_OPUS_INFO opusInfo;

            if (!CryptDecodeObjectEx(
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
                goto CleanupExit;
            }

            if (opusInfo->pwszProgramName)
            {
                signerName = PhCreateString(opusInfo->pwszProgramName);
            }

            LocalFree(opusInfo);
            break;
        }
    }

CleanupExit:
    PhFree(signerInfo);

    return signerName;
}

// rev from WTHelperIsChainedToMicrosoftFromStateData (dmex)
/**
 * Checks if state data is chained to Microsoft.
 *
 * \param StateData The state data handle.
 * \param IncludeMicrosoftTestRootCerts Whether to include Microsoft test root certificates.
 * \return TRUE if the state data is chained to Microsoft, FALSE otherwise.
 */
BOOLEAN PhIsChainedToMicrosoftFromStateData(
    _In_ HANDLE StateData,
    _In_ BOOLEAN IncludeMicrosoftTestRootCerts
    )
{
    BOOLEAN status = FALSE;
    PCRYPT_PROVIDER_DATA provData;
    PCRYPT_PROVIDER_SGNR provSigner;
    HCERTSTORE cryptStoreHandle;

    provData = PhGetCryptProviderDataFromStateData(StateData);

    if (!provData)
        return FALSE;

    provSigner = PhGetCryptProviderSignerFromChain(provData, 0, FALSE, 0);

    if (!provSigner)
        return FALSE;

    cryptStoreHandle = CertOpenStore(
        CERT_STORE_PROV_MSG,
        provData->dwEncoding,
        0,
        0,
        provData->hMsg
        );

    if (!cryptStoreHandle)
        return FALSE;

    status = PhIsChainedToMicrosoft(
        provSigner->pasCertChain->pCert,
        cryptStoreHandle,
        IncludeMicrosoftTestRootCerts
        );

    CertCloseStore(cryptStoreHandle, 0);

    return status;
}

// rev from ChainToMicrosoftRoot (dmex)
/**
 * Verifies a certificate chain to a Microsoft root.
 *
 * \param ChainContext The certificate chain context.
 * \param CheckOsBinary Whether to check for an OS binary root.
 * \return TRUE if the certificate chain is verified to a Microsoft root, FALSE otherwise.
 */
BOOLEAN PhVerifyCertificateChainToMicrosoftRoot(
    _In_ PCCERT_CHAIN_CONTEXT ChainContext,
    _In_ BOOLEAN CheckOsBinary
    )
{
    CERT_CHAIN_POLICY_PARA policyPara = { sizeof(CERT_CHAIN_POLICY_PARA) };
    CERT_CHAIN_POLICY_STATUS policyStatus = { sizeof(CERT_CHAIN_POLICY_STATUS) };

    if (CheckOsBinary)
    {
        SetFlag(policyPara.dwFlags, MICROSOFT_ROOT_CERT_CHAIN_POLICY_CHECK_APPLICATION_ROOT_FLAG); // MicrosoftWindows vs MicrosoftCorporation
    }

    if (CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_MICROSOFT_ROOT, ChainContext, &policyPara, &policyStatus))
    {
        if (policyStatus.dwError == ERROR_SUCCESS)
            return TRUE;
    }

    return FALSE;
}

// rev from IsMicrosoftRootChain (dmex)
/**
 * Checks if a certificate chain is a Microsoft root chain.
 *
 * \param ChainContext The certificate chain context.
 * \return TRUE if the certificate chain is a Microsoft root chain, FALSE otherwise.
 */
BOOLEAN PhVerifyCertificateIsMicrosoftRootChain(
    _In_ PCCERT_CHAIN_CONTEXT ChainContext
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOLEAN InsiderBuild = FALSE;
    CERT_CHAIN_POLICY_PARA policyPara = { sizeof(CERT_CHAIN_POLICY_PARA) };
    CERT_CHAIN_POLICY_STATUS policyStatus = { sizeof(CERT_CHAIN_POLICY_STATUS) };

    if (PhBeginInitOnce(&initOnce))
    {
        SYSTEM_CODEINTEGRITY_INFORMATION integrityInfo;

        if (NT_SUCCESS(NtQuerySystemInformation(
            SystemCodeIntegrityInformation,
            &integrityInfo,
            sizeof(SYSTEM_CODEINTEGRITY_INFORMATION),
            NULL
            )))
        {
            if (BooleanFlagOn(integrityInfo.CodeIntegrityOptions, CODEINTEGRITY_OPTION_FLIGHTING_ENABLED) ||
                BooleanFlagOn(integrityInfo.CodeIntegrityOptions, CODEINTEGRITY_OPTION_TEST_BUILD))
            {
                InsiderBuild = TRUE;
            }
        }

        PhEndInitOnce(&initOnce);
    }

    if (InsiderBuild)
    {
        policyPara.dwFlags = MICROSOFT_ROOT_CERT_CHAIN_POLICY_ENABLE_TEST_ROOT_FLAG; // required
    }

    if (CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_MICROSOFT_ROOT, ChainContext, &policyPara, &policyStatus))
    {
        if (policyStatus.dwError == ERROR_SUCCESS)
            return TRUE;
    }

    return FALSE;
}

#include <mssip.h>

#include <pshpack1.h>
typedef struct _SPC_PE_IMAGE_PAGE_HASHES_V1
{
    ULONG PageOffset;
    BYTE PageHash[20]; // SHA-1
} SPC_PE_IMAGE_PAGE_HASHES_V1, *PSPC_PE_IMAGE_PAGE_HASHES_V1;

typedef struct _SPC_PE_IMAGE_PAGE_HASHES_V2
{
    ULONG PageOffset;
    BYTE PageHash[32]; // SHA-256
} SPC_PE_IMAGE_PAGE_HASHES_V2, *PSPC_PE_IMAGE_PAGE_HASHES_V2;
#include <poppack.h>

// Based on peview PvEnumSpcAuthenticodePageHashes (dmex)
/**
 * Enumerates SPC Authenticode page hashes from state data.
 *
 * \param StateData The state data handle.
 * \return A pointer to a list of page hashes.
 */
PPH_LIST PhEnumSpcAuthenticodePageHashesFromStateData(
    _In_ HANDLE StateData
    )
{
    PPH_LIST pageHashList = NULL;
    PCRYPT_PROVIDER_DATA provData;
    PPROVDATA_SIP provSipData;
    PSIP_INDIRECT_DATA indirectData;
    PSPC_PE_IMAGE_DATA spcPeImageDataBuffer = NULL;
    ULONG spcPeImageDataLength = 0;

    // WintrustSetDefaultIncludePEPageHashes(TRUE);

    if (!(provData = PhGetCryptProviderDataFromStateData(StateData)))
        return FALSE;
    if (!(provSipData = provData->pPDSip))
        return FALSE;
    if (!(indirectData = provSipData->psIndirectData))
        return FALSE;

    if (!PhEqualBytesZ(indirectData->Data.pszObjId, SPC_PE_IMAGE_DATA_OBJID, FALSE))
        return FALSE;

    if (!CryptDecodeObjectEx(
        X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
        SPC_PE_IMAGE_DATA_STRUCT,
        indirectData->Data.Value.pbData,
        indirectData->Data.Value.cbData,
        CRYPT_DECODE_NOCOPY_FLAG | CRYPT_DECODE_ALLOC_FLAG,
        NULL,
        &spcPeImageDataBuffer,
        &spcPeImageDataLength
        ))
    {
        return FALSE;
    }

    if (
        spcPeImageDataBuffer->pFile->dwLinkChoice == SPC_MONIKER_LINK_CHOICE &&
        RtlEqualMemory(spcPeImageDataBuffer->pFile->Moniker.ClassId, (SPC_UUID)SpcSerializedObjectAttributesClassId, sizeof((SPC_UUID)SpcSerializedObjectAttributesClassId))
        )
    {
        ULONG spcSerializedObjectAttributesLength = 0;
        PCRYPT_ATTRIBUTES spcSerializedObjectAttributesBuffer = NULL;

        if (CryptDecodeObjectEx(
            X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
            PKCS_ATTRIBUTES,
            spcPeImageDataBuffer->pFile->Moniker.SerializedData.pbData,
            spcPeImageDataBuffer->pFile->Moniker.SerializedData.cbData,
            CRYPT_DECODE_NOCOPY_FLAG | CRYPT_DECODE_ALLOC_FLAG,
            NULL,
            &spcSerializedObjectAttributesBuffer,
            &spcSerializedObjectAttributesLength
            ))
        {
            for (ULONG i = 0; i < spcSerializedObjectAttributesBuffer->cAttr; i++)
            {
                CRYPT_ATTRIBUTE spcSerializedObjectBuffer = spcSerializedObjectAttributesBuffer->rgAttr[i];
                PCRYPT_DATA_BLOB spcImagePageHashesBuffer = NULL;
                ULONG spcImagePageHashesLength = 0;

                // for (ULONG j = 0; j < spcSerializedObjectBuffer.cValue; j++)

                if (CryptDecodeObjectEx(
                    X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                    X509_OCTET_STRING,
                    spcSerializedObjectBuffer.rgValue->pbData,
                    spcSerializedObjectBuffer.rgValue->cbData,
                    CRYPT_DECODE_NOCOPY_FLAG | CRYPT_DECODE_ALLOC_FLAG,
                    NULL,
                    &spcImagePageHashesBuffer,
                    &spcImagePageHashesLength
                    ))
                {
                    if (PhEqualBytesZ(spcSerializedObjectBuffer.pszObjId, SPC_PE_IMAGE_PAGE_HASHES_V1_OBJID, FALSE))
                    {
                        ULONG count = spcImagePageHashesBuffer->cbData / sizeof(SPC_PE_IMAGE_PAGE_HASHES_V1);
                        pageHashList = PhCreateList(count);

                        for (ULONG k = 0; k < count; k++)
                        {
                            PSPC_PE_IMAGE_PAGE_HASHES_V1 entry = PTR_ADD_OFFSET(spcImagePageHashesBuffer->pbData, sizeof(SPC_PE_IMAGE_PAGE_HASHES_V1) * k);
                            PSPC_PE_IMAGE_PAGE_HASHES_V2 thunk;

                            thunk = PhAllocateZero(sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2));
                            thunk->PageOffset = entry->PageOffset;
                            memcpy_s(thunk->PageHash, sizeof(thunk->PageHash), entry->PageHash, sizeof(entry->PageHash));
                            PhAddItemList(pageHashList, thunk);
                        }
                    }
                    else if (PhEqualBytesZ(spcSerializedObjectBuffer.pszObjId, SPC_PE_IMAGE_PAGE_HASHES_V2_OBJID, FALSE))
                    {
                        ULONG count = spcImagePageHashesBuffer->cbData / sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2);
                        pageHashList = PhCreateList(count);

                        for (ULONG k = 0; k < count; k++)
                        {
                            PSPC_PE_IMAGE_PAGE_HASHES_V2 entry = PTR_ADD_OFFSET(spcImagePageHashesBuffer->pbData, sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2) * k);

                            PhAddItemList(pageHashList, PhAllocateCopy(entry, sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2)));
                        }
                    }

                    LocalFree(spcImagePageHashesBuffer);
                }
            }

            LocalFree(spcSerializedObjectAttributesBuffer);
        }
    }

    LocalFree(spcPeImageDataBuffer);

    return pageHashList;
}

#endif

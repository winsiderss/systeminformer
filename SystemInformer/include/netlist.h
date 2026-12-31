/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2016
 *     dmex    2017-2023
 *
 */

#ifndef PH_NETLIST_H
#define PH_NETLIST_H

#include <phuisup.h>

// Columns

#define PHNETLC_PROCESS 0
#define PHNETLC_PID 1
#define PHNETLC_LOCALADDRESS 2
#define PHNETLC_LOCALPORT 3
#define PHNETLC_REMOTEADDRESS 4
#define PHNETLC_REMOTEPORT 5
#define PHNETLC_PROTOCOL 6
#define PHNETLC_STATE 7
#define PHNETLC_OWNER 8
#define PHNETLC_TIMESTAMP 9
#define PHNETLC_LOCALHOSTNAME 10
#define PHNETLC_REMOTEHOSTNAME 11
#define PHNETLC_TIMELINE 12
#define PHNETLC_HV_SERVICE 13
#define PHNETLC_MODE 14
#define PHNETLC_FAMILY 15
#define PHNETLC_NAGLE 16
#define PHNETLC_APPLIEDSETTING 17
#define PHNETLC_DURATION 18
#define PHNETLC_SACK 19
#define PHNETLC_SENDWINDOWSCALE 20
#define PHNETLC_RECEIVEWINDOWSCALE 21
#define PHNETLC_MAXIMUM 22

// begin_phapppub
typedef struct _PH_NETWORK_NODE
{
    PH_TREENEW_NODE Node;

    PH_SH_STATE ShState;

    PPH_NETWORK_ITEM NetworkItem;

    PPH_STRING ProcessNameText;
    PPH_STRING TimeStampText;
    WCHAR ProcessIdString[PH_INT32_STR_LEN_1];
// end_phapppub

    PPH_STRING TooltipText;
    WCHAR ConnectionDurationString[PH_INT32_STR_LEN_1];
    WCHAR SendWindowScaleString[PH_INT32_STR_LEN_1];
    WCHAR ReceiveWindowScaleString[PH_INT32_STR_LEN_1];

    ULONG64 UniqueId;

    PH_STRINGREF TextCache[PHNETLC_MAXIMUM];
// begin_phapppub
} PH_NETWORK_NODE, *PPH_NETWORK_NODE;
// end_phapppub

VOID PhNetworkTreeListInitialization(
    VOID
    );

VOID PhInitializeNetworkTreeList(
    _In_ HWND TreeNewHandle
    );

VOID PhLoadSettingsNetworkTreeList(
    VOID
    );

VOID PhSaveSettingsNetworkTreeList(
    VOID
    );

// begin_phapppub
PHAPPAPI
PPH_TN_FILTER_SUPPORT
NTAPI
PhGetFilterSupportNetworkTreeList(
    VOID
    );
// end_phapppub

PPH_NETWORK_NODE PhAddNetworkNode(
    _In_ PPH_NETWORK_ITEM NetworkItem,
    _In_ ULONG RunId
    );

// begin_phapppub
PHAPPAPI
PPH_NETWORK_NODE
NTAPI
PhFindNetworkNode(
    _In_ PPH_NETWORK_ITEM NetworkItem
    );
// end_phapppub

VOID PhRemoveNetworkNode(
    _In_ PPH_NETWORK_NODE NetworkNode
    );

VOID PhUpdateNetworkNode(
    _In_ PPH_NETWORK_NODE NetworkNode
    );

VOID PhTickNetworkNodes(
    VOID
    );

PPH_NETWORK_ITEM PhGetSelectedNetworkItem(
    VOID
    );

VOID PhGetSelectedNetworkItems(
    _Out_ PPH_NETWORK_ITEM **NetworkItems,
    _Out_ PULONG NumberOfNetworkItems
    );

// begin_phapppub
VOID PhDeselectAllNetworkNodes(
    VOID
    );
// end_phapppub

BOOLEAN PhSelectAndEnsureVisibleNetworkNode(
    _In_ PPH_NETWORK_NODE NetworkNode
    );

VOID PhInvalidateAllNetworkNodes(
    VOID
    );

VOID PhInvalidateAllNetworkNodesHostnames(
    VOID
    );

VOID PhCopyNetworkList(
    VOID
    );

VOID PhWriteNetworkList(
    _Inout_ PPH_FILE_STREAM FileStream,
    _In_ ULONG Mode
    );

PPH_LIST PhDuplicateNetworkNodeList(
    VOID
    );

#endif

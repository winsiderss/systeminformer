/*
 * NSI definitions
 *
 * This file is part of System Informer.
 */

#ifndef _NTNSI_H
#define _NTNSI_H

#ifndef __WINDOT11_H__
#define __WINDOT11_H__
#endif

#include <winsock2.h>
#include <rpc.h>
#include <ws2tcpip.h>
#include <ws2def.h>
#include <windns.h>
#include <nldef.h>
#include <ndis/types.h>
#include <ndis/oidtypes.h>
#include <ntddndis.h>
#include <ip2string.h>
#include <ipexport.h>
#include <ipmib.h>
#include <netiodef.h>
#include <iphlpapi.h>
#include <mstcpip.h>
#include <tcpestats.h>
#include <tcpmib.h>

// Prefer the SDK declaration (ndis/objectheader.h, included by ntddndis.h) so that header can be included in either
// order. Keep the definition below for SDKs that do not provide it.

#if defined(__has_include)
#if __has_include(<ndis/objectheader.h>)
#include <ndis/objectheader.h>
#define PHNT_NDIS_OBJECT_HEADER_DEFINED
#endif
#endif

#ifndef PHNT_NDIS_OBJECT_HEADER_DEFINED
#define PHNT_NDIS_OBJECT_HEADER_DEFINED
/**
 * The NDIS_OBJECT_HEADER structure identifies the type, revision and size of a versioned NDIS structure. NDIS validates
 * all three before it reads the rest of the structure, which lets a newer driver accept older callers' layouts.
 *
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/objectheader/ns-objectheader-ndis_object_header
 */
typedef struct _NDIS_OBJECT_HEADER
{
    UCHAR Type;                     // NDIS_OBJECT_TYPE_* value that identifies the structure.
    UCHAR Revision;                 // Structure revision; higher revisions append fields.
    USHORT Size;                    // Size in bytes of the structure, including this header.
} NDIS_OBJECT_HEADER, *PNDIS_OBJECT_HEADER;
#endif

#ifndef NDIS_OBJECT_TYPE_NSI_COMPARTMENT_RW_STRUCT
#define NDIS_OBJECT_TYPE_NSI_COMPARTMENT_RW_STRUCT 0xAD // ntddndis.h
#endif

#define NDIS_NSI_COMPARTMENT_RW_REVISION_1 1 // through CompartmentGuid
#define NDIS_NSI_COMPARTMENT_RW_REVISION_3 3 // through NamespaceGuid (current; written by iphlpapi.dll!CreateCompartment)

#define NDIS_SIZEOF_NSI_COMPARTMENT_RW_REVISION_1 RTL_SIZEOF_THROUGH_FIELD(NDIS_NSI_COMPARTMENT_RW, CompartmentGuid)
#define NDIS_SIZEOF_NSI_COMPARTMENT_RW_REVISION_3 RTL_SIZEOF_THROUGH_FIELD(NDIS_NSI_COMPARTMENT_RW, NamespaceGuid)

//
// NPI Module and Interface Identifiers
//

#ifndef _NETIODEF_
typedef GUID NPIID, *PNPIID;

/**
 * The NPI_MODULEID_TYPE values say how an NPI_MODULEID identifies its module: by GUID (all NSI providers) or by interface LUID.
 */
typedef enum _NPI_MODULEID_TYPE
{
    MIT_GUID = 0x1, // The module identifier is stored in NPI_MODULEID.Guid.
    MIT_IF_LUID = 0x2 // The module identifier is stored in NPI_MODULEID.IfLuid.
} NPI_MODULEID_TYPE, *PNPI_MODULEID_TYPE;

/**
 * The NPI_MODULEID structure identifies a Network Programming Interface (NPI) module, such as NPI_MS_TCP_MODULEID or
 * NPI_MS_NDIS_MODULEID. Every NSI routine takes a module ID to select the provider (tcpip.sys, ndis.sys, ...) that owns
 * the object being queried or set.
 *
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/netioddk/ns-netioddk-_npi_moduleid
 */
typedef struct _NPI_MODULEID
{
    USHORT Length;
    NPI_MODULEID_TYPE Type;
    union
    {
        GUID Guid;
        LUID IfLuid;
    };
} NPI_MODULEID, *PNPI_MODULEID;

#endif

//
// NPI module IDs
//

#define NPI_MS_IPV4_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A00, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // NSI_IP_OBJECT_ID
#define NPI_MS_IPV6_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A01, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // NSI_IP_OBJECT_ID
#define NPI_MS_UDP_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A02, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // NSI_UDP_OBJECT_ID
#define NPI_MS_TCP_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A03, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // NSI_TCP_OBJECT_ID
#define NPI_MS_NMR_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A09, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // NSI_NMR_OBJECT_ID
#define NPI_MS_TUN_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A10, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // tunnel.sys NMR clients; no NSI provider registration observed
#define NPI_MS_FL4L_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A0E, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // tcpip.sys IPv4 loopback framing provider
#define NPI_MS_FL6L_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A0F, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // tcpip.sys IPv6 loopback framing provider
#define NPI_MS_EQOS_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A1D, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          //
#define NPI_MS_WANARPV4_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A16, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }      //
#define NPI_MS_FL48_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A0A, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // NSI_FL_OBJECT_ID
#define NPI_MS_FL68_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A0B, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // NSI_FL_OBJECT_ID
#define NPI_MS_WANARPV6_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A17, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }      //
#define NPI_MS_FL_WANARP_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A18, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }     //
#define NPI_MS_TCPIP_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A35, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }         // No static object table
#define NPI_MS_NDIS_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A11, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // NSI_NDIS_OBJECT_ID
#define NPI_MS_FL4T_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A1B, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // tcpip.sys IPv4 tunnel framing provider
#define NPI_MS_FL6T_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A1C, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          // NSI_FL6T_OBJECT_ID
#define NPI_MS_FLRDMA_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A1E, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }        // NSI_FL_RDMA_OBJECT_ID
#define NPI_MS_RAW_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A07, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // NSI_RAW_OBJECT_ID
#define NPI_MS_WSK_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A0D, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           //
#define NPI_MS_PACER_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A19, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }         //
#define NPI_MS_RSS_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A22, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // NSI_RSS_OBJECT_ID
#define NPI_MS_EQOSPROXY_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A2A, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }     //
#define NPI_MS_FSE_CLIENT_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A32, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }    //
#define NPI_MS_IPSEC_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A34, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }         //
#define NPI_MS_IPS_LB_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xD49FE21E, 0x1F02, 0x400F, { 0xA9, 0xCB, 0xD9, 0xC8, 0x0A, 0x6E, 0x2E, 0x69 } } }        //
#define NPI_MS_PKTMON_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A2E, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }        //
#define NPI_MS_PKTMON_NETEVT_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A37, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } } //
#define NPI_MS_TDX_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A04, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // NSI_TDX_OBJECT_ID
#define NPI_MS_NSI_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A05, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           //
#define NPI_MS_NETIO_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A1A, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }         //
#define NPI_MS_AFD_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A36, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }           // NSI_AFD_OBJECT_ID
#define NPI_MS_DNSK_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A38, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }          //
#define NPI_MS_WINNAT_MODULEID_INIT { sizeof(NPI_MODULEID), MIT_GUID, { 0xEB004A20, 0x9B1A, 0x11D4, { 0x91, 0x23, 0x00, 0x50, 0x04, 0x77, 0x59, 0xBC } } }        // NSI_WINNAT_OBJECT_ID

EXTERN_C CONST NPI_MODULEID NPI_MS_IPV4_MODULEID;          // IPv4 network layer module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_IPV6_MODULEID;          // IPv6 network layer module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_UDP_MODULEID;           // UDP transport module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_TCP_MODULEID;           // TCP transport module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_NMR_MODULEID;           // Network Module Registrar (netio.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_TUN_MODULEID;           // Tunnel miniport module (tunnel.sys); registers NMR clients, not an NSI provider.
EXTERN_C CONST NPI_MODULEID NPI_MS_FL4L_MODULEID;          // IPv4 loopback framing layer.
EXTERN_C CONST NPI_MODULEID NPI_MS_FL6L_MODULEID;          // IPv6 loopback framing layer.
EXTERN_C CONST NPI_MODULEID NPI_MS_EQOS_MODULEID;          // Unified QoS provider registered by tcpip.sys for NPI_UQOS_INTERFACE_ID.
EXTERN_C CONST NPI_MODULEID NPI_MS_WANARPV4_MODULEID;      // IPv4 WAN ARP module (wanarp.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_FL48_MODULEID;          // IPv4 framing layer over NDIS (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_FL68_MODULEID;          // IPv6 framing layer over NDIS (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_WANARPV6_MODULEID;      // IPv6 WAN ARP module (wanarp.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_FL_WANARP_MODULEID;     // WANARP NMR client for network-layer PnP events (wanarp.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_TCPIP_MODULEID;         // TCP/IP stack module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_NDIS_MODULEID;          // NDIS module (ndis.sys): interfaces, compartments and interface stacks.
EXTERN_C CONST NPI_MODULEID NPI_MS_FL4T_MODULEID;          // IPv4 tunnel framing layer.
EXTERN_C CONST NPI_MODULEID NPI_MS_FL6T_MODULEID;          // IPv6 tunnel (Teredo) framing layer.
EXTERN_C CONST NPI_MODULEID NPI_MS_FLRDMA_MODULEID;        // RDMA framing layer.
EXTERN_C CONST NPI_MODULEID NPI_MS_EQOSPROXY_MODULEID;     // Unified QoS proxy NMR client registered by tcpip.sys for NPI_UQOS_INTERFACE_ID.
EXTERN_C CONST NPI_MODULEID NPI_MS_FSE_CLIENT_MODULEID;    // FSE client module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_IPS_LB_MODULEID;        // IPsec load balancing module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_IPSEC_MODULEID;         // IPsec module (tcpip.sys, IpsecPktMonClientInitialize).
EXTERN_C CONST NPI_MODULEID NPI_MS_PACER_MODULEID;         // QoS packet scheduler NMR provider (pacer.sys, PcpStartQoSProvider).
EXTERN_C CONST NPI_MODULEID NPI_MS_PKTMON_MODULEID;        // Packet Monitor NMR provider (pktmon.sys, PktMonNmrInitialize).
EXTERN_C CONST NPI_MODULEID NPI_MS_PKTMON_NETEVT_MODULEID; // Packet Monitor network event NMR provider (pktmon.sys, PktMonNetEvtNmrInitialize).
EXTERN_C CONST NPI_MODULEID NPI_MS_RAW_MODULEID;           // Raw IP transport module (tcpip.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_RSS_MODULEID;           // RSS NSI provider registered by tcpip.sys (RssStartNsiProvider).
EXTERN_C CONST NPI_MODULEID NPI_MS_WSK_MODULEID;           // Winsock Kernel (WSK) module (afd.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_TDX_MODULEID;           // TDI translation module (tdx.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_NSI_MODULEID;           // Network Store Interface module (netio.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_NETIO_MODULEID;         // NETIO module (netio.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_AFD_MODULEID;           // Ancillary Function Driver module (afd.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_DNSK_MODULEID;          // Kernel DNS module (afd.sys).
EXTERN_C CONST NPI_MODULEID NPI_MS_WINNAT_MODULEID;        // Windows NAT module (winnat.sys).

//
// NPI interface IDs
//

#define NPI_FRAMING_LAYER_ID_INIT { 0x2227E801, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_NETWORK_LAYER_ID_INIT { 0x2227E802, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_WSK_INTERFACE_ID_INIT { 0x2227E803, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_TRANSPORT_LAYER_ID_INIT { 0x2227E804, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_NSI_MODULE_ID_INIT { 0x2227E806, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_NL_PNP_EVENT_ACCESS_ID_INIT { 0x2227E808, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_WSK_RDMA_INTERFACE_ID_INIT { 0x2227E80A, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_QOS_INTERFACE_ID_INIT { 0x2227E80B, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_RSS_CONTROL_INTERFACE_ID_INIT { 0x2227E80D, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_RSS_HASH_INTERFACE_ID_INIT { 0x2227E80F, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_UQOS_INTERFACE_ID_INIT { 0x2227E810, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_IP_SWITCHING_ID_INIT { 0x2227E812, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_HTTP_KE_INTERFACE_ID_INIT { 0x2227E813, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_PKTMON_INTERFACE_ID_INIT { 0x2227E815, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_FSE_LOCAL_SERVER_INTERFACE_ID_INIT { 0x2227E816, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_FL_SWITCHING_ID_INIT { 0x2227E818, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_PKTMON_NETEVT_ID_INIT { 0x2227E81A, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_DATALINK_LAYER_ID_INIT { 0x2227E800, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_SESSION_LAYER_ID_INIT { 0x2227E805, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_NSI_ACCESS_ID_INIT { 0x2227E807, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_TL_OFFLOAD_INTERFACE_ID_INIT { 0x2227E809, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }
#define NPI_DNSK_INTERFACE_ID_INIT { 0x2227E819, 0x8D8B, 0x11D4, { 0xAB, 0xAD, 0x00, 0x90, 0x27, 0x71, 0x9E, 0x09 } }

EXTERN_C CONST NPIID NPI_FL_SWITCHING_ID;                  // Framing layer switching NPI.
EXTERN_C CONST NPIID NPI_FRAMING_LAYER_ID;                 // Framing layer NPI (between the network layer and framing layers).
EXTERN_C CONST NPIID NPI_FSE_LOCAL_SERVER_INTERFACE_ID;    // FSE local server interface NPI.
EXTERN_C CONST NPIID NPI_HTTP_KE_INTERFACE_ID;             // HTTP kernel extension interface NPI (http.sys).
EXTERN_C CONST NPIID NPI_IP_SWITCHING_ID;                  // IP switching NPI.
EXTERN_C CONST NPIID NPI_NETWORK_LAYER_ID;                 // Network layer NPI (between transports and the network layer).
EXTERN_C CONST NPIID NPI_NL_PNP_EVENT_ACCESS_ID;           // Network layer PnP event access NPI.
EXTERN_C CONST NPIID NPI_NSI_MODULE_ID;                    // NSI provider NPI; modules register through it to serve NSI objects.
EXTERN_C CONST NPIID NPI_PKTMON_INTERFACE_ID;              // Packet Monitor interface NPI (pktmon.sys).
EXTERN_C CONST NPIID NPI_PKTMON_NETEVT_ID;                 // Packet Monitor network event interface NPI (pktmon.sys).
EXTERN_C CONST NPIID NPI_QOS_INTERFACE_ID;                 // QoS interface NPI.
EXTERN_C CONST NPIID NPI_RSS_CONTROL_INTERFACE_ID;         // RSS control interface NPI.
EXTERN_C CONST NPIID NPI_RSS_HASH_INTERFACE_ID;            // RSS hash interface NPI.
EXTERN_C CONST NPIID NPI_TRANSPORT_LAYER_ID;               // Transport layer NPI (between WSK and transports).
EXTERN_C CONST NPIID NPI_UQOS_INTERFACE_ID;                // UQoS interface NPI.
EXTERN_C CONST NPIID NPI_WSK_INTERFACE_ID;                 // Winsock Kernel (WSK) client interface NPI.
EXTERN_C CONST NPIID NPI_WSK_RDMA_INTERFACE_ID;            // Winsock Kernel (WSK) RDMA interface NPI.
EXTERN_C CONST NPIID NPI_DATALINK_LAYER_ID;                // Data link layer NPI.
EXTERN_C CONST NPIID NPI_SESSION_LAYER_ID;                 // Session layer NPI.
EXTERN_C CONST NPIID NPI_NSI_ACCESS_ID;                    // NSI access NPI.
EXTERN_C CONST NPIID NPI_TL_OFFLOAD_INTERFACE_ID;          // Transport layer offload interface NPI.
EXTERN_C CONST NPIID NPI_DNSK_INTERFACE_ID;                // Kernel DNS interface NPI (afd.sys).

//
// NSI Device and IOCTLs
//

#define NSI_DEVICE_NAME L"\\Device\\Nsi"

#define IOCTL_NSI_GET_PARAMETER                                             CTL_CODE(FILE_DEVICE_NETWORK, 0x1, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x120007; in: NSI_GET_PARAMETER_EX_REQUEST; out: NSI_GET_PARAMETER_EX_REQUEST
#define IOCTL_NSI_SET_PARAMETER                                             CTL_CODE(FILE_DEVICE_NETWORK, 0x2, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x12000B; in: NSI_SET_PARAMETER_EX_REQUEST; out: NSI_SET_PARAMETER_EX_REQUEST
#define IOCTL_NSI_GET_ALL_PARAMETERS_EX                                     CTL_CODE(FILE_DEVICE_NETWORK, 0x3, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x12000F; in: NSI_GET_ALL_PARAMETERS_EX_REQUEST; out: NSI_GET_ALL_PARAMETERS_EX_REQUEST
#define IOCTL_NSI_SET_ALL_PARAMETERS                                        CTL_CODE(FILE_DEVICE_NETWORK, 0x4, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x120013; in: NSI_SET_ALL_PARAMETERS_EX_REQUEST; out: NSI_SET_ALL_PARAMETERS_EX_REQUEST
#define IOCTL_NSI_GET_ALL_PARAMETERS                                        CTL_CODE(FILE_DEVICE_NETWORK, 0x6, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x12001B; in: NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX; out: NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX
#define IOCTL_NSI_REGISTER_CHANGE_NOTIFICATION_EX                           CTL_CODE(FILE_DEVICE_NETWORK, 0x7, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x12001F; in: NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST; out: NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST
#define IOCTL_NSI_DEREGISTER_CHANGE_NOTIFICATION_EX                         CTL_CODE(FILE_DEVICE_NETWORK, 0x8, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x120023; in: NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST; out: NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST
#define IOCTL_NSI_GET_OBJECT_SECURITY                                       CTL_CODE(FILE_DEVICE_NETWORK, 0xD, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x120037; in/out: NSI_OBJECT_SECURITY_REQUEST
#define IOCTL_NSI_SET_OBJECT_SECURITY                                       CTL_CODE(FILE_DEVICE_NETWORK, 0xE, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x12003B; in/out: NSI_OBJECT_SECURITY_REQUEST
#define IOCTL_NSI_REQUEST_CHANGE_NOTIFICATION_EX                            CTL_CODE(FILE_DEVICE_NETWORK, 0xF, METHOD_NEITHER, FILE_ANY_ACCESS)    // 0x12003F; in: NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST; out: NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST
#define IOCTL_NSI_CANCEL_CHANGE_NOTIFICATION                                CTL_CODE(FILE_DEVICE_NETWORK, 0x10, METHOD_BUFFERED, FILE_ANY_ACCESS)  // 0x120040; in: HANDLE; out: none
#define IOCTL_NSI_ENUMERATE_OBJECTS_ALL_PERSISTENT_PARAMETERS_WITH_MASK     CTL_CODE(FILE_DEVICE_NETWORK, 0x11, METHOD_NEITHER, FILE_ANY_ACCESS)   // 0x120047; in: NSI_PERSISTENT_ENUMERATE_REQUEST; out: NSI_PERSISTENT_ENUMERATE_REQUEST
#define IOCTL_NSI_GET_ALL_PERSISTENT_PARAMETERS_WITH_MASK                   CTL_CODE(FILE_DEVICE_NETWORK, 0x12, METHOD_NEITHER, FILE_ANY_ACCESS)   // 0x12004B; in: NSI_PERSISTENT_GET_REQUEST; out: NSI_PERSISTENT_GET_REQUEST
#define IOCTL_NSI_SET_ALL_PERSISTENT_PARAMETERS_WITH_MASK                   CTL_CODE(FILE_DEVICE_NETWORK, 0x13, METHOD_NEITHER, FILE_ANY_ACCESS)   // 0x12004F; in: NSI_PERSISTENT_SET_REQUEST; out: NSI_PERSISTENT_SET_REQUEST

//
// NSI Enumerations
//

/**
 * The NSI_STORE values select which copy of an object's parameters an NSI call works on. NsiActive is the running
 * configuration, NsiPersistent the copy stored in the registry and reapplied at boot, NsiBoth applies a set to both,
 * and NsiCurrent reads the active values merged with persistent defaults. NsiBootFirmwareTable is the configuration
 * supplied by the firmware (iSCSI/network boot tables).
 * \remarks NsiEnumerateObjectsAllParametersEx rejects NsiBoth. NsiGetParameterEx rejects NsiBoth and any value above
 * NsiCurrent; NsiPersistent reads the registry copy (netio!NsipReadPersistentData) without calling the provider.
 */
typedef enum _NSI_STORE
{
    NsiPersistent,              // Registry-backed configuration reapplied at boot.
    NsiActive,                  // Active configuration used by the running system.
    NsiBoth,                    // Apply changes to both the active and persistent stores.
    NsiCurrent,                 // Active values merged with persistent defaults.
    NsiBootFirmwareTable        // Configuration supplied by firmware for network boot.
} NSI_STORE;

/**
 * The NSI_GET_ACTION enumeration selects which object instance a get or enumerate request returns. It is carried in the
 * request header (NSI_EX_REQUEST_COMMON.GetAction) and passed unchanged to the information provider.
 * \remarks netio.sys accepts 0-2 for NsiGetParameter(Ex)/NsiGetAllParameters(Ex), only NsiGetFirst and NsiGetNext
 * for NsiEnumerateObjectsAllParameters(Ex), and only NsiGetFirst for persistent-store enumeration; anything else fails with
 * STATUS_INVALID_PARAMETER (STATUS_NOT_IMPLEMENTED for the persistent store).
 */
typedef enum _NSI_GET_ACTION
{
    NsiGetExact = 0,            // The instance identified by the key (used by NsiGetParameter/NsiGetAllParameters).
    NsiGetFirst = 1,            // Start at the first instance (NsiAllocateAndGetTable and IP Helper always pass this).
    NsiGetNext = 2              // Continue with the instance that follows the key in the first KeyTable entry.
} NSI_GET_ACTION;

/**
 * The NSI_SET_ACTION values select what NsiSetParameter(Ex) and NsiSetAllParameters(Ex) do with the object named by
 * the key: change it, create it, create-or-change it, or delete it. The *WithReference variants keep a reference count so
 * that several callers can create and delete the same object (for example port reservations); Reset and Clear restore
 * or clear the stored parameters.
 * \remarks The value is the SetAction field of NSI_EX_REQUEST_COMMON.
 */
typedef enum _NSI_SET_ACTION
{
    NsiSetDefault = 0,                      // Update the parameters of an existing object.
    NsiSetCreateOnly = 1,                   // Create an object without updating an existing object.
    NsiSetCreateOrSet = 2,                  // Create an object or update its parameters if it already exists.
    NsiSetDelete = 3,                       // Delete the object identified by the key.
    NsiSetReset = 4,                        // Restore the stored parameters to their defaults.
    NsiSetClear = 5,                        // Clear the stored parameters.
    NsiSetCreateOrSetWithReference = 6,     // Create or update an object and retain a reference to it.
    NsiSetDeleteWithReference = 7,          // Release a reference to the object, deleting it when no references remain.
} NSI_SET_ACTION;

/**
 * The NSI_INTERFACE_INFORMATION_CLASS values select a conversion between interface identifiers (NET_LUID, interface
 * GUID and interface index). netsup.c uses NsiInterfaceIndexToLuid.
 */
typedef enum _NSI_INTERFACE_INFORMATION_CLASS
{
    NsiInterfaceLuidToGuid = 0,         // Convert an interface NET_LUID to its interface GUID.
    NsiInterfaceGuidToLuid = 1,         // Convert an interface GUID to its NET_LUID.
    NsiInterfaceIndexToLuid = 2,        // Convert an interface index to its NET_LUID.
} NSI_INTERFACE_INFORMATION_CLASS;

/**
 * The NSI_ICMP_SET_ACTION values are the NSI_SET_ACTION values passed to NsiSetAllParameters on NsiIpObjectEchoRequest
 * (NPI_MS_IPV4_MODULEID or NPI_MS_IPV6_MODULEID). tcpip!Ipv4/Ipv6SetAllEchoRequestParameters switch on the set action:
 * NsiSetCreateOrSetWithReference submits an echo request (the key is ICMP_REQUEST_RW, followed by the ICMP_REQUEST_V4/V6
 * read/write block) and NsiSetDeleteWithReference acknowledges its completion; anything else fails with
 * STATUS_INVALID_PARAMETER. An ICMP handle registers a change notification on NsiIpObjectEchoRequest to receive echo
 * completions (ICMP_NOTIFICATION_MESSAGE).
 */
typedef enum _NSI_ICMP_SET_ACTION
{
    NsiIcmpSetActionSubmitEchoRequest = NsiSetCreateOrSetWithReference,   // Submit an ICMP echo request.
    NsiIcmpSetActionCompleteEchoRequest = NsiSetDeleteWithReference       // Acknowledge completion of an ICMP echo request.
} NSI_ICMP_SET_ACTION;

/**
 * The NSI_TCP_APPLIED_SETTING values identify the TCP setting template applied to a connection
 * (Get-NetTCPSetting: Internet, Datacenter, Compat and their custom variants). Reported in NSI_TCP_STATUS_ROW.AppliedSetting.
 */
typedef enum _NSI_TCP_APPLIED_SETTING
{
    NsiTcpAppliedSettingInternet = 0,               // Internet TCP setting template.
    NsiTcpAppliedSettingDatacenter = 1,             // Datacenter TCP setting template.
    NsiTcpAppliedSettingCompat = 2,                 // Compatibility TCP setting template.
    NsiTcpAppliedSettingDatacenterCustom = 3,       // Custom Datacenter TCP setting template.
    NsiTcpAppliedSettingInternetCustom = 4,         // Custom Internet TCP setting template.
    NsiTcpAppliedSettingUnspecified = 6,            // IP Helper renders this value as an empty string.
} NSI_TCP_APPLIED_SETTING;

static_assert(sizeof(NSI_TCP_APPLIED_SETTING) == sizeof(ULONG), "NSI_TCP_APPLIED_SETTING size mismatch");
static_assert(NsiTcpAppliedSettingDatacenterCustom == 3, "NSI_TCP_APPLIED_SETTING DatacenterCustom value mismatch");
static_assert(NsiTcpAppliedSettingInternetCustom == 4, "NSI_TCP_APPLIED_SETTING InternetCustom value mismatch");

/**
 * The NSI_TCP_ENUMERATE_CONNECTION_TYPE values select which TCP endpoints a tcpip.sys connection enumeration returns.
 */
typedef enum _NSI_TCP_ENUMERATE_CONNECTION_TYPE
{
    NsiTcpEnumerateConnectionTypeBasic = 0,             // IPv6 and IPv4 connection TCBs (synchronizing, established, closing and TIME_WAIT); no listeners.
    NsiTcpEnumerateConnectionTypeListening = 1,         // Listening endpoints only.
    NsiTcpEnumerateConnectionTypeAll = 2,               // Connection TCBs followed by listeners (the GetTcpTable view).
    NsiTcpEnumerateConnectionTypeBoundConnections = 3   // Bound endpoints that are neither connected nor listening.
} NSI_TCP_ENUMERATE_CONNECTION_TYPE;

/**
 * The NSI_PARAMETER_TYPE values select which parameter block of an object NsiGetParameter and NsiSetParameter access:
 * the read/write block (configuration), the read-only dynamic block (state and statistics) or the read-only static block
 * (properties fixed when the object is created).
 */
typedef enum _NSI_PARAMETER_TYPE
{
    NsiParameterTypeReadWrite = 0,          // Configuration parameters that can be queried and changed.
    NsiParameterTypeReadOnlyDynamic = 1,    // Changing state and statistics available for queries.
    NsiParameterTypeReadOnlyStatic = 2      // Properties fixed when the object is created.
} NSI_PARAMETER_TYPE;

/**
 * The NSI_NMR_MODULE_STATE values are the registration state of an NMR provider or client module, returned as the
 * read-only dynamic block of NsiNmrObjectProvider and NsiNmrObjectClient (netio module +0x4).
 */
typedef enum _NSI_NMR_MODULE_STATE
{
    NsiNmrModuleStateInitializing = 1,          // Allocated by NmrpAllocateAndInitializeModule, not yet in the NPI table.
    NsiNmrModuleStateRegistered = 2,            // Inserted by NmrpRegisterModuleAndGetBindableCandidates.
    NsiNmrModuleStateDeregistering = 3          // Set by NmrpDeregisterModule.
} NSI_NMR_MODULE_STATE;

/**
 * The NSI_NMR_BINDING_STATE values are the state of an NMR client/provider binding, returned as the read-only dynamic block of NsiNmrObjectBinding.
 */
typedef enum _NSI_NMR_BINDING_STATE
{
    NsiNmrBindingStateProposed = 1,                     // Allocated by NmrpProposeAttachment; the client's attach callback is running.
    NsiNmrBindingStateAttached = 2,                     // Inserted by NmrpInsertBinding.
    NsiNmrBindingStateAttachedDuringDeregistration = 3, // Inserted while the client or provider was deregistering; detached at once.
    NsiNmrBindingStateDetachingClient = 4,              // Detaching because the client is deregistering (NmrpDeregisterModule).
    NsiNmrBindingStateDetachingProvider = 5,            // Detaching because the provider is deregistering (NmrpDeregisterModule).
    NsiNmrBindingStateDetachingFilter = 6               // Detaching because an NMR filter was created (NmrfpCreateFilterAndGetDetachList).
} NSI_NMR_BINDING_STATE;

/**
 * The NSI_NMR_FILTER_TYPE values are the read/write block of NsiNmrObjectFilter. NmrfpCreateFilterAndGetDetachList rejects
 * any other value with STATUS_INVALID_PARAMETER.
 */
typedef enum _NSI_NMR_FILTER_TYPE
{
    NsiNmrFilterTypeBlockClient = 0,            // The keyed client may not bind to the keyed provider; existing bindings are detached.
    NsiNmrFilterTypeExclusiveClient = 1         // Only the keyed client may bind to the keyed provider; other clients' bindings are detached.
} NSI_NMR_FILTER_TYPE;

//
// NSI Object IDs
//

typedef ULONG NSI_OBJECT_ID, *PNSI_OBJECT_ID;

/**
 * The NSI_IP_OBJECT_ID values are the NSI object IDs of the IPv4 and IPv6 network-layer modules
 * (NPI_MS_IPV4_MODULEID and NPI_MS_IPV6_MODULEID). Each object has its own key and parameter blocks, for example
 * NsiIpObjectRoute (MIB_IP_ROUTE_*), NsiIpObjectNeighbor (MIB_IP_NEIGHBOR_*) and NsiIpObjectPath (NSI_IP_PATH_*).
 * Both modules register the same 37-entry table (tcpip!IppStartNsip); "IPv6 only" objects have no handlers in the IPv4
 * table, and IDs not listed have no handlers in either. Block sizes are IPv4/IPv6 where they differ.
 */
typedef enum _NSI_IP_OBJECT_ID
{
    NsiIpObjectBestRoute = 0,                       // Key: NSI_IP_BEST_ROUTE_KEY4 / NSI_IP_BEST_ROUTE_KEY6 -- ROD: NSI_IP_BEST_ROUTE_ROD_V4 / NSI_IP_BEST_ROUTE_ROD_V6
    NsiIpObjectCompartmentForwarding = 1,           // Key: NET_IF_COMPARTMENT_ID; no blocks. SetAll only: CreateOrSetWithReference acquires the compartment forwarding reference (enables forwarding); DeleteWithReference releases it (clears forwarding when the reference count reaches zero).
    NsiIpObjectCompartment = 2,                     // Key: NET_IF_COMPARTMENT_ID -- RW: NSI_IP_COMPARTMENT_RW -- ROD: NSI_IP_COMPARTMENT_ROD
    NsiIpObjectIcmp = 3,                            // Key: No key; ROD: NSI_IP_ICMP_ROD (MIB_ICMP_EX_XPSP1)
    NsiIpObjectEchoRequest = 4,                     // Key: ICMP_REQUEST_RW -- RW: the part of ICMP_REQUEST_V4 / ICMP_REQUEST_V6 after ReadWrite (0x48/0x58 bytes on x64) -- ROD: NSI_IP_ECHO_REQUEST_ROD.
    NsiIpObjectEchoSequenceRequest = 5,             // Key: No key; ROD: NSI_IP_ECHO_SEQUENCE_REQUEST_ROD
    NsiIpObjectGlobal = 6,                          // Key: No key; RW: NSI_IP_GLOBAL_RW -- ROD: NSI_IP_STATISTICS_ROD
    NsiIpObjectIpInterface = 7,                     // Key: NET_LUID; RW: NSI_IP_INTERFACE_RW -- ROD: NSI_IP_INTERFACE_ROD -- ROS: NSI_IP_INTERFACE_ROS
    NsiIpObjectAnycastAddress = 8,                  // Key: MIB_IP_ANYCAST_KEY_ROW_V4 / MIB_IP_ANYCAST_KEY_ROW_V6
    NsiIpObjectMulticastAddress = 9,                // Key: NSI_IP_MULTICAST_ADDRESS_KEY_V4 / _V6 -- ROD: NSI_IP_MULTICAST_ADDRESS_ROD -- ROS: NSI_IP_MULTICAST_ADDRESS_ROS
    NsiIpObjectUnicastAddress = 10,                 // Key: MIB_IP_UNICAST_KEY_ROW_V4 / MIB_IP_UNICAST_KEY_ROW_V6 -- RW: MIB_IP_UNICAST_RW_ROW -- ROD: MIB_IP_UNICAST_DYNAMIC_ROW -- ROS: MIB_IP_UNICAST_STATIC_ROW
    NsiIpObjectNeighbor = 11,                       // Key: MIB_IP_NEIGHBOR_KEY_ROW_V4 / MIB_IP_NEIGHBOR_KEY_ROW_V6 -- RW: MIB_IP_NEIGHBOR_RW_ROW -- ROD: MIB_IP_NEIGHBOR_DYNAMIC_ROW -- ROS: MIB_IP_NEIGHBOR_STATIC_ROW
    NsiIpObjectPath = 12,                           // Key: NSI_IP_PATH_KEY_V4 / NSI_IP_PATH_KEY_V6 -- ROD: NSI_IP_PATH_ROD_V4 / NSI_IP_PATH_ROD_V6.
    NsiIpObjectPotentialRouter = 13,                // Key: NSI_IP_POTENTIAL_ROUTER_KEY (IPv6 only) -- ROD: NSI_IP_POTENTIAL_ROUTER_ROD
    NsiIpObjectPrefixPolicy = 14,                   // Key: NSI_IP_PREFIX_POLICY_KEY (IPv6 only) -- RW: NSI_IP_PREFIX_POLICY_RW
    NsiIpObjectProxyNeighbor = 15,                  // Key: NSI_IP_PROXY_NEIGHBOR_KEY_V4 / _V6 -- RW: NSI_IP_PROXY_NEIGHBOR_RW
    NsiIpObjectRoute = 16,                          // Key: MIB_IP_ROUTE_KEY_ROW_V4 / MIB_IP_ROUTE_KEY_ROW_V6 -- RW: MIB_IP_ROUTE_RW_ROW -- ROD: MIB_IP_ROUTE_DYNAMIC_ROW_V4 / MIB_IP_ROUTE_DYNAMIC_ROW_V6 -- ROS: MIB_IP_ROUTE_STATIC_ROW
    NsiIpObjectSitePrefix = 17,                     // Key: NSI_IP_SITE_PREFIX_KEY (IPv6 only) -- ROD: NSI_IP_SITE_PREFIX_ROD
    NsiIpObjectSubInterface = 18,                   // Key: NSI_IP_SUB_INTERFACE_KEY -- RW: NSI_IP_SUB_INTERFACE_RW -- ROD: NSI_IP_SUB_INTERFACE_ROD
    NsiIpObjectWakeUpPattern = 19,                  // Key: NSI_IP_WAKE_UP_PATTERN_KEY; SetAll only (NsiSetCreateOrSet adds, NsiSetDelete removes).
    NsiIpObjectResolveNeighbor = 20,                // Key: NSI_IP_RESOLVE_NEIGHBOR_KEY_V4 / _V6 -- RW: MIB_IP_NEIGHBOR_RW_ROW -- ROD: MIB_IP_NEIGHBOR_DYNAMIC_ROW -- ROS: MIB_IP_NEIGHBOR_STATIC_ROW (ResolveIpNetEntry2).
    NsiIpObjectSortedAddress = 21,                  // Key: NSI_IP_SORTED_ADDRESS_KEY (IPv6 only) -- ROD: NSI_IP_SORTED_ADDRESS_ROD (CreateSortedAddressPairs).
    NsiIpObjectMulticastForwarding = 22,            // Key: NSI_IP_MULTICAST_FORWARDING_KEY_V4 / _V6 -- RW: NSI_IP_MULTICAST_FORWARDING_RW -- ROD: NSI_IP_MULTICAST_FORWARDING_ROD
    NsiIpObjectMulticastForwardingChange = 23,      // Key: No key; ROD: NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4 / _V6; change notifications only.
    NsiIpObjectInterfaceHop = 24,                   // Key: NET_LUID -- ROD: NSI_IP_INTERFACE_HOP_ROD
    NsiIpObjectInterfaceUnprivileged = 25,          // Key: NET_LUID (IPv6 only); SetAll only (NsiSetClear restarts router discovery).
    NsiIpObjectTunnelPhysicalInterface = 26,        // Key: NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY -- RW: 8 bytes registered (omitted by IP Helper) -- ROD: NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD
    NsiIpObjectFeatureFallback = 27,                // Key: NSI_IP_FEATURE_FALLBACK_KEY (IPv6 only) -- ROD: NSI_IP_FEATURE_FALLBACK_ROD; enumeration only.
    NsiIpObjectAddressManager = 28,                 // Key: GUID network ID (IPv6 only) -- RW: NSI_IP_ADDRESS_MANAGER_RW; persistent store only (no handlers).
    NsiIpObjectLocalityPrivate = 29,                // Key: No key; RW: NSI_IP_LOCALITY_PRIVATE_RW (IPv6 only); SetAll only.
    NsiIpObjectBandwidth = 30,                      // Key: NSI_IP_BANDWIDTH_KEY -- RW: NSI_IP_BANDWIDTH_RW; persistent store only (no handlers); tcpip!IppInterfaceBwPersistParameters.
    NsiIpObjectTimer = 31,                          // Key: No key; ROD: NSI_IP_TIMER_ROD
    NsiIpObjectDisconnectInterface = 32,            // Key: NSI_IP_DISCONNECT_INTERFACE_KEY; SetAll only (NsiSetReset).
    NsiIpObjectRouterInformation = 33,              // Key: NET_LUID (IPv6 only) -- ROD: NSI_IP_ROUTER_INFORMATION_ROD; with CLAT PREF64-from-RA enabled and a >=0x410-byte output, NSI_IP_ROUTER_INFORMATION_PREF64_DATA follows the 0x34C-byte fixed block.
    NsiIpObjectReloadRegistryConfig = 34,           // Key: No key; No blocks; SetParameter reloads the registry configuration.
    NsiIpObjectSlaacSecretKey = 35,                 // Key: No key; RW: NSI_IP_SLAAC_SECRET_KEY_RW (IPv6 only) (administrators and network operators only).
    NsiIpObjectRoutingEpoch = 36                    // Key: No key; ROD: NSI_IP_ROUTING_EPOCH_ROD; change notifications only.
} NSI_IP_OBJECT_ID;

/**
 * The NSI_TCP_OBJECT_ID values are the NSI object IDs of the TCP module (NPI_MS_TCP_MODULEID): global statistics and
 * settings, connections, bound endpoints, and port reservations and exclusions. The table has 38 entries; IDs not listed
 * have no handlers. The port pool objects (18-20, 29, 34) are installed per compartment by tcpip!TcpCreateCompartment
 * (InetCreatePortPool). The connection ESTATS objects (6-15) are keyed by
 * NSI_ESTATS_TCP_KEY; netsup.c maps each TCP_ESTATS_TYPE value to one of them.
 */
typedef enum _NSI_TCP_OBJECT_ID
{
    NsiTcpObjectGlobal = 0,                     // Key: ADDRESS_FAMILY -- RW: NSI_TCP_GLOBAL_RW -- ROD: NETIO_TCP_STATS_DYNAMIC -- ROS: NSI_TCP_GLOBAL_ROS
    NsiTcpObjectInterface = 1,                  // Key: NET_LUID -- RW: NSI_TCP_INTERFACE_RW -- ROS: NSI_TCP_INTERFACE_ROS (optional).
    NsiTcpObjectInterfaceConnectionOffload = 2, // Key: NET_LUID -- ROD: NSI_TCP_INTERFACE_CONNECTION_OFFLOAD_ROD (always zeroed).
    NsiTcpObjectAllConnections = 3,             // Key: NSI_TCP_KEY_ROW -- ROD: NSI_TCP_STATUS_ROW -- ROS: NSI_TCP_OWNER_ROW; connections and listeners (TcpEnumerateAllConnections).
    NsiTcpObjectBasicConnections = 4,           // Key: NSI_TCP_KEY_ROW -- ROD: NSI_TCP_STATUS_ROW -- ROS: NSI_TCP_OWNER_ROW; connections only (TcpEnumerateBasicConnections).
    NsiTcpObjectListeningConnections = 5,       // Key: NSI_TCP_KEY_ROW -- ROD: NSI_TCP_STATUS_ROW -- ROS: NSI_TCP_OWNER_ROW; listeners only (TcpEnumerateListeningConnections).
    NsiTcpObjectEstatsSynOpts = 6,              // Key: NSI_ESTATS_TCP_KEY -- ROS: TCP_ESTATS_SYN_OPTS_ROS_v0; SYN option statistics.
    NsiTcpObjectEstatsData = 7,                 // Key: NSI_ESTATS_TCP_KEY -- RW: TCP_ESTATS_DATA_RW_v0 -- ROD: TCP_ESTATS_DATA_ROD_v0; data transfer statistics.
    NsiTcpObjectEstatsSndCong = 8,              // Key: NSI_ESTATS_TCP_KEY -- RW: NSI_ESTATS_SND_CONG_RW_v0 -- ROD: TCP_ESTATS_SND_CONG_ROD_v0 -- ROS: TCP_ESTATS_SND_CONG_ROS_v0; sender congestion statistics.
    NsiTcpObjectEstatsPath = 9,                 // Key: NSI_ESTATS_TCP_KEY -- RW: TCP_ESTATS_PATH_RW_v0 -- ROD: TCP_ESTATS_PATH_ROD_v0; network path statistics.
    NsiTcpObjectEstatsSendBuff = 10,            // Key: NSI_ESTATS_TCP_KEY -- RW: TCP_ESTATS_SEND_BUFF_RW_v0 -- ROD: TCP_ESTATS_SEND_BUFF_ROD_v0; send buffer statistics.
    NsiTcpObjectEstatsRec = 11,                 // Key: NSI_ESTATS_TCP_KEY -- RW: TCP_ESTATS_REC_RW_v0 -- ROD: NSI_ESTATS_REC_ROD_INTERNAL; local receiver statistics.
    NsiTcpObjectEstatsObsRec = 12,              // Key: NSI_ESTATS_TCP_KEY -- RW: TCP_ESTATS_OBS_REC_RW_v0 -- ROD: TCP_ESTATS_OBS_REC_ROD_v0; observed remote receiver statistics.
    NsiTcpObjectEstatsBandwidth = 14,           // Key: NSI_ESTATS_TCP_KEY -- RW: TCP_ESTATS_BANDWIDTH_RW_v0 -- ROD: TCP_ESTATS_BANDWIDTH_ROD_v0; bandwidth estimation statistics.
    NsiTcpObjectEstatsFineRtt = 15,             // Key: NSI_ESTATS_TCP_KEY -- RW: TCP_ESTATS_FINE_RTT_RW_v0 -- ROD: TCP_ESTATS_FINE_RTT_ROD_v0; fine-grained round-trip time statistics.
    NsiTcpObjectConnection = 16,                // Key: NSI_TCP_KEY_ROW (NSI_SET_TCP_ENTRY); no blocks; SetAll only (SetTcpEntry deletes the TCB through it).
    NsiTcpObjectSecurity = 17,                  // Key: No key -- RW: NSI_TCP_SECURITY_RW -- ROD: NSI_TCP_SECURITY_ROD (netsh tcp security mpp/profiles).
    NsiTcpObjectPortPool = 18,                  // Key: No key; per-compartment port pool.
    NsiTcpObjectPortReservationGranting = 19,   // Key: NSI_PORT_GRANTING_KEY; port reservation granting object (per compartment).
    NsiTcpObjectPortReservation = 20,           // Key: NSI_PORT_RESERVATION_KEY; port reservation object (per compartment).
    NsiTcpObjectPortProperty = 25,              // Key: NSI_TCP_PORT_PROPERTY_KEY -- RW: NSI_TCP_PORT_PROPERTY_RW
    NsiTcpObjectTemplate = 26,                  // Key: ULONG template index (0-4) -- RW: NSI_TCP_TEMPLATE_RW; TCP setting templates.
    NsiTcpObjectDefaultTemplate = 27,           // Key: ULONG (must be 6) -- RW: NSI_TCP_DEFAULT_TEMPLATE_RW
    NsiTcpObjectGlobalEx = 28,                  // Key: ADDRESS_FAMILY -- RW: NSI_TCP_GLOBAL_EX_RW -- ROS: NSI_TCP_GLOBAL_EX_ROS.
    NsiTcpObjectPortExclusionGranting = 29,     // Key: NSI_PORT_GRANTING_KEY -- RW: USHORT (exclusion flags; NSI_PORT_EXCLUSION_FLAG_ADMINISTERED); deletion requires the matching administered flag.
    NsiTcpObjectRscStats = 30,                  // Key: NET_LUID -- ROD: NSI_TCP_RSC_STATS_ROD; receive segment coalescing state and statistics.
    NsiTcpObjectNcContext = 31,                 // Key: NSI_TCP_NC_CONTEXT_KEY -- RW: NSI_TCP_NC_CONTEXT_RW -- ROD: NSI_TCP_NC_CONTEXT_ROD
    NsiTcpObjectRetransmitTimeout = 32,         // Key: NSI_TCP_KEY_ROW; no blocks; change notifications only.
    NsiTcpObjectPortExclusion = 34,             // Key: NSI_PORT_EXCLUSION_KEY -- RW: USHORT (exclusion flags; NSI_PORT_EXCLUSION_FLAG_ADMINISTERED); deletion requires the matching administered flag.
    NsiTcpObjectBoundConnections = 35,          // Key: NSI_TCP_KEY_ROW -- ROD: NSI_TCP_STATUS_ROW -- ROS: NSI_TCP_OWNER_ROW; bound endpoints, enumeration only.
    NsiTcpObjectReloadRegistryConfig = 36,      // Key: No key; no blocks; SetParameter reloads the registry configuration.
    NsiTcpObjectTraceRundown = 37               // Key: No key; no blocks; SetParameter emits the TCP trace rundown.
} NSI_TCP_OBJECT_ID;

/**
 * The NSI_UDP_OBJECT_ID values are the NSI object IDs of the UDP module (NPI_MS_UDP_MODULEID): global statistics,
 * endpoints, and port reservations and exclusions. The table has 7 entries. The port pool objects (2-5) are installed
 * per compartment by tcpip!UdpCreateCompartment (InetCreatePortPool).
 */
typedef enum _NSI_UDP_OBJECT_ID
{
    NsiUdpObjectGlobal = 0,                     // Key: ADDRESS_FAMILY -- RW: NSI_UDP_GLOBAL_RW -- ROD: NETIO_UDP_STATS_DYNAMIC
    NsiUdpObjectAllConnections = 1,             // Key: NSI_UDP_KEY_ROW -- ROD: NSI_UDP_STATUS_ROW -- ROS: NSI_UDP_OWNER_ROW; enumeration only.
    NsiUdpObjectPortPool = 2,                   // Key: No key; per-compartment port pool.
    NsiUdpObjectPortReservationGranting = 3,    // Key: NSI_PORT_GRANTING_KEY; port reservation granting object (per compartment).
    NsiUdpObjectPortReservation = 4,            // Key: NSI_PORT_RESERVATION_KEY; port reservation object (per compartment).
    NsiUdpObjectPortExclusionGranting = 5,      // Key: NSI_PORT_GRANTING_KEY -- RW: USHORT (exclusion flags; NSI_PORT_EXCLUSION_FLAG_ADMINISTERED); deletion requires the matching administered flag.
    NsiUdpObjectUroStats = 6                    // Key: NET_LUID (exactly 8 bytes) -- ROD: NSI_UDP_URO_STATS_ROD; UDP receive offload statistics (tcpip!UdpOffloadUroGetAllStats).
} NSI_UDP_OBJECT_ID;

/**
 * Key shared by the TCP and UDP port reservation granting and port exclusion granting objects.
 */
#define NSI_PORT_EXCLUSION_FLAG_ADMINISTERED 0x0010 // netiohlp prints '*' for this flag and documents it as administered.

typedef struct _NSI_PORT_GRANTING_KEY
{
    USHORT StartPort;                       // Network byte order.
    USHORT PortCount;                       // Host byte order.
} NSI_PORT_GRANTING_KEY, *PNSI_PORT_GRANTING_KEY;

static_assert(sizeof(NSI_PORT_GRANTING_KEY) == 4, "NSI_PORT_GRANTING_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_PORT_GRANTING_KEY, PortCount) == 2, "NSI_PORT_GRANTING_KEY.PortCount offset mismatch");

/**
 * Key shared by the TCP and UDP port reservation objects.
 */
typedef struct _NSI_PORT_RESERVATION_KEY
{
    ULONG64 Token;                          // Enumeration zero-extends the internal 32-bit token.
} NSI_PORT_RESERVATION_KEY, *PNSI_PORT_RESERVATION_KEY;

static_assert(sizeof(NSI_PORT_RESERVATION_KEY) == 8, "NSI_PORT_RESERVATION_KEY size mismatch");

/**
 * Key returned when enumerating TCP port exclusions.
 */
typedef struct _NSI_PORT_EXCLUSION_KEY
{
    USHORT StartPort;                       // Host byte order.
    USHORT PortCount;                       // Host byte order.
} NSI_PORT_EXCLUSION_KEY, *PNSI_PORT_EXCLUSION_KEY;

static_assert(sizeof(NSI_PORT_EXCLUSION_KEY) == 4, "NSI_PORT_EXCLUSION_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_PORT_EXCLUSION_KEY, PortCount) == 2, "NSI_PORT_EXCLUSION_KEY.PortCount offset mismatch");

/**
 * The NSI_NDIS_OBJECT_ID values are the NSI object IDs of the NDIS module (NPI_MS_NDIS_MODULEID): interfaces (with and
 * without statistics), index-to-LUID mapping, networks, compartments (by ID, by GUID, and the current thread's, session's
 * and job's compartment), the interface stack and isolation settings.
 */
typedef enum _NSI_NDIS_OBJECT_ID
{
    NsiNdisObjectInterface = 0,                         // Key: NET_LUID -- RW: NDIS_NSI_INTERFACE_INFORMATION_RW -- ROD: NDIS_NSI_INTERFACE_INFORMATION_ROD -- ROS: NDIS_NSI_INTERFACE_INFORMATION_ROS
    NsiNdisObjectInterfaceWithoutStatistics = 1,        // Key: NET_LUID -- ROD: NDIS_NSI_INTERFACE_ENUM_ROD -- ROS: NDIS_NSI_INTERFACE_ENUM_ROS
    NsiNdisObjectInterfaceIndex = 2,                    // Key: NET_IFINDEX -- ROS: NET_LUID
    NsiNdisObjectInterfaceReceiveAddress = 3,           // Key: NDIS_NSI_RCV_ADDRESS_KEY -- ROD: NDIS_NSI_RCV_ADDRESS_ROD; interface receive address table.
    NsiNdisObjectIfStackBasic = 4,                      // Key: MIB_NDIS_IFSTACK_KEY_ROW; no blocks; enumeration only (ndisNsiEnumerateAllIfStackEntries).
    NsiNdisObjectInvertedIfStack = 5,                   // Key: MIB_NDIS_IFSTACK_KEY_ROW; no blocks; enumeration only (ndisNsiEnumerateAllInvertedIfStackEntries).
    NsiNdisObjectNetwork = 6,                           // Key: NET_IF_NETWORK_GUID -- RW: NDIS_NSI_NETWORK_RW
    NsiNdisObjectCompartment = 7,                       // Key: MIB_NDIS_COMPARTMENT_KEY_ROW -- RW: NDIS_NSI_COMPARTMENT_RW
    NsiNdisObjectCurrentThreadCompartment = 8,          // Key: No key -- RW: NET_IF_COMPARTMENT_ID and NET_IF_COMPARTMENT_SCOPE (8 bytes).
    NsiNdisObjectSessionCompartment = 9,                // Key: NDIS_NSI_SESSION_COMPARTMENT_KEY -- RW: NDIS_NSI_SESSION_COMPARTMENT_RW
    NsiNdisObjectInterfacePersisted = 10,               // Key: NET_LUID -- RW: NDIS_NSI_INTERFACE_PERSIST_RW; persistent store only (no provider handlers).
    NsiNdisObjectCompartmentGuid = 11,                  // Key: GUID -- ROS: NET_IF_COMPARTMENT_ID
    NsiNdisObjectInterfaceRaw = 12,                     // Key: NDIS_NSI_INTERFACE_RAW_KEY -- RW: NDIS_NSI_INTERFACE_RAW_RW -- ROD: NDIS_NSI_INTERFACE_RAW_ROD -- ROS: NDIS_NSI_INTERFACE_RAW_ROS; get only, no enumeration.
    NsiNdisObjectInterfaceWithoutStatisticsRaw = 13,    // Key: NDIS_NSI_INTERFACE_ENUM_RAW_KEY -- ROD: NDIS_NSI_INTERFACE_ENUM_RAW_ROD -- ROS: NDIS_NSI_INTERFACE_ENUM_RAW_ROS
    NsiNdisObjectIfStack = 14,                          // Key: MIB_NDIS_IFSTACK_KEY_ROW; no blocks; enumeration only (ndisNsiEnumerateAllIfStackEntriesFull).
    NsiNdisObjectPersistentIsolation = 15,              // Key: NDIS_NSI_PERSISTENT_ISOLATION_KEY -- RW: NDIS_NSI_PERSISTENT_ISOLATION_RW; persistent store only (no provider handlers); used by tcpip.sys.
    NsiNdisObjectJobCompartment = 16,                   // Key: NDIS_NSI_JOB_COMPARTMENT_KEY -- RW: NDIS_NSI_JOB_COMPARTMENT_RW
    NsiNdisObjectTimestampConfigChange = 17             // Key: NET_LUID -- ROD: NDIS_NSI_TIMESTAMP_ROD
} NSI_NDIS_OBJECT_ID;

/**
 * The NSI_FL_OBJECT_ID values are NSI object IDs of the framing-layer modules (NPI_MS_FL48_MODULEID for IPv4 and
 * NPI_MS_FL68_MODULEID for IPv6; tcpip!Fl48Start/Fl68Start). Each table has 12 slots; IDs not listed have no handlers.
 * NSI object 9 (NetBT global triage) has handlers only in the FL48 table.
 */
typedef enum _NSI_FL_OBJECT_ID
{
    NsiFlObjectGlobal = 0,                  // Key: No key -- RW: NSI_FL_GLOBAL_RW -- ROD: NSI_FL_GLOBAL_ROD
    NsiFlObjectInterface = 2,               // Key: NET_LUID -- RW: NSI_FL_INTERFACE_RW
    NsiFlObjectWolPattern = 7,              // Key: NSI_FL_WOL_PATTERN_KEY; SetAll only (NsiSetCreateOnly adds, NsiSetDelete removes).
    NsiFlObjectNetBTGlobalTriage = 9,       // Key: NPI_MS_FL48_MODULEID only. Key: NSI_FL_NETBT_GLOBAL_TRIAGE_KEY; SetAll only.
    NsiFlObjectVirtualInterface = 11        // Key: NSI_FL_VIRTUAL_INTERFACE_KEY -- RW 1 byte -- ROD: NSI_FL_VIRTUAL_INTERFACE_ROD -- ROS: NSI_FL_VIRTUAL_INTERFACE_ROS
} NSI_FL_OBJECT_ID;

/**
 * The NSI_FL6T_OBJECT_ID values are the NSI object IDs of the Teredo framing-layer module (NPI_MS_FL6T_MODULEID;
 * tcpip!Fl6tStart). The table has 11 slots; IDs not listed have no handlers. Slot 5 has key/RW sizes 0x10/4 in the
 * descriptor but no handlers, so its purpose is not established. NsiFl6tObjectClientPort is the Teredo client port that
 * NotifyTeredoPortChange watches.
 */
typedef enum _NSI_FL6T_OBJECT_ID
{
    NsiFl6tObjectTunnel = 0,                                // Key: No key -- RW: NSI_FL6T_TUNNEL_RW -- ROD: NSI_FL6T_TUNNEL_ROD; change notifications.
    NsiFl6tObjectTeredo = 1,                                // Key: No key -- RW: NSI_FL6T_TEREDO_RW; change notifications.
    NsiFl6tObjectInterface = 2,                             // Key: NET_LUID -- RW: NSI_FL_INTERFACE_RW
    NsiFl6tObjectClientPort = 3,                            // Key: No key -- RW: NSI_FL6T_CLIENT_PORT_RW; the Teredo client port NotifyTeredoPortChange watches.
    NsiFl6tObjectInterfaceRemoteAddress = 4,                // Key: NET_LUID -- RW: NSI_FL6T_INTERFACE_REMOTE_ADDRESS_RW
    NsiFl6tObjectTunnelPhysicalInterfaceAssociation = 6,    // Key: NET_LUID -- RW: NSI_FL6T_TUNNEL_PHYSICAL_INTERFACE_ASSOCIATION_RW; SetAll only.
    NsiFl6tObjectTunnelPotentialRouter = 8,                 // Key: NET_LUID -- RW: NSI_FL6T_TUNNEL_POTENTIAL_ROUTER_RW; SetAll only.
    NsiFl6tObjectTeredoShunt = 10                           // Key: No key -- RW: NSI_FL6T_TEREDO_SHUNT_RW
} NSI_FL6T_OBJECT_ID;

/**
 * The NSI_FL_RDMA_OBJECT_ID values are the NSI object IDs of the tcpip RDMA framing-layer provider (tcpip!FlRdmaStart).
 */
typedef enum _NSI_FL_RDMA_OBJECT_ID
{
    NsiFlRdmaObjectInterface = 0,               // Key: NET_IFINDEX -- ROD: NSI_FL_RDMA_INTERFACE_ROD -- ROS: NSI_FL_RDMA_INTERFACE_ROS; change notifications.
    NsiFlRdmaObjectGlobal = 1,                  // Key: No key -- RW: NSI_FL_RDMA_GLOBAL_RW
    NsiFlRdmaObjectConnection = 2,              // Key: NSI_FL_RDMA_CONNECTION_KEY -- ROS: NSI_FL_RDMA_ENDPOINT_ROS; enumeration only.
    NsiFlRdmaObjectLocalEndpoint = 3            // Key: NSI_FL_RDMA_LOCAL_ENDPOINT_KEY -- ROS: NSI_FL_RDMA_ENDPOINT_ROS; enumeration only.
} NSI_FL_RDMA_OBJECT_ID;

/**
 * The NSI_RAW_OBJECT_ID values are the NSI object IDs of the raw IP transport module (NPI_MS_RAW_MODULEID).
 */
typedef enum _NSI_RAW_OBJECT_ID
{
    NsiRawObjectGlobal = 0                      // Key: ADDRESS_FAMILY (AF_INET or AF_INET6) -- ROD: NSI_RAW_GLOBAL_ROD (MIB_UDPSTATS2 layout).
} NSI_RAW_OBJECT_ID;

/**
 * The NSI_RSS_OBJECT_ID values are the NSI object IDs of the tcpip receive side scaling provider (tcpip!RssStartNsiProvider).
 */
typedef enum _NSI_RSS_OBJECT_ID
{
    NsiRssObjectInterface = 0                   // Key: NET_IFINDEX -- ROD: NSI_RSS_INTERFACE_ROD; change notifications.
} NSI_RSS_OBJECT_ID;

/**
 * The NSI_NMR_OBJECT_ID values are the NSI object IDs of the Network Module Registrar (NPI_MS_NMR_MODULEID;
 * netio!NmrfpNsiProviderDispatch). They expose NMR filters, registered providers and clients, and bindings.
 */
typedef enum _NSI_NMR_OBJECT_ID
{
    NsiNmrObjectFilter = 0,                     // Key: NSI_NMR_BINDING_KEY -- RW: NSI_NMR_FILTER_TYPE (ULONG); netio!NmrfpGetAllFilterParameters / NmrfpSetAllFilterParameters.
    NsiNmrObjectProvider = 1,                   // Key: NSI_NMR_MODULE_KEY -- ROD: NSI_NMR_MODULE_STATE (ULONG); registered providers (netio!NmrpGetAllProviderParameters).
    NsiNmrObjectClient = 2,                     // Key: NSI_NMR_MODULE_KEY -- ROD: NSI_NMR_MODULE_STATE (ULONG); registered clients (netio!NmrpGetAllClientParameters).
    NsiNmrObjectBinding = 3                     // Key: NSI_NMR_BINDING_KEY -- ROD: NSI_NMR_BINDING_STATE (ULONG); client/provider bindings (netio!NmrpGetAllBindingParameters).
} NSI_NMR_OBJECT_ID;

/**
 * The NSI_AFD_OBJECT_ID values are the NSI object IDs of the Ancillary Function Driver (NPI_MS_AFD_MODULEID; afd!AfdAttachNsiClient).
 */
typedef enum _NSI_AFD_OBJECT_ID
{
    NsiAfdObjectProcessDiagnostics = 0          // Key: ULONG process ID -- ROD: NSI_AFD_PROCESS_DIAGNOSTICS_ROD; enumeration only (afd!AfdEnumerateProcessDiagnostics).
} NSI_AFD_OBJECT_ID;

/**
 * The NSI_TDX_OBJECT_ID values are the NSI object IDs of the TDI translation driver (NPI_MS_TDX_MODULEID; tdx!TdxNsiProviderDispatch).
 */
typedef enum _NSI_TDX_OBJECT_ID
{
    NsiTdxObjectGlobal = 0                      // Key: No key -- ROD: NSI_TDX_GLOBAL_ROD; tdx!TdxGetAllGlobalParameters.
} NSI_TDX_OBJECT_ID;

/**
 * The NSI_WINNAT_OBJECT_ID values are the NSI object IDs of the Windows NAT driver (NPI_MS_WINNAT_MODULEID;
 * winnat!WinNatNsiProviderDispatch). The table has 12 entries: WinNAT instances and state (0-5), the SLB NAT objects (6-10)
 * and the IP translation (464XLAT) instance (11).
 */
typedef enum _NSI_WINNAT_OBJECT_ID
{
    NsiWinNatObjectInstance = 0,                // Key: NSI_WINNAT_INSTANCE_KEY -- RW: NSI_WINNAT_INSTANCE_RW; winnat!WinNatGet/Set/EnumerateInstanceHandler.
    NsiWinNatObjectPacketFilter = 1,            // Key: NSI_WINNAT_PACKET_FILTER_KEY; no blocks; winnat!WinNatSet/EnumeratePacketFilterHandler.
    NsiWinNatObjectAddressPool = 2,             // Key: NSI_WINNAT_ADDRESS_POOL_KEY -- ROD: BOOLEAN (address not present on the interface at creation); winnat!WinNatGet/Set/EnumerateAddressPoolHandler.
    NsiWinNatObjectBindingEntry = 3,            // Key: NSI_WINNAT_BINDING_KEY -- ROD: NSI_WINNAT_BINDING_ROD; winnat!WinNatGetBindingEntryHandler / WinNatEnumerateBindingEntriesHandler.
    NsiWinNatObjectSessionEntry = 4,            // Key: NSI_WINNAT_SESSION_KEY -- ROD: NSI_WINNAT_SESSION_ROD; enumeration only (Get returns STATUS_NOT_IMPLEMENTED); winnat!WinNatEnumerateSessionEntriesHandler.
    NsiWinNatObjectStaticBinding = 5,           // Key: NSI_WINNAT_STATIC_BINDING_KEY; no blocks; SetAll only (winnat!WinNatSetStaticBindingHandler).
    NsiWinNatObjectSlbInstance = 6,             // Key: NSI_WINNAT_SLB_INSTANCE_KEY -- RW: NSI_WINNAT_SLB_INSTANCE_RW -- ROD: NSI_WINNAT_SLB_INSTANCE_ROD; winnat!SlbNatNsiGet/Set/EnumerateInstanceHandler.
    NsiWinNatObjectSlbExternalAddress = 7,      // Key: NSI_WINNAT_SLB_EXTERNAL_ADDRESS_KEY -- RW: NSI_WINNAT_SLB_EXTERNAL_ADDRESS_RW; winnat!SlbNatNsiGet/Set/EnumerateExternalAddressHandler.
    NsiWinNatObjectSlbStaticMapping = 8,        // Key: NSI_WINNAT_SLB_STATIC_MAPPING_KEY -- RW: NSI_WINNAT_SLB_STATIC_MAPPING_RW; winnat!SlbNatNsiGet/Set/EnumerateStaticMappingHandler.
    NsiWinNatObjectSlbSession = 9,              // Key: NSI_WINNAT_SESSION_KEY -- ROD: NSI_WINNAT_SESSION_ROD; enumeration only (winnat!SlbNatNsiEnumerateSessionHandler, WinNatLibEnumerateSessions).
    NsiWinNatObjectSlbGlobal = 10,              // Key: No key -- RW: NSI_WINNAT_SLB_GLOBAL_RW;
    NsiWinNatObjectIPxlatInstance = 11          // Key: NSI_WINNAT_IPXLAT_INSTANCE_KEY (NET_LUID) -- RW: NSI_WINNAT_IPXLAT_INSTANCE_RW_V1 (0x2C bytes) or NSI_WINNAT_IPXLAT_INSTANCE_RW_V2 (0x3C bytes); Get/Set/Enumerate and change notifications.
} NSI_WINNAT_OBJECT_ID;

//
// NSI Parameter IDs
//

/**
 * NsiGetParameter on an object whose provider registers no GetParameter handler (the IP objects below, and the NDIS
 * session, job and current-thread compartment objects) is served by netio!NsiGetParameterEx itself: it allocates the
 * whole registered block, calls the provider's GetAll handler for the requested parameter type and copies
 * [offset, offset + length) out of it. Any offset works as long as offset + length does not exceed the registered block
 * size (STATUS_INVALID_PARAMETER otherwise); there is no field-boundary check.
 */

/**
 * The MIB_IP_ROUTE_KEY_ROW_V4 structure is the key of an IPv4 unicast route (NPI_MS_IPV4_MODULEID, NsiIpObjectRoute).
 */
typedef struct _MIB_IP_ROUTE_KEY_ROW_V4
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment that owns the route.
    union
    {
        IN_ADDR DestinationPrefix;
        IPAddr DestinationPrefixValue;
    } DUMMYUNIONNAME;
    UCHAR DestinationPrefixLength;          // Length in bits of DestinationPrefix.
    UCHAR Reserved1[3];                     // alignment padding; nothing reads or writes it
    union
    {
        IN_ADDR SourcePrefix;               // Source-specific route prefix (0.0.0.0/0 for ordinary routes).
        IPAddr SourcePrefixValue;
    } DUMMYUNIONNAME2;
    UCHAR SourcePrefixLength;               // Length in bits of SourcePrefix (0 for ordinary routes).
    UCHAR Reserved2[7];                     // alignment padding; nothing reads or writes it
    NET_LUID InterfaceLuid;                 // Interface the route uses.
    NET_LUID SubInterfaceLuid;              // Sub-interface of the next hop.
    union
    {
        IN_ADDR NextHop;
        IPAddr NextHopValue;
    } DUMMYUNIONNAME3;
    ULONG Reserved3;                        // alignment padding; nothing reads or writes it
} MIB_IP_ROUTE_KEY_ROW_V4, *PMIB_IP_ROUTE_KEY_ROW_V4;

static_assert(sizeof(MIB_IP_ROUTE_KEY_ROW_V4) == 0x30, "MIB_IP_ROUTE_KEY_ROW_V4 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, DestinationPrefix) == 0x04, "MIB_IP_ROUTE_KEY_ROW_V4 destination offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, DestinationPrefixLength) == 0x08, "MIB_IP_ROUTE_KEY_ROW_V4 prefix length offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, InterfaceLuid) == 0x18, "MIB_IP_ROUTE_KEY_ROW_V4 LUID offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, NextHop) == 0x28, "MIB_IP_ROUTE_KEY_ROW_V4 next hop offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, SourcePrefix) == 0x0C, "MIB_IP_ROUTE_KEY_ROW_V4.SourcePrefix offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, SubInterfaceLuid) == 0x20, "MIB_IP_ROUTE_KEY_ROW_V4.SubInterfaceLuid offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, NextHopValue) == FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, NextHop), "MIB_IP_ROUTE_KEY_ROW_V4.NextHopValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, SourcePrefixValue) == FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, SourcePrefix), "MIB_IP_ROUTE_KEY_ROW_V4.SourcePrefixValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, DestinationPrefixValue) == FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V4, DestinationPrefix), "MIB_IP_ROUTE_KEY_ROW_V4.DestinationPrefixValue offset mismatch");

/**
 * The MIB_IP_ROUTE_KEY_ROW_V6 structure is the key of an IPv6 unicast route (NPI_MS_IPV6_MODULEID, NsiIpObjectRoute).
 */
typedef struct _MIB_IP_ROUTE_KEY_ROW_V6
{
    NET_IF_COMPARTMENT_ID CompartmentId;        // Compartment that owns the route.
    union
    {
        IN6_ADDR DestinationPrefix;             // Destination prefix of the route (MIB_IPFORWARD_ROW2.DestinationPrefix).
        IPv6Addr DestinationPrefixValue;
    } DUMMYUNIONNAME;
    UCHAR DestinationPrefixLength;              // Length in bits of DestinationPrefix.
    UCHAR Reserved1;                            // alignment padding; nothing reads or writes it
    union
    {
        IN6_ADDR SourcePrefix;                  // Source-specific route prefix (::/0 for ordinary routes).
        IPv6Addr SourcePrefixValue;
    } DUMMYUNIONNAME2;
    UCHAR SourcePrefixLength;                   // Length in bits of SourcePrefix (0 for ordinary routes).
    UCHAR Reserved2;                            // alignment padding; nothing reads or writes it
    NET_LUID InterfaceLuid;                     // Interface the route uses.
    NET_LUID SubInterfaceLuid;                  // Sub-interface of the next hop.
    union
    {
        IN6_ADDR NextHop;                       // Next-hop address (MIB_IPFORWARD_ROW2.NextHop).
        IPv6Addr NextHopValue;
    } DUMMYUNIONNAME3;
} MIB_IP_ROUTE_KEY_ROW_V6, *PMIB_IP_ROUTE_KEY_ROW_V6;

static_assert(sizeof(MIB_IP_ROUTE_KEY_ROW_V6) == 0x48, "MIB_IP_ROUTE_KEY_ROW_V6 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, DestinationPrefix) == 0x04, "MIB_IP_ROUTE_KEY_ROW_V6 destination offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, DestinationPrefixLength) == 0x14, "MIB_IP_ROUTE_KEY_ROW_V6 prefix length offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, InterfaceLuid) == 0x28, "MIB_IP_ROUTE_KEY_ROW_V6 LUID offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, NextHop) == 0x38, "MIB_IP_ROUTE_KEY_ROW_V6 next hop offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, SourcePrefix) == 0x16, "MIB_IP_ROUTE_KEY_ROW_V6.SourcePrefix offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, SubInterfaceLuid) == 0x30, "MIB_IP_ROUTE_KEY_ROW_V6.SubInterfaceLuid offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, NextHopValue) == FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, NextHop), "MIB_IP_ROUTE_KEY_ROW_V6.NextHopValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, SourcePrefixValue) == FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, SourcePrefix), "MIB_IP_ROUTE_KEY_ROW_V6.SourcePrefixValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, DestinationPrefixValue) == FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, DestinationPrefix), "MIB_IP_ROUTE_KEY_ROW_V6.DestinationPrefixValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, DestinationPrefixValue) == 0x4, "MIB_IP_ROUTE_KEY_ROW_V6.DestinationPrefixValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, SourcePrefixValue) == 0x16, "MIB_IP_ROUTE_KEY_ROW_V6.SourcePrefixValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_KEY_ROW_V6, NextHopValue) == 0x38, "MIB_IP_ROUTE_KEY_ROW_V6.NextHopValue offset mismatch");

/**
 * The MIB_IP_ROUTE_RW_ROW structure is the read/write parameter block of a unicast route (NsiIpObjectRoute). IP Helper
 * converts it to and from MIB_IPFORWARD_ROW2. On a set, 0xFF (BOOLEAN) or 0xFFFFFFFF (ULONG) leaves a field unchanged.
 */
typedef struct _MIB_IP_ROUTE_RW_ROW
{
    UCHAR SitePrefixLength;                     // MIB_IPFORWARD_ROW2.SitePrefixLength
    UCHAR Reserved[3];                          // alignment padding; nothing reads it (IP Helper fills it with 0xFF on a set)
    ULONG ValidLifetime;                        // seconds
    ULONG PreferredLifetime;                    // seconds
    ULONG Metric;                               // Route metric (MIB_IPFORWARD_ROW2.Metric).
    NL_ROUTE_PROTOCOL Protocol;                 // How the route was created (MIB_IPFORWARD_ROW2.Protocol).
    BOOLEAN Loopback;                           // Non-zero for a route on the loopback interface.
    BOOLEAN AutoconfigureAddress;               // Advertised as the A flag of the router advertisement prefix option.
    BOOLEAN Publish;                            // Advertised in router advertisements.
    BOOLEAN Immortal;                           // Non-zero for a route that does not expire (its lifetimes are ignored).
    BOOLEAN AdvertiseDefaultValidLifetime;      // Router advertisements carry the default 30-day valid lifetime instead of the route's remaining lifetime (set by default on new routes).
    BOOLEAN AdvertiseDefaultPreferredLifetime;  // Same for the 7-day preferred lifetime (set by default on new routes).
    BOOLEAN OnLink;                             // Route without a gateway; advertised as the L (on-link) flag.
    UCHAR Reserved2;                            // alignment padding; nothing reads or writes it
    ULONG DgdState;                             // Dead gateway detection state. IppIsRouteDead accepts 0 and can admit state 2 subject to a quota and probability.
} MIB_IP_ROUTE_RW_ROW, *PMIB_IP_ROUTE_RW_ROW;

static_assert(sizeof(MIB_IP_ROUTE_RW_ROW) == 0x20, "MIB_IP_ROUTE_RW_ROW size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_RW_ROW, Protocol) == 0x10, "MIB_IP_ROUTE_RW_ROW.Protocol offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_RW_ROW, DgdState) == 0x1C, "MIB_IP_ROUTE_RW_ROW.DgdState offset mismatch");

/**
 * The NSI_IP_BEST_ROUTE_ROD_V4 structure is the read-only dynamic parameter block of the IPv4 best-route object
 * (NPI_MS_IPV4_MODULEID, NsiIpObjectBestRoute; key: NSI_IP_BEST_ROUTE_KEY4). Tcpip writes the route key, the route
 * read/write block, the route dynamic and static blocks and the best source address into it, letting later blocks
 * overwrite the tail of earlier ones.
 */
typedef struct _NSI_IP_BEST_ROUTE_ROD_V4
{
    MIB_IP_ROUTE_KEY_ROW_V4 Key;            // Key of the best route lookup.
    union
    {
        MIB_IP_ROUTE_RW_ROW Route;          // DgdState is not returned (overwritten by Age).
        struct
        {
            UCHAR RouteParameters[0x1C];
            ULONG Age;                      // MIB_IPFORWARD_ROW2.Age
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    ULONG InternalState;                    // First ULONG of MIB_IP_ROUTE_DYNAMIC_ROW_V4.InternalState.
    NL_ROUTE_ORIGIN Origin;                 // MIB_IPFORWARD_ROW2.Origin
    NET_IFINDEX InterfaceIndex;             // MIB_IPFORWARD_ROW2.InterfaceIndex
    SCOPE_ID SourceScopeId;                 // Scope of the best source address.
    union
    {
        IN_ADDR SourceAddress;              // Best source address (GetBestRoute2 BestSourceAddress).
        IPAddr SourceAddressValue;
    } DUMMYUNIONNAME2;
    ULONG Reserved;                         // alignment padding; nothing reads or writes it
} NSI_IP_BEST_ROUTE_ROD_V4, *PNSI_IP_BEST_ROUTE_ROD_V4;

static_assert(sizeof(NSI_IP_BEST_ROUTE_ROD_V4) == 0x68, "NSI_IP_BEST_ROUTE_ROD_V4 size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Age) == 0x4C, "NSI_IP_BEST_ROUTE_ROD_V4.Age offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, SourceAddress) == 0x60, "NSI_IP_BEST_ROUTE_ROD_V4.SourceAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Key) == 0x000, "NSI_IP_BEST_ROUTE_ROD_V4.Key offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Route) == 0x030, "NSI_IP_BEST_ROUTE_ROD_V4.Route offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Origin) == 0x054, "NSI_IP_BEST_ROUTE_ROD_V4.Origin offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, InterfaceIndex) == 0x058, "NSI_IP_BEST_ROUTE_ROD_V4.InterfaceIndex offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, SourceScopeId) == 0x05C, "NSI_IP_BEST_ROUTE_ROD_V4.SourceScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, SourceAddressValue) == FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, SourceAddress), "NSI_IP_BEST_ROUTE_ROD_V4.SourceAddressValue offset mismatch");

/**
 * The NSI_IP_BEST_ROUTE_ROD_V6 structure is the IPv6 counterpart of NSI_IP_BEST_ROUTE_ROD_V4 (key: NSI_IP_BEST_ROUTE_KEY6).
 */
typedef struct _NSI_IP_BEST_ROUTE_ROD_V6
{
    MIB_IP_ROUTE_KEY_ROW_V6 Key;            // Key of the best route lookup.
    union
    {
        MIB_IP_ROUTE_RW_ROW Route;          // DgdState is not returned (overwritten by Age).
        struct
        {
            UCHAR RouteParameters[0x1C];
            ULONG Age;                      // MIB_IPFORWARD_ROW2.Age
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    ULONG InternalState[3];                 // First ULONGs of MIB_IP_ROUTE_DYNAMIC_ROW_V6.InternalState.
    ULONG Reserved;                         // alignment padding; nothing reads or writes it
    NL_ROUTE_ORIGIN Origin;                 // MIB_IPFORWARD_ROW2.Origin
    NET_IFINDEX InterfaceIndex;             // MIB_IPFORWARD_ROW2.InterfaceIndex
    SCOPE_ID SourceScopeId;                 // Scope of the best source address.
    union
    {
        IN6_ADDR SourceAddress;             // Best source address (GetBestRoute2 BestSourceAddress).
        IPv6Addr SourceAddressValue;
    } DUMMYUNIONNAME2;
    ULONG Reserved1;                        // alignment padding; nothing reads or writes it
} NSI_IP_BEST_ROUTE_ROD_V6, *PNSI_IP_BEST_ROUTE_ROD_V6;

static_assert(sizeof(NSI_IP_BEST_ROUTE_ROD_V6) == 0x98, "NSI_IP_BEST_ROUTE_ROD_V6 size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Age) == 0x64, "NSI_IP_BEST_ROUTE_ROD_V6.Age offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, SourceAddress) == 0x84, "NSI_IP_BEST_ROUTE_ROD_V6.SourceAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Key) == 0x000, "NSI_IP_BEST_ROUTE_ROD_V6.Key offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Route) == 0x048, "NSI_IP_BEST_ROUTE_ROD_V6.Route offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Origin) == 0x078, "NSI_IP_BEST_ROUTE_ROD_V6.Origin offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, InterfaceIndex) == 0x07C, "NSI_IP_BEST_ROUTE_ROD_V6.InterfaceIndex offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, SourceScopeId) == 0x080, "NSI_IP_BEST_ROUTE_ROD_V6.SourceScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, SourceAddressValue) == FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, SourceAddress), "NSI_IP_BEST_ROUTE_ROD_V6.SourceAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, SourceAddressValue) == 0x84, "NSI_IP_BEST_ROUTE_ROD_V6.SourceAddressValue offset mismatch");

/**
 * The NSI_IP_BEST_ROUTE_PARAMETER_ID values are byte offsets passed to NsiGetParameter to read fields of the best-route
 * read-only dynamic block (NsiIpObjectBestRoute, NsiParameterTypeReadOnlyDynamic; tcpip!Ipv4/Ipv6GetAllBestRouteParameters,
 * served through the GetAll fallback). GetBestInterfaceEx uses the BestIfIndex values.
 */
typedef enum _NSI_IP_BEST_ROUTE_PARAMETER_ID
{
    NsiIpv4BestRouteType1Key = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Key), // MIB_IP_ROUTE_KEY_ROW_V4 Key (0x30 bytes).
    NsiIpv4BestRouteType1Route = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Route), // MIB_IP_ROUTE_RW_ROW Route (0x1C bytes before Age).
    NsiIpv4BestRouteType1Age = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Age), // ULONG Age.
    NsiIpv4BestRouteType1Origin = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, Origin), // NL_ROUTE_ORIGIN Origin.
    NsiIpv4BestRouteType1BestIfIndex = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, InterfaceIndex), // NET_IFINDEX InterfaceIndex.
    NsiIpv4BestRouteType1SourceScopeId = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, SourceScopeId), // SCOPE_ID SourceScopeId.
    NsiIpv4BestRouteType1SourceAddress = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V4, SourceAddress), // IN_ADDR SourceAddress.

    NsiIpv6BestRouteType1Key = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Key), // MIB_IP_ROUTE_KEY_ROW_V6 Key (0x48 bytes).
    NsiIpv6BestRouteType1Route = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Route), // MIB_IP_ROUTE_RW_ROW Route (0x1C bytes before Age).
    NsiIpv6BestRouteType1Age = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Age), // ULONG Age.
    NsiIpv6BestRouteType1Origin = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, Origin), // NL_ROUTE_ORIGIN Origin.
    NsiIpv6BestRouteType1BestIfIndex = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, InterfaceIndex), // NET_IFINDEX InterfaceIndex.
    NsiIpv6BestRouteType1SourceScopeId = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, SourceScopeId), // SCOPE_ID SourceScopeId.
    NsiIpv6BestRouteType1SourceAddress = FIELD_OFFSET(NSI_IP_BEST_ROUTE_ROD_V6, SourceAddress) // IN6_ADDR SourceAddress.
} NSI_IP_BEST_ROUTE_PARAMETER_ID;

/**
 * The NSI_IP_INTERFACE_RW structure is the read/write row of an IP interface (NPI_MS_IPV4_MODULEID or
 * NPI_MS_IPV6_MODULEID, NsiIpObjectIpInterface; key: NET_LUID). The fields used by GetIpInterfaceEntry and
 * GetIpInterfaceTable map to MIB_IPINTERFACE_ROW.
 */
typedef struct _NSI_IP_INTERFACE_RW
{
    BOOLEAN AdvertisingEnabled;                                 // Router advertisements are sent on the interface.
    BOOLEAN ForwardingEnabled;                                  // IP forwarding is enabled on the interface (MIB_IPINTERFACE_ROW.ForwardingEnabled).
    UCHAR Reserved2;
    BOOLEAN WeakHostSend;                                       // Weak host model for sending (MIB_IPINTERFACE_ROW.WeakHostSend).
    BOOLEAN WeakHostReceive;                                    // Weak host model for receiving (MIB_IPINTERFACE_ROW.WeakHostReceive).
    BOOLEAN UseNeighborUnreachabilityDetection;                 // Neighbor unreachability detection is used (MIB_IPINTERFACE_ROW.UseNeighborUnreachabilityDetection).
    BOOLEAN UseAutomaticMetric;                                 // Metric is computed from the link speed (MIB_IPINTERFACE_ROW.UseAutomaticMetric).
    UCHAR Reserved7[3];
    BOOLEAN ManagedAddressConfigurationSupported;               // Managed address configuration (DHCPv6) is advertised (MIB_IPINTERFACE_ROW.ManagedAddressConfigurationSupported).
    BOOLEAN OtherStatefulConfigurationSupported;                // Other stateful configuration is advertised (MIB_IPINTERFACE_ROW.OtherStatefulConfigurationSupported).
    BOOLEAN AdvertiseDefaultRoute;                              // Default route is advertised in router advertisements (MIB_IPINTERFACE_ROW.AdvertiseDefaultRoute).
    UCHAR ReservedD[7];
    NL_ROUTER_DISCOVERY_BEHAVIOR RouterDiscoveryBehavior;       // Router discovery behavior (MIB_IPINTERFACE_ROW.RouterDiscoveryBehavior).
    ULONG Reserved18;
    ULONG Metric;                                               // Interface metric (MIB_IPINTERFACE_ROW.Metric).
    ULONG BaseReachableTime;                                    // Base reachable time in milliseconds (MIB_IPINTERFACE_ROW.BaseReachableTime).
    ULONG RetransmitTime;                                       // Neighbor solicitation retransmit time in milliseconds (MIB_IPINTERFACE_ROW.RetransmitTime).
    ULONG PathMtuDiscoveryTimeout;                              // Path MTU discovery timeout in milliseconds (MIB_IPINTERFACE_ROW.PathMtuDiscoveryTimeout).
    ULONG DadTransmits;                                         // Number of duplicate address detection probes (MIB_IPINTERFACE_ROW.DadTransmits).
    NL_LINK_LOCAL_ADDRESS_BEHAVIOR LinkLocalAddressBehavior;    // Link-local address behavior (MIB_IPINTERFACE_ROW.LinkLocalAddressBehavior).
    ULONG LinkLocalAddressTimeout;                              // Link-local address timeout in seconds (MIB_IPINTERFACE_ROW.LinkLocalAddressTimeout).
    ULONG ZoneIndices[ScopeLevelCount];
    ULONG NlMtu;                                                // Interface MTU in bytes (MIB_IPINTERFACE_ROW.NlMtu).
    ULONG SitePrefixLength;                                     // Site prefix length (MIB_IPINTERFACE_ROW.SitePrefixLength).
    UCHAR Reserved80[0x18];
    BOOLEAN DisableDefaultRoutes;                               // Non-zero disables default routes on the interface.
    UCHAR Reserved99[0x27];
    GUID NetworkId;                                             // Network identifier copied to the IP interface and used for network-state and bandwidth persistence.
    UCHAR ReservedD0[0x10];
    ULONG ForwardingTag;                                        // SetAll accepts 1-4 or MAXULONG (unchanged); stored at interface +0x3F4 and reported by IP_FORWARDING_TAG_CHANGED.
    UCHAR ReservedE4[5];                                        // +0xE4..+0xE7 update interface flag byte +0x18C bits 4-7; +0xE8 updates +0x18D bit 0. Precise field purposes are not established.
    UCHAR PromiscuousMode;                                      // Nonzero adds a promiscuous reference; 0xFF leaves it unchanged.
    UCHAR AllMulticastEnabled;                                  // Nonzero adds an all-multicast reference; 0xFF leaves it unchanged.
    UCHAR NoLocalPacketFilter;                                  // Nonzero adds NDIS_PACKET_TYPE_NO_LOCAL (0x10000); 0xFF leaves it unchanged.
    UCHAR ReservedEC[4];                                        // Updates interface flag byte +0x18D bit 4; precise control meaning is unknown.
} NSI_IP_INTERFACE_RW, *PNSI_IP_INTERFACE_RW;

static_assert(sizeof(NSI_IP_INTERFACE_RW) == 0xf0, "NSI_IP_INTERFACE_RW size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ForwardingTag) == 0xE0, "NSI_IP_INTERFACE_RW.ForwardingTag offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ReservedE4) == 0xE4, "NSI_IP_INTERFACE_RW.ReservedE4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, PromiscuousMode) == 0xE9, "NSI_IP_INTERFACE_RW.PromiscuousMode offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, AllMulticastEnabled) == 0xEA, "NSI_IP_INTERFACE_RW.AllMulticastEnabled offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, NoLocalPacketFilter) == 0xEB, "NSI_IP_INTERFACE_RW.NoLocalPacketFilter offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ReservedEC) == 0xEC, "NSI_IP_INTERFACE_RW.ReservedEC offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, Metric) == 0x1c, "NSI_IP_INTERFACE_RW.Metric offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) == 0x38, "NSI_IP_INTERFACE_RW.ZoneIndices offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, DisableDefaultRoutes) == 0x98, "NSI_IP_INTERFACE_RW.DisableDefaultRoutes offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, NetworkId) == 0xC0, "NSI_IP_INTERFACE_RW.NetworkId offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, BaseReachableTime) == 0x020, "NSI_IP_INTERFACE_RW.BaseReachableTime offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, RetransmitTime) == 0x024, "NSI_IP_INTERFACE_RW.RetransmitTime offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, PathMtuDiscoveryTimeout) == 0x028, "NSI_IP_INTERFACE_RW.PathMtuDiscoveryTimeout offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, DadTransmits) == 0x02C, "NSI_IP_INTERFACE_RW.DadTransmits offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, LinkLocalAddressTimeout) == 0x034, "NSI_IP_INTERFACE_RW.LinkLocalAddressTimeout offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, NlMtu) == 0x078, "NSI_IP_INTERFACE_RW.NlMtu offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, SitePrefixLength) == 0x07C, "NSI_IP_INTERFACE_RW.SitePrefixLength offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, AdvertisingEnabled) == 0x0, "NSI_IP_INTERFACE_RW.AdvertisingEnabled offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ForwardingEnabled) == 0x1, "NSI_IP_INTERFACE_RW.ForwardingEnabled offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, WeakHostSend) == 0x3, "NSI_IP_INTERFACE_RW.WeakHostSend offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, WeakHostReceive) == 0x4, "NSI_IP_INTERFACE_RW.WeakHostReceive offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, UseNeighborUnreachabilityDetection) == 0x5, "NSI_IP_INTERFACE_RW.UseNeighborUnreachabilityDetection offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, UseAutomaticMetric) == 0x6, "NSI_IP_INTERFACE_RW.UseAutomaticMetric offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ManagedAddressConfigurationSupported) == 0xA, "NSI_IP_INTERFACE_RW.ManagedAddressConfigurationSupported offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, OtherStatefulConfigurationSupported) == 0xB, "NSI_IP_INTERFACE_RW.OtherStatefulConfigurationSupported offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, AdvertiseDefaultRoute) == 0xC, "NSI_IP_INTERFACE_RW.AdvertiseDefaultRoute offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, RouterDiscoveryBehavior) == 0x14, "NSI_IP_INTERFACE_RW.RouterDiscoveryBehavior offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, LinkLocalAddressBehavior) == 0x30, "NSI_IP_INTERFACE_RW.LinkLocalAddressBehavior offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelInterface * sizeof(ULONG) == 0x03C, "NSI_IP_INTERFACE_RW.ZoneIndices[ScopeLevelInterface] offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelLink * sizeof(ULONG) == 0x040, "NSI_IP_INTERFACE_RW.ZoneIndices[ScopeLevelLink] offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelSubnet * sizeof(ULONG) == 0x044, "NSI_IP_INTERFACE_RW.ZoneIndices[ScopeLevelSubnet] offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelAdmin * sizeof(ULONG) == 0x048, "NSI_IP_INTERFACE_RW.ZoneIndices[ScopeLevelAdmin] offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelSite * sizeof(ULONG) == 0x04C, "NSI_IP_INTERFACE_RW.ZoneIndices[ScopeLevelSite] offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelOrganization * sizeof(ULONG) == 0x058, "NSI_IP_INTERFACE_RW.ZoneIndices[ScopeLevelOrganization] offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelGlobal * sizeof(ULONG) == 0x070, "NSI_IP_INTERFACE_RW.ZoneIndices[ScopeLevelGlobal] offset mismatch");

/**
 * The NSI_IP_INTERFACE_ROD structure is the read-only dynamic row of an IP interface (NPI_MS_IPV4_MODULEID or
 * NPI_MS_IPV6_MODULEID, NsiIpObjectIpInterface; key: NET_LUID). IP Helper reads it for GetIpInterfaceEntry and
 * GetIpInterfaceTable (MIB_IPINTERFACE_ROW) and for GetIpNetworkConnectionBandwidthEstimates.
 */
typedef struct _NSI_IP_INTERFACE_ROD
{
    NET_IFINDEX InterfaceIndex;                             // IP interface index.
    NET_IF_COMPARTMENT_ID CompartmentId;                    // Compartment that owns the interface.
    BOOLEAN SupportsWakeUpPatterns;                         // MIB_IPINTERFACE_ROW.SupportsWakeUpPatterns.
    UCHAR Reserved1[3];                                     // alignment padding; nothing reads or writes it
    ULONG ReachableTime;                                    // MIB_IPINTERFACE_ROW.ReachableTime (milliseconds).
    LOGICAL Connected;                                      // Non-zero when the interface is connected (MIB_IPINTERFACE_ROW.Connected).
    ULONG TimerRemaining;                                   // Best-effort name: milliseconds until the interface's periodic timer fires
                                                            //      (tcpip converts the remaining ticks with 500 ms per tick).
    union
    {
        ULONG64 FlInterfaceContext;                         // Kernel address; tcpip returns 0 to user-mode callers.
        PVOID64 FlInterfaceContextPointer;
    } DUMMYUNIONNAME;
    union
    {
        UCHAR TransmitOffload;                              // MIB_IPINTERFACE_ROW.TransmitOffload (NL_INTERFACE_OFFLOAD_ROD bits).
        NL_INTERFACE_OFFLOAD_ROD TransmitOffloadFlags;
    } DUMMYUNIONNAME2;
    union
    {
        UCHAR ReceiveOffload;                               // MIB_IPINTERFACE_ROW.ReceiveOffload (NL_INTERFACE_OFFLOAD_ROD bits).
        NL_INTERFACE_OFFLOAD_ROD ReceiveOffloadFlags;
    } DUMMYUNIONNAME3;
    UCHAR Reserved2[6];
    NL_BANDWIDTH_INFORMATION InboundBandwidthInformation;   // MIB_IP_NETWORK_CONNECTION_BANDWIDTH_ESTIMATES.InboundBandwidthInformation.
    NL_BANDWIDTH_INFORMATION OutboundBandwidthInformation;  // MIB_IP_NETWORK_CONNECTION_BANDWIDTH_ESTIMATES.OutboundBandwidthInformation.
} NSI_IP_INTERFACE_ROD, *PNSI_IP_INTERFACE_ROD;

static_assert(sizeof(NSI_IP_INTERFACE_ROD) == 0x58, "NSI_IP_INTERFACE_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, InboundBandwidthInformation) == 0x28, "NSI_IP_INTERFACE_ROD.InboundBandwidthInformation offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, InterfaceIndex) == 0x000, "NSI_IP_INTERFACE_ROD.InterfaceIndex offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, CompartmentId) == 0x004, "NSI_IP_INTERFACE_ROD.CompartmentId offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, SupportsWakeUpPatterns) == 0x008, "NSI_IP_INTERFACE_ROD.SupportsWakeUpPatterns offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, ReachableTime) == 0x00C, "NSI_IP_INTERFACE_ROD.ReachableTime offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, TimerRemaining) == 0x014, "NSI_IP_INTERFACE_ROD.TimerRemaining offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, Connected) == 0x10, "NSI_IP_INTERFACE_ROD.Connected offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, FlInterfaceContext) == 0x18, "NSI_IP_INTERFACE_ROD.FlInterfaceContext offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, FlInterfaceContextPointer) == 0x18, "NSI_IP_INTERFACE_ROD.FlInterfaceContextPointer offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, TransmitOffload) == 0x20, "NSI_IP_INTERFACE_ROD.TransmitOffload offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, TransmitOffloadFlags) == 0x20, "NSI_IP_INTERFACE_ROD.TransmitOffloadFlags offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, ReceiveOffload) == 0x21, "NSI_IP_INTERFACE_ROD.ReceiveOffload offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, ReceiveOffloadFlags) == 0x21, "NSI_IP_INTERFACE_ROD.ReceiveOffloadFlags offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, Reserved2) == 0x22, "NSI_IP_INTERFACE_ROD.Reserved2 offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROD, OutboundBandwidthInformation) == 0x40, "NSI_IP_INTERFACE_ROD.OutboundBandwidthInformation offset mismatch");

/**
 * The NSI_IP_INTERFACE_ROS structure is the read-only static row of an IP interface.
 */
typedef struct _NSI_IP_INTERFACE_ROS
{
    BOOLEAN SupportsNeighborDiscovery;  // Non-zero if the interface supports neighbor discovery (MIB_IPINTERFACE_ROW.SupportsNeighborDiscovery).
    BOOLEAN SupportsRouterDiscovery;    // Non-zero if the interface supports router discovery (MIB_IPINTERFACE_ROW.SupportsRouterDiscovery).
    UCHAR Reserved[0x1e];
} NSI_IP_INTERFACE_ROS, *PNSI_IP_INTERFACE_ROS;

static_assert(sizeof(NSI_IP_INTERFACE_ROS) == 0x20, "NSI_IP_INTERFACE_ROS size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROS, SupportsNeighborDiscovery) == 0x0, "NSI_IP_INTERFACE_ROS.SupportsNeighborDiscovery offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_ROS, SupportsRouterDiscovery) == 0x1, "NSI_IP_INTERFACE_ROS.SupportsRouterDiscovery offset mismatch");

/**
 * The NSI_IP_INTERFACE_PARAMETER_ID values are byte offsets passed to NsiGetParameter to read fields of an IP interface
 * (NsiIpObjectIpInterface; key: NET_LUID; tcpip!IpGetAllInterfaceParameters, served through the GetAll fallback).
 * Type0 values index NSI_IP_INTERFACE_RW, Type1 NSI_IP_INTERFACE_ROD and Type2 NSI_IP_INTERFACE_ROS.
 */
typedef enum _NSI_IP_INTERFACE_PARAMETER_ID
{
    NsiIpInterfaceType0AdvertisingEnabled = FIELD_OFFSET(NSI_IP_INTERFACE_RW, AdvertisingEnabled), // BOOLEAN AdvertisingEnabled.
    NsiIpInterfaceType0ForwardingEnabled = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ForwardingEnabled), // BOOLEAN ForwardingEnabled.
    NsiIpInterfaceType0WeakHostSend = FIELD_OFFSET(NSI_IP_INTERFACE_RW, WeakHostSend), // BOOLEAN WeakHostSend.
    NsiIpInterfaceType0WeakHostReceive = FIELD_OFFSET(NSI_IP_INTERFACE_RW, WeakHostReceive), // BOOLEAN WeakHostReceive.
    NsiIpInterfaceType0UseNeighborUnreachabilityDetection = FIELD_OFFSET(NSI_IP_INTERFACE_RW, UseNeighborUnreachabilityDetection), // BOOLEAN UseNeighborUnreachabilityDetection.
    NsiIpInterfaceType0UseAutomaticMetric = FIELD_OFFSET(NSI_IP_INTERFACE_RW, UseAutomaticMetric), // BOOLEAN UseAutomaticMetric.
    NsiIpInterfaceType0ManagedAddressConfigurationSupported = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ManagedAddressConfigurationSupported), // BOOLEAN ManagedAddressConfigurationSupported.
    NsiIpInterfaceType0OtherStatefulConfigurationSupported = FIELD_OFFSET(NSI_IP_INTERFACE_RW, OtherStatefulConfigurationSupported), // BOOLEAN OtherStatefulConfigurationSupported.
    NsiIpInterfaceType0AdvertiseDefaultRoute = FIELD_OFFSET(NSI_IP_INTERFACE_RW, AdvertiseDefaultRoute), // BOOLEAN AdvertiseDefaultRoute.
    NsiIpInterfaceType0RouterDiscoveryBehavior = FIELD_OFFSET(NSI_IP_INTERFACE_RW, RouterDiscoveryBehavior), // NL_ROUTER_DISCOVERY_BEHAVIOR RouterDiscoveryBehavior.
    NsiIpInterfaceType0Metric = FIELD_OFFSET(NSI_IP_INTERFACE_RW, Metric), // ULONG Metric.
    NsiIpInterfaceType0BaseReachableTime = FIELD_OFFSET(NSI_IP_INTERFACE_RW, BaseReachableTime), // ULONG BaseReachableTime.
    NsiIpInterfaceType0RetransmitTime = FIELD_OFFSET(NSI_IP_INTERFACE_RW, RetransmitTime), // ULONG RetransmitTime.
    NsiIpInterfaceType0PathMtuDiscoveryTimeout = FIELD_OFFSET(NSI_IP_INTERFACE_RW, PathMtuDiscoveryTimeout), // ULONG PathMtuDiscoveryTimeout.
    NsiIpInterfaceType0DadTransmits = FIELD_OFFSET(NSI_IP_INTERFACE_RW, DadTransmits), // ULONG DadTransmits.
    NsiIpInterfaceType0LinkLocalAddressBehavior = FIELD_OFFSET(NSI_IP_INTERFACE_RW, LinkLocalAddressBehavior), // NL_LINK_LOCAL_ADDRESS_BEHAVIOR LinkLocalAddressBehavior.
    NsiIpInterfaceType0LinkLocalAddressTimeout = FIELD_OFFSET(NSI_IP_INTERFACE_RW, LinkLocalAddressTimeout), // ULONG LinkLocalAddressTimeout.
    NsiIpInterfaceType0ZoneIndices = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices), // ULONG ZoneIndices[ScopeLevelCount] (0x40 bytes), indexed by SCOPE_LEVEL; the entry for level L is at 0x038 + 4 * L.
    NsiIpInterfaceType0ZoneIndexInterface = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelInterface * sizeof(ULONG), // ZoneIndices[ScopeLevelInterface].
    NsiIpInterfaceType0ZoneIndexLink = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelLink * sizeof(ULONG), // ZoneIndices[ScopeLevelLink].
    NsiIpInterfaceType0ZoneIndexSubnet = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelSubnet * sizeof(ULONG), // ZoneIndices[ScopeLevelSubnet].
    NsiIpInterfaceType0ZoneIndexAdmin = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelAdmin * sizeof(ULONG), // ZoneIndices[ScopeLevelAdmin].
    NsiIpInterfaceType0ZoneIndexSite = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelSite * sizeof(ULONG), // ZoneIndices[ScopeLevelSite].
    NsiIpInterfaceType0ZoneIndexOrganization = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelOrganization * sizeof(ULONG), // ZoneIndices[ScopeLevelOrganization].
    NsiIpInterfaceType0ZoneIndexGlobal = FIELD_OFFSET(NSI_IP_INTERFACE_RW, ZoneIndices) + ScopeLevelGlobal * sizeof(ULONG), // ZoneIndices[ScopeLevelGlobal].
    NsiIpInterfaceType0NlMtu = FIELD_OFFSET(NSI_IP_INTERFACE_RW, NlMtu), // ULONG NlMtu.
    NsiIpInterfaceType0SitePrefixLength = FIELD_OFFSET(NSI_IP_INTERFACE_RW, SitePrefixLength), // ULONG SitePrefixLength.
    NsiIpInterfaceType0DisableDefaultRoutes = FIELD_OFFSET(NSI_IP_INTERFACE_RW, DisableDefaultRoutes), // BOOLEAN DisableDefaultRoutes.

    NsiIpInterfaceType1InterfaceIndex = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, InterfaceIndex), // NET_IFINDEX InterfaceIndex.
    NsiIpInterfaceType1CompartmentId = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, CompartmentId), // NET_IF_COMPARTMENT_ID CompartmentId.
    NsiIpInterfaceType1SupportsWakeUpPatterns = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, SupportsWakeUpPatterns), // BOOLEAN SupportsWakeUpPatterns.
    NsiIpInterfaceType1ReachableTime = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, ReachableTime), // ULONG ReachableTime.
    NsiIpInterfaceType1Connected = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, Connected), // LOGICAL Connected.
    NsiIpInterfaceType1TimerRemaining = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, TimerRemaining), // ULONG TimerRemaining.
    NsiIpInterfaceType1FlInterfaceContext = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, FlInterfaceContext), // ULONG64 FlInterfaceContext (0 for user-mode callers).
    NsiIpInterfaceType1TransmitOffload = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, TransmitOffload), // NL_INTERFACE_OFFLOAD_ROD TransmitOffload (1 byte).
    NsiIpInterfaceType1ReceiveOffload = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, ReceiveOffload), // NL_INTERFACE_OFFLOAD_ROD ReceiveOffload (1 byte).
    NsiIpInterfaceType1InboundBandwidthInformation = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, InboundBandwidthInformation), // NL_BANDWIDTH_INFORMATION InboundBandwidthInformation.
    NsiIpInterfaceType1OutboundBandwidthInformation = FIELD_OFFSET(NSI_IP_INTERFACE_ROD, OutboundBandwidthInformation), // NL_BANDWIDTH_INFORMATION OutboundBandwidthInformation.

    NsiIpInterfaceType2SupportsNeighborDiscovery = FIELD_OFFSET(NSI_IP_INTERFACE_ROS, SupportsNeighborDiscovery), // BOOLEAN SupportsNeighborDiscovery.
    NsiIpInterfaceType2SupportsRouterDiscovery = FIELD_OFFSET(NSI_IP_INTERFACE_ROS, SupportsRouterDiscovery) // BOOLEAN SupportsRouterDiscovery.
} NSI_IP_INTERFACE_PARAMETER_ID;

/**
 * Read-only static result for NsiNdisObjectCompartmentGuid.
 */
typedef struct _NDIS_NSI_COMPARTMENT_GUID_ROS
{
    NET_IF_COMPARTMENT_ID CompartmentId;
} NDIS_NSI_COMPARTMENT_GUID_ROS, *PNDIS_NSI_COMPARTMENT_GUID_ROS;

static_assert(sizeof(NDIS_NSI_COMPARTMENT_GUID_ROS) == 0x4, "NDIS_NSI_COMPARTMENT_GUID_ROS size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_GUID_ROS, CompartmentId) == 0x000, "NDIS_NSI_COMPARTMENT_GUID_ROS.CompartmentId offset mismatch");

/**
 * The NSI_NDIS_COMPARTMENT_GUID_PARAMETER_ID values are byte offsets for NsiNdisObjectCompartmentGuid (key: GUID, the
 * compartment GUID). NsiNdisCompartmentGuidType2Id reads the compartment ID from the read-only static block; ConvertCompartmentGuidToId uses it.
 *
 * ndis.sys registers only a GetParameter handler (ndisNsiGetCompartmentIdForGuid); there is no GetAll or enumeration.
 * The request must use a 16-byte key, NsiParameterTypeReadOnlyStatic, offset 0, a length of exactly 4 and NsiGetExact;
 * anything else fails with STATUS_INVALID_PARAMETER. An unknown GUID fails with STATUS_OBJECT_NAME_NOT_FOUND.
 */
typedef enum _NSI_NDIS_COMPARTMENT_GUID_PARAMETER_ID
{
    NsiNdisCompartmentGuidType2Id = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_GUID_ROS, CompartmentId) // NET_IF_COMPARTMENT_ID CompartmentId (4 bytes).
} NSI_NDIS_COMPARTMENT_GUID_PARAMETER_ID;

/**
 * The NDIS_NSI_COMPARTMENT_RW structure is the read/write parameter block of an NDIS network compartment
 * (NPI_MS_NDIS_MODULEID, NdisNsiObjectCompartment). Callers fill the header, CompartmentGuid, CompartmentName and Flags to
 * create a compartment; ndis.sys creates the compartment's network and software loopback interface, fills the loopback and
 * network fields, keeps a copy in the compartment block and returns that copy from enumeration.
 * \remarks Setting compartment parameters requires a 0x668-byte input.
 * Persisted records with Revision < 3 or Size < 0x664 are upgraded during compartment initialization.
 */
typedef struct _NDIS_NSI_COMPARTMENT_RW
{
    NDIS_OBJECT_HEADER Header;                          // Type = NDIS_OBJECT_TYPE_NSI_COMPARTMENT_RW_STRUCT, Revision = NDIS_NSI_COMPARTMENT_RW_REVISION_3, Size = sizeof(NDIS_NSI_COMPARTMENT_RW).
    ULONG Reserved;                                     // alignment padding; nothing reads or writes it
    NET_LUID LoopbackInterfaceLuid;                     // [out] LUID of the compartment's software loopback interface (IfType IF_TYPE_SOFTWARE_LOOPBACK).
    NET_IF_NETWORK_GUID NetworkGuid;                    // [out] GUID of the network ndis.sys creates for the compartment; the loopback interface joins it.
    GUID LoopbackInterfaceGuid;                         // [out] Interface GUID generated for the loopback interface.
    IF_COUNTED_STRING LoopbackInterfaceAlias;           // [out] Loopback friendly name (ifAlias), suffixed with the compartment ID.
    IF_COUNTED_STRING LoopbackInterfaceDescription;     // [out] Loopback description (ifDescr), suffixed with the compartment ID.
    GUID CompartmentGuid;                               // [in] Identifies the compartment; ConvertCompartmentGuidToId looks it up.
    IF_COUNTED_STRING CompartmentName;                  // [in] Length is in bytes; the default compartment is named "Default Compartment".
    LOGICAL SystemCompartment;                          // [out] 1 for ndis.sys compartments (the default compartment and migrated persisted records), 0 for iphlpapi compartments // enumeration only; ndis.sys never tests it.
    union
    {
        ULONG Flags;                                    // [in] NDIS_COMPARTMENT_FLAGS (Revision >= 2).
        struct
        {
            ULONG NonPersistent : 1;
            ULONG NotEnumerable : 1;
            ULONG OwnNamespace : 1;
            ULONG ReservedFlags : 29;
        } FlagsBits;
    } DUMMYUNIONNAME;
    GUID NamespaceGuid;                                 // [in] Namespace the compartment belongs to; replaced with CompartmentGuid when NdisCompartmentFlagOwnNamespace is set, otherwise inherited from the default compartment.
} NDIS_NSI_COMPARTMENT_RW, *PNDIS_NSI_COMPARTMENT_RW;

static_assert(sizeof(NDIS_NSI_COMPARTMENT_RW) == 0x668, "NDIS_NSI_COMPARTMENT_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceLuid) == 0x008, "NDIS_NSI_COMPARTMENT_RW loopback LUID offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, NetworkGuid) == 0x010, "NDIS_NSI_COMPARTMENT_RW network GUID offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceGuid) == 0x020, "NDIS_NSI_COMPARTMENT_RW loopback GUID offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceAlias) == 0x030, "NDIS_NSI_COMPARTMENT_RW loopback alias offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceDescription) == 0x234, "NDIS_NSI_COMPARTMENT_RW loopback description offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, CompartmentGuid) == 0x438, "NDIS_NSI_COMPARTMENT_RW compartment GUID offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, CompartmentName) == 0x448, "NDIS_NSI_COMPARTMENT_RW name offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, SystemCompartment) == 0x64C, "NDIS_NSI_COMPARTMENT_RW system compartment offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, Flags) == 0x650, "NDIS_NSI_COMPARTMENT_RW flags offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, NamespaceGuid) == 0x654, "NDIS_NSI_COMPARTMENT_RW namespace GUID offset mismatch");
static_assert(NDIS_SIZEOF_NSI_COMPARTMENT_RW_REVISION_1 == 0x448, "NDIS_NSI_COMPARTMENT_RW revision 1 size mismatch");
static_assert(NDIS_SIZEOF_NSI_COMPARTMENT_RW_REVISION_3 == 0x664, "NDIS_NSI_COMPARTMENT_RW revision 3 size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, Flags) == 0x650, "NDIS_NSI_COMPARTMENT_RW.Flags offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, FlagsBits) == 0x650, "NDIS_NSI_COMPARTMENT_RW.FlagsBits offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, Header) == 0x000, "NDIS_NSI_COMPARTMENT_RW.Header offset mismatch");

/**
 * The NSI_NDIS_COMPARTMENT_PARAMETER_ID values are byte offsets into NDIS_NSI_COMPARTMENT_RW (NsiNdisObjectCompartment,
 * read/write block; key: MIB_NDIS_COMPARTMENT_KEY_ROW).
 *
 * ndis.sys (ndisNsiGetCompartmentInfo) accepts only these offsets; any other offset fails with STATUS_INVALID_PARAMETER,
 * and any block other than read/write fails with STATUS_INVALID_DEVICE_REQUEST. Each field is copied whole, so the
 * parameter length must be at least the field size; a longer length continues into the following fields. Reserved
 * (0x004) and SystemCompartment (0x64C) are not addressable and are skipped when a read continues past them.
 *
 * NsiGetExact looks up the key's compartment ID (STATUS_OBJECT_NAME_NOT_FOUND if absent). NsiGetFirst/NsiGetNext walk
 * the compartments in ID order, write the found ID back into the key and end with STATUS_NO_MORE_ENTRIES. A compartment
 * whose NamespaceGuid differs from the caller's is visible only when the caller is in NET_IF_COMPARTMENT_ID_PRIMARY and
 * the compartment is not NotEnumerable. The caller's compartment is the thread's, else its session's, else NET_IF_COMPARTMENT_ID_PRIMARY.
 */
typedef enum _NSI_NDIS_COMPARTMENT_PARAMETER_ID
{
    NsiNdisCompartmentType0Header = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, Header), // NDIS_OBJECT_HEADER Header (4 bytes).
    NsiNdisCompartmentType0LoopbackInterfaceLuid = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceLuid), // NET_LUID LoopbackInterfaceLuid (8 bytes).
    NsiNdisCompartmentType0NetworkGuid = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, NetworkGuid), // NET_IF_NETWORK_GUID NetworkGuid (16 bytes).
    NsiNdisCompartmentType0LoopbackInterfaceGuid = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceGuid), // GUID LoopbackInterfaceGuid (16 bytes).
    NsiNdisCompartmentType0LoopbackInterfaceAlias = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceAlias), // IF_COUNTED_STRING LoopbackInterfaceAlias (0x204 bytes).
    NsiNdisCompartmentType0LoopbackInterfaceDescription = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, LoopbackInterfaceDescription), // IF_COUNTED_STRING LoopbackInterfaceDescription (0x204 bytes).
    NsiNdisCompartmentType0CompartmentGuid = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, CompartmentGuid), // GUID CompartmentGuid (16 bytes).
    NsiNdisCompartmentType0CompartmentName = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, CompartmentName), // IF_COUNTED_STRING CompartmentName (0x204 bytes); a continued read skips SystemCompartment.
    NsiNdisCompartmentType0Flags = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, Flags), // ULONG Flags (4 bytes).
    NsiNdisCompartmentType0NamespaceGuid = FIELD_OFFSET(NDIS_NSI_COMPARTMENT_RW, NamespaceGuid) // GUID NamespaceGuid (16 bytes); last field.
} NSI_NDIS_COMPARTMENT_PARAMETER_ID;

/**
 * Read/write parameter block for NsiNdisObjectCurrentThreadCompartment.
 */
typedef struct _NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW
{
    NET_IF_COMPARTMENT_ID CompartmentId;
    NET_IF_COMPARTMENT_SCOPE CompartmentScope;
} NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW, *PNDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW;

static_assert(sizeof(NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW) == 0x8, "NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW, CompartmentId) == 0x000, "NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW.CompartmentId offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW, CompartmentScope) == 0x004, "NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW.CompartmentScope offset mismatch");

/**
 * The NSI_NDIS_CURRENT_THREAD_COMPARTMENT_PARAMETER_ID values are byte offsets for NsiNdisObjectCurrentThreadCompartment
 * (no key; 8-byte read/write block: NET_IF_COMPARTMENT_ID CompartmentId, NET_IF_COMPARTMENT_SCOPE CompartmentScope).
 * NsiNdisCurrentThreadCompartmentType0Id is used by GetCurrentThreadCompartmentId and
 * NsiNdisCurrentThreadCompartmentType0Scope by GetCurrentThreadCompartmentScope.
 *
 * ndis.sys registers GetAll, SetParameter and SetAll handlers, read/write block only:
 * - GetAll (ndisNsiGetAllThreadInformation): returns the thread's compartment and scope. When the thread has no
 *   compartment, CompartmentId is the session's compartment (from the impersonation token's session, else the thread's),
 *   else NET_IF_COMPARTMENT_ID_PRIMARY, and CompartmentScope is 0.
 * - SetParameter (ndisNsiSetThreadInformation): NsiActive only (STATUS_NOT_IMPLEMENTED otherwise), NsiSetDefault and a
 *   non-NULL parameter; offset 0 calls NdisSetThreadObjectCompartmentId and offset 4 NdisSetThreadObjectCompartmentScope.
 *   Any other offset fails with STATUS_INVALID_PARAMETER.
 */
typedef enum _NSI_NDIS_CURRENT_THREAD_COMPARTMENT_PARAMETER_ID
{
    NsiNdisCurrentThreadCompartmentType0Id = FIELD_OFFSET(NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW, CompartmentId), // NET_IF_COMPARTMENT_ID CompartmentId (4 bytes).
    NsiNdisCurrentThreadCompartmentType0Scope = FIELD_OFFSET(NDIS_NSI_CURRENT_THREAD_COMPARTMENT_RW, CompartmentScope) // NET_IF_COMPARTMENT_SCOPE CompartmentScope (4 bytes).
} NSI_NDIS_CURRENT_THREAD_COMPARTMENT_PARAMETER_ID;

/**
 * Read-only static result for NsiNdisObjectInterfaceIndex.
 */
typedef struct _NDIS_NSI_INTERFACE_INDEX_ROS
{
    NET_LUID InterfaceLuid;
} NDIS_NSI_INTERFACE_INDEX_ROS, *PNDIS_NSI_INTERFACE_INDEX_ROS;

static_assert(sizeof(NDIS_NSI_INTERFACE_INDEX_ROS) == 0x8, "NDIS_NSI_INTERFACE_INDEX_ROS size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INDEX_ROS, InterfaceLuid) == 0x000, "NDIS_NSI_INTERFACE_INDEX_ROS.InterfaceLuid offset mismatch");

/**
 * The NSI_NDIS_INTERFACE_INDEX_PARAMETER_ID values are byte offsets for NsiNdisObjectInterfaceIndex (key: NET_IFINDEX).
 * NsiNdisInterfaceIndexToLuid reads the interface's NET_LUID from the read-only static block (ConvertInterfaceIndexToLuid).
 *
 * ndis.sys registers only a GetParameter handler (ndisNsiGetIfNameForIfIndex); there is no GetAll or enumeration.
 * The request must use a 4-byte key, NsiParameterTypeReadOnlyStatic, offset 0, a length of exactly 8 and NsiGetExact;
 * anything else fails with STATUS_INVALID_PARAMETER. An unknown index fails with STATUS_OBJECT_NAME_NOT_FOUND.
 */
typedef enum _NSI_NDIS_INTERFACE_INDEX_PARAMETER_ID
{
    NsiNdisInterfaceIndexToLuid = FIELD_OFFSET(NDIS_NSI_INTERFACE_INDEX_ROS, InterfaceLuid) // NET_LUID InterfaceLuid (8 bytes).
} NSI_NDIS_INTERFACE_INDEX_PARAMETER_ID;

//
// The NSI_NDIS_INTERFACE_{RW,DYNAMIC,STATIC,ENUM_DYNAMIC,ENUM_STATIC}_PARAMETER_ID values below are the byte offsets that
// the ndis.sys interface handlers accept for NsiGetParameter on NsiNdisObjectInterface (and NsiNdisObjectInterfaceRaw) and
// NsiNdisObjectInterfaceWithoutStatistics (and NsiNdisObjectInterfaceWithoutStatisticsRaw). Any other offset fails with
// STATUS_INVALID_PARAMETER. Each field is copied whole, so the parameter length must be at least the field size; a longer
// length continues into the following fields until the last one. Fields marked "provider OID" are queried from the
// interface provider when ndis.sys is not the provider (or always, where noted) and are zeroed if that query fails.
//

/**
 * The NDIS_NSI_INTERFACE_PURPOSE values describe why an interface exists (NDIS_NSI_INTERFACE_INFORMATION_RW.ifPurpose).
 */
typedef enum _NDIS_NSI_INTERFACE_PURPOSE
{
    NDIS_NSI_INTERFACE_PURPOSE_DEFAULT = 0,                     // Default interface purpose.
    NDIS_NSI_INTERFACE_PURPOSE_INTERNAL_VSWITCH_NIC = 1,        // Host vNIC of a Hyper-V virtual switch.
    NDIS_NSI_INTERFACE_PURPOSE_SECONDARY_OR_ONDEMAND = 2,       // Secondary or on-demand interface.
    NDIS_NSI_INTERFACE_PURPOSE_IN_DISCONNECTED_STANDBY = 3,     // Interface in disconnected standby.
    NDIS_NSI_INTERFACE_PURPOSE_IN_FAILOVER = 4,                 // Interface in failover.
    NDIS_NSI_INTERFACE_PURPOSE_MAX = 5                          // Upper bound of the interface purpose values.
} NDIS_NSI_INTERFACE_PURPOSE;

/**
 * The NDIS_NSI_INTERFACE_INFORMATION_RW structure is the read/write parameter block of an NDIS interface
 * (NPI_MS_NDIS_MODULEID, NsiNdisObjectInterface; key: NET_LUID).
 */
typedef struct _NDIS_NSI_INTERFACE_INFORMATION_RW
{
    NET_IF_NETWORK_GUID NetworkGuid;        // Network the interface is connected to.
    NET_IF_ADMIN_STATUS ifAdminStatus;      // Administrative status of the interface (MIB_IF_ROW2.InterfaceAdminStatus).
    IF_COUNTED_STRING ifAlias;              // Friendly name; Length is in bytes.
    IF_PHYSICAL_ADDRESS ifPhysAddress;      // Current physical address (read-only; ndis.sys rejects a set that changes it).
    IF_COUNTED_STRING ifL2NetworkInfo;      // Layer-2 network description.
    NDIS_NSI_INTERFACE_PURPOSE ifPurpose;   // Purpose of the interface.
} NDIS_NSI_INTERFACE_INFORMATION_RW, *PNDIS_NSI_INTERFACE_INFORMATION_RW;

static_assert(sizeof(NDIS_NSI_INTERFACE_INFORMATION_RW) == 0x444, "NDIS_NSI_INTERFACE_INFORMATION_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifPhysAddress) == 0x218, "NDIS_NSI_INTERFACE_INFORMATION_RW.ifPhysAddress offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifL2NetworkInfo) == 0x23A, "NDIS_NSI_INTERFACE_INFORMATION_RW.ifL2NetworkInfo offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifPurpose) == 0x440, "NDIS_NSI_INTERFACE_INFORMATION_RW.ifPurpose offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, NetworkGuid) == 0x000, "NDIS_NSI_INTERFACE_INFORMATION_RW.NetworkGuid offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifAdminStatus) == 0x010, "NDIS_NSI_INTERFACE_INFORMATION_RW.ifAdminStatus offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifAlias) == 0x014, "NDIS_NSI_INTERFACE_INFORMATION_RW.ifAlias offset mismatch");

/**
 * The NSI_NDIS_INTERFACE_RW_PARAMETER_ID values are byte offsets into NDIS_NSI_INTERFACE_INFORMATION_RW
 * (NsiNdisObjectInterface, read/write block; ndisNsiGetInterfaceRwInformation). NsiNdisIfType0Alias is ifAlias (ConvertInterfaceLuidToAlias).
 */
typedef enum _NSI_NDIS_INTERFACE_RW_PARAMETER_ID
{
    NsiNdisIfType0NetworkGuid = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, NetworkGuid), // NET_IF_NETWORK_GUID NetworkGuid (16 bytes).
    NsiNdisIfType0AdminStatus = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifAdminStatus), // NET_IF_ADMIN_STATUS ifAdminStatus (4 bytes); always provider OID_GEN_ADMIN_STATUS.
    NsiNdisIfType0Alias = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifAlias), // IF_COUNTED_STRING ifAlias (0x204 bytes); provider OID_GEN_ALIAS. Filter interfaces get a generated "<miniport>-<filter>-<suffix>" alias.
    NsiNdisIfType0PhysAddress = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifPhysAddress), // IF_PHYSICAL_ADDRESS ifPhysAddress (0x22 bytes); provider OID_802_3_CURRENT_ADDRESS.
    NsiNdisIfType0L2NetworkInfo = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifL2NetworkInfo), // IF_COUNTED_STRING ifL2NetworkInfo (0x204 bytes); zeroed when not set.
    NsiNdisIfType0Purpose = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_RW, ifPurpose) // NDIS_NSI_INTERFACE_PURPOSE ifPurpose (4 bytes); last field.
} NSI_NDIS_INTERFACE_RW_PARAMETER_ID;

/**
 * The read-only dynamic parameter block of NsiNdisObjectInterface is the public NDIS_INTERFACE_INFORMATION (ifdef.h).
 */
typedef NDIS_INTERFACE_INFORMATION NDIS_NSI_INTERFACE_INFORMATION_ROD, *PNDIS_NSI_INTERFACE_INFORMATION_ROD;

/**
 * The NSI_NDIS_INTERFACE_DYNAMIC_PARAMETER_ID values are byte offsets into NDIS_NSI_INTERFACE_INFORMATION_ROD
 * (NDIS_INTERFACE_INFORMATION; NsiNdisObjectInterface, read-only dynamic block; ndisNsiGetInterfaceRodInformation).
 * Most counters are provider OIDs. Offset 0 with a length of at least 0xD8 (non-filter interfaces) and offset 0x40 with a
 * length of at least 0x90 (NDIS-provided interfaces) are each satisfied by a single bulk provider query.
 */
typedef enum _NSI_NDIS_INTERFACE_DYNAMIC_PARAMETER_ID
{
    NsiNdisIfType1OperStatus = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOperStatus), // NET_IF_OPER_STATUS ifOperStatus (4 bytes); provider OID.
    NsiNdisIfType1OperStatusFlags = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOperStatusFlags), // ULONG ifOperStatusFlags (4 bytes).
    NsiNdisIfType1MediaConnectState = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, MediaConnectState), // NET_IF_MEDIA_CONNECT_STATE MediaConnectState (4 bytes).
    NsiNdisIfType1MediaDuplexState = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, MediaDuplexState), // NET_IF_MEDIA_DUPLEX_STATE MediaDuplexState (4 bytes).
    NsiNdisIfType1Mtu = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifMtu), // ULONG ifMtu (4 bytes); always provider OID.
    NsiNdisIfType1PromiscuousMode = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifPromiscuousMode), // BOOLEAN ifPromiscuousMode (1 byte).
    NsiNdisIfType1DeviceWakeUpEnable = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifDeviceWakeUpEnable), // BOOLEAN ifDeviceWakeUpEnable (1 byte).
    NsiNdisIfType1XmitLinkSpeed = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, XmitLinkSpeed), // ULONG64 XmitLinkSpeed (8 bytes).
    NsiNdisIfType1RcvLinkSpeed = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, RcvLinkSpeed), // ULONG64 RcvLinkSpeed (8 bytes).
    NsiNdisIfType1LastChange = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifLastChange), // ULONG64 ifLastChange (8 bytes); provider OID.
    NsiNdisIfType1CounterDiscontinuityTime = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifCounterDiscontinuityTime), // ULONG64 ifCounterDiscontinuityTime (8 bytes); provider OID.
    NsiNdisIfType1InUnknownProtos = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifInUnknownProtos), // ULONG64 ifInUnknownProtos (8 bytes); provider OID.
    NsiNdisIfType1InDiscards = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifInDiscards), // ULONG64 ifInDiscards (8 bytes); provider OID.
    NsiNdisIfType1InErrors = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifInErrors), // ULONG64 ifInErrors (8 bytes); provider OID.
    NsiNdisIfType1HCInOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInOctets), // ULONG64 ifHCInOctets (8 bytes); provider OID.
    NsiNdisIfType1HCInUcastPkts = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInUcastPkts), // ULONG64 ifHCInUcastPkts (8 bytes); provider OID.
    NsiNdisIfType1HCInMulticastPkts = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInMulticastPkts), // ULONG64 ifHCInMulticastPkts (8 bytes); provider OID.
    NsiNdisIfType1HCInBroadcastPkts = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInBroadcastPkts), // ULONG64 ifHCInBroadcastPkts (8 bytes); provider OID.
    NsiNdisIfType1HCOutOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutOctets), // ULONG64 ifHCOutOctets (8 bytes); provider OID.
    NsiNdisIfType1HCOutUcastPkts = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutUcastPkts), // ULONG64 ifHCOutUcastPkts (8 bytes); provider OID.
    NsiNdisIfType1HCOutMulticastPkts = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutMulticastPkts), // ULONG64 ifHCOutMulticastPkts (8 bytes); provider OID.
    NsiNdisIfType1HCOutBroadcastPkts = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutBroadcastPkts), // ULONG64 ifHCOutBroadcastPkts (8 bytes); provider OID.
    NsiNdisIfType1OutErrors = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOutErrors), // ULONG64 ifOutErrors (8 bytes); provider OID.
    NsiNdisIfType1OutDiscards = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOutDiscards), // ULONG64 ifOutDiscards (8 bytes); provider OID.
    NsiNdisIfType1HCInUcastOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInUcastOctets), // ULONG64 ifHCInUcastOctets (8 bytes); provider OID.
    NsiNdisIfType1HCInMulticastOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInMulticastOctets), // ULONG64 ifHCInMulticastOctets (8 bytes); provider OID.
    NsiNdisIfType1HCInBroadcastOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInBroadcastOctets), // ULONG64 ifHCInBroadcastOctets (8 bytes); provider OID.
    NsiNdisIfType1HCOutUcastOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutUcastOctets), // ULONG64 ifHCOutUcastOctets (8 bytes); provider OID.
    NsiNdisIfType1HCOutMulticastOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutMulticastOctets), // ULONG64 ifHCOutMulticastOctets (8 bytes); provider OID.
    NsiNdisIfType1HCOutBroadcastOctets = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutBroadcastOctets), // ULONG64 ifHCOutBroadcastOctets (8 bytes); provider OID.
    NsiNdisIfType1CompartmentId = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, CompartmentId), // NET_IF_COMPARTMENT_ID CompartmentId (4 bytes).
    NsiNdisIfType1SupportedStatistics = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, SupportedStatistics) // ULONG SupportedStatistics (4 bytes); last field.
} NSI_NDIS_INTERFACE_DYNAMIC_PARAMETER_ID;

static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOperStatus) == 0x000, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifOperStatus offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOperStatusFlags) == 0x004, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifOperStatusFlags offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, MediaConnectState) == 0x008, "NDIS_NSI_INTERFACE_INFORMATION_ROD.MediaConnectState offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, MediaDuplexState) == 0x00C, "NDIS_NSI_INTERFACE_INFORMATION_ROD.MediaDuplexState offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifMtu) == 0x010, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifMtu offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifPromiscuousMode) == 0x014, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifPromiscuousMode offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifDeviceWakeUpEnable) == 0x015, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifDeviceWakeUpEnable offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, XmitLinkSpeed) == 0x018, "NDIS_NSI_INTERFACE_INFORMATION_ROD.XmitLinkSpeed offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, RcvLinkSpeed) == 0x020, "NDIS_NSI_INTERFACE_INFORMATION_ROD.RcvLinkSpeed offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifLastChange) == 0x028, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifLastChange offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifCounterDiscontinuityTime) == 0x030, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifCounterDiscontinuityTime offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifInUnknownProtos) == 0x038, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifInUnknownProtos offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifInDiscards) == 0x040, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifInDiscards offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifInErrors) == 0x048, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifInErrors offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInOctets) == 0x050, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCInOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInUcastPkts) == 0x058, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCInUcastPkts offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInMulticastPkts) == 0x060, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCInMulticastPkts offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInBroadcastPkts) == 0x068, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCInBroadcastPkts offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutOctets) == 0x070, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCOutOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutUcastPkts) == 0x078, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCOutUcastPkts offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutMulticastPkts) == 0x080, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCOutMulticastPkts offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutBroadcastPkts) == 0x088, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCOutBroadcastPkts offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOutErrors) == 0x090, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifOutErrors offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifOutDiscards) == 0x098, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifOutDiscards offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInUcastOctets) == 0x0A0, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCInUcastOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInMulticastOctets) == 0x0A8, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCInMulticastOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCInBroadcastOctets) == 0x0B0, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCInBroadcastOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutUcastOctets) == 0x0B8, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCOutUcastOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutMulticastOctets) == 0x0C0, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCOutMulticastOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, ifHCOutBroadcastOctets) == 0x0C8, "NDIS_NSI_INTERFACE_INFORMATION_ROD.ifHCOutBroadcastOctets offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, CompartmentId) == 0x0D0, "NDIS_NSI_INTERFACE_INFORMATION_ROD.CompartmentId offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROD, SupportedStatistics) == 0x0D4, "NDIS_NSI_INTERFACE_INFORMATION_ROD.SupportedStatistics offset mismatch");

/**
 * The NDIS_NSI_INTERFACE_INFORMATION_ROS structure is the read-only static parameter block of NsiNdisObjectInterface.
 */
typedef struct _NDIS_NSI_INTERFACE_INFORMATION_ROS
{
    NET_IFINDEX ifIndex;                        // Index of the interface (MIB_IF_ROW2.InterfaceIndex).
    IF_COUNTED_STRING ifDescription;            // Description; Length is in bytes.
    NET_IFTYPE ifType;                          // IFTYPE (IF_TYPE_*)
    USHORT Reserved;                            // alignment padding; nothing reads or writes it
    NET_IF_ACCESS_TYPE AccessType;              // Access type of the interface (MIB_IF_ROW2.AccessType).
    NET_IF_DIRECTION_TYPE DirectionType;        // Direction of the interface (MIB_IF_ROW2.TransmitLinkSpeed direction).
    NET_IF_CONNECTION_TYPE ConnectionType;      // Connection type of the interface (MIB_IF_ROW2.ConnectionType).
    GUID InterfaceGuid;                         // GUID of the interface (MIB_IF_ROW2.InterfaceGuid).
    BOOLEAN ifConnectorPresent;                 // Non-zero if a connector is present.
    UCHAR Reserved1;                            // alignment padding; nothing reads or writes it
    IF_PHYSICAL_ADDRESS PermanentPhysAddress;   // Permanent physical address of the interface (MIB_IF_ROW2.PermanentPhysicalAddress).
    union
    {
        ULONG ifFlags;                          // NET_IF_INTERFACE_FLAGS
        struct
        {
            ULONG HardwareInterface : 1;
            ULONG FilterInterface : 1;
            ULONG ReservedFlags1 : 3;
            ULONG NdisWdm : 1;
            ULONG EndPointInterface : 1;
            ULONG ReservedFlags2 : 1;
            ULONG AoAcCapable : 1;
            ULONG ReservedFlags3 : 23;
        } FlagsBits;
    } DUMMYUNIONNAME;
    NDIS_MEDIUM MediaType;                      // NDIS media type of the interface.
    NDIS_PHYSICAL_MEDIUM PhysicalMediumType;    // NDIS physical medium type of the interface.
} NDIS_NSI_INTERFACE_INFORMATION_ROS, *PNDIS_NSI_INTERFACE_INFORMATION_ROS;

static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifIndex) == 0x000, "NDIS_NSI_INTERFACE_INFORMATION_ROS.ifIndex offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifDescription) == 0x004, "NDIS_NSI_INTERFACE_INFORMATION_ROS.ifDescription offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, AccessType) == 0x20C, "NDIS_NSI_INTERFACE_INFORMATION_ROS.AccessType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, DirectionType) == 0x210, "NDIS_NSI_INTERFACE_INFORMATION_ROS.DirectionType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ConnectionType) == 0x214, "NDIS_NSI_INTERFACE_INFORMATION_ROS.ConnectionType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, InterfaceGuid) == 0x218, "NDIS_NSI_INTERFACE_INFORMATION_ROS.InterfaceGuid offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifConnectorPresent) == 0x228, "NDIS_NSI_INTERFACE_INFORMATION_ROS.ifConnectorPresent offset mismatch");
static_assert(sizeof(NDIS_NSI_INTERFACE_INFORMATION_ROS) == 0x258, "NDIS_NSI_INTERFACE_INFORMATION_ROS size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, PermanentPhysAddress) == 0x22A, "NDIS_NSI_INTERFACE_INFORMATION_ROS.PermanentPhysAddress offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifFlags) == 0x24C, "NDIS_NSI_INTERFACE_INFORMATION_ROS.ifFlags offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifType) == 0x208, "NDIS_NSI_INTERFACE_INFORMATION_ROS.ifType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, MediaType) == 0x250, "NDIS_NSI_INTERFACE_INFORMATION_ROS.MediaType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, PhysicalMediumType) == 0x254, "NDIS_NSI_INTERFACE_INFORMATION_ROS.PhysicalMediumType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, FlagsBits) == 0x24C, "NDIS_NSI_INTERFACE_INFORMATION_ROS.FlagsBits offset mismatch");

/**
 * The NDIS_NSI_INTERFACE_ENUM_ROD structure is the read-only dynamic row of NsiNdisObjectInterfaceWithoutStatistics
 * (key: NET_LUID); it omits the statistics that make NsiNdisObjectInterface expensive to enumerate.
 */
typedef struct _NDIS_NSI_INTERFACE_ENUM_ROD
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment of the interface.
    NET_IF_NETWORK_GUID NetworkGuid;        // Network GUID of the interface (MIB_IF_ROW2.NetworkGuid).
    IF_COUNTED_STRING ifAlias;              // Friendly name; Length is in bytes.
    NET_IF_OPER_STATUS ifOperStatus;        // Operational status of the interface (MIB_IF_ROW2.OperStatus).
    union
    {
        ULONG ifOperStatusFlags;            // NET_IF_OPER_STATUS_* reason bits
        struct
        {
            ULONG DownNotAuthenticated : 1;
            ULONG DownNotMediaConnected : 1;
            ULONG DormantPaused : 1;
            ULONG DormantLowPower : 1;
            ULONG ReservedFlags : 28;
        } OperStatusFlagsBits;
    } DUMMYUNIONNAME;
    ULONG ifMtu;                            // MTU of the interface in bytes (MIB_IF_ROW2.Mtu).
    IF_PHYSICAL_ADDRESS ifPhysAddress;      // Physical address of the interface (MIB_IF_ROW2.PhysicalAddress).
    IF_PHYSICAL_ADDRESS PermanentPhysAddress; // Permanent physical address of the interface (MIB_IF_ROW2.PermanentPhysicalAddress).
    NET_IF_ADMIN_STATUS ifAdminStatus;      // Administrative status of the interface (MIB_IF_ROW2.InterfaceAdminStatus).
    ULONG Reserved;                         // alignment padding; nothing reads or writes it
    ULONG64 XmitLinkSpeed;                  // bits per second
    ULONG64 RcvLinkSpeed;                   // bits per second
    BOOLEAN ifPromiscuousMode;              // Non-zero if the interface is in promiscuous mode.
    BOOLEAN ifDeviceWakeUpEnable;           // Non-zero if the device can wake the system.
    BOOLEAN ifHideInterfaceInUi;            // Non-zero to hide the interface in the UI.
    UCHAR Reserved1;                        // alignment padding; nothing reads or writes it
    NET_IF_MEDIA_CONNECT_STATE MediaConnectState; // Media connect state of the interface.
    NET_IF_MEDIA_DUPLEX_STATE MediaDuplexState; // Media duplex state of the interface.
    ULONG Reserved2;                        // alignment padding; nothing reads or writes it
} NDIS_NSI_INTERFACE_ENUM_ROD, *PNDIS_NSI_INTERFACE_ENUM_ROD;

static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, CompartmentId) == 0x000, "NDIS_NSI_INTERFACE_ENUM_ROD.CompartmentId offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, NetworkGuid) == 0x004, "NDIS_NSI_INTERFACE_ENUM_ROD.NetworkGuid offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifAlias) == 0x014, "NDIS_NSI_INTERFACE_ENUM_ROD.ifAlias offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, PermanentPhysAddress) == 0x246, "NDIS_NSI_INTERFACE_ENUM_ROD.PermanentPhysAddress offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, RcvLinkSpeed) == 0x278, "NDIS_NSI_INTERFACE_ENUM_ROD.RcvLinkSpeed offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifPromiscuousMode) == 0x280, "NDIS_NSI_INTERFACE_ENUM_ROD.ifPromiscuousMode offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifDeviceWakeUpEnable) == 0x281, "NDIS_NSI_INTERFACE_ENUM_ROD.ifDeviceWakeUpEnable offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifHideInterfaceInUi) == 0x282, "NDIS_NSI_INTERFACE_ENUM_ROD.ifHideInterfaceInUi offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, MediaDuplexState) == 0x288, "NDIS_NSI_INTERFACE_ENUM_ROD.MediaDuplexState offset mismatch");
static_assert(sizeof(NDIS_NSI_INTERFACE_ENUM_ROD) == 0x290, "NDIS_NSI_INTERFACE_ENUM_ROD size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifOperStatus) == 0x218, "NDIS_NSI_INTERFACE_ENUM_ROD.ifOperStatus offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifPhysAddress) == 0x224, "NDIS_NSI_INTERFACE_ENUM_ROD.ifPhysAddress offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifAdminStatus) == 0x268, "NDIS_NSI_INTERFACE_ENUM_ROD.ifAdminStatus offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, XmitLinkSpeed) == 0x270, "NDIS_NSI_INTERFACE_ENUM_ROD.XmitLinkSpeed offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, MediaConnectState) == 0x284, "NDIS_NSI_INTERFACE_ENUM_ROD.MediaConnectState offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, OperStatusFlagsBits) == FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifOperStatusFlags), "NDIS_NSI_INTERFACE_ENUM_ROD.OperStatusFlagsBits offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifOperStatusFlags) == 0x21C, "NDIS_NSI_INTERFACE_ENUM_ROD.ifOperStatusFlags offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifMtu) == 0x220, "NDIS_NSI_INTERFACE_ENUM_ROD.ifMtu offset mismatch");

/**
 * The NSI_NDIS_INTERFACE_STATIC_PARAMETER_ID values are byte offsets into NDIS_NSI_INTERFACE_INFORMATION_ROS
 * (NsiNdisObjectInterface, read-only static block). IP Helper's ConvertInterfaceLuidToIndex/ToGuid and the description
 * lookup use the first three. ndis.sys handler: ndisNsiGetInterfaceRosInformation.
 */
typedef enum _NSI_NDIS_INTERFACE_STATIC_PARAMETER_ID
{
    NsiNdisInterfaceLuidToIndex = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifIndex), // NET_IFINDEX ifIndex (4 bytes).
    NsiNdisInterfaceLuidToDescription = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifDescription), // IF_COUNTED_STRING ifDescription (0x204 bytes).
    // 0x005-0x207 are within ifDescription.
    NsiNdisInterfaceLuidToType = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifType), // NET_IFTYPE ifType (2 bytes).
    // 0x20A-0x20B are alignment padding.
    NsiNdisInterfaceLuidToAccessType = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, AccessType), // NET_IF_ACCESS_TYPE AccessType (4 bytes).
    NsiNdisInterfaceLuidToDirectionType = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, DirectionType), // NET_IF_DIRECTION_TYPE DirectionType (4 bytes).
    NsiNdisInterfaceLuidToConnectionType = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ConnectionType), // NET_IF_CONNECTION_TYPE ConnectionType (4 bytes).
    NsiNdisInterfaceLuidToGuid = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, InterfaceGuid), // GUID InterfaceGuid (16 bytes).
    NsiNdisInterfaceLuidToConnectorPresent = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifConnectorPresent), // BOOLEAN ifConnectorPresent (1 byte).
    // 0x229 is alignment padding.
    NsiNdisInterfaceLuidToPermanentPhysAddress = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, PermanentPhysAddress), // IF_PHYSICAL_ADDRESS PermanentPhysAddress (0x22 bytes); for non-NDIS providers it is queried from the provider (OID_802_3_PERMANENT_ADDRESS).
    NsiNdisInterfaceLuidToFlags = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, ifFlags), // ULONG ifFlags (4 bytes).
    NsiNdisInterfaceLuidToMediaType = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, MediaType), // NDIS_MEDIUM MediaType (4 bytes).
    NsiNdisInterfaceLuidToPhysicalMediumType = FIELD_OFFSET(NDIS_NSI_INTERFACE_INFORMATION_ROS, PhysicalMediumType) // NDIS_PHYSICAL_MEDIUM PhysicalMediumType (4 bytes); last field, the walk stops here.
} NSI_NDIS_INTERFACE_STATIC_PARAMETER_ID;

/**
 * The NSI_NDIS_INTERFACE_ENUM_DYNAMIC_PARAMETER_ID values are byte offsets into NDIS_NSI_INTERFACE_ENUM_ROD
 * (NsiNdisObjectInterfaceWithoutStatistics, read-only dynamic block; ndisNsiGetInterfaceRodEnumObject).
 */
typedef enum _NSI_NDIS_INTERFACE_ENUM_DYNAMIC_PARAMETER_ID
{
    NsiNdisIfEnumRodCompartmentId = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, CompartmentId), // NET_IF_COMPARTMENT_ID CompartmentId (4 bytes).
    NsiNdisIfEnumRodNetworkGuid = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, NetworkGuid), // NET_IF_NETWORK_GUID NetworkGuid (16 bytes).
    NsiNdisIfEnumRodAlias = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifAlias), // IF_COUNTED_STRING ifAlias (0x204 bytes); provider OID_GEN_ALIAS.
    // 0x015-0x217 are within ifAlias.
    NsiNdisIfEnumRodOperStatus = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifOperStatus), // NET_IF_OPER_STATUS ifOperStatus (4 bytes); always provider OID.
    NsiNdisIfEnumRodOperStatusFlags = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifOperStatusFlags), // ULONG ifOperStatusFlags (4 bytes).
    NsiNdisIfEnumRodMtu = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifMtu), // ULONG ifMtu (4 bytes); always provider OID.
    NsiNdisIfEnumRodPhysAddress = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifPhysAddress), // IF_PHYSICAL_ADDRESS ifPhysAddress (0x22 bytes); provider OID_802_3_CURRENT_ADDRESS.
    NsiNdisIfEnumRodPermanentPhysAddress = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, PermanentPhysAddress), // IF_PHYSICAL_ADDRESS PermanentPhysAddress (0x22 bytes); provider OID_802_3_PERMANENT_ADDRESS.
    NsiNdisIfEnumRodAdminStatus = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifAdminStatus), // NET_IF_ADMIN_STATUS ifAdminStatus (4 bytes); always provider OID_GEN_ADMIN_STATUS.
    // 0x26C-0x26F are alignment padding.
    NsiNdisIfEnumRodXmitLinkSpeed = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, XmitLinkSpeed), // ULONG64 XmitLinkSpeed (8 bytes).
    NsiNdisIfEnumRodRcvLinkSpeed = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, RcvLinkSpeed), // ULONG64 RcvLinkSpeed (8 bytes).
    NsiNdisIfEnumRodPromiscuousMode = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifPromiscuousMode), // BOOLEAN ifPromiscuousMode (1 byte).
    NsiNdisIfEnumRodDeviceWakeUpEnable = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifDeviceWakeUpEnable), // BOOLEAN ifDeviceWakeUpEnable (1 byte).
    NsiNdisIfEnumRodHideInterfaceInUi = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, ifHideInterfaceInUi), // BOOLEAN ifHideInterfaceInUi (1 byte).
    // 0x283 is alignment padding.
    NsiNdisIfEnumRodMediaConnectState = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, MediaConnectState), // NET_IF_MEDIA_CONNECT_STATE MediaConnectState (4 bytes).
    NsiNdisIfEnumRodMediaDuplexState = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROD, MediaDuplexState) // NET_IF_MEDIA_DUPLEX_STATE MediaDuplexState (4 bytes); last field.
} NSI_NDIS_INTERFACE_ENUM_DYNAMIC_PARAMETER_ID;

/**
 * The NDIS_NSI_INTERFACE_ENUM_ROS structure is the read-only static row of NsiNdisObjectInterfaceWithoutStatistics.
 */
typedef struct _NDIS_NSI_INTERFACE_ENUM_ROS
{
    NET_IFINDEX ifIndex;                    // Index of the interface (MIB_IF_ROW2.InterfaceIndex).
    IF_COUNTED_STRING ifDescription;        // Description; Length is in bytes.
    NET_IFTYPE ifType;                      // IFTYPE (IF_TYPE_*)
    USHORT Reserved;                        // alignment padding; nothing reads or writes it
    NET_IF_ACCESS_TYPE AccessType;          // Access type of the interface (MIB_IF_ROW2.AccessType).
    NET_IF_DIRECTION_TYPE DirectionType;    // Direction of the interface.
    NET_IF_CONNECTION_TYPE ConnectionType;  // Connection type of the interface (MIB_IF_ROW2.ConnectionType).
    GUID InterfaceGuid;                     // GUID of the interface (MIB_IF_ROW2.InterfaceGuid).
    BOOLEAN ifConnectorPresent;             // Non-zero if a connector is present.
    UCHAR Reserved1[3];                     // alignment padding; nothing reads or writes it
    union
    {
        ULONG ifFlags;                      // NET_IF_INTERFACE_FLAGS
        struct
        {
            ULONG HardwareInterface : 1;
            ULONG FilterInterface : 1;
            ULONG ReservedFlags1 : 3;
            ULONG NdisWdm : 1;
            ULONG EndPointInterface : 1;
            ULONG ReservedFlags2 : 1;
            ULONG AoAcCapable : 1;
            ULONG ReservedFlags3 : 23;
        } FlagsBits;
    } DUMMYUNIONNAME;
    NDIS_MEDIUM MediaType;                  // NDIS media type of the interface.
    NDIS_PHYSICAL_MEDIUM PhysicalMediumType; // NDIS physical medium type of the interface.
} NDIS_NSI_INTERFACE_ENUM_ROS, *PNDIS_NSI_INTERFACE_ENUM_ROS;

static_assert(sizeof(NDIS_NSI_INTERFACE_ENUM_ROS) == 0x238, "NDIS_NSI_INTERFACE_ENUM_ROS size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifIndex) == 0x000, "NDIS_NSI_INTERFACE_ENUM_ROS.ifIndex offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifDescription) == 0x004, "NDIS_NSI_INTERFACE_ENUM_ROS.ifDescription offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, AccessType) == 0x20C, "NDIS_NSI_INTERFACE_ENUM_ROS.AccessType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, DirectionType) == 0x210, "NDIS_NSI_INTERFACE_ENUM_ROS.DirectionType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ConnectionType) == 0x214, "NDIS_NSI_INTERFACE_ENUM_ROS.ConnectionType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifConnectorPresent) == 0x228, "NDIS_NSI_INTERFACE_ENUM_ROS.ifConnectorPresent offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifType) == 0x208, "NDIS_NSI_INTERFACE_ENUM_ROS.ifType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, InterfaceGuid) == 0x218, "NDIS_NSI_INTERFACE_ENUM_ROS.InterfaceGuid offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifFlags) == 0x22C, "NDIS_NSI_INTERFACE_ENUM_ROS.ifFlags offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, MediaType) == 0x230, "NDIS_NSI_INTERFACE_ENUM_ROS.MediaType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, PhysicalMediumType) == 0x234, "NDIS_NSI_INTERFACE_ENUM_ROS.PhysicalMediumType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, FlagsBits) == 0x22C, "NDIS_NSI_INTERFACE_ENUM_ROS.FlagsBits offset mismatch");

/**
 * The NSI_NDIS_INTERFACE_ENUM_STATIC_PARAMETER_ID values are byte offsets into NDIS_NSI_INTERFACE_ENUM_ROS
 * (NsiNdisObjectInterfaceWithoutStatistics, read-only static block; ndisNsiGetInterfaceRosEnumObject).
 */
typedef enum _NSI_NDIS_INTERFACE_ENUM_STATIC_PARAMETER_ID
{
    NsiNdisIfEnumRosIndex = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifIndex), // NET_IFINDEX ifIndex (4 bytes).
    NsiNdisIfEnumRosDescription = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifDescription), // IF_COUNTED_STRING ifDescription (0x204 bytes).
    NsiNdisIfEnumRosType = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifType), // NET_IFTYPE ifType (2 bytes).
    NsiNdisIfEnumRosAccessType = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, AccessType), // NET_IF_ACCESS_TYPE AccessType (4 bytes).
    NsiNdisIfEnumRosDirectionType = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, DirectionType), // NET_IF_DIRECTION_TYPE DirectionType (4 bytes).
    NsiNdisIfEnumRosConnectionType = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ConnectionType), // NET_IF_CONNECTION_TYPE ConnectionType (4 bytes).
    NsiNdisIfEnumRosGuid = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, InterfaceGuid), // GUID InterfaceGuid (16 bytes).
    NsiNdisIfEnumRosConnectorPresent = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifConnectorPresent), // BOOLEAN ifConnectorPresent (1 byte).
    NsiNdisIfEnumRosFlags = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, ifFlags), // ULONG ifFlags (4 bytes).
    NsiNdisIfEnumRosMediaType = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, MediaType), // NDIS_MEDIUM MediaType (4 bytes).
    NsiNdisIfEnumRosPhysicalMediumType = FIELD_OFFSET(NDIS_NSI_INTERFACE_ENUM_ROS, PhysicalMediumType) // NDIS_PHYSICAL_MEDIUM PhysicalMediumType (4 bytes); last field.
} NSI_NDIS_INTERFACE_ENUM_STATIC_PARAMETER_ID;

/**
 * The NDIS_NSI_JOB_COMPARTMENT_RW structure is the read/write parameter block of NsiNdisObjectJobCompartment.
 */
typedef struct _NDIS_NSI_JOB_COMPARTMENT_RW
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // NdisGetJobObjectCompartmentId.
} NDIS_NSI_JOB_COMPARTMENT_RW, *PNDIS_NSI_JOB_COMPARTMENT_RW;

static_assert(sizeof(NDIS_NSI_JOB_COMPARTMENT_RW) == 0x04, "NDIS_NSI_JOB_COMPARTMENT_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_JOB_COMPARTMENT_RW, CompartmentId) == 0x000, "NDIS_NSI_JOB_COMPARTMENT_RW.CompartmentId offset mismatch");

/**
 * The NSI_NDIS_JOB_COMPARTMENT_PARAMETER_ID values are byte offsets into NDIS_NSI_JOB_COMPARTMENT_RW
 * (NsiNdisObjectJobCompartment; key: NDIS_NSI_JOB_COMPARTMENT_KEY). NsiNdisJobCompartmentType0Id is the compartment ID
 * assigned to a job object.
 *
 * ndis.sys registers only GetAll and SetAll handlers for this object (no enumeration), and only the read/write block. Both
 * reference the job handle from the caller's handle table with JOB_OBJECT_QUERY access (UserMode):
 * - GetAll (ndisNsiGetAllJobInformation): NdisGetJobObjectCompartmentId.
 * - SetAll (ndisNsiSetAllJobInformation): NdisSetJobObjectCompartmentId. Requires NsiActive, NsiSetDefault and a
 *   read/write block.
 */
typedef enum _NSI_NDIS_JOB_COMPARTMENT_PARAMETER_ID
{
    NsiNdisJobCompartmentType0Id = FIELD_OFFSET(NDIS_NSI_JOB_COMPARTMENT_RW, CompartmentId) // NET_IF_COMPARTMENT_ID CompartmentId (4 bytes).
} NSI_NDIS_JOB_COMPARTMENT_PARAMETER_ID;

/**
 * The NDIS_NSI_SESSION_COMPARTMENT_RW structure is the read/write parameter block of NsiNdisObjectSessionCompartment.
 */
typedef struct _NDIS_NSI_SESSION_COMPARTMENT_RW
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // NdisGetSessionCompartmentId.
} NDIS_NSI_SESSION_COMPARTMENT_RW, *PNDIS_NSI_SESSION_COMPARTMENT_RW;

static_assert(sizeof(NDIS_NSI_SESSION_COMPARTMENT_RW) == 0x04, "NDIS_NSI_SESSION_COMPARTMENT_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_SESSION_COMPARTMENT_RW, CompartmentId) == 0x000, "NDIS_NSI_SESSION_COMPARTMENT_RW.CompartmentId offset mismatch");

/**
 * The NSI_NDIS_SESSION_COMPARTMENT_PARAMETER_ID values are byte offsets into NDIS_NSI_SESSION_COMPARTMENT_RW
 * (NsiNdisObjectSessionCompartment; key: NDIS_NSI_SESSION_COMPARTMENT_KEY). NsiNdisSessionCompartmentType0Id is the
 * compartment ID assigned to a session.
 *
 * ndis.sys registers only GetAll, SetAll and EnumerateObjectsAll handlers for this object, and only the read/write block:
 * - GetAll (ndisNsiGetAllSessionInformation): NdisGetSessionCompartmentId.
 * - SetAll (ndisNsiSetAllSessionInformation): NdisSetSessionCompartmentId. Requires NsiActive and NsiSetDefault; a NULL
 *   read/write block sets compartment 0 (clears the assignment).
 * - EnumerateObjectsAll (ndisNsiEnumerateAllSessionInformation): one row per session that has an assigned compartment.
 */
typedef enum _NSI_NDIS_SESSION_COMPARTMENT_PARAMETER_ID
{
    NsiNdisSessionCompartmentType0Id = FIELD_OFFSET(NDIS_NSI_SESSION_COMPARTMENT_RW, CompartmentId) // NET_IF_COMPARTMENT_ID CompartmentId (4 bytes).
} NSI_NDIS_SESSION_COMPARTMENT_PARAMETER_ID;

//
// NSI Structures
//

/**
 * The NSI_SET_TCP_ENTRY structure is the key of a TCP connection (NPI_MS_TCP_MODULEID, NsiTcpObjectConnection): the local
 * and remote endpoints as SOCKADDR_IN/SOCKADDR_IN6 values (56 bytes). SetTcpEntry passes it with MIB_TCP_STATE_DELETE_TCB
 * to reset a connection; System Informer uses it to close connections from the network tab.
 * \remarks Layout matches NSI_TCP_KEY_ROW.
 */
typedef struct _NSI_SET_TCP_ENTRY
{
    union
    {
        union
        {
            SOCKADDR_INET LocalSockaddr;
            SOCKADDR_IN LocalTcpEntryIpV4;
            SOCKADDR_IN6 LocalTcpEntryIpV6;
        } DUMMYUNIONNAME;
        struct
        {
            ADDRESS_FAMILY LocalFamily;
            USHORT LocalPort;
            union
            {
                IN_ADDR LocalAddressIPv4;
                IPAddr LocalAddressIPv4Value;
            } DUMMYUNIONNAME3;
            union
            {
                IN6_ADDR LocalAddressIPv6;
                IPv6Addr LocalAddressIPv6Value;
            } DUMMYUNIONNAME5;
            SCOPE_ID LocalScopeID;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    union
    {
        union
        {
            SOCKADDR_INET RemoteSockaddr;
            SOCKADDR_IN RemoteTcpEntryIpV4;
            SOCKADDR_IN6 RemoteTcpEntryIpV6;
        } DUMMYUNIONNAME2;
        struct
        {
            ADDRESS_FAMILY RemoteFamily;
            USHORT RemotePort;
            union
            {
                IN_ADDR RemoteAddressIPv4;
                IPAddr RemoteAddressIPv4Value;
            } DUMMYUNIONNAME4;
            union
            {
                IN6_ADDR RemoteAddressIPv6;
                IPv6Addr RemoteAddressIPv6Value;
            } DUMMYUNIONNAME6;
            SCOPE_ID RemoteScopeID;
        } DUMMYSTRUCTNAME2;
    } DUMMYUNIONNAME2;
} NSI_SET_TCP_ENTRY, *PNSI_SET_TCP_ENTRY;

static_assert(sizeof(NSI_SET_TCP_ENTRY) == 56, "NSI_SET_TCP_ENTRY size mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv6Value) == FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv6), "NSI_SET_TCP_ENTRY.RemoteAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv6Value) == FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv6), "NSI_SET_TCP_ENTRY.LocalAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv6Value) == 0x8, "NSI_SET_TCP_ENTRY.LocalAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv6Value) == 0x24, "NSI_SET_TCP_ENTRY.RemoteAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv4Value) == 32, "NSI_SET_TCP_ENTRY.RemoteAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv4Value) == FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv4), "NSI_SET_TCP_ENTRY.RemoteAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv4Value) == 4, "NSI_SET_TCP_ENTRY.LocalAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv4Value) == FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv4), "NSI_SET_TCP_ENTRY.LocalAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalFamily) == 0, "NSI_SET_TCP_ENTRY.LocalFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalPort) == 2, "NSI_SET_TCP_ENTRY.LocalPort offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv4) == 4, "NSI_SET_TCP_ENTRY.LocalAddressIPv4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalAddressIPv6) == 8, "NSI_SET_TCP_ENTRY.LocalAddressIPv6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalScopeID) == 24, "NSI_SET_TCP_ENTRY.LocalScopeID offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteFamily) == 28, "NSI_SET_TCP_ENTRY.RemoteFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemotePort) == 30, "NSI_SET_TCP_ENTRY.RemotePort offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv4) == 32, "NSI_SET_TCP_ENTRY.RemoteAddressIPv4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteAddressIPv6) == 36, "NSI_SET_TCP_ENTRY.RemoteAddressIPv6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteScopeID) == 52, "NSI_SET_TCP_ENTRY.RemoteScopeID offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalSockaddr) == 0, "NSI_SET_TCP_ENTRY.LocalSockaddr offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalTcpEntryIpV4) == 0, "NSI_SET_TCP_ENTRY.LocalTcpEntryIpV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, LocalTcpEntryIpV6) == 0, "NSI_SET_TCP_ENTRY.LocalTcpEntryIpV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteSockaddr) == 28, "NSI_SET_TCP_ENTRY.RemoteSockaddr offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteTcpEntryIpV4) == 28, "NSI_SET_TCP_ENTRY.RemoteTcpEntryIpV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_SET_TCP_ENTRY, RemoteTcpEntryIpV6) == 28, "NSI_SET_TCP_ENTRY.RemoteTcpEntryIpV6 offset mismatch");

/**
 * Optional tail accepted after NSI_IP_INTERFACE_RW by tcpip!IppCommitSetAllInterfaceParameters when the
 * CLAT_DHCP_Option108 feature is enabled. The handler reads this tail only when the RW buffer is at least 0xF8 bytes;
 * 0xFF leaves the setting unchanged, while 0 or 1 updates the interface's internal bit 0x40.
 */
typedef struct _NSI_IP_INTERFACE_RW_EXTENSION
{
    BOOLEAN DhcpOption108Enabled;                            // Optional SetAll input at overall RW offset 0xF0.
    UCHAR Reserved01[7];
} NSI_IP_INTERFACE_RW_EXTENSION, *PNSI_IP_INTERFACE_RW_EXTENSION;

static_assert(sizeof(NSI_IP_INTERFACE_RW_EXTENSION) == 8, "NSI_IP_INTERFACE_RW_EXTENSION size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_INTERFACE_RW_EXTENSION, DhcpOption108Enabled) == 0, "NSI_IP_INTERFACE_RW_EXTENSION.DhcpOption108Enabled offset mismatch");
static_assert(sizeof(NSI_IP_INTERFACE_RW) + FIELD_OFFSET(NSI_IP_INTERFACE_RW_EXTENSION, DhcpOption108Enabled) == 0xF0, "NSI_IP_INTERFACE_RW_EXTENSION.DhcpOption108Enabled overall offset mismatch");
static_assert(sizeof(NSI_IP_INTERFACE_RW) + sizeof(NSI_IP_INTERFACE_RW_EXTENSION) == 0xF8, "NSI_IP_INTERFACE_RW extended size mismatch");

/**
 * The NETIO_TCP_STATS_DYNAMIC structure is the read-only dynamic parameter block of the TCP global object
 * (NPI_MS_TCP_MODULEID, NsiTcpObjectGlobal; key: ADDRESS_FAMILY). Tcpip sums its per-processor TCP statistics into it.
 * \remarks The field names from the "TcpGlobalRoParameters" event, which tcpip!TcpTraceConnectionSummary fills from the
 * same per-processor blocks TcpGetAllGlobalParameters fills this block only when the buffer holds at least 104 bytes.
 */
typedef struct _NETIO_TCP_STATS_DYNAMIC
{
    ULONG ActiveOpens;                  // MIB_TCPSTATS2.dwActiveOpens
    ULONG PassiveOpens;                 // MIB_TCPSTATS2.dwPassiveOpens
    ULONG AttemptFails;                 // MIB_TCPSTATS2.dwAttemptFails
    ULONG EstabResets;                  // MIB_TCPSTATS2.dwEstabResets
    ULONG CurrEstab;                    // MIB_TCPSTATS2.dwCurrEstab
    ULONG TimeWaitCollisions;           // Connection attempts whose 4-tuple collided with a TIME_WAIT TCB ("TCPIP Extended Performance Diagnostics\TWTCB collisions").
    ULONG64 InSegs;                     // MIB_TCPSTATS2.dw64InSegs
    ULONG64 OutSegs;                    // MIB_TCPSTATS2.dw64OutSegs
    ULONG RetransSegs;                  // MIB_TCPSTATS2.dwRetransSegs
    ULONG OutRsts;                      // MIB_TCPSTATS2.dwOutRsts
    ULONG InErrs;                       // MIB_TCPSTATS2.dwInErrs
    ULONG NumConns;                     // MIB_TCPSTATS2.dwNumConns (TcpListenerCount plus the per-processor connection counts)
    ULONG64 BytesBuffered;              // Bytes of received data queued in TCB receive buffers (TcpDeliverInput adds, TcpFlushTcbInput subtracts). tcpip's NSI handler leaves it 0; only the telemetry event reports it.
    ULONG64 SendAvailable;              // Bytes of application send data queued on TCBs (TcpEnqueueTcbSend adds, TcpDequeueTcbSend subtracts). Left 0 by the NSI handler, like BytesBuffered.
    ULONG SilentModeRcvDrops;           // Received segments discarded silently by TcpDiscardReceive (silent-drop flag set). Left 0 by the NSI handler.
    ULONG SilentModeOutRstDrops;        // Of those, non-RST segments whose RST reply was suppressed. Left 0 by the NSI handler.
    ULONG FastopenActiveOpens;          // Client connections whose TCP Fast Open (RFC 7413) SYN data was accepted by the peer (TcpTcbCarefulDatagram, Fast Open state 7).
    ULONG FastopenPassiveOpens;         // Server connections that accepted data in the SYN with a valid Fast Open cookie (TcpHandleServerSideFastopenOption, Fast Open state 1).
    ULONG FastopenAttemptsFailed;       // Fast Open attempts that fell back to a normal handshake: cookie rejected, SYN data not acknowledged, or SYN retransmitted (Fast Open states 14, 15, 16, 18).
    ULONG FirstSynRexmits;              // Connections whose SYN was retransmitted at least once (first SYN RTO, TcpRtoTimeout).
    ULONG FirstSynRexmitsWithFastopen;  // Subset of FirstSynRexmits for connections attempting Fast Open.
    ULONG Reserved;                     // alignment padding; nothing reads or writes it
} NETIO_TCP_STATS_DYNAMIC, *PNETIO_TCP_STATS_DYNAMIC;

static_assert(sizeof(NETIO_TCP_STATS_DYNAMIC) == 104, "NETIO_TCP_STATS_DYNAMIC size mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATS_DYNAMIC, BytesBuffered) == 0x38, "NETIO_TCP_STATS_DYNAMIC.BytesBuffered offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATS_DYNAMIC, FastopenActiveOpens) == 0x50, "NETIO_TCP_STATS_DYNAMIC.FastopenActiveOpens offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATS_DYNAMIC, FirstSynRexmitsWithFastopen) == 0x60, "NETIO_TCP_STATS_DYNAMIC.FirstSynRexmitsWithFastopen offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATS_DYNAMIC, InSegs) == 0x18, "NETIO_TCP_STATS_DYNAMIC.InSegs offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATS_DYNAMIC, OutSegs) == 0x20, "NETIO_TCP_STATS_DYNAMIC.OutSegs offset mismatch");

/**
 * The NSI_TCP_GLOBAL_HEADER structure is the shared 16-byte RTO and connection-limit prefix of TCP statistics.
 */
typedef struct _NSI_TCP_GLOBAL_HEADER
{
    TCP_RTO_ALGORITHM RtoAlgorithm;     // Retransmission timeout algorithm (MIB_TCPSTATS.RtoAlgorithm).
    ULONG RtoMin;                       // Minimum retransmission timeout in milliseconds (MIB_TCPSTATS.RtoMin).
    ULONG RtoMax;                       // Maximum retransmission timeout in milliseconds (MIB_TCPSTATS.RtoMax).
    ULONG MaxConn;                      // Maximum number of TCP connections (MIB_TCPSTATS.MaxConn).
} NSI_TCP_GLOBAL_HEADER, *PNSI_TCP_GLOBAL_HEADER;

static_assert(sizeof(NSI_TCP_GLOBAL_HEADER) == 0x10, "NSI_TCP_GLOBAL_HEADER size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, RtoAlgorithm) == 0 * sizeof(ULONG), "NSI_TCP_GLOBAL_HEADER.RtoAlgorithm offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, RtoMin) == 1 * sizeof(ULONG), "NSI_TCP_GLOBAL_HEADER.RtoMin offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, RtoMax) == 2 * sizeof(ULONG), "NSI_TCP_GLOBAL_HEADER.RtoMax offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, MaxConn) == 3 * sizeof(ULONG), "NSI_TCP_GLOBAL_HEADER.MaxConn offset mismatch");

/**
 * The NSI_TCP_GLOBAL_ROS structure is the read-only static parameter block of the TCP global object (NPI_MS_TCP_MODULEID, NsiTcpObjectGlobal).
 * \remarks TcpGetAllGlobalParameters requires at least sizeof(NSI_TCP_GLOBAL_ROS) (20) bytes; GetTcpStatisticsEx2 copies the first 16 bytes.
 */
typedef struct _NSI_TCP_GLOBAL_ROS
{
    union
    {
        NSI_TCP_GLOBAL_HEADER GlobalParameters;
        struct
        {
            TCP_RTO_ALGORITHM RtoAlgorithm;             // MIB_TCPSTATS2.RtoAlgorithm (TCP_RTO_ALGORITHM)
            ULONG RtoMin;                               // MIB_TCPSTATS2.dwRtoMin
            ULONG RtoMax;                               // MIB_TCPSTATS2.dwRtoMax
            ULONG MaxConn;                              // MIB_TCPSTATS2.dwMaxConn
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    BOOLEAN AutoTuningLevelLocalSet;            // TRUE once NSI_TCP_GLOBAL_RW.AutoTuningLevelLocal was set to a level (not -2).
                                                //      While FALSE and no group policy level is set, TcpSelectRcvWndScaleFactor may pick the
                                                //      next higher receive-window scale. TcpUpdateGlobalParameters writes it.
    UCHAR Reserved[3];                          // alignment padding; nothing reads or writes it
} NSI_TCP_GLOBAL_ROS, *PNSI_TCP_GLOBAL_ROS;

static_assert(sizeof(NSI_TCP_GLOBAL_ROS) == 20, "NSI_TCP_GLOBAL_ROS size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_ROS, GlobalParameters) == 0, "NSI_TCP_GLOBAL_ROS.GlobalParameters offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_ROS, AutoTuningLevelLocalSet) == 0x10, "NSI_TCP_GLOBAL_ROS.AutoTuningLevelLocalSet offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_ROS, RtoAlgorithm) == FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, RtoAlgorithm), "NSI_TCP_GLOBAL_ROS.RtoAlgorithm offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_ROS, RtoMin) == FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, RtoMin), "NSI_TCP_GLOBAL_ROS.RtoMin offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_ROS, RtoMax) == FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, RtoMax), "NSI_TCP_GLOBAL_ROS.RtoMax offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_ROS, MaxConn) == FIELD_OFFSET(NSI_TCP_GLOBAL_HEADER, MaxConn), "NSI_TCP_GLOBAL_ROS.MaxConn offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_ROS, RtoAlgorithm) == 0x0, "NSI_TCP_GLOBAL_ROS.RtoAlgorithm offset mismatch");

// rev
/**
 * The NSI_TCP_CONGESTION_ALGORITHM enumeration identifies the TCP congestion provider. Names are the netsh keywords.
 */
typedef enum _NSI_TCP_CONGESTION_ALGORITHM
{
    NsiTcpCongestionAlgorithmNone = 0,
    NsiTcpCongestionAlgorithmNewReno = 1,
    NsiTcpCongestionAlgorithmCtcp = 2,
    NsiTcpCongestionAlgorithmDctcp = 3,
    NsiTcpCongestionAlgorithmLedbat = 4,
    NsiTcpCongestionAlgorithmCubic = 5,
    NsiTcpCongestionAlgorithmBbr2 = 6
} NSI_TCP_CONGESTION_ALGORITHM;

// rev
/**
 * The NSI_TCP_TIMESTAMPS_MODE enumeration selects the use of TCP timestamps. Names are the netsh keywords.
 */
typedef enum _NSI_TCP_TIMESTAMPS_MODE
{
    NsiTcpTimestampsDisabled = 0,
    NsiTcpTimestampsEnabled = 1,
    NsiTcpTimestampsAllowed = 2
} NSI_TCP_TIMESTAMPS_MODE;

// rev
/**
 * The NSI_TCP_AUTO_TUNING_LEVEL enumeration selects the receive-window auto-tuning level. Names are the netsh keywords.
 */
typedef enum _NSI_TCP_AUTO_TUNING_LEVEL
{
    NsiTcpAutoTuningLevelNotConfigured = -2,
    NsiTcpAutoTuningLevelDisabled = 0,
    NsiTcpAutoTuningLevelHighlyRestricted = 1,
    NsiTcpAutoTuningLevelRestricted = 2,
    NsiTcpAutoTuningLevelNormal = 3,
    NsiTcpAutoTuningLevelExperimental = 4
} NSI_TCP_AUTO_TUNING_LEVEL;

// rev
/**
 * The NSI_TCP_PACING_PROFILE enumeration selects when TCP paces its sends. Names are the netsh keywords; 4 is accepted but has no keyword.
 */
typedef enum _NSI_TCP_PACING_PROFILE
{
    NsiTcpPacingProfileOff = 0,
    NsiTcpPacingProfileInitialWindow = 1,
    NsiTcpPacingProfileSlowStart = 2,
    NsiTcpPacingProfileAlways = 3
} NSI_TCP_PACING_PROFILE;

/**
 * The NSI_TCP_GLOBAL_RW structure is the read/write parameter block of the TCP global object (NPI_MS_TCP_MODULEID,
 * NsiTcpObjectGlobal; key: ADDRESS_FAMILY). These are the "netsh interface tcp set global" settings. On a set,
 * 0xFF (BOOLEAN/UCHAR) or 0xFFFFFFFF (ULONG/LONG) leaves a field unchanged.
 * \remarks The field names are tcpip's own, taken from its "TcpGlobalRwParameters" TraceLogging event and the
 * "TCP: Global parameters updated" ETW message. 
 */
typedef struct _NSI_TCP_GLOBAL_RW
{
    BOOLEAN EnablePMtuDiscovery;        // Default TRUE.
    BOOLEAN UseRfc1122UrgentPointer;    // Default FALSE.
    BOOLEAN DisableTaskOffload;         // Default FALSE.
    BOOLEAN EnablePMtuBHDetect;         // PMTU black-hole detection. Default TRUE.
    BOOLEAN DisableTcpChimneyOffload;   // Legacy chimney offload setting. Ignored on a set; always reported as 0.
    BOOLEAN DisableRss;                 // Receive-side scaling. A get reports the global RSS state, not a per-family value.
    BOOLEAN EcnCapability;              // Explicit Congestion Notification.
    UCHAR MaxDataRetransmissions;       // Default 5.
    ULONG KeepAliveTime;                // Milliseconds. Default 7200000.
    ULONG KeepAliveInterval;            // Milliseconds. Default 1000.
    ULONG TimedWaitDelay;               // Seconds, 2..300. Default 120.
    ULONG SillyWindowTimeout;           // Milliseconds, 200..60000. Default 5000.
    ULONG FinWait2Timeout;              // Seconds, 30..2073600. Default 120.
    UCHAR CongestionAlgorithm;          // NSI_TCP_CONGESTION_ALGORITHM, 0..7. Default 0.
    UCHAR UseRfc1323Timestamps;         // NSI_TCP_TIMESTAMPS_MODE. Default 2 (allowed).
    UCHAR Reserved1[2];                 // alignment padding; nothing reads or writes it
    LONG AutoTuningLevelLocal;          // Receive-window auto-tuning level (NSI_TCP_AUTO_TUNING_LEVEL). Default 3.
    LONG AutoTuningLevelGroupPolicy;    // Group-policy auto-tuning level (NSI_TCP_AUTO_TUNING_LEVEL). Default -2.
    BOOLEAN DisableRsc;                 // Receive segment coalescing (OlmUpdateTcpGlobalParameters).
    BOOLEAN NotifyOnAllRetransmitTimeouts;
    UCHAR Reserved2[2];                 // alignment padding; nothing reads or writes it
    ULONG PacingProfile;                // TCP pacing profile (NSI_TCP_PACING_PROFILE), 0..4; TcpCacheAfOptions copies it into each TCB unless the
                                        //      TcpPacingRate override is set. Default 0. Not in tcpip's ETW events (best-effort name).
} NSI_TCP_GLOBAL_RW, *PNSI_TCP_GLOBAL_RW;

static_assert(sizeof(NSI_TCP_GLOBAL_RW) == 48, "NSI_TCP_GLOBAL_RW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_RW, AutoTuningLevelLocal) == 0x20, "NSI_TCP_GLOBAL_RW.AutoTuningLevelLocal offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_RW, PacingProfile) == 0x2C, "NSI_TCP_GLOBAL_RW.PacingProfile offset mismatch");

/**
 * The NETIO_UDP_STATS_DYNAMIC structure is the read-only dynamic parameter block of the UDP global object
 * (NPI_MS_UDP_MODULEID, NsiUdpObjectGlobal; key: ADDRESS_FAMILY). Tcpip sums its per-processor UDP statistics into it.
 * \remarks  SwSegments and HwSegments use the names of tcpip's "UDP: Endpoint segment message" ETW event.
 */
typedef struct _NETIO_UDP_STATS_DYNAMIC
{
    ULONG64 InDatagrams;                // MIB_UDPSTATS2.dw64InDatagrams
    ULONG NoPorts;                      // MIB_UDPSTATS2.dwNoPorts
    ULONG InErrors;                     // MIB_UDPSTATS2.dwInErrors
    ULONG64 OutDatagrams;               // MIB_UDPSTATS2.dw64OutDatagrams
    ULONG NumAddrs;                     // MIB_UDPSTATS2.dwNumAddrs
    ULONG Reserved;                     // alignment padding; nothing reads or writes it
    ULONG64 SwSegments;                 // Datagrams that tcpip split in software from a segmented (UDP_SEND_MSG_SIZE) send.
    ULONG64 HwSegments;                 // Datagrams the adapter produced through UDP segmentation offload (USO).
} NETIO_UDP_STATS_DYNAMIC, *PNETIO_UDP_STATS_DYNAMIC;

static_assert(sizeof(NETIO_UDP_STATS_DYNAMIC) == 48, "NETIO_UDP_STATS_DYNAMIC size mismatch");
static_assert(FIELD_OFFSET(MIB_UDPSTATS2, dw64InDatagrams) == FIELD_OFFSET(NETIO_UDP_STATS_DYNAMIC, InDatagrams), "MIB_UDPSTATS2.dw64InDatagrams offset mismatch");
static_assert(FIELD_OFFSET(MIB_UDPSTATS2, dwNoPorts) == FIELD_OFFSET(NETIO_UDP_STATS_DYNAMIC, NoPorts), "MIB_UDPSTATS2.dwNoPorts offset mismatch");
static_assert(FIELD_OFFSET(MIB_UDPSTATS2, dwInErrors) == FIELD_OFFSET(NETIO_UDP_STATS_DYNAMIC, InErrors), "MIB_UDPSTATS2.dwInErrors offset mismatch");
static_assert(FIELD_OFFSET(MIB_UDPSTATS2, dw64OutDatagrams) == FIELD_OFFSET(NETIO_UDP_STATS_DYNAMIC, OutDatagrams), "MIB_UDPSTATS2.dw64OutDatagrams offset mismatch");
static_assert(FIELD_OFFSET(MIB_UDPSTATS2, dwNumAddrs) == FIELD_OFFSET(NETIO_UDP_STATS_DYNAMIC, NumAddrs), "MIB_UDPSTATS2.dwNumAddrs offset mismatch");
static_assert(FIELD_OFFSET(NETIO_UDP_STATS_DYNAMIC, InDatagrams) == 0x0, "NETIO_UDP_STATS_DYNAMIC.InDatagrams offset mismatch");
static_assert(FIELD_OFFSET(NETIO_UDP_STATS_DYNAMIC, OutDatagrams) == 0x10, "NETIO_UDP_STATS_DYNAMIC.OutDatagrams offset mismatch");

/**
 * The NSI_UDP_GLOBAL_RW structure is the read/write parameter block of the UDP global object (NPI_MS_UDP_MODULEID,
 * NsiUdpObjectGlobal; key: ADDRESS_FAMILY). These are the "netsh interface udp set global" settings. On a set, 0xFF leaves a field unchanged.
 */
typedef struct _NSI_UDP_GLOBAL_RW
{
    BOOLEAN DisableUro;             // UDP receive offload (receive segment coalescing). UdpOffloadSetUro applies it.
    BOOLEAN DisableUso;             // UDP segmentation offload. UdpUpdateUsoDisabledMask applies it.
} NSI_UDP_GLOBAL_RW, *PNSI_UDP_GLOBAL_RW;

static_assert(sizeof(NSI_UDP_GLOBAL_RW) == 2, "NSI_UDP_GLOBAL_RW size mismatch");

// rev
/**
 * The NSI_UDP_URO_DISABLE_REASONS enumeration lists why UDP receive offload is not allowed. Names are inferred.
 */
typedef _Enum_is_bitflag_ enum _NSI_UDP_URO_DISABLE_REASONS
{
    NSI_UDP_URO_DISABLE_REASON_CALLOUT     = 0x00000008, // An incompatible callout is registered
    NSI_UDP_URO_DISABLE_REASON_HARDWARE    = 0x00000010, // No hardware support
    NSI_UDP_URO_DISABLE_REASON_IPSEC       = 0x00000040, // IPsec
    NSI_UDP_URO_DISABLE_REASON_GLOBAL_IPV4 = 0x00000080, // Disabled by the global IPv4 setting
    NSI_UDP_URO_DISABLE_REASON_GLOBAL      = 0x00000400 // Fallback, reached by the global IPv6 setting
} NSI_UDP_URO_DISABLE_REASONS;
DEFINE_ENUM_FLAG_OPERATORS(NSI_UDP_URO_DISABLE_REASONS);

/**
 * The NSI_UDP_URO_STATS_ROD structure is the read-only dynamic parameter block for NsiUdpObjectUroStats.
 * UdpOffloadUroGetAllStats selects entries by NET_LUID. UdpOffloadIsUroAllowed computes DisableReasons.
 * The mask includes 0x08 for an incompatible URO callout, 0x10 for missing hardware support, 0x40 for IPsec,
 * and 0x80 when the global IPv4 URO setting disables it. The global IPv6 setting reaches the 0x400 fallback
 * when no higher-priority global reason is selected.
 */
typedef struct _NSI_UDP_URO_STATS_ROD
{
    UCHAR HardwareSupported; // UDP RSC capability from OID_TCP_OFFLOAD_HARDWARE_CAPABILITIES.
    UCHAR Enabled;           // Current UDP RSC configuration of the first matching entry.
    UCHAR Reserved[2];       // Unwritten by UdpOffloadUroGetAllStats.
    ULONG DisableReasons;    // Bitwise OR of the disable-reason masks (NSI_UDP_URO_DISABLE_REASONS) for all matching entries.
} NSI_UDP_URO_STATS_ROD, *PNSI_UDP_URO_STATS_ROD;

static_assert(sizeof(NSI_UDP_URO_STATS_ROD) == 8, "NSI_UDP_URO_STATS_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_URO_STATS_ROD, Enabled) == 0x1, "NSI_UDP_URO_STATS_ROD.Enabled offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_URO_STATS_ROD, Reserved) == 0x2, "NSI_UDP_URO_STATS_ROD.Reserved offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_URO_STATS_ROD, DisableReasons) == 0x4, "NSI_UDP_URO_STATS_ROD.DisableReasons offset mismatch");

/**
 * The ICMP_ECHO_REQUEST_CONTEXT structure tracks one outstanding echo request on an ICMP handle until the
 * completion notification arrives. It holds the caller's completion mechanism (event, or APC routine and context run on a
 * duplicated thread handle) and the reply buffer the notification is decoded into.
 * \remarks Mirrors the 0x48-byte block iphlpapi.dll!IcmpSendEcho2Ex allocates and links into ICMP_HANDLE_INTERNAL.RequestList.
 */
typedef struct _ICMP_ECHO_REQUEST_CONTEXT
{
    HANDLE EventHandle;                 // Event signaled when the echo request completes.
    HANDLE ThreadHandle;                // Thread that submitted the echo request.
    PIO_APC_ROUTINE ApcRoutine;         // APC routine called on completion (asynchronous requests).
    PVOID ApcContext;                   // Context passed to ApcRoutine.
    PVOID ReplyBuffer;                  // Buffer that receives the echo reply.
    IO_STATUS_BLOCK IoStatusBlock;      // Status of the completed echo request.
    LIST_ENTRY Link;                    // Link in the handle's request list.
} ICMP_ECHO_REQUEST_CONTEXT, *PICMP_ECHO_REQUEST_CONTEXT;

#ifdef _WIN64
static_assert(sizeof(ICMP_ECHO_REQUEST_CONTEXT) == 72, "ICMP_ECHO_REQUEST_CONTEXT size mismatch");
#else
static_assert(sizeof(ICMP_ECHO_REQUEST_CONTEXT) == 36, "ICMP_ECHO_REQUEST_CONTEXT size mismatch");
#endif

/**
 * The ICMP_HANDLE_INTERNAL structure is the object behind an ICMP handle (IcmpCreateFile/Icmp6CreateFile). It records
 * the owning process, the address family and NSI module used to submit echo requests, and the list of requests that are
 * still waiting for a reply.
 * \remarks Mirrors the 0x50-byte block iphlpapi.dll!IcmpCreateFileEx allocates.
 */
typedef struct _ICMP_HANDLE_INTERNAL
{
    ULONG ProcessId;                    // Process that opened the ICMP handle.
    BOOLEAN IsIpv4;                     // Non-zero for an IPv4 handle, zero for IPv6.
    UCHAR Reserved0[3];                 // alignment padding; nothing reads or writes it
    CONST NPI_MODULEID* ModuleId;
    RTL_CRITICAL_SECTION Lock;          // Lock that protects the handle state and its request list.
    LONG ActiveRequestCount;            // Number of echo requests in progress on the handle.
    ULONG Reserved1;                    // alignment padding; nothing reads or writes it
    LIST_ENTRY RequestList;             // Echo requests in progress on the handle.
} ICMP_HANDLE_INTERNAL, *PICMP_HANDLE_INTERNAL;

static_assert(FIELD_OFFSET(ICMP_HANDLE_INTERNAL, Reserved0) == 0x5, "ICMP_HANDLE_INTERNAL.Reserved0 offset mismatch");
#ifdef _WIN64
static_assert(FIELD_OFFSET(ICMP_HANDLE_INTERNAL, Lock) == 0x10, "ICMP_HANDLE_INTERNAL.Lock offset mismatch");
static_assert(sizeof(ICMP_HANDLE_INTERNAL) == 0x50, "ICMP_HANDLE_INTERNAL size mismatch");
#else
static_assert(FIELD_OFFSET(ICMP_HANDLE_INTERNAL, Lock) == 0xC, "ICMP_HANDLE_INTERNAL.Lock offset mismatch");
static_assert(sizeof(ICMP_HANDLE_INTERNAL) == 0x34, "ICMP_HANDLE_INTERNAL size mismatch");
#endif

/**
 * The ICMP_NOTIFICATION_HEADER structure starts every echo-completion notification tcpip.sys sends through the ICMP NSI
 * change notification. Status is the NTSTATUS of the request; when it is STATUS_UNSUCCESSFUL with HasIcmpError set, the
 * reply was an ICMP error whose type and code are given, and the caller converts them to an IP_STATUS.
 */
typedef struct _ICMP_NOTIFICATION_HEADER
{
    NTSTATUS Status;                    // Completion status of the echo request.
    LOGICAL HasIcmpError;               // Non-zero if an ICMP error was received instead of an echo reply.
    ULONG IcmpType;                     // ICMP message type of the reply or error.
    ULONG IcmpCode;                     // ICMP message code of the reply or error.
} ICMP_NOTIFICATION_HEADER, *PICMP_NOTIFICATION_HEADER;

static_assert(sizeof(ICMP_NOTIFICATION_HEADER) == 0x10, "ICMP_NOTIFICATION_HEADER size mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_HEADER, HasIcmpError) == 0x4, "ICMP_NOTIFICATION_HEADER.HasIcmpError offset mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_HEADER, Status) == 0x0, "ICMP_NOTIFICATION_HEADER.Status offset mismatch");

/**
 * The ICMP_NOTIFICATION_FLAGS union is the one-byte flags field of ICMP_NOTIFICATION_V4 (tcpip writes it at offset 0x20).
 */
typedef union _ICMP_NOTIFICATION_FLAGS
{
    BOOLEAN Flags;                      // IP_FLAG_REVERSE/IP_FLAG_DF; copied to ICMP_ECHO_REPLY.Options.Flags.
    struct
    {
        BOOLEAN Reverse : 1;
        BOOLEAN DontFragment : 1;
        BOOLEAN ReservedFlags : 6;
    } DUMMYSTRUCTNAME;
} ICMP_NOTIFICATION_FLAGS, *PICMP_NOTIFICATION_FLAGS;

static_assert(sizeof(ICMP_NOTIFICATION_FLAGS) == 1, "ICMP_NOTIFICATION_FLAGS size mismatch");

/**
 * The ICMP_NOTIFICATION_V4 structure is the IPv4 echo-completion notification. IP Helper converts it into an
 * ICMP_ECHO_REPLY followed by the echo data and IP options.
 * Layout (x64 and x86, verified against tcpip.sys IppNotifyEchoRequestChange, which copies 36 bytes from the echo
 * request object): DataLength at 0x10, Ttl at 0x14, Tos at 0x15, RoundTripTime at 0x18, Address at 0x1C,
 * Flags at 0x20 (one byte; the DF and reverse bits are set individually), OptionsSize at 0x21. Size 36 bytes.
 */
typedef struct _ICMP_NOTIFICATION_V4
{
    ICMP_NOTIFICATION_HEADER Header;    // Header common to IPv4 and IPv6 notifications.
    ULONG DataLength;                   // Bytes of echo data in the reply (tcpip writes a ULONG; IP Helper reads the low USHORT).
    UCHAR Ttl;                          // TTL of the reply (copied to ICMP_ECHO_REPLY.Options.Ttl)
    UCHAR Tos;                          // TOS of the reply (copied to ICMP_ECHO_REPLY.Options.Tos)
    UCHAR Reserved[2];                  // alignment padding; nothing reads or writes it
    ULONG RoundTripTime;                // milliseconds
    union
    {
        IPAddr Address;                 // replying address
        IN_ADDR AddressV4;
    } DUMMYUNIONNAME;
    ICMP_NOTIFICATION_FLAGS Flags;      // IP flags of the reply (reverse and DF bits).
    UCHAR OptionsSize;                  // Length of the IP options that follow the notification.
} ICMP_NOTIFICATION_V4, *PICMP_NOTIFICATION_V4;

static_assert(sizeof(ICMP_NOTIFICATION_V4) == 0x24, "ICMP_NOTIFICATION_V4 size mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, DataLength) == 0x10, "Unexpected IPv4 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, Ttl) == 0x14, "Unexpected IPv4 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, RoundTripTime) == 0x18, "Unexpected IPv4 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, Address) == 0x1C, "Unexpected IPv4 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, Flags) == 0x20, "Unexpected IPv4 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, OptionsSize) == 0x21, "Unexpected IPv4 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, Reserved) == 0x16, "ICMP_NOTIFICATION_V4.Reserved offset mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V4, AddressV4) == FIELD_OFFSET(ICMP_NOTIFICATION_V4, Address), "ICMP_NOTIFICATION_V4.AddressV4 offset mismatch");

/**
 * The ICMP_NOTIFICATION_V6 structure is the IPv6 echo-completion notification. IP Helper converts it into an
 * ICMPV6_ECHO_REPLY followed by the echo data.
 */
typedef struct _ICMP_NOTIFICATION_V6
{
    ICMP_NOTIFICATION_HEADER Header;    // Header common to IPv4 and IPv6 notifications.
    ULONG DataLength;                   // Bytes of echo data in the reply.
    UCHAR HopLimit;                     // Hop limit of the reply's IPv6 header; IP Helper does not report it.
    UCHAR TrafficClass;                 // Traffic class of the reply's IPv6 header; IP Helper does not report it.
    UCHAR Reserved[2];                  // alignment padding; nothing reads or writes it
    ULONG RoundTripTime;                // milliseconds
    union
    {
        IN6_ADDR Address;               // replying address
        IPv6Addr AddressValue;
    } DUMMYUNIONNAME;
    SCOPE_ID ScopeId;                   // Scope of the replying address.
} ICMP_NOTIFICATION_V6, *PICMP_NOTIFICATION_V6;

static_assert(sizeof(ICMP_NOTIFICATION_V6) == 0x30, "ICMP_NOTIFICATION_V6 size mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, DataLength) == 0x10, "Unexpected IPv6 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, RoundTripTime) == 0x18, "Unexpected IPv6 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, Address) == 0x1C, "Unexpected IPv6 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, ScopeId) == 0x2C, "Unexpected IPv6 notification layout");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, HopLimit) == 0x14, "ICMP_NOTIFICATION_V6.HopLimit offset mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, Reserved) == 0x16, "ICMP_NOTIFICATION_V6.Reserved offset mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, AddressValue) == FIELD_OFFSET(ICMP_NOTIFICATION_V6, Address), "ICMP_NOTIFICATION_V6.AddressValue offset mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, AddressValue) == 0x1C, "ICMP_NOTIFICATION_V6.AddressValue offset mismatch");
static_assert(FIELD_OFFSET(ICMP_NOTIFICATION_V6, ScopeId) == 0x2C, "ICMP_NOTIFICATION_V6.ScopeId offset mismatch");

/**
 * The ICMP_NOTIFICATION_MESSAGE structure is the parameter-data argument of the ICMP NSI change-notification callback.
 * NotificationData points to an ICMP_NOTIFICATION_V4 or ICMP_NOTIFICATION_V6 depending on the module the handle was registered with.
 */
typedef struct _ICMP_NOTIFICATION_MESSAGE
{
    ULONG NotificationDataLength;   // Best-effort name: length half of the RPC counted buffer winnsi.dll unmarshals NotificationData into (NsiWorkerThread);
    union
    {
        PVOID Pointer;
        PICMP_NOTIFICATION_HEADER Header;
        PICMP_NOTIFICATION_V4 V4;
        PICMP_NOTIFICATION_V6 V6;
    } NotificationData;
} ICMP_NOTIFICATION_MESSAGE, *PICMP_NOTIFICATION_MESSAGE;

static_assert(sizeof(ICMP_NOTIFICATION_MESSAGE) == sizeof(PVOID) * 2, "Unexpected notification message layout");

/**
 * The ICMP_REQUEST_RW structure is the NSI key of an echo request (NsiSetAllParameters with
 * NsiIcmpSetActionSubmitEchoRequest/CompleteEchoRequest). Tcpip.sys stores it with the request and returns it in the
 * completion notification, which is how the caller finds its ICMP_ECHO_REQUEST_CONTEXT again.
 */
typedef struct _ICMP_REQUEST_RW
{
    PICMP_HANDLE_INTERNAL Handle;       // Internal handle of the ICMP echo request.
    ULONG ProcessId;                    // Process that submitted the request.
    PVOID ReplyBuffer;                  // Buffer that receives the echo reply.
    PICMP_ECHO_REQUEST_CONTEXT RequestContext; // Context of the echo request.
} ICMP_REQUEST_RW, *PICMP_REQUEST_RW;

#ifdef _WIN64
static_assert(sizeof(ICMP_REQUEST_RW) == 32, "ICMP_REQUEST_RW size mismatch");
#else
static_assert(sizeof(ICMP_REQUEST_RW) == 16, "ICMP_REQUEST_RW size mismatch");
#endif

/**
 * The ICMP_REQUEST_V4 structure is the buffer System Informer submits to send an IPv4 echo request: the
 * ICMP_REQUEST_RW key followed by the read/write block tcpip.sys reads (request data, reply buffer, timeout, IP options,
 * TTL, DF/reverse flags and the source and destination addresses).
 */
typedef struct _ICMP_REQUEST_V4
{
    ICMP_REQUEST_RW ReadWrite;          // NSI key of the echo request
    ULONG RequestSize;                  // (the read/write block tcpip!Ipv4SetEchoRequestCreate reads starts here)
    ULONG ReplySize;                    // Size of ReplyBuffer in bytes.
    PVOID RequestData;                  // Echo data sent in the request.
    PVOID ReplyBuffer;                  // Buffer that receives the echo reply.
    ULONG ReplyHeaderSize;              // Bytes of ICMP_ECHO_REPLY header written before the echo data (must not exceed ReplySize).
    ULONG Timeout;                      // Timeout in milliseconds.
    PUCHAR OptionsData;                 // IP options sent with the request.
    USHORT OptionsSize;                 // Length of OptionsData in bytes.
    UCHAR Reserved0[2];                 // alignment padding; nothing reads or writes it
    SCOPE_ID SourceScopeId;             // Scope of SourceAddress; tcpip uses it only when SourceAddress != 0.
    SCOPE_ID DestinationScopeId;        // Scope of DestinationAddress.
    UCHAR Ttl;                          // Time to live of the request.
    BOOLEAN Reverse;                    // IP_FLAG_REVERSE
    UCHAR Reserved1[2];                 // alignment padding; nothing reads or writes it
    BOOLEAN DontFragment;               // IP_FLAG_DF
    UCHAR Reserved2[3];                 // alignment padding; nothing reads or writes it
    union
    {
        IPAddr SourceAddress;
        IN_ADDR SourceAddressV4;
    } DUMMYUNIONNAME5;
    union
    {
        IPAddr DestinationAddress;
        IN_ADDR DestinationAddressV4;
    } DUMMYUNIONNAME6;
    ULONG Reserved3;                    // alignment padding; nothing reads or writes it
} ICMP_REQUEST_V4, *PICMP_REQUEST_V4;

static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, SourceAddressV4) == FIELD_OFFSET(ICMP_REQUEST_V4, SourceAddress), "ICMP_REQUEST_V4.SourceAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, DestinationAddressV4) == FIELD_OFFSET(ICMP_REQUEST_V4, DestinationAddress), "ICMP_REQUEST_V4.DestinationAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, SourceScopeId) == FIELD_OFFSET(ICMP_REQUEST_V4, OptionsSize) + sizeof(USHORT) + 2, "ICMP_REQUEST_V4.SourceScopeId offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, DestinationScopeId) == FIELD_OFFSET(ICMP_REQUEST_V4, SourceScopeId) + sizeof(SCOPE_ID), "ICMP_REQUEST_V4.DestinationScopeId offset mismatch");
#ifdef _WIN64
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, SourceScopeId) == 0x4C, "ICMP_REQUEST_V4.SourceScopeId offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, DontFragment) == 0x58, "ICMP_REQUEST_V4.DontFragment offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, SourceAddress) == 0x5C, "ICMP_REQUEST_V4.SourceAddress offset mismatch");
static_assert(sizeof(ICMP_REQUEST_V4) == 0x68, "ICMP_REQUEST_V4 size mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reverse) == 0x55, "ICMP_REQUEST_V4.Reverse offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reserved0) == 0x4A, "ICMP_REQUEST_V4.Reserved0 offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reserved1) == 0x56, "ICMP_REQUEST_V4.Reserved1 offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reserved2) == 0x59, "ICMP_REQUEST_V4.Reserved2 offset mismatch");
#else
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reverse) == 0x39, "ICMP_REQUEST_V4.Reverse offset mismatch");
static_assert(sizeof(ICMP_REQUEST_V4) == 0x4C, "ICMP_REQUEST_V4 size mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reserved0) == 0x2E, "ICMP_REQUEST_V4.Reserved0 offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reserved1) == 0x3A, "ICMP_REQUEST_V4.Reserved1 offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V4, Reserved2) == 0x3D, "ICMP_REQUEST_V4.Reserved2 offset mismatch");
#endif

/**
 * The ICMP_REQUEST_V6 structure is the IPv6 counterpart of ICMP_REQUEST_V4 (Icmp6SendEcho2).
 */
typedef struct _ICMP_REQUEST_V6
{
    ICMP_REQUEST_RW ReadWrite;          // NSI key of the echo request.
    ULONG RequestSize;                  // Size of RequestData in bytes.
    ULONG ReplySize;                    // Size of ReplyBuffer in bytes.
    PVOID RequestData;                  // Echo data sent in the request.
    PVOID ReplyBuffer;                  // Buffer that receives the echo reply.
    ULONG ReplyHeaderSize;              // Bytes of ICMP_ECHO_REPLY header written before the echo data.
    ULONG Timeout;                      // Timeout in milliseconds.
    PUCHAR OptionsData;                 // IPv6 options sent with the request.
    USHORT OptionsSize;                 // Length of OptionsData in bytes.
    UCHAR Reserved1[2];                 // alignment padding; nothing reads or writes it
    SCOPE_ID SourceScopeId;             // Scope of SourceAddress.
    SCOPE_ID DestinationScopeId;        // Scope of DestinationAddress.
    UCHAR Ttl;                          // Hop limit of the request.
    BOOLEAN Reverse;                    // IP_FLAG_REVERSE.
    UCHAR Reserved2[2];                 // alignment padding; nothing reads or writes it
    union
    {
        IN6_ADDR SourceAddress;
        IPv6Addr SourceAddressValue;
    } DUMMYUNIONNAME;
    union
    {
        IN6_ADDR DestinationAddress;
        IPv6Addr DestinationAddressValue;
    } DUMMYUNIONNAME2;
} ICMP_REQUEST_V6, *PICMP_REQUEST_V6;

static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, DestinationAddressValue) == FIELD_OFFSET(ICMP_REQUEST_V6, DestinationAddress), "ICMP_REQUEST_V6.DestinationAddressValue offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, SourceAddressValue) == FIELD_OFFSET(ICMP_REQUEST_V6, SourceAddress), "ICMP_REQUEST_V6.SourceAddressValue offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, SourceScopeId) == FIELD_OFFSET(ICMP_REQUEST_V6, OptionsSize) + sizeof(USHORT) + 2, "ICMP_REQUEST_V6.SourceScopeId offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, DestinationScopeId) == FIELD_OFFSET(ICMP_REQUEST_V6, SourceScopeId) + sizeof(SCOPE_ID), "ICMP_REQUEST_V6.DestinationScopeId offset mismatch");
#ifdef _WIN64
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, SourceAddress) == 0x58, "ICMP_REQUEST_V6.SourceAddress offset mismatch");
static_assert(sizeof(ICMP_REQUEST_V6) == 0x78, "ICMP_REQUEST_V6 size mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, Reverse) == 0x55, "ICMP_REQUEST_V6.Reverse offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, SourceAddressValue) == 0x58, "ICMP_REQUEST_V6.SourceAddressValue offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, DestinationAddressValue) == 0x68, "ICMP_REQUEST_V6.DestinationAddressValue offset mismatch");
#else
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, Reverse) == 0x39, "ICMP_REQUEST_V6.Reverse offset mismatch");
static_assert(sizeof(ICMP_REQUEST_V6) == 0x5C, "ICMP_REQUEST_V6 size mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, SourceAddressValue) == 0x3C, "ICMP_REQUEST_V6.SourceAddressValue offset mismatch");
static_assert(FIELD_OFFSET(ICMP_REQUEST_V6, DestinationAddressValue) == 0x4C, "ICMP_REQUEST_V6.DestinationAddressValue offset mismatch");
#endif

/**
 * The NSI_COUNTED_WCHAR_PARAMETER structure is a counted Unicode string as NSI providers return it for single string
 * parameters (interface alias and description, compartment and network names). Length is in bytes and the buffer is not
 * necessarily null-terminated. It has the same layout as IF_COUNTED_STRING (516 bytes).
 */
typedef struct _NSI_COUNTED_WCHAR_PARAMETER
{
    union
    {
        IF_COUNTED_STRING CountedString;
        struct
        {
            USHORT Length;
            _Field_size_part_(257, Length / sizeof(WCHAR))
            WCHAR Buffer[257];
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} NSI_COUNTED_WCHAR_PARAMETER, *PNSI_COUNTED_WCHAR_PARAMETER;

static_assert(sizeof(NSI_COUNTED_WCHAR_PARAMETER) == 516, "NSI counted string size mismatch");
static_assert(sizeof(NSI_COUNTED_WCHAR_PARAMETER) == sizeof(IF_COUNTED_STRING), "NSI_COUNTED_WCHAR_PARAMETER size mismatch");
static_assert(__alignof(NSI_COUNTED_WCHAR_PARAMETER) == __alignof(IF_COUNTED_STRING), "NSI_COUNTED_WCHAR_PARAMETER alignment mismatch");
static_assert(FIELD_OFFSET(NSI_COUNTED_WCHAR_PARAMETER, CountedString) == 0, "NSI_COUNTED_WCHAR_PARAMETER.CountedString offset mismatch");
static_assert(FIELD_OFFSET(NSI_COUNTED_WCHAR_PARAMETER, Length) == FIELD_OFFSET(IF_COUNTED_STRING, Length), "NSI_COUNTED_WCHAR_PARAMETER.Length offset mismatch");
static_assert(FIELD_OFFSET(NSI_COUNTED_WCHAR_PARAMETER, Buffer) == FIELD_OFFSET(IF_COUNTED_STRING, String), "NSI_COUNTED_WCHAR_PARAMETER.Buffer offset mismatch");
static_assert(FIELD_OFFSET(NSI_COUNTED_WCHAR_PARAMETER, Length) == 0x0, "NSI_COUNTED_WCHAR_PARAMETER.Length offset mismatch");
static_assert(FIELD_OFFSET(NSI_COUNTED_WCHAR_PARAMETER, Buffer) == 0x2, "NSI_COUNTED_WCHAR_PARAMETER.Buffer offset mismatch");

/**
 * The NET_IF_INTERFACE_FLAGS bits are stored in NDIS_NSI_INTERFACE_INFORMATION_ROS.ifFlags and NDIS_NSI_INTERFACE_ENUM_ROS.ifFlags
 * (ndis.sys NDIS_IF_BLOCK ifFlags). IP Helper
 * converts them into MIB_IF_ROW2.InterfaceAndOperStatusFlags, and ConvertInterfacePhysicalAddressToLuid skips filter interfaces.
 * \remarks Each bit is derived from NDIS_MINIPORT_BLOCK state when the interface is initialized; IP Helper
 *          (FillIfEntryWithInterfaceInfo) only reads 0x1, 0x2 and 0x40.
 */
typedef enum _NET_IF_INTERFACE_FLAGS
{
    NetIfInterfaceFlagHardwareInterface = 0x00000001, // Miniport registered NDIS_MINIPORT_ATTRIBUTES_HARDWARE_DEVICE (MIB_IF_ROW2 HardwareInterface).
    NetIfInterfaceFlagFilterInterface = 0x00000002,   // Miniport with more than one bind path (MIB_IF_ROW2 FilterInterface).
    NetIfInterfaceFlagNdisWdm = 0x00000020,           // Miniport registered NDIS_MINIPORT_ATTRIBUTES_NDIS_WDM: an NDIS-WDM miniport whose lower edge is a
                                                      // WDM bus driver (USB, IEEE 1394) instead of claimed hardware resources.
    NetIfInterfaceFlagEndPointInterface = 0x00000040, // *NdisDeviceType = NDIS_DEVICE_TYPE_ENDPOINT (MIB_IF_ROW2 EndPointInterface).
    NetIfInterfaceFlagAoAcCapable = 0x00000100        // Miniport (or a filter above it) supports connected standby (AOAC).
} NET_IF_INTERFACE_FLAGS;

typedef NSI_COUNTED_WCHAR_PARAMETER NSI_STRING_256, *PNSI_STRING_256;

//
// NSI provider handle values.
//
// In user mode, set ModuleHandle to NSI_MODULE_HANDLE_BY_ID (0) and supply
// the provider's NPI_MODULEID in ModuleId (for example, NPI_MS_TCP_MODULEID).
// netio.sys resolves the provider at runtime. IP Helper also uses this form
// when calling NsiRequestChangeNotification.
//
// NsiGetModuleHandle returns the numeric handle in kernel mode. There is no
// documented user-mode equivalent. Use ModuleId to avoid depending on the
// numeric handle assignments of a particular Windows build.
//
#define NSI_MODULE_HANDLE_BY_ID 0x00
#define NSI_MODULE_HANDLE_NSI 0x01
#define NSI_MODULE_HANDLE_NMR 0x02
#define NSI_MODULE_HANDLE_RSS 0x03
#define NSI_MODULE_HANDLE_TCP 0x04
#define NSI_MODULE_HANDLE_UDP 0x05
#define NSI_MODULE_HANDLE_RAW 0x06
#define NSI_MODULE_HANDLE_IPV4 0x07
#define NSI_MODULE_HANDLE_IPV6 0x08
#define NSI_MODULE_HANDLE_NDIS 0x09
#define NSI_MODULE_HANDLE_FL48 0x0A
#define NSI_MODULE_HANDLE_FL68 0x0B
#define NSI_MODULE_HANDLE_FL6T 0x0C
#define NSI_MODULE_HANDLE_FL_RDMA 0x0D
#define NSI_MODULE_HANDLE_TCPIP 0x0E
#define NSI_MODULE_HANDLE_TDX 0x0F
#define NSI_MODULE_HANDLE_AFD 0x10
#define NSI_MODULE_HANDLE_WINNAT 0x11

typedef enum _NSI_MODULE_HANDLE
{
    NsiModuleHandleById = NSI_MODULE_HANDLE_BY_ID,
    NsiModuleHandleNsi = NSI_MODULE_HANDLE_NSI,
    NsiModuleHandleNmr = NSI_MODULE_HANDLE_NMR,
    NsiModuleHandleRss = NSI_MODULE_HANDLE_RSS,
    NsiModuleHandleTcp = NSI_MODULE_HANDLE_TCP,
    NsiModuleHandleUdp = NSI_MODULE_HANDLE_UDP,
    NsiModuleHandleRaw = NSI_MODULE_HANDLE_RAW,
    NsiModuleHandleIpv4 = NSI_MODULE_HANDLE_IPV4,
    NsiModuleHandleIpv6 = NSI_MODULE_HANDLE_IPV6,
    NsiModuleHandleNdis = NSI_MODULE_HANDLE_NDIS,
    NsiModuleHandleFl48 = NSI_MODULE_HANDLE_FL48,
    NsiModuleHandleFl68 = NSI_MODULE_HANDLE_FL68,
    NsiModuleHandleFl6t = NSI_MODULE_HANDLE_FL6T,
    NsiModuleHandleFlRdma = NSI_MODULE_HANDLE_FL_RDMA,
    NsiModuleHandleTcpip = NSI_MODULE_HANDLE_TCPIP,
    NsiModuleHandleTdx = NSI_MODULE_HANDLE_TDX,
    NsiModuleHandleAfd = NSI_MODULE_HANDLE_AFD,
    NsiModuleHandleWinNat = NSI_MODULE_HANDLE_WINNAT
} NSI_MODULE_HANDLE, *PNSI_MODULE_HANDLE;

typedef struct _NSI_REQUEST_HEADER
{
    ULONG ModuleHandle;             // NSI_MODULE_HANDLE_BY_ID selects the module by ModuleId.
#ifdef _WIN64
    ULONG Padding;                  // x64 alignment padding; nothing reads or writes it
#endif
    PNPI_MODULEID ModuleId;         // Module identifier (NPI module ID) of the object.
    NSI_OBJECT_ID ObjectId;         // Object index within the module.
} NSI_REQUEST_HEADER, *PNSI_REQUEST_HEADER;

#ifdef _WIN64
static_assert(FIELD_OFFSET(NSI_REQUEST_HEADER, ModuleHandle) == 0, "NSI_REQUEST_HEADER.ModuleHandle offset mismatch");
static_assert(FIELD_OFFSET(NSI_REQUEST_HEADER, ModuleId) == 8, "NSI_REQUEST_HEADER.ModuleId offset mismatch");
static_assert(FIELD_OFFSET(NSI_REQUEST_HEADER, ObjectId) == 0x10, "NSI_REQUEST_HEADER.ObjectId offset mismatch");
static_assert(sizeof(NSI_REQUEST_HEADER) == 0x18, "NSI_REQUEST_HEADER size mismatch");
#else
static_assert(FIELD_OFFSET(NSI_REQUEST_HEADER, ModuleId) == 4, "NSI_REQUEST_HEADER.ModuleId offset mismatch");
static_assert(FIELD_OFFSET(NSI_REQUEST_HEADER, ObjectId) == 8, "NSI_REQUEST_HEADER.ObjectId offset mismatch");
static_assert(sizeof(NSI_REQUEST_HEADER) == 0xC, "NSI_REQUEST_HEADER size mismatch");
#endif

/**
 * The NSI_OBJECT_SECURITY_REQUEST structure selects an NSI information object and supplies its security descriptor.
 * NsiGetObjectSecurity writes SecurityDescriptorLength and, when the buffer is large enough, SecurityDescriptor.
 * NsiSetObjectSecurity reads SecurityDescriptor; a zero SecurityInformation selects DACL_SECURITY_INFORMATION.
 */
typedef struct _NSI_OBJECT_SECURITY_REQUEST
{
    NSI_REQUEST_HEADER Header;                  // Module and object identity of the information object.
#ifdef _WIN64
    ULONG Padding;
#endif
    SECURITY_INFORMATION SecurityInformation;   // Security information flags (owner, group, DACL, or SACL).
    PSECURITY_DESCRIPTOR SecurityDescriptor;    // Buffer holding the security descriptor.
    ULONG SecurityDescriptorLength;             // Length of the security descriptor in bytes.
} NSI_OBJECT_SECURITY_REQUEST, *PNSI_OBJECT_SECURITY_REQUEST;

static_assert(sizeof(NSI_OBJECT_SECURITY_REQUEST) == 6 * sizeof(PVOID), "NSI_OBJECT_SECURITY_REQUEST size mismatch");

/**
 * The NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST structure is the input of NsiDeregisterChangeNotificationEx. It
 * cancels a notification registered with NsiRegisterChangeNotificationEx.
 */
typedef struct _NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST
{
    NSI_REQUEST_HEADER Header;          // Module and object identity of the notification.
    HANDLE NotificationHandle;          // Handle returned by the registration.
    ULONG ProcessId;                    // Process that registered the notification.
} NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST, *PNSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST) == 0x28, "NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST size mismatch");
static_assert(FIELD_OFFSET(NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST, NotificationHandle) == 0x18, "NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST.NotificationHandle offset mismatch");
#else
static_assert(sizeof(NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST) == 0x14, "NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST size mismatch");
static_assert(FIELD_OFFSET(NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST, NotificationHandle) == 0xC, "NSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST.NotificationHandle offset mismatch");
#endif

/**
 * The NSI_REQUEST_HEADER structure is the common identity prefix of extended NSI requests.
 */
/**
 * The NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX structure is the input of NsiEnumerateObjectsAllParametersEx. It
 * describes up to four parallel tables (key, read/write, read-only dynamic, read-only static) that the provider fills with
 * one row per object; on input Count is the number of rows the tables can hold, on output the number returned.
 */
typedef struct _NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX
{
    ULONG_PTR MustBeZero;               // Must be zero.
    NSI_REQUEST_HEADER RequestHeader;   // Module and object identity of the request.
    NSI_STORE Store;                    // NsiPersistent, NsiActive or NsiCurrent (NsiBoth is rejected)
    NSI_GET_ACTION Action;              // NsiGetFirst or NsiGetNext only
    PVOID KeyTable;                     // Table that receives the object keys.
    ULONG KeyEntrySize;                 // Size of one KeyTable entry in bytes.
    PVOID ReadWriteTable;               // Table that receives the read/write rows.
    ULONG ReadWriteEntrySize;           // Size of one ReadWriteTable entry in bytes.
    PVOID DynamicTable;                 // Table that receives the read-only dynamic rows.
    ULONG DynamicEntrySize;             // Size of one DynamicTable entry in bytes.
    PVOID StaticTable;                  // Table that receives the read-only static rows.
    ULONG StaticEntrySize;              // Size of one StaticTable entry in bytes.
#ifdef _WIN64
    ULONG Reserved64;                   // alignment padding (x64 only); nothing reads or writes it
#endif
    ULONG Count;
#ifdef _WIN64
    ULONG Reserved6C;                   // alignment padding (x64 only); nothing reads or writes it
#endif
} NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, *PNSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX;

static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, MustBeZero) == 0, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.MustBeZero offset mismatch");
static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, RequestHeader) == sizeof(ULONG_PTR), "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.RequestHeader offset mismatch");
#ifdef _WIN64
static_assert(sizeof(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX) == 0x70, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX size mismatch");
static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, Store) == 0x20, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.Store offset mismatch");
static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, Action) == 0x24, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.Action offset mismatch");
static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, KeyTable) == 0x28, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.KeyTable offset mismatch");
#else
static_assert(sizeof(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX) == 0x3C, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX size mismatch");
static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, Store) == 0x10, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.Store offset mismatch");
static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, Action) == 0x14, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.Action offset mismatch");
static_assert(FIELD_OFFSET(NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX, KeyTable) == 0x18, "NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.KeyTable offset mismatch");
#endif

// GetPerTcpConnectionEStats/SetPerTcpConnectionEStats block versions for the tcpestats.h structures; only v0 exists.
#define NSI_ESTATS_SYN_OPTS_ROS_VERSION 0   // TCP_ESTATS_SYN_OPTS_ROS_v0
#define NSI_ESTATS_DATA_RW_VERSION 0        // TCP_ESTATS_DATA_RW_v0
#define NSI_ESTATS_DATA_ROD_VERSION 0       // TCP_ESTATS_DATA_ROD_v0
#define NSI_ESTATS_SND_CONG_ROS_VERSION 0   // TCP_ESTATS_SND_CONG_ROS_v0
#define NSI_ESTATS_SND_CONG_ROD_VERSION 0   // TCP_ESTATS_SND_CONG_ROD_v0

/**
 * The NSI_ESTATS_REC_ROD_INTERNAL structure is the read-only dynamic block of the receive extended statistics of a TCP
 * connection (TcpConnectionEstatsRec). GetPerTcpConnectionEStats converts it to TCP_ESTATS_REC_ROD_v0.
 */
typedef struct _NSI_ESTATS_REC_ROD_INTERNAL
{
    ULONG CurRwinSent;                  // Current receive window sent (TCP_ESTATS_REC_ROD.CurRwinSent).
    ULONG MaxRwinSent;                  // Maximum receive window sent (TCP_ESTATS_REC_ROD.MaxRwinSent).
    ULONG MinRwinSent;                  // Minimum receive window sent (TCP_ESTATS_REC_ROD.MinRwinSent).
    ULONG LimRwin;                      // Receive window limit (TCP_ESTATS_REC_ROD.LimRwin).
    ULONG DupAckEpisodes;               // Duplicate ACK episodes (TCP_ESTATS_REC_ROD.DupAckEpisodes).
    ULONG DupAcksOut;                   // Duplicate ACKs sent (TCP_ESTATS_REC_ROD.DupAcksOut).
    ULONG CeRcvd;                       // Segments received with the ECN CE mark (TCP_ESTATS_REC_ROD.CeRcvd).
    ULONG EcnSent;                      // ECN-capable segments sent (TCP_ESTATS_REC_ROD.EcnSent).
    ULONG EcnNoncesRcvd;                // ECN nonces received (TCP_ESTATS_REC_ROD.EcnNoncesRcvd).
    ULONG CurReasmQueue;                // Current reassembly queue length (TCP_ESTATS_REC_ROD.CurReasmQueue).
    ULONG MaxReasmQueue;                // Maximum reassembly queue length (TCP_ESTATS_REC_ROD.MaxReasmQueue).
    ULONG CurAppRQueue;                 // Current application receive queue length (TCP_ESTATS_REC_ROD.CurAppRQueue).
    ULONG MaxAppRQueue;                 // Maximum application receive queue length (TCP_ESTATS_REC_ROD.MaxAppRQueue).
    ULONG WinScaleSent;                 // Window scale factor sent (TCP_ESTATS_REC_ROD.WinScaleSent).
} NSI_ESTATS_REC_ROD_INTERNAL, *PNSI_ESTATS_REC_ROD_INTERNAL;

static_assert(sizeof(NSI_ESTATS_REC_ROD_INTERNAL) == 56, "Unexpected internal REC ROD size");

#define NSI_ESTATS_SND_CONG_RW_VERSION 0

/**
 * The NSI_ESTATS_SND_CONG_RW_v0 structure is the read/write block of the send-congestion extended statistics of a TCP
 * connection. Setting EnableCollection starts or stops collection (SetPerTcpConnectionEStats).
 */
typedef struct _NSI_ESTATS_SND_CONG_RW_v0
{
    BOOLEAN EnableCollection;           // Non-zero to enable collection of the ESTATS counters.
} NSI_ESTATS_SND_CONG_RW_v0, *PNSI_ESTATS_SND_CONG_RW_v0;

static_assert(sizeof(NSI_ESTATS_SND_CONG_RW_v0) == 1, "Unexpected SND_CONG RW size");

/**
 * The NSI_ESTATS_TCP_KEY structure is the key that selects a TCP connection for the extended statistics (ESTATS)
 * objects. It holds both an IPv4 and an IPv6 address slot for each endpoint; only the slot matching the address family is used.
 */
typedef struct _NSI_ESTATS_TCP_KEY
{
    union
    {
        SOCKADDR_INET LocalSockaddr;
        SOCKADDR_IN LocalSockaddrV4;
        SOCKADDR_IN6 LocalSockaddrV6;
        struct
        {
            ADDRESS_FAMILY AddressFamily;
            USHORT LocalPort;
            union
            {
                IN_ADDR LocalAddressIPv4;
                IPAddr LocalAddressIPv4Value;
            } DUMMYUNIONNAME3;
            union
            {
                IN6_ADDR LocalAddressIPv6;
                IPv6Addr LocalAddressIPv6Value;
            } DUMMYUNIONNAME5;
            SCOPE_ID LocalScopeId;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    union
    {
        SOCKADDR_INET RemoteSockaddr;
        SOCKADDR_IN RemoteSockaddrV4;
        SOCKADDR_IN6 RemoteSockaddrV6;
        struct
        {
            ADDRESS_FAMILY RemoteAddressFamily;
            USHORT RemotePort;
            union
            {
                IN_ADDR RemoteAddressIPv4;
                IPAddr RemoteAddressIPv4Value;
            } DUMMYUNIONNAME4;
            union
            {
                IN6_ADDR RemoteAddressIPv6;
                IPv6Addr RemoteAddressIPv6Value;
            } DUMMYUNIONNAME6;
            SCOPE_ID RemoteScopeId;
        } DUMMYSTRUCTNAME2;
    } DUMMYUNIONNAME2;
} NSI_ESTATS_TCP_KEY, *PNSI_ESTATS_TCP_KEY;

static_assert(sizeof(NSI_ESTATS_TCP_KEY) == 56, "NSI_ESTATS_TCP_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv6Value) == FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv6), "NSI_ESTATS_TCP_KEY.RemoteAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv6Value) == FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv6), "NSI_ESTATS_TCP_KEY.LocalAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv6Value) == 0x8, "NSI_ESTATS_TCP_KEY.LocalAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv6Value) == 0x24, "NSI_ESTATS_TCP_KEY.RemoteAddressIPv6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv4Value) == 32, "NSI_ESTATS_TCP_KEY.RemoteAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv4Value) == FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv4), "NSI_ESTATS_TCP_KEY.RemoteAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv4Value) == 4, "NSI_ESTATS_TCP_KEY.LocalAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv4Value) == FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv4), "NSI_ESTATS_TCP_KEY.LocalAddressIPv4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, AddressFamily) == 0, "NSI_ESTATS_TCP_KEY.AddressFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalPort) == 2, "NSI_ESTATS_TCP_KEY.LocalPort offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv4) == 4, "NSI_ESTATS_TCP_KEY.LocalAddressIPv4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalAddressIPv6) == 8, "NSI_ESTATS_TCP_KEY.LocalAddressIPv6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalScopeId) == 24, "NSI_ESTATS_TCP_KEY.LocalScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressFamily) == 28, "NSI_ESTATS_TCP_KEY.RemoteAddressFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemotePort) == 30, "NSI_ESTATS_TCP_KEY.RemotePort offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv4) == 32, "NSI_ESTATS_TCP_KEY.RemoteAddressIPv4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteAddressIPv6) == 36, "NSI_ESTATS_TCP_KEY.RemoteAddressIPv6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteScopeId) == 52, "NSI_ESTATS_TCP_KEY.RemoteScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalSockaddr) == 0, "NSI_ESTATS_TCP_KEY.LocalSockaddr offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalSockaddrV4) == 0, "NSI_ESTATS_TCP_KEY.LocalSockaddrV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, LocalSockaddrV6) == 0, "NSI_ESTATS_TCP_KEY.LocalSockaddrV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteSockaddr) == 28, "NSI_ESTATS_TCP_KEY.RemoteSockaddr offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteSockaddrV4) == 28, "NSI_ESTATS_TCP_KEY.RemoteSockaddrV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY, RemoteSockaddrV6) == 28, "NSI_ESTATS_TCP_KEY.RemoteSockaddrV6 offset mismatch");

/**
 * The NSI_ESTATS_TCP_KEY_V4 structure is the AF_INET view of NSI_ESTATS_TCP_KEY. System Informer fills it from a
 * MIB_TCPROW to query the extended statistics of an IPv4 connection.
 */
typedef struct _NSI_ESTATS_TCP_KEY_V4
{
    union
    {
        SOCKADDR_IN LocalSockaddrV4;
        struct
        {
            ADDRESS_FAMILY AddressFamily;   // AF_INET
            USHORT LocalPort;
            union
            {
                IPAddr LocalAddress;
                IN_ADDR LocalAddressV4;
            } DUMMYUNIONNAME3;
            ULONG Reserved08[5];            // unused IPv6 address and scope slots of the AF_INET key; nothing reads or writes it
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    union
    {
        SOCKADDR_IN RemoteSockaddrV4;
        struct
        {
            ADDRESS_FAMILY RemoteAddressFamily; // AF_INET
            USHORT RemotePort;
            union
            {
                IPAddr RemoteAddress;
                IN_ADDR RemoteAddressV4;
            } DUMMYUNIONNAME4;
            ULONG Reserved24[5];            // unused IPv6 address and scope slots of the AF_INET key; nothing reads or writes it
        } DUMMYSTRUCTNAME2;
    } DUMMYUNIONNAME2;
} NSI_ESTATS_TCP_KEY_V4, *PNSI_ESTATS_TCP_KEY_V4;

static_assert(sizeof(NSI_ESTATS_TCP_KEY_V4) == 0x38, "NSI_ESTATS_TCP_KEY_V4 size mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, RemoteAddressFamily) == 0x1C, "NSI_ESTATS_TCP_KEY_V4.RemoteAddressFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, LocalAddressV4) == 4, "NSI_ESTATS_TCP_KEY_V4.LocalAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, RemoteAddressV4) == 32, "NSI_ESTATS_TCP_KEY_V4.RemoteAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, AddressFamily) == 0, "NSI_ESTATS_TCP_KEY_V4.AddressFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, LocalPort) == 2, "NSI_ESTATS_TCP_KEY_V4.LocalPort offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, LocalAddress) == 4, "NSI_ESTATS_TCP_KEY_V4.LocalAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, Reserved08) == 8, "NSI_ESTATS_TCP_KEY_V4.Reserved08 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, RemoteAddressFamily) == 28, "NSI_ESTATS_TCP_KEY_V4.RemoteAddressFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, RemotePort) == 30, "NSI_ESTATS_TCP_KEY_V4.RemotePort offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, RemoteAddress) == 32, "NSI_ESTATS_TCP_KEY_V4.RemoteAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, Reserved24) == 36, "NSI_ESTATS_TCP_KEY_V4.Reserved24 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, LocalSockaddrV4) == 0, "NSI_ESTATS_TCP_KEY_V4.LocalSockaddrV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_ESTATS_TCP_KEY_V4, RemoteSockaddrV4) == 28, "NSI_ESTATS_TCP_KEY_V4.RemoteSockaddrV4 offset mismatch");

/**
 * The NSI_EX_REQUEST_COMMON structure is the header shared by the *Ex request blocks that nsi.dll passes to netio.sys
 * (NsiGetParameterEx, NsiGetAllParametersEx, NsiSetParameterEx, NsiSetAllParametersEx). It selects the module, object and
 * store, and the get or set action.
 */
typedef struct _NSI_EX_REQUEST_COMMON
{
    ULONG_PTR MustBeZero;               // Must be zero.
    NSI_REQUEST_HEADER RequestHeader;   // Module and object identity of the request.
    NSI_STORE Store;                    // Store the request reads or writes (persistent, active, or current).
    union
    {
        NSI_GET_ACTION GetAction;       // get/enumerate requests
        NSI_SET_ACTION SetAction;       // set requests
    } DUMMYUNIONNAME2;
} NSI_EX_REQUEST_COMMON, *PNSI_EX_REQUEST_COMMON;

static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, MustBeZero) == 0, "NSI_EX_REQUEST_COMMON.MustBeZero offset mismatch");
static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, RequestHeader) == sizeof(ULONG_PTR), "NSI_EX_REQUEST_COMMON.RequestHeader offset mismatch");
#ifdef _WIN64
static_assert(sizeof(NSI_EX_REQUEST_COMMON) == 0x28, "NSI_EX_REQUEST_COMMON size mismatch");
static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, Store) == 0x20, "NSI_EX_REQUEST_COMMON.Store offset mismatch");
static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, GetAction) == 0x24, "NSI_EX_REQUEST_COMMON.GetAction offset mismatch");
static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, SetAction) == 0x24, "NSI_EX_REQUEST_COMMON.SetAction offset mismatch");
#else
static_assert(sizeof(NSI_EX_REQUEST_COMMON) == 0x18, "NSI_EX_REQUEST_COMMON size mismatch");
static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, Store) == 0x10, "NSI_EX_REQUEST_COMMON.Store offset mismatch");
static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, GetAction) == 0x14, "NSI_EX_REQUEST_COMMON.GetAction offset mismatch");
static_assert(FIELD_OFFSET(NSI_EX_REQUEST_COMMON, SetAction) == 0x14, "NSI_EX_REQUEST_COMMON.SetAction offset mismatch");
#endif

/**
 * The NSI_PERSISTENT_GET_REQUEST structure is the IOCTL request for persistent parameter data and its mask.
 */
typedef struct _NSI_PERSISTENT_GET_REQUEST
{
    ULONG_PTR MustBeZero;               // Must be zero.
    NSI_REQUEST_HEADER RequestHeader;   // Module and object identity of the request.
    PVOID Key;                          // Key of the persistent setting.
    ULONG KeySize;                      // Size of Key in bytes.
    PVOID ParameterData;                // Buffer that receives the parameter data.
    PVOID ParameterMask;                // Buffer that receives the parameter mask.
    ULONG ParameterDataSize;            // Size of ParameterData in bytes.

#ifdef _WIN64
    ULONG Reserved44;
#endif

} NSI_PERSISTENT_GET_REQUEST, *PNSI_PERSISTENT_GET_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_PERSISTENT_GET_REQUEST) == 0x48, "NSI_PERSISTENT_GET_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_PERSISTENT_GET_REQUEST) == 0x24, "NSI_PERSISTENT_GET_REQUEST size mismatch");
#endif
static_assert(FIELD_OFFSET(NSI_PERSISTENT_GET_REQUEST, MustBeZero) == 0, "NSI_PERSISTENT_GET_REQUEST.MustBeZero offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_GET_REQUEST, RequestHeader) == sizeof(ULONG_PTR), "NSI_PERSISTENT_GET_REQUEST.RequestHeader offset mismatch");
#ifdef _WIN64
static_assert(FIELD_OFFSET(NSI_PERSISTENT_GET_REQUEST, Key) == 0x20, "NSI_PERSISTENT_GET_REQUEST.Key offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_GET_REQUEST, KeySize) == 0x28, "NSI_PERSISTENT_GET_REQUEST.KeySize offset mismatch");
#else
static_assert(FIELD_OFFSET(NSI_PERSISTENT_GET_REQUEST, Key) == 0x10, "NSI_PERSISTENT_GET_REQUEST.Key offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_GET_REQUEST, KeySize) == 0x14, "NSI_PERSISTENT_GET_REQUEST.KeySize offset mismatch");
#endif

/**
 * The NSI_PERSISTENT_SET_REQUEST structure is the IOCTL request to change persistent parameter data and its mask.
 */
typedef struct _NSI_PERSISTENT_SET_REQUEST
{
    ULONG_PTR MustBeZero;               // Must be zero.
    NSI_REQUEST_HEADER RequestHeader;   // Module and object identity of the request.
    NSI_SET_ACTION Action;              // Set action (set, create, or delete).
    PVOID Key;                          // Key of the persistent setting.
    ULONG KeySize;                      // Size of Key in bytes.
    PVOID ParameterData;                // Parameter data to write.
    PVOID ParameterMask;                // Parameter mask to apply.
    ULONG ParameterDataSize;            // Size of ParameterData in bytes.

#ifdef _WIN64
    ULONG Reserved4C;
#endif

} NSI_PERSISTENT_SET_REQUEST, *PNSI_PERSISTENT_SET_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_PERSISTENT_SET_REQUEST) == 0x50, "NSI_PERSISTENT_SET_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_PERSISTENT_SET_REQUEST) == 0x28, "NSI_PERSISTENT_SET_REQUEST size mismatch");
#endif
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, MustBeZero) == 0, "NSI_PERSISTENT_SET_REQUEST.MustBeZero offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, RequestHeader) == sizeof(ULONG_PTR), "NSI_PERSISTENT_SET_REQUEST.RequestHeader offset mismatch");
#ifdef _WIN64
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, Action) == 0x20, "NSI_PERSISTENT_SET_REQUEST.Action offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, Key) == 0x28, "NSI_PERSISTENT_SET_REQUEST.Key offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, KeySize) == 0x30, "NSI_PERSISTENT_SET_REQUEST.KeySize offset mismatch");
#else
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, Action) == 0x10, "NSI_PERSISTENT_SET_REQUEST.Action offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, Key) == 0x14, "NSI_PERSISTENT_SET_REQUEST.Key offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_SET_REQUEST, KeySize) == 0x18, "NSI_PERSISTENT_SET_REQUEST.KeySize offset mismatch");
#endif

/**
 * The NSI_PERSISTENT_ENUMERATE_REQUEST structure is the IOCTL request to enumerate persistent parameter data and masks.
 */
typedef struct _NSI_PERSISTENT_ENUMERATE_REQUEST
{
    ULONG_PTR MustBeZero;               // Must be zero.
    NSI_REQUEST_HEADER RequestHeader;   // Module and object identity of the request.
    NSI_GET_ACTION Action;              // Get action (first or next).
    PVOID KeyTable;                     // Table that receives the setting keys.
    ULONG KeyEntrySize;                 // Size of one KeyTable entry in bytes.
    PVOID ParameterDataTable;           // Table that receives the parameter data.
    PVOID ParameterMaskTable;           // Table that receives the parameter masks.
    ULONG ParameterDataEntrySize;       // Size of one ParameterDataTable entry in bytes.
#ifdef _WIN64
    ULONG Reserved4C;
#endif
    ULONG Count;                        // Rows the tables hold on input; rows returned on output.
#ifdef _WIN64
    ULONG Reserved54;
#endif
} NSI_PERSISTENT_ENUMERATE_REQUEST, *PNSI_PERSISTENT_ENUMERATE_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_PERSISTENT_ENUMERATE_REQUEST) == 0x58, "NSI_PERSISTENT_ENUMERATE_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_PERSISTENT_ENUMERATE_REQUEST) == 0x2C, "NSI_PERSISTENT_ENUMERATE_REQUEST size mismatch");
#endif
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, MustBeZero) == 0, "NSI_PERSISTENT_ENUMERATE_REQUEST.MustBeZero offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, RequestHeader) == sizeof(ULONG_PTR), "NSI_PERSISTENT_ENUMERATE_REQUEST.RequestHeader offset mismatch");
#ifdef _WIN64
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, Action) == 0x20, "NSI_PERSISTENT_ENUMERATE_REQUEST.Action offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, KeyTable) == 0x28, "NSI_PERSISTENT_ENUMERATE_REQUEST.KeyTable offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, KeyEntrySize) == 0x30, "NSI_PERSISTENT_ENUMERATE_REQUEST.KeyEntrySize offset mismatch");
#else
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, Action) == 0x10, "NSI_PERSISTENT_ENUMERATE_REQUEST.Action offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, KeyTable) == 0x14, "NSI_PERSISTENT_ENUMERATE_REQUEST.KeyTable offset mismatch");
static_assert(FIELD_OFFSET(NSI_PERSISTENT_ENUMERATE_REQUEST, KeyEntrySize) == 0x18, "NSI_PERSISTENT_ENUMERATE_REQUEST.KeyEntrySize offset mismatch");
#endif

#if defined(_WIN64)
static_assert(sizeof(NSI_PERSISTENT_GET_REQUEST) == 0x48, "NSI_PERSISTENT_GET_REQUEST size mismatch");
static_assert(sizeof(NSI_PERSISTENT_SET_REQUEST) == 0x50, "NSI_PERSISTENT_SET_REQUEST size mismatch");
static_assert(sizeof(NSI_PERSISTENT_ENUMERATE_REQUEST) == 0x58, "NSI_PERSISTENT_ENUMERATE_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_PERSISTENT_GET_REQUEST) == 0x24, "NSI_PERSISTENT_GET_REQUEST size mismatch");
static_assert(sizeof(NSI_PERSISTENT_SET_REQUEST) == 0x28, "NSI_PERSISTENT_SET_REQUEST size mismatch");
static_assert(sizeof(NSI_PERSISTENT_ENUMERATE_REQUEST) == 0x2C, "NSI_PERSISTENT_ENUMERATE_REQUEST size mismatch");
#endif

/**
 * The NSI_GET_ALL_PARAMETERS_EX_REQUEST structure is the input of NsiGetAllParametersEx. It reads the read/write,
 * read-only dynamic and read-only static blocks of one object in a single call; any buffer may be NULL.
 * \remarks Nsi.dll fails the call with STATUS_INVALID_PARAMETER if the provider returns a read/write block smaller than ReadWriteBufferSize.
 */
typedef struct _NSI_GET_ALL_PARAMETERS_EX_REQUEST
{
    NSI_EX_REQUEST_COMMON Header;       // Common request header (module, object, store, and action).
    PVOID Key;                          // Key of the object.
    ULONG KeySize;                      // Size of Key in bytes.
    PVOID ReadWriteBuffer;              // Buffer that receives the read/write block.
    ULONG ReadWriteBufferSize;          // Size of ReadWriteBuffer in bytes.
    PVOID DynamicBuffer;                // Buffer that receives the read-only dynamic block.
    ULONG DynamicBufferSize;            // Size of DynamicBuffer in bytes.
    PVOID StaticBuffer;                 // Buffer that receives the read-only static block.
    ULONG StaticBufferSize;             // Size of StaticBuffer in bytes.
#ifdef _WIN64
    ULONG Reserved64;                   // alignment padding (x64 only); nothing reads or writes it
#endif
} NSI_GET_ALL_PARAMETERS_EX_REQUEST, *PNSI_GET_ALL_PARAMETERS_EX_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_GET_ALL_PARAMETERS_EX_REQUEST) == 0x68, "NSI_GET_ALL_PARAMETERS_EX_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_GET_ALL_PARAMETERS_EX_REQUEST) == 0x38, "NSI_GET_ALL_PARAMETERS_EX_REQUEST size mismatch");
#endif

/**
 * The NSI_GET_PARAMETER_EX_REQUEST structure is the input of NsiGetParameterEx. It reads BufferLength bytes at
 * ParameterOffset of one block (ParameterType) of one object, for example a single interface's alias.
 */
typedef struct _NSI_GET_PARAMETER_EX_REQUEST
{
    NSI_EX_REQUEST_COMMON Header;       // Common request header (module, object, store, and action).
    PVOID Key;                          // Key of the object.
    ULONG KeySize;                      // Size of Key in bytes.
#ifdef _WIN64
    ULONG Reserved34;                   // alignment padding (x64 only); nothing reads or writes it
#endif
    NSI_PARAMETER_TYPE ParameterType;   // Parameter block to read (read/write, read-only dynamic, or read-only static).
    PVOID Buffer;                       // Buffer that receives the parameter bytes.
    ULONG BufferLength;                 // in: size of Buffer (also used as the IOCTL output length); out: bytes returned
    ULONG ParameterOffset;              // byte offset of the field within the ParameterType row
} NSI_GET_PARAMETER_EX_REQUEST, *PNSI_GET_PARAMETER_EX_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_GET_PARAMETER_EX_REQUEST) == 0x50, "NSI_GET_PARAMETER_EX_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_GET_PARAMETER_EX_REQUEST) == 0x30, "NSI_GET_PARAMETER_EX_REQUEST size mismatch");
#endif

/**
 * The MIB_IP_ANYCAST_KEY_ROW_V4 structure is the key of an IPv4 anycast address (NPI_MS_IPV4_MODULEID,
 * NsiIpObjectAnycastAddress). IP Helper converts it to MIB_ANYCASTIPADDRESS_ROW.
 */
typedef struct _MIB_IP_ANYCAST_KEY_ROW_V4
{
    NET_LUID InterfaceLuid;             // Interface that owns the anycast address.
    union
    {
        IN_ADDR Address;
        IPAddr AddressValue;
    } DUMMYUNIONNAME;
    UCHAR Reserved[4];              // alignment padding; nothing reads or writes it
} MIB_IP_ANYCAST_KEY_ROW_V4, *PMIB_IP_ANYCAST_KEY_ROW_V4;

static_assert(sizeof(MIB_IP_ANYCAST_KEY_ROW_V4) == 0x10, "MIB_IP_ANYCAST_KEY_ROW_V4 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ANYCAST_KEY_ROW_V4, AddressValue) == FIELD_OFFSET(MIB_IP_ANYCAST_KEY_ROW_V4, Address), "MIB_IP_ANYCAST_KEY_ROW_V4.AddressValue offset mismatch");

/**
 * The MIB_IP_ANYCAST_KEY_ROW_V6 structure is the key of an IPv6 anycast address (NPI_MS_IPV6_MODULEID, NsiIpObjectAnycastAddress).
 */
typedef struct _MIB_IP_ANYCAST_KEY_ROW_V6
{
    NET_LUID InterfaceLuid;             // Interface that owns the anycast address.
    union
    {
        IN6_ADDR Address;
        IPv6Addr AddressValue;
    } DUMMYUNIONNAME;
} MIB_IP_ANYCAST_KEY_ROW_V6, *PMIB_IP_ANYCAST_KEY_ROW_V6;

static_assert(sizeof(MIB_IP_ANYCAST_KEY_ROW_V6) == 0x18, "MIB_IP_ANYCAST_KEY_ROW_V6 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ANYCAST_KEY_ROW_V6, AddressValue) == FIELD_OFFSET(MIB_IP_ANYCAST_KEY_ROW_V6, Address), "MIB_IP_ANYCAST_KEY_ROW_V6.AddressValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ANYCAST_KEY_ROW_V6, AddressValue) == 0x8, "MIB_IP_ANYCAST_KEY_ROW_V6.AddressValue offset mismatch");

/**
 * The MIB_IP_NEIGHBOR_DYNAMIC_ROW structure is the read-only dynamic row of a neighbor (NsiIpObjectNeighbor), that is an
 * ARP (IPv4) or neighbor discovery (IPv6) cache entry. IP Helper converts it to MIB_IPNET_ROW2.
 */
typedef struct _MIB_IP_NEIGHBOR_DYNAMIC_ROW
{
    NL_NEIGHBOR_STATE State;                // Neighbor reachability state (MIB_IPNET_ROW2.State).
    ULONG ReachabilityTime;                 // MIB_IPNET_ROW2.ReachabilityTime (LastReachable/LastUnreachable)
    BOOLEAN IsRouter;                       // MIB_IPNET_ROW2.IsRouter
    BOOLEAN IsUnreachable;                  // MIB_IPNET_ROW2.IsUnreachable
    USHORT PhysicalAddressLength;           // Length in bytes of the neighbor physical address (MIB_IPNET_ROW2.PhysicalAddressLength).
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment that owns the neighbor entry.
} MIB_IP_NEIGHBOR_DYNAMIC_ROW, *PMIB_IP_NEIGHBOR_DYNAMIC_ROW;

static_assert(sizeof(MIB_IP_NEIGHBOR_DYNAMIC_ROW) == 0x10, "MIB_IP_NEIGHBOR_DYNAMIC_ROW size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_NEIGHBOR_DYNAMIC_ROW, PhysicalAddressLength) == 0x0A, "MIB_IP_NEIGHBOR_DYNAMIC_ROW address length offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_NEIGHBOR_DYNAMIC_ROW, CompartmentId) == 0x0C, "MIB_IP_NEIGHBOR_DYNAMIC_ROW compartment offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_NEIGHBOR_DYNAMIC_ROW, IsUnreachable) == 0x09, "MIB_IP_NEIGHBOR_DYNAMIC_ROW.IsUnreachable offset mismatch");

/**
 * The MIB_IP_NEIGHBOR_KEY_ROW_V4 structure is the key of an IPv4 neighbor (NPI_MS_IPV4_MODULEID, NsiIpObjectNeighbor).
 * \remarks Tcpip copies only the address length of Address.
 */
typedef struct _MIB_IP_NEIGHBOR_KEY_ROW_V4
{
    NET_LUID InterfaceLuid;         // IP interface.
    NET_LUID SubInterfaceLuid;      // Sub-interface the neighbor was resolved on (tcpip!IppFindSubInterfaceByLuid).
    union
    {
        IN_ADDR Address;
        IPAddr AddressValue;
    } DUMMYUNIONNAME;
    UCHAR Reserved[4];              // alignment padding; nothing reads or writes it
} MIB_IP_NEIGHBOR_KEY_ROW_V4, *PMIB_IP_NEIGHBOR_KEY_ROW_V4;

static_assert(sizeof(MIB_IP_NEIGHBOR_KEY_ROW_V4) == 0x18, "MIB_IP_NEIGHBOR_KEY_ROW_V4 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_NEIGHBOR_KEY_ROW_V4, Address) == 0x10, "MIB_IP_NEIGHBOR_KEY_ROW_V4.Address offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_NEIGHBOR_KEY_ROW_V4, AddressValue) == FIELD_OFFSET(MIB_IP_NEIGHBOR_KEY_ROW_V4, Address), "MIB_IP_NEIGHBOR_KEY_ROW_V4.AddressValue offset mismatch");

/**
 * The MIB_IP_NEIGHBOR_KEY_ROW_V6 structure is the key of an IPv6 neighbor (NPI_MS_IPV6_MODULEID, NsiIpObjectNeighbor).
 */
typedef struct _MIB_IP_NEIGHBOR_KEY_ROW_V6
{
    NET_LUID InterfaceLuid;         // IP interface.
    NET_LUID SubInterfaceLuid;      // Sub-interface the neighbor was resolved on (tcpip!IppFindSubInterfaceByLuid).
    union
    {
        IN6_ADDR Address;
        IPv6Addr AddressValue;
    } DUMMYUNIONNAME;
} MIB_IP_NEIGHBOR_KEY_ROW_V6, *PMIB_IP_NEIGHBOR_KEY_ROW_V6;

static_assert(sizeof(MIB_IP_NEIGHBOR_KEY_ROW_V6) == 0x20, "MIB_IP_NEIGHBOR_KEY_ROW_V6 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_NEIGHBOR_KEY_ROW_V6, AddressValue) == FIELD_OFFSET(MIB_IP_NEIGHBOR_KEY_ROW_V6, Address), "MIB_IP_NEIGHBOR_KEY_ROW_V6.AddressValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_NEIGHBOR_KEY_ROW_V6, AddressValue) == 0x10, "MIB_IP_NEIGHBOR_KEY_ROW_V6.AddressValue offset mismatch");

/**
 * The MIB_IP_NEIGHBOR_RW_ROW structure is the read/write row of a neighbor (NsiIpObjectNeighbor): its link-layer
 * address. The valid length is MIB_IP_NEIGHBOR_DYNAMIC_ROW.PhysicalAddressLength. CreateIpNetEntry2/SetIpNetEntry2 write it.
 */
typedef struct _MIB_IP_NEIGHBOR_RW_ROW
{
    UCHAR PhysicalAddress[IF_MAX_PHYS_ADDRESS_LENGTH]; // Physical (link-layer) address of the neighbor (MIB_IPNET_ROW2.PhysicalAddress).
} MIB_IP_NEIGHBOR_RW_ROW, *PMIB_IP_NEIGHBOR_RW_ROW;

static_assert(sizeof(MIB_IP_NEIGHBOR_RW_ROW) == 0x20, "MIB_IP_NEIGHBOR_RW_ROW size mismatch");

/**
 * The MIB_IP_NEIGHBOR_STATIC_ROW structure is the read-only static row of a neighbor (NsiIpObjectNeighbor).
 */
typedef struct _MIB_IP_NEIGHBOR_STATIC_ROW
{
    NET_IFINDEX InterfaceIndex;             // IP interface index (tcpip!IppFillNeighborParametersUnderLock; MIB_IPNET_ROW2.InterfaceIndex).
} MIB_IP_NEIGHBOR_STATIC_ROW, *PMIB_IP_NEIGHBOR_STATIC_ROW;

static_assert(sizeof(MIB_IP_NEIGHBOR_STATIC_ROW) == 4, "MIB_IP_NEIGHBOR_STATIC_ROW size mismatch");

/**
 * The MIB_IP_ROUTE_DYNAMIC_ROW_V4 structure is the read-only dynamic row of an IPv4 route (NsiIpObjectRoute). Age is
 * MIB_IPFORWARD_ROW2.Age (seconds since the route was added); tcpip copies route object dwords at +0x8C, +0x90, and
 * +0x94 into the first three InternalState dwords (IppFillUnicastRouteData). The first dword is the route's active-path
 * count (IppSetRouteInPath). The third dword (route +0x94) counts suspect-path reports in
 * IpNlpSuspectPathReachability and may be decremented when a path detaches in DGD state 0. The second dword
 * (route +0x90) participates with the active-path and suspect-path counts in the DGD threshold ratio, and increments when a
 * qualifying suspect path detaches in IppSetRouteInPath. IpNlpSuspectPathReachability clears both counters together.
 * IppGetRouteState observes states 0, 1, and 2; states 1 and 2 age into one another
 * using configurable timeouts, while forward-reachability confirmation resets the state to 0. The public meanings of
 * states 1/2 are not established. The family-sized first-hop address follows the counters.
 */
typedef struct _MIB_IP_ROUTE_DYNAMIC_ROW_V4
{
    ULONG Age;                              // Age of the route in seconds.
    union
    {
        UCHAR InternalState[16];
        struct
        {
            ULONG ActivePathCount;
            ULONG DetachedSuspectPathCount;    // Qualifying suspect paths retained in the DGD threshold calculation.
            ULONG SuspectPathCount;
            IN_ADDR FirstHopAddress;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} MIB_IP_ROUTE_DYNAMIC_ROW_V4, *PMIB_IP_ROUTE_DYNAMIC_ROW_V4;

static_assert(sizeof(MIB_IP_ROUTE_DYNAMIC_ROW_V4) == 0x14, "NSI_IP_ROUTE_DYNAMIC_ROW_V4 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V4, InternalState) == 0x4, "MIB_IP_ROUTE_DYNAMIC_ROW_V4.InternalState offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V4, ActivePathCount) == 0x4, "MIB_IP_ROUTE_DYNAMIC_ROW_V4.ActivePathCount offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V4, DetachedSuspectPathCount) == 0x8, "MIB_IP_ROUTE_DYNAMIC_ROW_V4.DetachedSuspectPathCount offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V4, SuspectPathCount) == 0xC, "MIB_IP_ROUTE_DYNAMIC_ROW_V4.SuspectPathCount offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V4, FirstHopAddress) == 0x10, "MIB_IP_ROUTE_DYNAMIC_ROW_V4.FirstHopAddress offset mismatch");

/**
 * The MIB_IP_ROUTE_DYNAMIC_ROW_V6 structure is the IPv6 counterpart of MIB_IP_ROUTE_DYNAMIC_ROW_V4.
 */
typedef struct _MIB_IP_ROUTE_DYNAMIC_ROW_V6
{
    ULONG Age;                              // Age of the route in seconds.
    union
    {
        UCHAR InternalState[28];
        struct
        {
            ULONG ActivePathCount;
            ULONG DetachedSuspectPathCount;    // Qualifying suspect paths retained in the DGD threshold calculation.
            ULONG SuspectPathCount;
            IN6_ADDR FirstHopAddress;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} MIB_IP_ROUTE_DYNAMIC_ROW_V6, *PMIB_IP_ROUTE_DYNAMIC_ROW_V6;

static_assert(sizeof(MIB_IP_ROUTE_DYNAMIC_ROW_V6) == 0x20, "MIB_IP_ROUTE_DYNAMIC_ROW_V6 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V6, InternalState) == 0x4, "MIB_IP_ROUTE_DYNAMIC_ROW_V6.InternalState offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V6, ActivePathCount) == 0x4, "MIB_IP_ROUTE_DYNAMIC_ROW_V6.ActivePathCount offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V6, DetachedSuspectPathCount) == 0x8, "MIB_IP_ROUTE_DYNAMIC_ROW_V6.DetachedSuspectPathCount offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V6, SuspectPathCount) == 0xC, "MIB_IP_ROUTE_DYNAMIC_ROW_V6.SuspectPathCount offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_ROUTE_DYNAMIC_ROW_V6, FirstHopAddress) == 0x10, "MIB_IP_ROUTE_DYNAMIC_ROW_V6.FirstHopAddress offset mismatch");

/**
 * The MIB_IP_ROUTE_STATIC_ROW structure is the read-only static row of a unicast route (NsiIpObjectRoute).
 */
typedef struct _MIB_IP_ROUTE_STATIC_ROW
{
    NL_ROUTE_ORIGIN Origin;         // MIB_IPFORWARD_ROW2.Origin
    NET_IFINDEX InterfaceIndex;     // MIB_IPFORWARD_ROW2.InterfaceIndex
} MIB_IP_ROUTE_STATIC_ROW, *PMIB_IP_ROUTE_STATIC_ROW;

static_assert(sizeof(MIB_IP_ROUTE_STATIC_ROW) == 8, "MIB_IP_ROUTE_STATIC_ROW size mismatch");

/**
 * The MIB_IP_UNICAST_DYNAMIC_ROW structure is the read-only dynamic row of a unicast address
 * (NsiIpObjectUnicastAddress): the address scope and duplicate address detection state (MIB_UNICASTIPADDRESS_ROW ScopeId and DadState).
 */
typedef struct _MIB_IP_UNICAST_DYNAMIC_ROW
{
    SCOPE_ID ScopeId;                   // Scope of the unicast address.
    NL_DAD_STATE DadState;              // Duplicate address detection state (MIB_UNICASTIPADDRESS_ROW.DadState).
} MIB_IP_UNICAST_DYNAMIC_ROW, *PMIB_IP_UNICAST_DYNAMIC_ROW;

static_assert(sizeof(MIB_IP_UNICAST_DYNAMIC_ROW) == 8, "MIB_IP_UNICAST_DYNAMIC_ROW size mismatch");

/**
 * The MIB_IP_UNICAST_RW_ROW structure is the read/write parameter block of a unicast address
 * (NsiIpObjectUnicastAddress). On a set, 0xFF (BOOLEAN) or 0xFFFFFFFF (ULONG) leaves a field unchanged.
 */
typedef struct _MIB_IP_UNICAST_RW_ROW
{
    ULONG PreferredLifetime;            // Seconds until the address stops being preferred (MIB_UNICASTIPADDRESS_ROW.PreferredLifetime).
    ULONG ValidLifetime;                // Seconds until the address becomes invalid (MIB_UNICASTIPADDRESS_ROW.ValidLifetime).
    NL_PREFIX_ORIGIN PrefixOrigin;      // How the prefix was learned: manual, well-known, DHCP, router advertisement, or other.
    NL_SUFFIX_ORIGIN SuffixOrigin;      // How the interface identifier was created: manual, well-known, DHCP, link layer, random, or other.
    UCHAR OnLinkPrefixLength;           // Length in bits of the on-link prefix (MIB_UNICASTIPADDRESS_ROW.OnLinkPrefixLength).
    BOOLEAN SkipAsSource;               // Non-zero excludes the address from source address selection (MIB_UNICASTIPADDRESS_ROW.SkipAsSource).
    USHORT Reserved;                    // alignment padding; nothing reads or writes it
    ULONG SourcePreference;             // Best-effort name: stored in the address; changing it invalidates the destination cache, so it influences source address selection. IP Helper does not expose it.
    BOOLEAN SkipAsSourceOverride;       // Best-effort name: address flag 0x80; tcpip changes it only while SkipAsSource is set.
    BOOLEAN SkipDad;                    // Create only: the new address starts in IpDadStatePreferred without duplicate address detection.
    UCHAR Reserved2[2];                 // alignment padding; nothing reads or writes it
} MIB_IP_UNICAST_RW_ROW, *PMIB_IP_UNICAST_RW_ROW;

static_assert(sizeof(MIB_IP_UNICAST_RW_ROW) == 0x1C, "MIB_IP_UNICAST_RW_ROW size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_UNICAST_RW_ROW, SourcePreference) == 0x14, "MIB_IP_UNICAST_RW_ROW.SourcePreference offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_UNICAST_RW_ROW, SkipDad) == 0x19, "MIB_IP_UNICAST_RW_ROW.SkipDad offset mismatch");

/**
 * The MIB_IP_UNICAST_KEY_ROW_V4 structure is the key of an IPv4 unicast address (NPI_MS_IPV4_MODULEID,
 * NsiIpObjectUnicastAddress). IP Helper converts it to MIB_UNICASTIPADDRESS_ROW.
 */
typedef struct _MIB_IP_UNICAST_KEY_ROW_V4
{
    NET_LUID InterfaceLuid;             // Interface that owns the address.
    union
    {
        IN_ADDR Address;
        IPAddr AddressValue;
    } DUMMYUNIONNAME;
    UCHAR Reserved[4];
} MIB_IP_UNICAST_KEY_ROW_V4, *PMIB_IP_UNICAST_KEY_ROW_V4;

static_assert(sizeof(MIB_IP_UNICAST_KEY_ROW_V4) == 0x10, "MIB_IP_UNICAST_KEY_ROW_V4 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_UNICAST_KEY_ROW_V4, AddressValue) == FIELD_OFFSET(MIB_IP_UNICAST_KEY_ROW_V4, Address), "MIB_IP_UNICAST_KEY_ROW_V4.AddressValue offset mismatch");

/**
 * The MIB_IP_UNICAST_KEY_ROW_V6 structure is the key of an IPv6 unicast address (NPI_MS_IPV6_MODULEID, NsiIpObjectUnicastAddress).
 */
typedef struct _MIB_IP_UNICAST_KEY_ROW_V6
{
    NET_LUID InterfaceLuid;             // Interface that owns the address.
    union
    {
        IN6_ADDR Address;
        IPv6Addr AddressValue;
    } DUMMYUNIONNAME;
} MIB_IP_UNICAST_KEY_ROW_V6, *PMIB_IP_UNICAST_KEY_ROW_V6;

static_assert(sizeof(MIB_IP_UNICAST_KEY_ROW_V6) == 0x18, "MIB_IP_UNICAST_KEY_ROW_V6 size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_UNICAST_KEY_ROW_V6, AddressValue) == FIELD_OFFSET(MIB_IP_UNICAST_KEY_ROW_V6, Address), "MIB_IP_UNICAST_KEY_ROW_V6.AddressValue offset mismatch");
static_assert(FIELD_OFFSET(MIB_IP_UNICAST_KEY_ROW_V6, AddressValue) == 0x8, "MIB_IP_UNICAST_KEY_ROW_V6.AddressValue offset mismatch");

/**
 * The MIB_IP_UNICAST_STATIC_ROW structure is the read-only static row of a unicast address: the time the address was
 * created (MIB_UNICASTIPADDRESS_ROW.CreationTimeStamp).
 */
typedef struct _MIB_IP_UNICAST_STATIC_ROW
{
    LARGE_INTEGER CreationTimestamp;    // Time the address was created (100-nanosecond units).
} MIB_IP_UNICAST_STATIC_ROW, *PMIB_IP_UNICAST_STATIC_ROW;

static_assert(sizeof(MIB_IP_UNICAST_STATIC_ROW) == 8, "MIB_IP_UNICAST_STATIC_ROW size mismatch");
static_assert(FIELD_OFFSET(MIB_IP_UNICAST_STATIC_ROW, CreationTimestamp) == 0, "MIB_IP_UNICAST_STATIC_ROW.CreationTimestamp offset mismatch");

/**
 * The MIB_NDIS_COMPARTMENT_KEY_ROW structure is the key of an NDIS network compartment (NPI_MS_NDIS_MODULEID,
 * NsiNdisObjectCompartment). Its read/write row is NDIS_NSI_COMPARTMENT_RW.
 */
typedef struct _MIB_NDIS_COMPARTMENT_KEY_ROW
{
    NET_IF_COMPARTMENT_ID CompartmentId;
} MIB_NDIS_COMPARTMENT_KEY_ROW, *PMIB_NDIS_COMPARTMENT_KEY_ROW;

static_assert(sizeof(MIB_NDIS_COMPARTMENT_KEY_ROW) == 4, "MIB_NDIS_COMPARTMENT_KEY_ROW size mismatch");

/**
 * The NDIS_COMPARTMENT_FLAGS bits are stored in NDIS_NSI_COMPARTMENT_RW.Flags when a compartment is created through
 * NsiSetAllParameters(NPI_MS_NDIS_MODULEID, NdisNsiObjectCompartment) and copied into the ndis.sys compartment block.
 * \remarks Ndis.sys copies Flags into the compartment block only when Header.Revision >= 2.
 */
typedef enum _NDIS_COMPARTMENT_FLAGS
{
    NdisCompartmentFlagNonPersistent = 0x00000001,  // The loopback interface's NET_LUID index is allocated without being recorded in the registry (not reserved across reboots). iphlpapi.dll!CreateCompartment always sets it.
    NdisCompartmentFlagNotEnumerable = 0x00000002,  // Hidden from enumeration and from callers in other compartments.
    NdisCompartmentFlagOwnNamespace = 0x00000004    // The compartment GUID becomes its namespace GUID (callers in that namespace may access it).
} NDIS_COMPARTMENT_FLAGS;

/**
 * The MIB_NDIS_IFSTACK_KEY_ROW structure is the key of an interface stack entry (NPI_MS_NDIS_MODULEID,
 * NsiNdisObjectIfStack): one higher/lower layer relationship between two interfaces, for example a filter or a LBFO team
 * above a physical adapter. IP Helper returns it as MIB_IFSTACK_ROW (GetIfStackTable).
 */
typedef struct _MIB_NDIS_IFSTACK_KEY_ROW
{
    NET_IFINDEX HigherLayerInterfaceIndex;
    NET_IFINDEX LowerLayerInterfaceIndex;
} MIB_NDIS_IFSTACK_KEY_ROW, *PMIB_NDIS_IFSTACK_KEY_ROW;

static_assert(sizeof(MIB_NDIS_IFSTACK_KEY_ROW) == 8, "MIB_NDIS_IFSTACK_KEY_ROW size mismatch");

#ifndef NDIS_OBJECT_TYPE_NSI_NETWORK_RW_STRUCT
#define NDIS_OBJECT_TYPE_NSI_NETWORK_RW_STRUCT 0xAC // ntddndis.h
#endif
#ifndef NDIS_OBJECT_TYPE_NSI_INTERFACE_PERSIST_RW_STRUCT
#define NDIS_OBJECT_TYPE_NSI_INTERFACE_PERSIST_RW_STRUCT 0xAE // ntddndis.h
#endif

#define NDIS_NSI_NETWORK_RW_REVISION_1 1

/**
 * The NDIS_NSI_NETWORK_RW structure is the read/write parameter block of an NDIS network (NPI_MS_NDIS_MODULEID,
 * NsiNdisObjectNetwork; key: NET_IF_NETWORK_GUID).
 */
typedef struct _NDIS_NSI_NETWORK_RW
{
    NDIS_OBJECT_HEADER Header;              // Type = NDIS_OBJECT_TYPE_NSI_NETWORK_RW_STRUCT, Revision = NDIS_NSI_NETWORK_RW_REVISION_1, Size = sizeof(NDIS_NSI_NETWORK_RW).
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment the network belongs to.
    ULONG SiteId;                           // Site identifier of the network.
    IF_COUNTED_STRING NetworkName;          // Length is in bytes.
} NDIS_NSI_NETWORK_RW, *PNDIS_NSI_NETWORK_RW;

static_assert(sizeof(NDIS_NSI_NETWORK_RW) == 0x210, "NDIS_NSI_NETWORK_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_NETWORK_RW, NetworkName) == 0x0C, "NDIS_NSI_NETWORK_RW.NetworkName offset mismatch");

/**
 * The NDIS_NSI_SESSION_COMPARTMENT_KEY structure is the key of NsiNdisObjectSessionCompartment (NPI_MS_NDIS_MODULEID).
 */
typedef struct _NDIS_NSI_SESSION_COMPARTMENT_KEY
{
    ULONG SessionId;                        // Logon session ID.
} NDIS_NSI_SESSION_COMPARTMENT_KEY, *PNDIS_NSI_SESSION_COMPARTMENT_KEY;

static_assert(sizeof(NDIS_NSI_SESSION_COMPARTMENT_KEY) == 0x04, "NDIS_NSI_SESSION_COMPARTMENT_KEY size mismatch");

/**
 * The NDIS_NSI_JOB_COMPARTMENT_KEY structure is the key of NsiNdisObjectJobCompartment (NPI_MS_NDIS_MODULEID).
 */
typedef struct _NDIS_NSI_JOB_COMPARTMENT_KEY
{
    HANDLE JobHandle;                       // Job object handle in the caller's handle table; requires JOB_OBJECT_QUERY.
} NDIS_NSI_JOB_COMPARTMENT_KEY, *PNDIS_NSI_JOB_COMPARTMENT_KEY;

static_assert(sizeof(NDIS_NSI_JOB_COMPARTMENT_KEY) == sizeof(HANDLE), "NDIS_NSI_JOB_COMPARTMENT_KEY size mismatch");

/**
 * The NDIS_NSI_TIMESTAMP_ROD structure is the read-only dynamic parameter block of NsiNdisObjectTimestampConfigChange
 * (key: NET_LUID). Only NsiGetAllParameters is supported, and RW/ROS must be NULL.
 */
typedef struct _NDIS_NSI_TIMESTAMP_ROD
{
    ULONG TimestampFlags;                   // The miniport's timestamping capability/configuration flags (0 if no miniport).
} NDIS_NSI_TIMESTAMP_ROD, *PNDIS_NSI_TIMESTAMP_ROD;

static_assert(sizeof(NDIS_NSI_TIMESTAMP_ROD) == 0x04, "NDIS_NSI_TIMESTAMP_ROD size mismatch");

/**
 * The NDIS_NSI_INTERFACE_RAW_KEY structure is the key of NsiNdisObjectInterfaceRaw (NPI_MS_NDIS_MODULEID).
 * NsiNdisObjectInterfaceRaw is served by the same handlers as NsiNdisObjectInterface (get only, no enumeration),
 * so its parameter blocks are the NsiNdisObjectInterface blocks.
 */
typedef struct _NDIS_NSI_INTERFACE_RAW_KEY
{
    NET_LUID InterfaceLuid;             // LUID of the interface.
} NDIS_NSI_INTERFACE_RAW_KEY, *PNDIS_NSI_INTERFACE_RAW_KEY;

static_assert(sizeof(NDIS_NSI_INTERFACE_RAW_KEY) == 0x08, "NDIS_NSI_INTERFACE_RAW_KEY size mismatch");

typedef NDIS_NSI_INTERFACE_INFORMATION_RW NDIS_NSI_INTERFACE_RAW_RW, *PNDIS_NSI_INTERFACE_RAW_RW;
typedef NDIS_NSI_INTERFACE_INFORMATION_ROD NDIS_NSI_INTERFACE_RAW_ROD, *PNDIS_NSI_INTERFACE_RAW_ROD;
typedef NDIS_NSI_INTERFACE_INFORMATION_ROS NDIS_NSI_INTERFACE_RAW_ROS, *PNDIS_NSI_INTERFACE_RAW_ROS;

/**
 * The NDIS_NSI_INTERFACE_ENUM_RAW_KEY structure is the key of NsiNdisObjectInterfaceWithoutStatisticsRaw
 * (NPI_MS_NDIS_MODULEID). NsiNdisObjectInterfaceWithoutStatisticsRaw is served by the same handlers as
 * NsiNdisObjectInterfaceWithoutStatistics (get, get all and enumerate), so its parameter blocks are the
 * NsiNdisObjectInterfaceWithoutStatistics blocks.
 */
typedef struct _NDIS_NSI_INTERFACE_ENUM_RAW_KEY
{
    NET_LUID InterfaceLuid;             // LUID of the interface.
} NDIS_NSI_INTERFACE_ENUM_RAW_KEY, *PNDIS_NSI_INTERFACE_ENUM_RAW_KEY;

static_assert(sizeof(NDIS_NSI_INTERFACE_ENUM_RAW_KEY) == 0x08, "NDIS_NSI_INTERFACE_ENUM_RAW_KEY size mismatch");

typedef NDIS_NSI_INTERFACE_ENUM_ROD NDIS_NSI_INTERFACE_ENUM_RAW_ROD, *PNDIS_NSI_INTERFACE_ENUM_RAW_ROD;
typedef NDIS_NSI_INTERFACE_ENUM_ROS NDIS_NSI_INTERFACE_ENUM_RAW_ROS, *PNDIS_NSI_INTERFACE_ENUM_RAW_ROS;

/**
 * The NDIS_NSI_INTERFACE_PERSIST_RW structure is the read/write parameter block of NsiNdisObjectInterfacePersisted
 * (NPI_MS_NDIS_MODULEID; key: NET_LUID). The object is registered without provider handlers; it exists only in the NSI
 * persistent store, which ndis.sys updates with NsiSetParameterEx (ndisIfUpdatePersistedInterfaceInfo) when an
 * interface's alias, description, media type or physical addresses change. The inspected update paths persist these
 * properties separately; they do not write Reserved or Reserved1, whose contents remain unverified.
 */
typedef struct _NDIS_NSI_INTERFACE_PERSIST_RW
{
    NDIS_OBJECT_HEADER Header;                  // SDK identifies Type as NDIS_OBJECT_TYPE_NSI_INTERFACE_PERSIST_RW_STRUCT (0xAE); inspected ndis.sys persistence writers do not write it.
    IF_COUNTED_STRING ifAlias;                  // Friendly name; Length is in bytes (ndisIfAliasChange).
    IF_COUNTED_STRING ifDescr;                  // Description; Length is in bytes (ndisIfSetIfDescr, ndisIfUpdateInterfaceOnAddDevice).
    UCHAR Reserved[0x28];                       // Not written by ndis.sys.
    NDIS_MEDIUM MediaType;                      // ndisIfUpdateInterfaceOnInitialize.
    NDIS_PHYSICAL_MEDIUM PhysicalMediumType;    // NDIS physical medium type of the interface.
    ULONG Reserved1;                            // Not written by ndis.sys.
    IF_PHYSICAL_ADDRESS ifPhysAddress;          // ndisIfUpdateInterfaceOnInitialize.
    IF_PHYSICAL_ADDRESS PermanentPhysAddress;   // Permanent physical address of the interface.
} NDIS_NSI_INTERFACE_PERSIST_RW, *PNDIS_NSI_INTERFACE_PERSIST_RW;

static_assert(sizeof(NDIS_NSI_INTERFACE_PERSIST_RW) == 0x484, "NDIS_NSI_INTERFACE_PERSIST_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_PERSIST_RW, ifAlias) == 0x004, "NDIS_NSI_INTERFACE_PERSIST_RW.ifAlias offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_PERSIST_RW, ifDescr) == 0x208, "NDIS_NSI_INTERFACE_PERSIST_RW.ifDescr offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_PERSIST_RW, MediaType) == 0x434, "NDIS_NSI_INTERFACE_PERSIST_RW.MediaType offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_PERSIST_RW, ifPhysAddress) == 0x440, "NDIS_NSI_INTERFACE_PERSIST_RW.ifPhysAddress offset mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_INTERFACE_PERSIST_RW, PermanentPhysAddress) == 0x462, "NDIS_NSI_INTERFACE_PERSIST_RW.PermanentPhysAddress offset mismatch");

/**
 * The NDIS_NSI_RCV_ADDRESS_KEY structure is the key of NsiNdisObjectInterfaceReceiveAddress (NPI_MS_NDIS_MODULEID): one
 * entry of an interface's receive address table (IF-MIB ifRcvAddressTable). ndis.sys fills the table from the miniport's
 * current address and multicast list (ndisIfGetRcvAddressFromMiniport).
 * \remarks ndisNsiGetIfRcvAddress requires a 0x28-byte key and accepts NsiGetExact, NsiGetFirst and NsiGetNext; NsiGetFirst
 * with InterfaceLuid -1 starts at the first interface. The found InterfaceLuid and Address are written back into the key.
 * Only the read-only dynamic block is returned.
 */
typedef struct _NDIS_NSI_RCV_ADDRESS_KEY
{
    NET_LUID InterfaceLuid;                 // LUID of the interface that receives the address.
    UCHAR Address[32];                      // Link-layer address; the valid length is NDIS_NSI_RCV_ADDRESS_ROD.AddressLength.
} NDIS_NSI_RCV_ADDRESS_KEY, *PNDIS_NSI_RCV_ADDRESS_KEY;

static_assert(sizeof(NDIS_NSI_RCV_ADDRESS_KEY) == 0x28, "NDIS_NSI_RCV_ADDRESS_KEY size mismatch");

/**
 * The NDIS_NSI_RCV_ADDRESS_ROD structure is the read-only dynamic block of NsiNdisObjectInterfaceReceiveAddress
 * (ndisNsiGetIfRcvAddressRodInformation accepts offsets 0 and 4 only).
 */
typedef struct _NDIS_NSI_RCV_ADDRESS_ROD
{
    ULONG Type;                             // IF-MIB ifRcvAddressType; ndis.sys always sets 2 (volatile).
    USHORT AddressLength;                   // 6 for Ethernet.
    USHORT Reserved;                        // Not returned (the parameter walk stops after AddressLength).
} NDIS_NSI_RCV_ADDRESS_ROD, *PNDIS_NSI_RCV_ADDRESS_ROD;

static_assert(sizeof(NDIS_NSI_RCV_ADDRESS_ROD) == 0x8, "NDIS_NSI_RCV_ADDRESS_ROD size mismatch");

/**
 * The NDIS_NSI_PERSISTENT_ISOLATION_KEY structure is the key of NsiNdisObjectPersistentIsolation. The object has no
 * provider handlers; it exists only in the NSI persistent store. tcpip.sys reads it with
 * NsiAllocateAndGetTable(NsiPersistent) (InternalCleanPersistentIsolationInfo) and deletes a record with
 * NsiSetAllParameters(NsiPersistent, NsiSetDelete) when a framing-layer virtual interface goes away (FlIfDeleteVirtualInterface).
 */
typedef struct _NDIS_NSI_PERSISTENT_ISOLATION_KEY
{
    NET_LUID InterfaceLuid;                 // Parent framing-layer interface LUID.
    ULONG VirtualInterfaceId;                // Same ID as in NSI_FL_VIRTUAL_INTERFACE_KEY.
    ULONG Reserved;
} NDIS_NSI_PERSISTENT_ISOLATION_KEY, *PNDIS_NSI_PERSISTENT_ISOLATION_KEY;

static_assert(sizeof(NDIS_NSI_PERSISTENT_ISOLATION_KEY) == 0x10, "NDIS_NSI_PERSISTENT_ISOLATION_KEY size mismatch");

/**
 * The NDIS_NSI_PERSISTENT_ISOLATION_RW structure is the read/write block of NsiNdisObjectPersistentIsolation. For each
 * record that matches an interface, tcpip deletes the persistent IP addresses, routes, neighbors and IP interface settings of IsolatedInterfaceLuid.
 */
typedef struct _NDIS_NSI_PERSISTENT_ISOLATION_RW
{
    UCHAR Reserved00[8];                    // Not read by tcpip.sys.
    NET_LUID IsolatedInterfaceLuid;         // LUID of the isolated interface.
    UCHAR Reserved10[16];                   // Not read by tcpip.sys.
} NDIS_NSI_PERSISTENT_ISOLATION_RW, *PNDIS_NSI_PERSISTENT_ISOLATION_RW;

static_assert(sizeof(NDIS_NSI_PERSISTENT_ISOLATION_RW) == 0x20, "NDIS_NSI_PERSISTENT_ISOLATION_RW size mismatch");
static_assert(FIELD_OFFSET(NDIS_NSI_PERSISTENT_ISOLATION_RW, IsolatedInterfaceLuid) == 0x8, "NDIS_NSI_PERSISTENT_ISOLATION_RW.IsolatedInterfaceLuid offset mismatch");

/**
 * The NSI_NEIGHBOR_IPV4_ROW structure is a System Informer-defined row (not a Windows structure). netsup.c builds it
 * from the key, read/write and dynamic rows of the IPv4 neighbor table so callers get one flat record per ARP entry.
 */
typedef struct _NSI_NEIGHBOR_IPV4_ROW
{
    union
    {
        IN_ADDR Address;
        IPAddr AddressValue;
    } DUMMYUNIONNAME;
    NET_LUID InterfaceLuid;                 // Interface the neighbor is on (MIB_IPNET_ROW2.InterfaceLuid).
    NET_IFINDEX InterfaceIndex;             // Index of the interface the neighbor is on (MIB_IPNET_ROW2.InterfaceIndex).
    UCHAR PhysicalAddress[IF_MAX_PHYS_ADDRESS_LENGTH]; // Physical (link-layer) address of the neighbor (MIB_IPNET_ROW2.PhysicalAddress).
    ULONG PhysicalAddressLength;            // Length in bytes of PhysicalAddress (MIB_IPNET_ROW2.PhysicalAddressLength).
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment that owns the neighbor entry.
    NL_NEIGHBOR_STATE State;                // Reachability state of the neighbor (MIB_IPNET_ROW2.State).
    BOOLEAN IsRouter : 1;
    BOOLEAN IsUnreachable : 1;
    UCHAR FlagsReserved : 6;
} NSI_NEIGHBOR_IPV4_ROW, *PNSI_NEIGHBOR_IPV4_ROW;

static_assert(sizeof(NSI_NEIGHBOR_IPV4_ROW) == 0x48, "NSI_NEIGHBOR_IPV4_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_NEIGHBOR_IPV4_ROW, AddressValue) == FIELD_OFFSET(NSI_NEIGHBOR_IPV4_ROW, Address), "NSI_NEIGHBOR_IPV4_ROW.AddressValue offset mismatch");

/**
 * The NSI_NEIGHBOR_IPV4_TABLE structure is a System Informer-defined table of NSI_NEIGHBOR_IPV4_ROW entries (not a Windows structure).
 */
typedef struct _NSI_NEIGHBOR_IPV4_TABLE
{
    ULONG Count;                        // Number of entries in Entries.
    ULONG Reserved;
    NSI_NEIGHBOR_IPV4_ROW Entries[ANYSIZE_ARRAY]; // Neighbor entries.
} NSI_NEIGHBOR_IPV4_TABLE, *PNSI_NEIGHBOR_IPV4_TABLE;

static_assert(sizeof(NSI_NEIGHBOR_IPV4_TABLE) == 80, "NSI_NEIGHBOR_IPV4_TABLE size mismatch");

/**
 * The NSI_NEIGHBOR_IPV6_ROW structure is the System Informer-defined IPv6 counterpart of NSI_NEIGHBOR_IPV4_ROW.
 */
typedef struct _NSI_NEIGHBOR_IPV6_ROW
{
    union
    {
        IN6_ADDR Address;
        IPv6Addr AddressValue;
    } DUMMYUNIONNAME;
    NET_LUID InterfaceLuid;                 // Interface the neighbor is on (MIB_IPNET_ROW2.InterfaceLuid).
    NET_IFINDEX InterfaceIndex;             // Index of the interface the neighbor is on (MIB_IPNET_ROW2.InterfaceIndex).
    UCHAR PhysicalAddress[IF_MAX_PHYS_ADDRESS_LENGTH]; // Physical (link-layer) address of the neighbor (MIB_IPNET_ROW2.PhysicalAddress).
    ULONG PhysicalAddressLength;            // Length in bytes of PhysicalAddress (MIB_IPNET_ROW2.PhysicalAddressLength).
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment that owns the neighbor entry.
    NL_NEIGHBOR_STATE State;                // Reachability state of the neighbor (MIB_IPNET_ROW2.State).
    BOOLEAN IsRouter : 1;
    BOOLEAN IsUnreachable : 1;
    UCHAR FlagsReserved : 6;
} NSI_NEIGHBOR_IPV6_ROW, *PNSI_NEIGHBOR_IPV6_ROW;

static_assert(sizeof(NSI_NEIGHBOR_IPV6_ROW) == 0x50, "NSI_NEIGHBOR_IPV6_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_NEIGHBOR_IPV6_ROW, AddressValue) == FIELD_OFFSET(NSI_NEIGHBOR_IPV6_ROW, Address), "NSI_NEIGHBOR_IPV6_ROW.AddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_NEIGHBOR_IPV6_ROW, AddressValue) == 0x0, "NSI_NEIGHBOR_IPV6_ROW.AddressValue offset mismatch");

/**
 * The NSI_NEIGHBOR_IPV6_TABLE structure is a System Informer-defined table of NSI_NEIGHBOR_IPV6_ROW entries (not a Windows structure).
 */
typedef struct _NSI_NEIGHBOR_IPV6_TABLE
{
    ULONG Count;                        // Number of entries in Entries.
    ULONG Reserved;
    NSI_NEIGHBOR_IPV6_ROW Entries[ANYSIZE_ARRAY]; // Neighbor entries.
} NSI_NEIGHBOR_IPV6_TABLE, *PNSI_NEIGHBOR_IPV6_TABLE;

static_assert(sizeof(NSI_NEIGHBOR_IPV6_TABLE) == 88, "NSI_NEIGHBOR_IPV6_TABLE size mismatch");

typedef union _NSI_IP_ADDRESS_KEY
{
    MIB_IP_UNICAST_KEY_ROW_V4 V4;       // Key for an IPv4 unicast address.
    MIB_IP_UNICAST_KEY_ROW_V6 V6;       // Key for an IPv6 unicast address.
} NSI_IP_ADDRESS_KEY, *PNSI_IP_ADDRESS_KEY;

static_assert(sizeof(NSI_IP_ADDRESS_KEY) == 24, "NSI_IP_ADDRESS_KEY size mismatch");

typedef struct _NSI_UNICAST_TABLE
{
    PVOID Keys;                             // Table of unicast address keys.
    PMIB_IP_UNICAST_RW_ROW ReadWrite;       // Table of read/write unicast address rows.
    PMIB_IP_UNICAST_DYNAMIC_ROW Dynamic;    // Table of read-only dynamic unicast address rows.
    ULONG Count;                            // Number of rows in the tables.
} NSI_UNICAST_TABLE, *PNSI_UNICAST_TABLE;

#ifdef _WIN64
static_assert(sizeof(NSI_UNICAST_TABLE) == 32, "NSI_UNICAST_TABLE size mismatch");
#else
static_assert(sizeof(NSI_UNICAST_TABLE) == 16, "NSI_UNICAST_TABLE size mismatch");
#endif

typedef struct _NSI_CHANGE_DATA
{
    PVOID Reserved;
    PVOID Data;                         // Changed data passed to the change callback.
} NSI_CHANGE_DATA, *PNSI_CHANGE_DATA;

#ifdef _WIN64
static_assert(sizeof(NSI_CHANGE_DATA) == 16, "NSI_CHANGE_DATA size mismatch");
#else
static_assert(sizeof(NSI_CHANGE_DATA) == 8, "NSI_CHANGE_DATA size mismatch");
#endif

// Second argument of the NSI RPC change callback for keyed objects (iphlpapi!NetioInterfaceChangeCallBack).
typedef struct _NSI_CHANGE_KEY
{
    PVOID Key;                          // Key of the changed object.
    ULONG KeyLength;                    // Length of Key in bytes.
} NSI_CHANGE_KEY, *PNSI_CHANGE_KEY;

#ifdef _WIN64
static_assert(sizeof(NSI_CHANGE_KEY) == 16, "NSI_CHANGE_KEY size mismatch");
#else
static_assert(sizeof(NSI_CHANGE_KEY) == 8, "NSI_CHANGE_KEY size mismatch");
#endif

/**
 * The NSI change notification callback. It is called with the CallerContext passed at registration, the key and
 * parameter block of the object that changed (NULL for the initial notification), and the kind of change.
 *
 * \param[in] CallerContext The caller-defined context passed at registration.
 * \param[in] ObjectKey The key of the object that changed, or NULL.
 * \param[in] ObjectParameter The parameter block of the object that changed, or NULL.
 * \param[in] NotificationType The kind of change.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
typedef _Function_class_(NSI_CHANGE_CALLBACK)
ULONG NTAPI NSI_CHANGE_CALLBACK(
    _In_opt_ PVOID CallerContext,
    _In_opt_ PVOID ObjectKey,
    _In_opt_ PVOID ObjectParameter,
    _In_ MIB_NOTIFICATION_TYPE NotificationType
    );
typedef NSI_CHANGE_CALLBACK *PNSI_CHANGE_CALLBACK;

/**
 * The NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST structure is the input of NsiRegisterChangeNotificationEx. Netio.sys
 * calls ChangeCallback(CallerContext, ...) whenever an object of ObjectId is added, deleted or changed; with NotifyCurrent
 * set it is also called once per existing object. The handle returned in *NotificationHandle is passed to NsiDeregisterChangeNotificationEx.
 */
typedef struct _NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST
{
    NSI_REQUEST_HEADER Header;              // Module and object identity of the notification.
    PNSI_CHANGE_CALLBACK ChangeCallback;    // Callback (must be NULL over the device interface).
    BOOLEAN NotifyCurrent;                  // Non-zero to call the callback for the current objects.
    PVOID CallerContext;                    // Caller context passed to the callback.
    ULONG ScopeOrCompartment0;              // Scope or compartment filter (low part).
    ULONG ScopeOrCompartment1;              // Scope or compartment filter (high part).
    ULONG ProcessId;                        // Process that registered the notification.
    _Outptr_result_maybenull_ PHANDLE NotificationHandle; // Receives the notification handle.
} NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST, *PNSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST) == 0x48, "NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST size mismatch");
static_assert(FIELD_OFFSET(NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST, NotificationHandle) == 0x40, "NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST.NotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST, ChangeCallback) == 0x18, "NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST.ChangeCallback offset mismatch");
#else
static_assert(sizeof(NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST) == 0x28, "NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST size mismatch");
static_assert(FIELD_OFFSET(NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST, NotificationHandle) == 0x24, "NSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST.NotificationHandle offset mismatch");
#endif

/**
 * The NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST structure is the input of NsiRequestChangeNotificationEx: a one-shot
 * change notification for an object that completes the caller's OVERLAPPED.
 */
typedef struct _NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST
{
    NSI_REQUEST_HEADER Header;          // Module and object identity of the notification.
    LPOVERLAPPED Overlapped;            // OVERLAPPED structure completed when the object changes.
    PHANDLE NotificationHandle;         // Receives the notification handle.
} NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST, *PNSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST) == 0x28, "NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST) == 0x14, "NSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST size mismatch");
#endif

/**
 * The NSI_SET_ALL_PARAMETERS_EX_REQUEST structure is the input of NsiSetAllParametersEx. It writes the whole
 * read/write block of one object; Header.SetAction selects set, create or delete.
 */
typedef struct _NSI_SET_ALL_PARAMETERS_EX_REQUEST
{
    NSI_EX_REQUEST_COMMON Header;       // (Header.SetAction = NSI_SET_ACTION)
    PVOID Key;                          // Key of the object.
    ULONG KeySize;                      // Size of Key in bytes.
    PVOID ReadWriteBuffer;              // Read/write block to write.
    ULONG ReadWriteBufferSize;          // Size of ReadWriteBuffer in bytes.
#ifdef _WIN64
    ULONG Reserved44;                   // alignment padding (x64 only); nothing reads or writes it
#endif
} NSI_SET_ALL_PARAMETERS_EX_REQUEST, *PNSI_SET_ALL_PARAMETERS_EX_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_SET_ALL_PARAMETERS_EX_REQUEST) == 0x48, "NSI_SET_ALL_PARAMETERS_EX_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_SET_ALL_PARAMETERS_EX_REQUEST) == 0x28, "NSI_SET_ALL_PARAMETERS_EX_REQUEST size mismatch");
#endif

/**
 * The NSI_SET_PARAMETER_EX_REQUEST structure is the input of NsiSetParameterEx. It writes ParameterBufferSize bytes at
 * ParameterOffset of one block of one object.
 */
typedef struct _NSI_SET_PARAMETER_EX_REQUEST
{
    NSI_EX_REQUEST_COMMON Header;       // (Header.SetAction = NSI_SET_ACTION)
    PVOID Key;                          // Key of the object.
    ULONG KeySize;                      // Size of Key in bytes.
#ifdef _WIN64
    ULONG Reserved34;                   // alignment padding (x64 only); nothing reads or writes it
#endif
    NSI_PARAMETER_TYPE ParameterType;   // Parameter block to write (read/write only).
    PVOID ParameterBuffer;              // Buffer holding the parameter bytes to write.
    ULONG ParameterBufferSize;          // in: size of ParameterBuffer; out: overwritten with the IOCTL bytes-returned count
    ULONG ParameterOffset;              // byte offset of the field within the ParameterType row
} NSI_SET_PARAMETER_EX_REQUEST, *PNSI_SET_PARAMETER_EX_REQUEST;

#ifdef _WIN64
static_assert(sizeof(NSI_SET_PARAMETER_EX_REQUEST) == 0x50, "NSI_SET_PARAMETER_EX_REQUEST size mismatch");
#else
static_assert(sizeof(NSI_SET_PARAMETER_EX_REQUEST) == 0x30, "NSI_SET_PARAMETER_EX_REQUEST size mismatch");
#endif

/**
 * The NSI_TCP_IPV4_ROW structure is a System Informer-defined row (not a Windows structure). netsup.c builds it from the
 * NSI_TCP_KEY_ROW, NSI_TCP_STATUS_ROW and NSI_TCP_OWNER_ROW of one IPv4 TCP endpoint.
 */
typedef struct _NSI_TCP_IPV4_ROW
{
    MIB_TCP_STATE State;                // TCP connection state (MIB_TCPROW.State).
    union
    {
        IN_ADDR LocalAddress;
        IPAddr LocalAddressValue;
    } DUMMYUNIONNAME;
    USHORT LocalPort;                   // Local port in network byte order.
    UCHAR Reserved1[2];                 // alignment padding; nothing reads or writes it
    union
    {
        IN_ADDR RemoteAddress;
        IPAddr RemoteAddressValue;
    } DUMMYUNIONNAME2;
    USHORT RemotePort;                  // Remote port in network byte order.
    UCHAR Reserved2[2];                 // alignment padding; nothing reads or writes it
    NSI_TCP_APPLIED_SETTING AppliedSetting; // TCP setting applied to the connection.
    ULONG OwningPid;                    // Process that owns the connection.
    UCHAR Reserved3[4];                 // alignment padding; nothing reads or writes it
    LARGE_INTEGER CreateTimestamp;      // Time the connection was created.
    TCP_CONNECTION_OFFLOAD_STATE OffloadState; // Connection offload state (MIB_TCP_ROW2.OffloadState).
    UCHAR Reserved4[4];                 // alignment padding; nothing reads or writes it
} NSI_TCP_IPV4_ROW, *PNSI_TCP_IPV4_ROW;

static_assert(sizeof(NSI_TCP_IPV4_ROW) == 48, "NSI_TCP_IPV4_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV4_ROW, RemoteAddressValue) == FIELD_OFFSET(NSI_TCP_IPV4_ROW, RemoteAddress), "NSI_TCP_IPV4_ROW.RemoteAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV4_ROW, LocalAddressValue) == FIELD_OFFSET(NSI_TCP_IPV4_ROW, LocalAddress), "NSI_TCP_IPV4_ROW.LocalAddressValue offset mismatch");

/**
 * The NSI_TCP_IPV4_TABLE structure is a System Informer-defined table of NSI_TCP_IPV4_ROW entries (not a Windows structure).
 */
typedef struct _NSI_TCP_IPV4_TABLE
{
    ULONG Count;                        // Number of entries in Entries.
    ULONG Reserved;
    NSI_TCP_IPV4_ROW Entries[ANYSIZE_ARRAY]; // TCP connection entries.
} NSI_TCP_IPV4_TABLE, *PNSI_TCP_IPV4_TABLE;

static_assert(sizeof(NSI_TCP_IPV4_TABLE) == 56, "NSI_TCP_IPV4_TABLE size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV4_TABLE, Entries) == 8, "NSI_TCP_IPV4_TABLE header mismatch");

/**
 * The NSI_TCP_IPV6_ROW structure is the System Informer-defined IPv6 counterpart of NSI_TCP_IPV4_ROW.
 */
typedef struct _NSI_TCP_IPV6_ROW
{
    union
    {
        IN6_ADDR LocalAddress;
        IPv6Addr LocalAddressValue;
    } DUMMYUNIONNAME;
    SCOPE_ID LocalScopeId;              // Scope of the local address (MIB_TCP6ROW2.LocalScopeId).
    USHORT LocalPort;                   // Local port in network byte order.
    UCHAR Reserved1[2];                 // alignment padding; nothing reads or writes it
    union
    {
        IN6_ADDR RemoteAddress;
        IPv6Addr RemoteAddressValue;
    } DUMMYUNIONNAME2;
    SCOPE_ID RemoteScopeId;             // Scope of the remote address (MIB_TCP6ROW2.RemoteScopeId).
    USHORT RemotePort;                  // Remote port in network byte order.
    UCHAR Reserved2[2];                 // alignment padding; nothing reads or writes it
    MIB_TCP_STATE State;                // TCP connection state (MIB_TCP6ROW.State).
    NSI_TCP_APPLIED_SETTING AppliedSetting; // TCP setting applied to the connection.
    ULONG OwningPid;                    // Process that owns the connection.
    UCHAR Reserved3[4];                 // alignment padding; nothing reads or writes it
    LARGE_INTEGER CreateTimestamp;      // Time the connection was created.
    TCP_CONNECTION_OFFLOAD_STATE OffloadState; // Connection offload state (MIB_TCP_ROW2.OffloadState).
    UCHAR Reserved4[4];                 // alignment padding; nothing reads or writes it
} NSI_TCP_IPV6_ROW, *PNSI_TCP_IPV6_ROW;

static_assert(sizeof(NSI_TCP_IPV6_ROW) == 80, "NSI_TCP_IPV6_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV6_ROW, RemoteAddressValue) == FIELD_OFFSET(NSI_TCP_IPV6_ROW, RemoteAddress), "NSI_TCP_IPV6_ROW.RemoteAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV6_ROW, LocalAddressValue) == FIELD_OFFSET(NSI_TCP_IPV6_ROW, LocalAddress), "NSI_TCP_IPV6_ROW.LocalAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV6_ROW, LocalAddressValue) == 0x0, "NSI_TCP_IPV6_ROW.LocalAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV6_ROW, RemoteAddressValue) == 0x18, "NSI_TCP_IPV6_ROW.RemoteAddressValue offset mismatch");

/**
 * The NSI_TCP_IPV6_TABLE structure is a System Informer-defined table of NSI_TCP_IPV6_ROW entries (not a Windows structure).
 */
typedef struct _NSI_TCP_IPV6_TABLE
{
    ULONG Count;                        // Number of entries in Entries.
    ULONG Reserved;                     // alignment padding; nothing reads or writes it
    NSI_TCP_IPV6_ROW Entries[ANYSIZE_ARRAY]; // TCP connection entries.
} NSI_TCP_IPV6_TABLE, *PNSI_TCP_IPV6_TABLE;

static_assert(sizeof(NSI_TCP_IPV6_TABLE) == 88, "NSI_TCP_IPV6_TABLE size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_IPV6_TABLE, Entries) == 8, "NSI_TCP_IPV6_TABLE header mismatch");

/**
 * The NSI_TCP_KEY_ROW structure is the key row of a TCP endpoint returned by the TCP connection and listener
 * enumerations (NPI_MS_TCP_MODULEID): the local and remote endpoints as SOCKADDR_INET values (remote is zero for
 * listeners). IPv4 endpoints use the SOCKADDR_IN view.
 */
typedef struct _NSI_TCP_KEY_ROW
{
    union
    {
        SOCKADDR_INET LocalAddress;
        SOCKADDR_IN LocalSockaddrV4;
        SOCKADDR_IN6 LocalSockaddrV6;
        struct
        {
            ADDRESS_FAMILY LocalFamily;
            USHORT LocalPort;
            union
            {
                IN_ADDR LocalAddressV4;
                IPAddr LocalAddressV4Value;
            } DUMMYUNIONNAME3;
            union
            {
                IN6_ADDR LocalAddressV6;
                IPv6Addr LocalAddressV6Value;
            } DUMMYUNIONNAME2;
            SCOPE_ID LocalScopeId;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    union
    {
        SOCKADDR_INET RemoteAddress;
        SOCKADDR_IN RemoteSockaddrV4;
        SOCKADDR_IN6 RemoteSockaddrV6;
        struct
        {
            ADDRESS_FAMILY RemoteFamily;
            USHORT RemotePort;
            union
            {
                IN_ADDR RemoteAddressV4;
                IPAddr RemoteAddressV4Value;
            } DUMMYUNIONNAME4;
            union
            {
                IN6_ADDR RemoteAddressV6;
                IPv6Addr RemoteAddressV6Value;
            } DUMMYUNIONNAME5;
            SCOPE_ID RemoteScopeId;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} NSI_TCP_KEY_ROW, *PNSI_TCP_KEY_ROW;

static_assert(sizeof(NSI_TCP_KEY_ROW) == 56, "NSI_TCP_KEY_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV6Value) == FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV6), "NSI_TCP_KEY_ROW.RemoteAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV6Value) == FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV6), "NSI_TCP_KEY_ROW.LocalAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV6Value) == 0x8, "NSI_TCP_KEY_ROW.LocalAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV6Value) == 0x24, "NSI_TCP_KEY_ROW.RemoteAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV4Value) == 32, "NSI_TCP_KEY_ROW.RemoteAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV4Value) == FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV4), "NSI_TCP_KEY_ROW.RemoteAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV4Value) == 4, "NSI_TCP_KEY_ROW.LocalAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV4Value) == FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV4), "NSI_TCP_KEY_ROW.LocalAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalFamily) == 0, "NSI_TCP_KEY_ROW.LocalFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalPort) == 2, "NSI_TCP_KEY_ROW.LocalPort offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV4) == 4, "NSI_TCP_KEY_ROW.LocalAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddressV6) == 8, "NSI_TCP_KEY_ROW.LocalAddressV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalScopeId) == 24, "NSI_TCP_KEY_ROW.LocalScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteFamily) == 28, "NSI_TCP_KEY_ROW.RemoteFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemotePort) == 30, "NSI_TCP_KEY_ROW.RemotePort offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV4) == 32, "NSI_TCP_KEY_ROW.RemoteAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddressV6) == 36, "NSI_TCP_KEY_ROW.RemoteAddressV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteScopeId) == 52, "NSI_TCP_KEY_ROW.RemoteScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalAddress) == 0, "NSI_TCP_KEY_ROW.LocalAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteAddress) == 28, "NSI_TCP_KEY_ROW.RemoteAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalSockaddrV4) == 0, "NSI_TCP_KEY_ROW.LocalSockaddrV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, LocalSockaddrV6) == 0, "NSI_TCP_KEY_ROW.LocalSockaddrV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteSockaddrV4) == 28, "NSI_TCP_KEY_ROW.RemoteSockaddrV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_KEY_ROW, RemoteSockaddrV6) == 28, "NSI_TCP_KEY_ROW.RemoteSockaddrV6 offset mismatch");

/**
 * The NSI_TCP_OWNER_ROW structure is the read-only static row returned for each TCP endpoint by the TCP connection
 * enumerations. It reports the owning process and the TCP options that were negotiated during the handshake.
 * \remarks  The option fields are 0 for listeners and TIME_WAIT entries; for SYN_RCVD entries
 * they come from the half-open SYN TCB.
 */
typedef struct _NSI_TCP_OWNER_ROW
{
    BOOLEAN SackEnabled;                // SACK-permitted was negotiated (RFC 2018); the TCB emits SACK blocks.
    BOOLEAN TimestampsEnabled;          // TCP timestamps were negotiated (RFC 7323); also set by the TCP_TIMESTAMPS socket option.
    BOOLEAN EcnEnabled;                 // ECN was negotiated (RFC 3168); the TCB sets ECE/CWR on outgoing segments.
    BOOLEAN DualMode;                   // listener: IPv6 wildcard socket that also accepts IPv4 (IP Helper lists it as 0.0.0.0 in the IPv4 table)
    ULONG SendWindowScale;              // Window-scale shift advertised by the peer (0-14); applied to the peer's receive window.
    ULONG ReceiveWindowScale;           // Window-scale shift this host advertised; applied to the local receive window.
    ULONG OwningPid;                    // Process that owns the connection.
    LARGE_INTEGER CreateTimestamp;      // Time the connection was created.
    ULONGLONG OwningModuleInfo;         // Module information of the owning process.
} NSI_TCP_OWNER_ROW, *PNSI_TCP_OWNER_ROW;

static_assert(sizeof(NSI_TCP_OWNER_ROW) == 32, "NSI_TCP_OWNER_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_OWNER_ROW, DualMode) == 3, "NSI_TCP_OWNER_ROW.DualMode offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_OWNER_ROW, SendWindowScale) == 4, "NSI_TCP_OWNER_ROW.SendWindowScale offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_OWNER_ROW, ReceiveWindowScale) == 8, "NSI_TCP_OWNER_ROW.ReceiveWindowScale offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_OWNER_ROW, OwningPid) == 12, "NSI_TCP_OWNER_ROW.OwningPid offset mismatch");

/**
 * The NSI_TCP_STATUS_ROW structure is the read-only dynamic row returned for each TCP endpoint by the TCP connection
 * enumerations. IP Helper GetTcpTable2 copies State and OffloadState into MIB_TCPROW2.
 */
typedef struct _NSI_TCP_STATUS_ROW
{
    MIB_TCP_STATE State;                    // TCP connection state.
    BOOLEAN NagleEnabled;                   // TRUE unless TCP_NODELAY is set on the endpoint (always FALSE for SYN_RCVD and TIME_WAIT entries).
    UCHAR Reserved1[3];                     // alignment padding; nothing reads or writes it
    TCP_CONNECTION_OFFLOAD_STATE OffloadState; // Connection offload state.
    NSI_TCP_APPLIED_SETTING AppliedSetting; // listeners report 6, which has no NSI_TCP_APPLIED_SETTING name.
    ULONG ConnectionDuration;               // Milliseconds since the TCB was created (enumeration only; a single-object get leaves it 0).
    UCHAR QosFlowTag;                       // QoS flow tag of the connection.
    UCHAR Reserved2[3];                     // alignment padding; nothing reads or writes it
} NSI_TCP_STATUS_ROW, *PNSI_TCP_STATUS_ROW;

static_assert(sizeof(NSI_TCP_STATUS_ROW) == 24, "NSI_TCP_STATUS_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_STATUS_ROW, NagleEnabled) == 4, "NSI_TCP_STATUS_ROW.NagleEnabled offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_STATUS_ROW, AppliedSetting) == 12, "NSI_TCP_STATUS_ROW.AppliedSetting offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_STATUS_ROW, QosFlowTag) == 20, "NSI_TCP_STATUS_ROW.QosFlowTag offset mismatch");

/**
 * The NSI_UDP_IPV4_ROW structure is a System Informer-defined row (not a Windows structure). netsup.c builds it from the
 * NSI_UDP_KEY_ROW and NSI_UDP_OWNER_ROW of one IPv4 UDP endpoint.
 */
typedef struct _NSI_UDP_IPV4_ROW
{
    union
    {
        IN_ADDR LocalAddress;
        IPAddr LocalAddressValue;
    } DUMMYUNIONNAME;
    USHORT LocalPort;                   // Local port in network byte order.
    UCHAR Reserved1[2];                 // alignment padding; nothing reads or writes it
    ULONG OwningPid;                    // Process that owns the endpoint.
    UCHAR Reserved2[4];                 // alignment padding; nothing reads or writes it
    LARGE_INTEGER CreateTimestamp;      // Time the endpoint was created.
} NSI_UDP_IPV4_ROW, *PNSI_UDP_IPV4_ROW;

static_assert(sizeof(NSI_UDP_IPV4_ROW) == 24, "NSI_UDP_IPV4_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_IPV4_ROW, LocalAddressValue) == FIELD_OFFSET(NSI_UDP_IPV4_ROW, LocalAddress), "NSI_UDP_IPV4_ROW.LocalAddressValue offset mismatch");

/**
 * The NSI_UDP_IPV4_TABLE structure is a System Informer-defined table of NSI_UDP_IPV4_ROW entries (not a Windows structure).
 */
typedef struct _NSI_UDP_IPV4_TABLE
{
    ULONG Count;                        // Number of entries in Entries.
    ULONG Reserved;                     // alignment padding; nothing reads or writes it
    NSI_UDP_IPV4_ROW Entries[ANYSIZE_ARRAY]; // UDP endpoint entries.
} NSI_UDP_IPV4_TABLE, *PNSI_UDP_IPV4_TABLE;

static_assert(sizeof(NSI_UDP_IPV4_TABLE) == 32, "NSI_UDP_IPV4_TABLE size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_IPV4_TABLE, Entries) == 8, "NSI_UDP_IPV4_TABLE header mismatch");

/**
 * The NSI_UDP_IPV6_ROW structure is the System Informer-defined IPv6 counterpart of NSI_UDP_IPV4_ROW.
 */
typedef struct _NSI_UDP_IPV6_ROW
{
    union
    {
        IN6_ADDR LocalAddress;
        IPv6Addr LocalAddressValue;
    } DUMMYUNIONNAME;
    SCOPE_ID LocalScopeId;              // Scope of the local address.
    USHORT LocalPort;                   // Local port in network byte order.
    UCHAR Reserved1[2];                 // alignment padding; nothing reads or writes it
    ULONG OwningPid;                    // Process that owns the endpoint.
    UCHAR Reserved2[4];                 // alignment padding; nothing reads or writes it
    LARGE_INTEGER CreateTimestamp;      // Time the endpoint was created.
} NSI_UDP_IPV6_ROW, *PNSI_UDP_IPV6_ROW;

static_assert(sizeof(NSI_UDP_IPV6_ROW) == 40, "NSI_UDP_IPV6_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_IPV6_ROW, LocalAddressValue) == FIELD_OFFSET(NSI_UDP_IPV6_ROW, LocalAddress), "NSI_UDP_IPV6_ROW.LocalAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_IPV6_ROW, LocalAddressValue) == 0x0, "NSI_UDP_IPV6_ROW.LocalAddressValue offset mismatch");

/**
 * The NSI_UDP_IPV6_TABLE structure is a System Informer-defined table of NSI_UDP_IPV6_ROW entries (not a Windows structure).
 */
typedef struct _NSI_UDP_IPV6_TABLE
{
    ULONG Count;                            // Number of entries in Entries.
    ULONG Reserved;
    NSI_UDP_IPV6_ROW Entries[ANYSIZE_ARRAY]; // UDP endpoint entries.
} NSI_UDP_IPV6_TABLE, *PNSI_UDP_IPV6_TABLE;

static_assert(sizeof(NSI_UDP_IPV6_TABLE) == 48, "NSI_UDP_IPV6_TABLE size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_IPV6_TABLE, Entries) == 8, "NSI_UDP_IPV6_TABLE header mismatch");

/**
 * The NSI_UDP_KEY_ROW structure is the key row of a UDP endpoint returned by the UDP endpoint enumeration
 * (NPI_MS_UDP_MODULEID): the local endpoint as a SOCKADDR_INET value.
 * \remarks For AF_INET endpoints tcpip writes the IPv4 address at offset 4.
 */
typedef struct _NSI_UDP_KEY_ROW
{
    union
    {
        SOCKADDR_INET LocalSockaddr;
        SOCKADDR_IN LocalSockaddrV4;
        SOCKADDR_IN6 LocalSockaddrV6;
        struct
        {
            ADDRESS_FAMILY AddressFamily;
            USHORT LocalPort;
            union
            {
                IN_ADDR LocalAddressV4;
                IPAddr LocalAddressV4Value;
            } DUMMYUNIONNAME;
            union
            {
                IN6_ADDR LocalAddressV6;
                IPv6Addr LocalAddressV6Value;
            } DUMMYUNIONNAME2;
            SCOPE_ID LocalScopeId;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} NSI_UDP_KEY_ROW, *PNSI_UDP_KEY_ROW;

static_assert(sizeof(NSI_UDP_KEY_ROW) == 28, "NSI_UDP_KEY_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV6Value) == FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV6), "NSI_UDP_KEY_ROW.LocalAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV6Value) == 0x8, "NSI_UDP_KEY_ROW.LocalAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV4Value) == 4, "NSI_UDP_KEY_ROW.LocalAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV4Value) == FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV4), "NSI_UDP_KEY_ROW.LocalAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, AddressFamily) == 0, "NSI_UDP_KEY_ROW.AddressFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalPort) == 2, "NSI_UDP_KEY_ROW.LocalPort offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV4) == 4, "NSI_UDP_KEY_ROW.LocalAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalAddressV6) == 8, "NSI_UDP_KEY_ROW.LocalAddressV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalScopeId) == 24, "NSI_UDP_KEY_ROW.LocalScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalSockaddr) == 0, "NSI_UDP_KEY_ROW.LocalSockaddr offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalSockaddrV4) == 0, "NSI_UDP_KEY_ROW.LocalSockaddrV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_KEY_ROW, LocalSockaddrV6) == 0, "NSI_UDP_KEY_ROW.LocalSockaddrV6 offset mismatch");

/**
 * The NSI_UDP_OWNER_FLAGS bits are stored in NSI_UDP_OWNER_ROW.Flags; IP Helper copies them into MIB_UDPROW_OWNER_MODULE.dwFlags.
 */
typedef enum _NSI_UDP_OWNER_FLAGS
{
    NsiUdpOwnerFlagSpecificPortBind = 0x00000001 // The socket was bound to a specific port (MIB_UDPROW_OWNER_MODULE SpecificPortBind).
} NSI_UDP_OWNER_FLAGS;

/**
 * The NSI_UDP_OWNER_ROW structure is the read-only static row of a UDP endpoint: owning process, creation time, flags
 * and the owning-module cookie used by GetOwnerModuleFromUdpEntry. IP Helper converts it to MIB_UDPROW_OWNER_MODULE.
 */
typedef struct _NSI_UDP_OWNER_ROW
{
    ULONG OwningPid;                    // Process that owns the endpoint.
    BOOLEAN DualMode;                   // IPv6 wildcard socket that also accepts IPv4 (IP Helper lists it as 0.0.0.0 in the IPv4 table)
    UCHAR Reserved05[3];                // alignment padding; nothing reads or writes it
    LARGE_INTEGER CreateTimestamp;      // Time the endpoint was created.
    union
    {
        ULONG Flags;                    // NSI_UDP_OWNER_FLAGS
        struct
        {
            ULONG SpecificPortBind : 1;
            ULONG ReservedFlags : 31;   // unused bits; tcpip writes the whole ULONG (0 or SpecificPortBind) and nothing reads them
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    ULONG Reserved;                     // alignment padding; nothing reads or writes it
    ULONGLONG OwningModuleInfo;         // Module information of the owning process.
} NSI_UDP_OWNER_ROW, *PNSI_UDP_OWNER_ROW;

static_assert(sizeof(NSI_UDP_OWNER_ROW) == 32, "NSI_UDP_OWNER_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_OWNER_ROW, DualMode) == 4, "NSI_UDP_OWNER_ROW.DualMode offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_OWNER_ROW, Flags) == 16, "NSI_UDP_OWNER_ROW.Flags offset mismatch");

/**
 * The NSI_UDP_STATUS_ROW structure is the read-only dynamic row of a UDP endpoint.
 * The remote address describes the connected peer; TrafficClass is returned by NetioQueryFlowTrafficClass.
 */
typedef struct _NSI_UDP_STATUS_ROW
{
    union
    {
        SOCKADDR_INET RemoteAddress;
        SOCKADDR_IN RemoteSockaddrV4;
        SOCKADDR_IN6 RemoteSockaddrV6;
        struct
        {
            ADDRESS_FAMILY RemoteFamily;
            USHORT RemotePort;
            union
            {
                IN_ADDR RemoteAddressV4;
                IPAddr RemoteAddressV4Value;
            } DUMMYUNIONNAME;
            union
            {
                IN6_ADDR RemoteAddressV6;
                IPv6Addr RemoteAddressV6Value;
            } DUMMYUNIONNAME2;
            SCOPE_ID RemoteScopeId;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    ULONG TrafficClass; // NDIS_QOS_MAXIMUM_TRAFFIC_CLASSES
} NSI_UDP_STATUS_ROW, *PNSI_UDP_STATUS_ROW;

static_assert(sizeof(NSI_UDP_STATUS_ROW) == 32, "NSI_UDP_STATUS_ROW size mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV6Value) == FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV6), "NSI_UDP_STATUS_ROW.RemoteAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV6Value) == 0x8, "NSI_UDP_STATUS_ROW.RemoteAddressV6Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV4Value) == 4, "NSI_UDP_STATUS_ROW.RemoteAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV4Value) == FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV4), "NSI_UDP_STATUS_ROW.RemoteAddressV4Value offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteFamily) == 0, "NSI_UDP_STATUS_ROW.RemoteFamily offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemotePort) == 2, "NSI_UDP_STATUS_ROW.RemotePort offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV4) == 4, "NSI_UDP_STATUS_ROW.RemoteAddressV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddressV6) == 8, "NSI_UDP_STATUS_ROW.RemoteAddressV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteScopeId) == 24, "NSI_UDP_STATUS_ROW.RemoteScopeId offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteSockaddrV4) == 0, "NSI_UDP_STATUS_ROW.RemoteSockaddrV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteSockaddrV6) == 0, "NSI_UDP_STATUS_ROW.RemoteSockaddrV6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, RemoteAddress) == 0, "NSI_UDP_STATUS_ROW.RemoteAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_UDP_STATUS_ROW, TrafficClass) == 28, "NSI_UDP_STATUS_ROW.TrafficClass offset mismatch");

/**
 * The NETIO_RECOVERED_128 union is a 16-byte untyped block. It is used where only the size of a value is known, so the
 * bytes can be copied and without assuming a layout.
 */
typedef union _NETIO_RECOVERED_128
{
    UCHAR Byte[16];                     // The 16 bytes viewed as bytes.
    USHORT Word[8];                     // The 16 bytes viewed as 16-bit words.
    ULONG Dword[4];                     // The 16 bytes viewed as 32-bit values.
    ULONGLONG Qword[2];                 // The 16 bytes viewed as 64-bit values.
} NETIO_RECOVERED_128, *PNETIO_RECOVERED_128;

static_assert(sizeof(NETIO_RECOVERED_128) == 16, "NETIO_RECOVERED_128 size mismatch");

/**
 * The NETIO_TCP_STATISTICS_EX2 structure is a System Informer-defined output of PhGetTcpStatisticsEx2:
 * the 16-byte RTO/connection-limit prefix followed by counters from NETIO_TCP_STATS_DYNAMIC.
 * The counter order is custom: OutRsts precedes InErrs, unlike MIB_TCPSTATS2. Do not reinterpret this buffer as MIB_TCPSTATS2.
 */
typedef struct _NETIO_TCP_STATISTICS_EX2
{
    union
    {
        NETIO_RECOVERED_128 Header;
        NSI_TCP_GLOBAL_HEADER GlobalParameters;
    } DUMMYUNIONNAME;
    ULONG ActiveOpens;                  // Connections opened actively (MIB_TCPSTATS.dwActiveOpens).
    ULONG PassiveOpens;                 // Connections opened passively (MIB_TCPSTATS.dwPassiveOpens).
    ULONG AttemptFails;                 // Failed connection attempts (MIB_TCPSTATS.dwAttemptFails).
    ULONG EstabResets;                  // Resets of established connections (MIB_TCPSTATS.dwEstabResets).
    ULONG CurrEstab;                    // Currently established connections (MIB_TCPSTATS.dwCurrEstab).
    ULONG Reserved24;                   // alignment padding; nothing reads or writes it
    ULONG64 InSegs;                     // Segments received (MIB_TCPSTATS2.InSegs).
    ULONG64 OutSegs;                    // Segments sent (MIB_TCPSTATS2.OutSegs).
    ULONG RetransSegs;                  // Segments retransmitted (MIB_TCPSTATS.dwRetransSegs).
    ULONG OutRsts;                      // Reset segments sent (MIB_TCPSTATS.dwOutRsts).
    ULONG InErrs;                       // Segments received with errors (MIB_TCPSTATS.dwInErrs).
    ULONG NumConns;                     // Number of connections (MIB_TCPSTATS.dwNumConns).
} NETIO_TCP_STATISTICS_EX2, *PNETIO_TCP_STATISTICS_EX2;

static_assert(sizeof(NETIO_TCP_STATISTICS_EX2) == 72, "NETIO_TCP_STATISTICS_EX2 size mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATISTICS_EX2, Header) == 0, "NETIO_TCP_STATISTICS_EX2.Header offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATISTICS_EX2, GlobalParameters) == 0, "NETIO_TCP_STATISTICS_EX2.GlobalParameters offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATISTICS_EX2, OutRsts) == 0x3C, "NETIO_TCP_STATISTICS_EX2.OutRsts offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATISTICS_EX2, InErrs) == 0x40, "NETIO_TCP_STATISTICS_EX2.InErrs offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATISTICS_EX2, InSegs) == 0x28, "NETIO_TCP_STATISTICS_EX2.InSegs offset mismatch");
static_assert(FIELD_OFFSET(NETIO_TCP_STATISTICS_EX2, OutSegs) == 0x30, "NETIO_TCP_STATISTICS_EX2.OutSegs offset mismatch");

/**
 * The NETIO_UDP_STATISTICS_EX2 structure is a 32-byte UDP statistics buffer with an SDK MIB_UDPSTATS2 view
 * and the original two raw 16-byte blocks. NETIO_UDP_STATS_DYNAMIC additionally contains offload counters.
 */
typedef struct _NETIO_UDP_STATISTICS_EX2
{
    union
    {
        MIB_UDPSTATS2 NativeStatistics;
        struct
        {
            NETIO_RECOVERED_128 Header;
            NETIO_RECOVERED_128 Dynamic;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} NETIO_UDP_STATISTICS_EX2, *PNETIO_UDP_STATISTICS_EX2;

static_assert(sizeof(NETIO_UDP_STATISTICS_EX2) == 32, "NETIO_UDP_STATISTICS_EX2 size mismatch");
static_assert(__alignof(NETIO_UDP_STATISTICS_EX2) == __alignof(MIB_UDPSTATS2), "NETIO_UDP_STATISTICS_EX2 alignment mismatch");
static_assert(FIELD_OFFSET(NETIO_UDP_STATISTICS_EX2, NativeStatistics) == 0, "NETIO_UDP_STATISTICS_EX2.NativeStatistics offset mismatch");
static_assert(FIELD_OFFSET(NETIO_UDP_STATISTICS_EX2, Header) == 0, "NETIO_UDP_STATISTICS_EX2.Header offset mismatch");
static_assert(FIELD_OFFSET(NETIO_UDP_STATISTICS_EX2, Dynamic) == 0x10, "NETIO_UDP_STATISTICS_EX2.Dynamic offset mismatch");

/**
 * The NETIO_CONNECTIVITY_HINT structure is the network connectivity hint passed to
 * PNET_NETWORK_CONNECTIVITY_HINT_CHANGE_CALLBACK. It has the layout of NL_NETWORK_CONNECTIVITY_HINT
 * (GetNetworkConnectivityHint): the connectivity level and the cost of the current network.
 */
typedef NL_NETWORK_CONNECTIVITY_HINT NETIO_CONNECTIVITY_HINT, *PNETIO_CONNECTIVITY_HINT;

/**
 * The NETIO_INTERFACE_HARDWARE_CROSSTIMESTAMP structure contains two system clock readings around one NIC hardware
 * clock reading. It has the layout of INTERFACE_HARDWARE_CROSSTIMESTAMP (CaptureInterfaceHardwareCrossTimestamp).
 */
typedef struct _NETIO_INTERFACE_HARDWARE_CROSSTIMESTAMP
{
    ULONG64 SystemTimestamp1;           // System time before the hardware clock read.
    ULONG64 HardwareClockTimestamp;     // Hardware clock value.
    ULONG64 SystemTimestamp2;           // System time after the hardware clock read.
} NETIO_INTERFACE_HARDWARE_CROSSTIMESTAMP, *PNETIO_INTERFACE_HARDWARE_CROSSTIMESTAMP;

static_assert(sizeof(NETIO_INTERFACE_HARDWARE_CROSSTIMESTAMP) == 24, "NETIO_INTERFACE_HARDWARE_CROSSTIMESTAMP size mismatch");

#define NETIO_NDIS_CROSSTIMESTAMP_REQUEST_TYPE 0xB9
#define NETIO_NDIS_CROSSTIMESTAMP_REQUEST_REVISION 1
#define NETIO_OID_TIMESTAMP_CAPABILITY 0x00A00001
#define NETIO_OID_TIMESTAMP_CURRENT_CONFIG 0x00A00002
#define NETIO_OID_TIMESTAMP_GET_CROSSTIMESTAMP 0x00A00003
#define IOCTL_NETIO_NDIS_CROSSTIMESTAMP CTL_CODE(FILE_DEVICE_PHYSICAL_NETCARD, 0x27, METHOD_BUFFERED, FILE_ANY_ACCESS)

/**
 * The NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA structure is the NDIS_HARDWARE_CROSSTIMESTAMP payload returned for
 * OID_TIMESTAMP_GET_CROSSTIMESTAMP. Its timestamp fields begin eight bytes after the payload header.
 */
typedef struct _NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA
{
    NDIS_OBJECT_HEADER Header;
    ULONG Flags;                        // Flags of the cross-timestamp data.
    ULONG SystemTimestamp1Low;          // System time before the hardware clock read (low 32 bits).
    ULONG SystemTimestamp1High;         // System time before the hardware clock read (high 32 bits).
    ULONG HardwareClockTimestampLow;    // Hardware clock value (low 32 bits).
    ULONG HardwareClockTimestampHigh;   // Hardware clock value (high 32 bits).
    ULONG SystemTimestamp2Low;          // System time after the hardware clock read (low 32 bits).
    ULONG SystemTimestamp2High;         // System time after the hardware clock read (high 32 bits).
} NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, *PNETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA;

static_assert(__alignof(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA) == 4, "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA alignment mismatch");
static_assert(sizeof(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA) == 32, "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA size mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, SystemTimestamp1Low) == 0x08, "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA.SystemTimestamp1Low offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, HardwareClockTimestampLow) == 0x10, "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA.HardwareClockTimestampLow offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, SystemTimestamp2Low) == 0x18, "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA.SystemTimestamp2Low offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, Header) == 0, "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA.Header offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, Header.Type) == FIELD_OFFSET(NDIS_OBJECT_HEADER, Type), "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA.Header.Type offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, Header.Revision) == FIELD_OFFSET(NDIS_OBJECT_HEADER, Revision), "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA.Header.Revision offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA, Header.Size) == FIELD_OFFSET(NDIS_OBJECT_HEADER, Size), "NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA.Header.Size offset mismatch");

/**
 * The NETIO_NDIS_REQUEST_HEADER structure is the shared 0x2C-byte prefix of NETIO NDIS timestamp requests.
 * This definition is inside the four-byte packing region used by both request layouts.
 */
typedef struct _NETIO_NDIS_REQUEST_HEADER
{
    NDIS_OBJECT_HEADER Header;          // NDIS object header.
    ULONG Reserved04[2];
    NDIS_OID Oid;                       // NDIS object identifier of the request.
    UCHAR Reserved10[20];
    NDIS_STATUS Status;                 // Status of the NDIS request.
    USHORT DataOffset;                  // Offset of the data in the request buffer.
    USHORT Reserved2A;
} NETIO_NDIS_REQUEST_HEADER, *PNETIO_NDIS_REQUEST_HEADER;

static_assert(__alignof(NETIO_NDIS_REQUEST_HEADER) == 4, "NETIO_NDIS_REQUEST_HEADER alignment mismatch");
static_assert(sizeof(NETIO_NDIS_REQUEST_HEADER) == 44, "NETIO_NDIS_REQUEST_HEADER size mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Header) == 0, "NETIO_NDIS_REQUEST_HEADER.Header offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved04) == 4, "NETIO_NDIS_REQUEST_HEADER.Reserved04 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Oid) == 12, "NETIO_NDIS_REQUEST_HEADER.Oid offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved10) == 16, "NETIO_NDIS_REQUEST_HEADER.Reserved10 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Status) == 36, "NETIO_NDIS_REQUEST_HEADER.Status offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, DataOffset) == 40, "NETIO_NDIS_REQUEST_HEADER.DataOffset offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved2A) == 42, "NETIO_NDIS_REQUEST_HEADER.Reserved2A offset mismatch");

/**
 * The NETIO_NDIS_CROSSTIMESTAMP_REQUEST structure is the in/out buffer used by IP Helper's hardware cross timestamp
 * query. The observed buffer is 0x50 bytes on x64 and 0x4C bytes on x86; DataOffset points to Data at byte 0x2C.
 */
typedef struct _NETIO_NDIS_CROSSTIMESTAMP_REQUEST
{
    union
    {
        NETIO_NDIS_REQUEST_HEADER RequestHeader;
        struct
        {
            NDIS_OBJECT_HEADER Header;
            ULONG Reserved04[2];
            NDIS_OID Oid;
            UCHAR Reserved10[20];
            NDIS_STATUS Status;
            USHORT DataOffset;
            USHORT Reserved2A;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    NETIO_NDIS_HARDWARE_CROSSTIMESTAMP_DATA Data; // Cross-timestamp data returned by the request.
#if defined(_WIN64)
    ULONG Reserved4C;
#endif
} NETIO_NDIS_CROSSTIMESTAMP_REQUEST, *PNETIO_NDIS_CROSSTIMESTAMP_REQUEST;

static_assert(__alignof(NETIO_NDIS_CROSSTIMESTAMP_REQUEST) == 4, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST alignment mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Oid) == 0x0C, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Oid offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Status) == 0x24, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Status offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, DataOffset) == 0x28, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.DataOffset offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Data) == 0x2C, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Data offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Header) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Header), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Header offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Reserved04) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved04), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Reserved04 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Oid) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Oid), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Oid offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Reserved10) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved10), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Reserved10 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Status) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Status), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Status offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, DataOffset) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, DataOffset), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.DataOffset offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Reserved2A) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved2A), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Reserved2A offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, RequestHeader) == 0, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.RequestHeader offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Data) == sizeof(NETIO_NDIS_REQUEST_HEADER), "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Data offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_CROSSTIMESTAMP_REQUEST, Header) == 0, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST.Header offset mismatch");

#if defined(_WIN64)
static_assert(sizeof(NETIO_NDIS_CROSSTIMESTAMP_REQUEST) == 0x50, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST size mismatch");
#else
static_assert(sizeof(NETIO_NDIS_CROSSTIMESTAMP_REQUEST) == 0x4C, "NETIO_NDIS_CROSSTIMESTAMP_REQUEST size mismatch");
#endif

/**
 * The NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA structure is the NDIS_TIMESTAMP_CAPABILITIES payload returned for
 * OID_TIMESTAMP_CAPABILITY and OID_TIMESTAMP_CURRENT_CONFIG. TimestampFlags holds eleven hardware flags followed by
 * three software flags (NDIS_TIMESTAMP_CAPABILITY_FLAGS).
 */
typedef struct _NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA
{
    NDIS_OBJECT_HEADER Header;
    ULONG Reserved04;                   // alignment padding; nothing reads or writes it
    ULONG HardwareClockFrequencyHzLow;  // Frequency of the hardware clock in hertz (low 32 bits).
    ULONG HardwareClockFrequencyHzHigh; // Frequency of the hardware clock in hertz (high 32 bits).
    BOOLEAN CrossTimestamp;             // Non-zero if cross timestamps are supported.
    UCHAR Reserved11[7];                // alignment padding; nothing reads or writes it
    ULONG Reserved1[2];                 // NDIS_TIMESTAMP_CAPABILITIES.Reserved1.
    ULONG Reserved2[2];                 // NDIS_TIMESTAMP_CAPABILITIES.Reserved2.
    union
    {
        BOOLEAN TimestampFlags[14];
        NDIS_TIMESTAMP_CAPABILITY_FLAGS TimestampFlagsInfo;
    } DUMMYUNIONNAME2;
    UCHAR Reserved36[2];                // alignment padding; nothing reads or writes it
} NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, *PNETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA;

static_assert(__alignof(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA) == 4, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA alignment mismatch");
static_assert(sizeof(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA) == 56, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA size mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, HardwareClockFrequencyHzLow) == 0x08, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.HardwareClockFrequencyHzLow offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, CrossTimestamp) == 0x10, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.CrossTimestamp offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, Reserved1) == 0x18, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.Reserved1 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, Reserved2) == 0x20, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.Reserved2 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, TimestampFlags) == 0x28, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.TimestampFlags offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, Header) == 0, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.Header offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, Header.Type) == FIELD_OFFSET(NDIS_OBJECT_HEADER, Type), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.Header.Type offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, Header.Revision) == FIELD_OFFSET(NDIS_OBJECT_HEADER, Revision), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.Header.Revision offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, Header.Size) == FIELD_OFFSET(NDIS_OBJECT_HEADER, Size), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.Header.Size offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA, TimestampFlagsInfo) == 0x28, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA.TimestampFlagsInfo offset mismatch");

#define NETIO_NDIS_TIMESTAMP_HARDWARE_FLAG_COUNT 11
#define NETIO_NDIS_TIMESTAMP_SOFTWARE_FLAG_COUNT 3

/**
 * The NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST structure is the in/out buffer used by IP Helper's interface timestamp
 * capability query (IOCTL_NETIO_NDIS_CROSSTIMESTAMP). It shares the NETIO_NDIS_CROSSTIMESTAMP_REQUEST header;
 * the observed buffer is 0x68 bytes on x64.
 */
typedef struct _NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST
{
    union
    {
        NETIO_NDIS_REQUEST_HEADER RequestHeader;
        struct
        {
            NDIS_OBJECT_HEADER Header;
            ULONG Reserved04[2];
            NDIS_OID Oid;
            UCHAR Reserved10[20];
            NDIS_STATUS Status;
            USHORT DataOffset;
            USHORT Reserved2A;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    NETIO_NDIS_TIMESTAMP_CAPABILITIES_DATA Data; // Timestamp capabilities returned by the request.
#if defined(_WIN64)
    ULONG Reserved64;
#endif
} NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, *PNETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST;

static_assert(__alignof(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST) == 4, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST alignment mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Oid) == 0x0C, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Oid offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Status) == 0x24, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Status offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, DataOffset) == 0x28, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.DataOffset offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Data) == 0x2C, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Data offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Header) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Header), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Header offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Reserved04) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved04), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Reserved04 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Oid) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Oid), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Oid offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Reserved10) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved10), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Reserved10 offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Status) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Status), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Status offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, DataOffset) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, DataOffset), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.DataOffset offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Reserved2A) == FIELD_OFFSET(NETIO_NDIS_REQUEST_HEADER, Reserved2A), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Reserved2A offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, RequestHeader) == 0, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.RequestHeader offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Data) == sizeof(NETIO_NDIS_REQUEST_HEADER), "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Data offset mismatch");
static_assert(FIELD_OFFSET(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST, Header) == 0, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST.Header offset mismatch");

#if defined(_WIN64)
static_assert(sizeof(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST) == 0x68, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST size mismatch");
#else
static_assert(sizeof(NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST) == 0x64, "NETIO_NDIS_TIMESTAMP_CAPABILITIES_REQUEST size mismatch");
#endif

typedef _Function_class_(NET_NETWORK_CONNECTIVITY_HINT_CHANGE_CALLBACK)
VOID NTAPI NET_NETWORK_CONNECTIVITY_HINT_CHANGE_CALLBACK(
    _In_opt_ PVOID CallerContext,
    _In_ PNETIO_CONNECTIVITY_HINT ConnectivityHint
    );
typedef NET_NETWORK_CONNECTIVITY_HINT_CHANGE_CALLBACK *PNET_NETWORK_CONNECTIVITY_HINT_CHANGE_CALLBACK;

/**
 * The NETIO_CHANGE_CALLBACK_CONTEXT structure is the per-module context IP Helper passes to NsiRpcRegisterChangeNotification
 * for the Notify*Change2 routines; its NSI callback converts the NSI row and calls Callback(CallerContext, Row, Type).
 */
typedef struct _NETIO_CHANGE_CALLBACK_CONTEXT
{
    ADDRESS_FAMILY Family;          // Family reported to the caller (AF_INET for the IPv4 module, AF_INET6 for the IPv6 module).
    ULONG Reserved;                 // alignment padding; nothing reads or writes it
    union
    {
        PVOID Callback;             // Caller's callback; select the typed view matching the registration.
        PIPINTERFACE_CHANGE_CALLBACK InterfaceCallback;
        PIPFORWARD_CHANGE_CALLBACK RouteCallback;
    } DUMMYUNIONNAME;
    PVOID CallerContext;                // Caller context passed to the callback.
} NETIO_CHANGE_CALLBACK_CONTEXT, *PNETIO_CHANGE_CALLBACK_CONTEXT;

static_assert(FIELD_OFFSET(NETIO_CHANGE_CALLBACK_CONTEXT, InterfaceCallback) == FIELD_OFFSET(NETIO_CHANGE_CALLBACK_CONTEXT, Callback), "NETIO_CHANGE_CALLBACK_CONTEXT.InterfaceCallback offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_CALLBACK_CONTEXT, RouteCallback) == FIELD_OFFSET(NETIO_CHANGE_CALLBACK_CONTEXT, Callback), "NETIO_CHANGE_CALLBACK_CONTEXT.RouteCallback offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_CALLBACK_CONTEXT, Callback) == 0x8, "NETIO_CHANGE_CALLBACK_CONTEXT.Callback offset mismatch");
#ifdef _WIN64
static_assert(sizeof(NETIO_CHANGE_CALLBACK_CONTEXT) == 0x18, "NETIO_CHANGE_CALLBACK_CONTEXT size mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_CALLBACK_CONTEXT, CallerContext) == 0x10, "NETIO_CHANGE_CALLBACK_CONTEXT.CallerContext offset mismatch");
#else
static_assert(sizeof(NETIO_CHANGE_CALLBACK_CONTEXT) == 0x10, "NETIO_CHANGE_CALLBACK_CONTEXT size mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_CALLBACK_CONTEXT, CallerContext) == 0xC, "NETIO_CHANGE_CALLBACK_CONTEXT.CallerContext offset mismatch");
#endif

/**
 * The NETIO_CHANGE_REGISTRATION_HEADER structure starts every notification handle returned by the IP Helper Notify*Change
 * routines. CancelMibChangeNotify2 deregisters each non-NULL module handle and then frees the block.
 */
typedef struct _NETIO_CHANGE_REGISTRATION_HEADER
{
    PVOID Reserved;                             // nothing reads or writes it (IP Helper's register, callback and cancel paths start at ObjectId)
    NSI_OBJECT_ID ObjectId;                     // NSI object the registration watches.
    ULONG Reserved1;                            // alignment padding; nothing reads or writes it
    HANDLE Ipv4NotificationHandle;              // NsiRpcRegisterChangeNotification handle for NPI_MS_IPV4_MODULEID.
    HANDLE Ipv6NotificationHandle;              // Handle for NPI_MS_IPV6_MODULEID.
    HANDLE TeredoNotificationHandle;            // Handle for NPI_MS_FL6T_MODULEID.
    HANDLE NdisNotificationHandle;              // Handle for NPI_MS_NDIS_MODULEID.
    HANDLE ConnectivityHintRegistration;        // Non-NULL for NotifyNetworkConnectivityHintChange registrations.
    PVOID Ipv4CallbackContext;                  // Context registered with the IPv4 (or only) module.
    PVOID Ipv6CallbackContext;                  // Context registered with the IPv6 module.
} NETIO_CHANGE_REGISTRATION_HEADER, *PNETIO_CHANGE_REGISTRATION_HEADER;

#ifdef _WIN64
static_assert(sizeof(NETIO_CHANGE_REGISTRATION_HEADER) == 72, "NETIO_CHANGE_REGISTRATION_HEADER size mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, Ipv4NotificationHandle) == 0x10, "NETIO_CHANGE_REGISTRATION_HEADER.Ipv4NotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, Ipv6NotificationHandle) == 0x18, "NETIO_CHANGE_REGISTRATION_HEADER.Ipv6NotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, TeredoNotificationHandle) == 0x20, "NETIO_CHANGE_REGISTRATION_HEADER.TeredoNotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, NdisNotificationHandle) == 0x28, "NETIO_CHANGE_REGISTRATION_HEADER.NdisNotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, ConnectivityHintRegistration) == 0x30, "NETIO_CHANGE_REGISTRATION_HEADER.ConnectivityHintRegistration offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, ObjectId) == 0x8, "NETIO_CHANGE_REGISTRATION_HEADER.ObjectId offset mismatch");
#else
static_assert(sizeof(NETIO_CHANGE_REGISTRATION_HEADER) == 40, "NETIO_CHANGE_REGISTRATION_HEADER size mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, Ipv4NotificationHandle) == 0xC, "NETIO_CHANGE_REGISTRATION_HEADER.Ipv4NotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, Ipv6NotificationHandle) == 0x10, "NETIO_CHANGE_REGISTRATION_HEADER.Ipv6NotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, TeredoNotificationHandle) == 0x14, "NETIO_CHANGE_REGISTRATION_HEADER.TeredoNotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, NdisNotificationHandle) == 0x18, "NETIO_CHANGE_REGISTRATION_HEADER.NdisNotificationHandle offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, ConnectivityHintRegistration) == 0x1C, "NETIO_CHANGE_REGISTRATION_HEADER.ConnectivityHintRegistration offset mismatch");
static_assert(FIELD_OFFSET(NETIO_CHANGE_REGISTRATION_HEADER, ObjectId) == 0x4, "NETIO_CHANGE_REGISTRATION_HEADER.ObjectId offset mismatch");
#endif

/**
 * The NETIO_COMPARTMENT_CHANGE_ROW structure is the row IP Helper passes to a NotifyCompartmentChange callback.
 */
typedef struct _NETIO_COMPARTMENT_CHANGE_ROW
{
    GUID CompartmentGuid;                   // Copied from the NDIS_NSI_COMPARTMENT_RW of add and parameter-change notifications.
    NET_IF_COMPARTMENT_ID CompartmentId;    // Key of the notification.
    UCHAR Reserved[0x208];                  // nothing reads or writes it (IP Helper zeroes the row and never fills this part)
} NETIO_COMPARTMENT_CHANGE_ROW, *PNETIO_COMPARTMENT_CHANGE_ROW;

static_assert(sizeof(NETIO_COMPARTMENT_CHANGE_ROW) == 540, "NETIO_COMPARTMENT_CHANGE_ROW size mismatch");

/**
 * The NETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION structure is the 0x278-byte notification handle IP Helper's
 * NotifyCompartmentChange allocates. NetioCompartmentChangeCallBack fills Row and calls Callback(CallerContext, &Row, Type).
 */
typedef struct _NETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION
{
    NETIO_CHANGE_REGISTRATION_HEADER Header;    // ObjectId = NsiNdisObjectCompartment; Ipv4CallbackContext = &Callback
    PVOID Callback;                             // Callback invoked on compartment changes.
    PVOID CallerContext;                        // Caller context passed to the callback.
    NETIO_COMPARTMENT_CHANGE_ROW Row;           // Compartment that changed.
} NETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION, *PNETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION;

#ifdef _WIN64
static_assert(sizeof(NETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION) == 632, "NETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION size mismatch");
#else
static_assert(sizeof(NETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION) == 588, "NETIO_NDIS_COMPARTMENT_CHANGE_REGISTRATION size mismatch");
#endif

/**
 * The NETIO_IP_INTERFACE_CHANGE_REGISTRATION structure is the 0x1C8-byte notification handle NotifyIpInterfaceChange
 * allocates, with one callback context and MIB_IPINTERFACE_ROW buffer per address family.
 */
typedef struct _NETIO_IP_INTERFACE_CHANGE_REGISTRATION
{
    NETIO_CHANGE_REGISTRATION_HEADER Header;        // ObjectId = NsiIpObjectIpInterface
    NETIO_CHANGE_CALLBACK_CONTEXT Ipv4Callback;     // Header.Ipv4CallbackContext points here.
    MIB_IPINTERFACE_ROW Ipv4Row;                    // Row filled before the IPv4 callback is called.
    NETIO_CHANGE_CALLBACK_CONTEXT Ipv6Callback;     // Header.Ipv6CallbackContext points here.
    MIB_IPINTERFACE_ROW Ipv6Row;                    // IPv6 interface row for the change.
} NETIO_IP_INTERFACE_CHANGE_REGISTRATION, *PNETIO_IP_INTERFACE_CHANGE_REGISTRATION;

#ifdef _WIN64
static_assert(sizeof(NETIO_IP_INTERFACE_CHANGE_REGISTRATION) == 456, "NETIO_IP_INTERFACE_CHANGE_REGISTRATION size mismatch");
#else
static_assert(sizeof(NETIO_IP_INTERFACE_CHANGE_REGISTRATION) == 408, "NETIO_IP_INTERFACE_CHANGE_REGISTRATION size mismatch");
#endif

/**
 * The NETIO_ROUTE_CHANGE_REGISTRATION structure is the 0x148-byte notification handle NotifyRouteChange2 allocates,
 * with one callback context and MIB_IPFORWARD_ROW2 buffer per address family.
 */
typedef struct _NETIO_ROUTE_CHANGE_REGISTRATION
{
    NETIO_CHANGE_REGISTRATION_HEADER Header;    // ObjectId = NsiIpObjectRoute
    NETIO_CHANGE_CALLBACK_CONTEXT Ipv4Callback; // Header.Ipv4CallbackContext points here.
    MIB_IPFORWARD_ROW2 Ipv4Row;                 // Row NetioRouteChangeCallBack fills before calling the IPv4 callback.
    NETIO_CHANGE_CALLBACK_CONTEXT Ipv6Callback; // Header.Ipv6CallbackContext points here.
    MIB_IPFORWARD_ROW2 Ipv6Row;                 // IPv6 route row for the change.
} NETIO_ROUTE_CHANGE_REGISTRATION, *PNETIO_ROUTE_CHANGE_REGISTRATION;

#ifdef _WIN64
static_assert(sizeof(NETIO_ROUTE_CHANGE_REGISTRATION) == 328, "NETIO_ROUTE_CHANGE_REGISTRATION size mismatch");
#else
static_assert(sizeof(NETIO_ROUTE_CHANGE_REGISTRATION) == 280, "NETIO_ROUTE_CHANGE_REGISTRATION size mismatch");
#endif

/**
 * The NETIO_TEREDO_PORT_CHANGE_REGISTRATION structure is the 0x58-byte notification handle NotifyTeredoPortChange
 * allocates; it is registered with the Teredo framing-layer module (NPI_MS_FL6T_MODULEID).
 */
typedef struct _NETIO_TEREDO_PORT_CHANGE_REGISTRATION
{
    NETIO_CHANGE_REGISTRATION_HEADER Header;    // ObjectId = 3 (NPI_MS_FL6T_MODULEID); Ipv4CallbackContext = &Callback
    PTEREDO_PORT_CHANGE_CALLBACK Callback;      // Callback invoked on Teredo port changes.
    PVOID CallerContext;                        // Caller context passed to the callback.
} NETIO_TEREDO_PORT_CHANGE_REGISTRATION, *PNETIO_TEREDO_PORT_CHANGE_REGISTRATION;

#ifdef _WIN64
static_assert(sizeof(NETIO_TEREDO_PORT_CHANGE_REGISTRATION) == 88, "NETIO_TEREDO_PORT_CHANGE_REGISTRATION size mismatch");
#else
static_assert(sizeof(NETIO_TEREDO_PORT_CHANGE_REGISTRATION) == 48, "NETIO_TEREDO_PORT_CHANGE_REGISTRATION size mismatch");
#endif

/**
 * The NSI_FL_VIRTUAL_INTERFACE_KEY structure is the key of a framing-layer virtual interface (NPI_MS_FL48_MODULEID or
 * NPI_MS_FL68_MODULEID, NsiFlObjectVirtualInterface). IP Helper uses it for Get/Set/Create/DeleteFlVirtualInterface.
 */
typedef struct _NSI_FL_VIRTUAL_INTERFACE_KEY
{
    NET_LUID InterfaceLuid;                     // Framing-layer (physical) interface.
    GUID CompartmentGuid;                       // Get: compartment of the virtual interface; create: compartment to put it in.
    ULONG VirtualInterfaceId;                   // 0 selects the interface's default client interface.
    NET_FL_ISOLATION_MODE IsolationMode;        // 0..2 (get: from the NDIS isolation mode; set: values above 2 are rejected).
} NSI_FL_VIRTUAL_INTERFACE_KEY, *PNSI_FL_VIRTUAL_INTERFACE_KEY;

static_assert(sizeof(NSI_FL_VIRTUAL_INTERFACE_KEY) == 32, "NSI_FL_VIRTUAL_INTERFACE_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_KEY, IsolationMode) == 0x1C, "NSI_FL_VIRTUAL_INTERFACE_KEY.IsolationMode offset mismatch");

/**
 * The NSI_FL_VIRTUAL_INTERFACE_RW structure is the read/write block of a framing-layer virtual interface
 * (NsiFlObjectVirtualInterface). CreateFlVirtualInterface and SetFlVirtualInterface write it.
 */
typedef struct _NSI_FL_VIRTUAL_INTERFACE_RW
{
    BOOLEAN AllowLocalNd;                   // MIB_FL_VIRTUAL_INTERFACE_ROW.AllowLocalNd; SetAll maps 0/1 to client-interface state bit 0x02, or 0xFF to leave it unchanged.
} NSI_FL_VIRTUAL_INTERFACE_RW, *PNSI_FL_VIRTUAL_INTERFACE_RW;

static_assert(sizeof(NSI_FL_VIRTUAL_INTERFACE_RW) == 1, "NSI_FL_VIRTUAL_INTERFACE_RW size mismatch");

/**
 * The NSI_FL_VIRTUAL_INTERFACE_ROD structure is the read-only dynamic block of a framing-layer virtual interface: its
 * index and the per-processor statistics of its client interface summed over all processors.
 */
typedef struct _NSI_FL_VIRTUAL_INTERFACE_ROD
{
    NET_IFINDEX VirtualInterfaceIndex;      // Best-effort name: index FlIfCreateVirtualInterface returned for the virtual interface.
    union
    {
        ULONG Counters32[2];                // Per-processor client interface statistics.
        struct
        {
            ULONG AttachedFlsnpiClients;
            ULONG FlsnpiClientConfigErrors;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    ULONG Reserved;                         // alignment padding; nothing reads or writes it
    union
    {
        ULONG64 Counters64[15];             // Per-processor client interface statistics.
        struct
        {
            ULONG64 FlsnpiClientInjectErrors;
            ULONG64 FlsnpiClientCloneErrors;
            ULONG64 InFlsnpiIndicatedPackets;
            ULONG64 InFlsnpiClientReturnedPackets;
            ULONG64 InFlsnpiClientSilentlyDroppedPackets;
            ULONG64 InFlsnpiClientDroppedPackets;
            ULONG64 InFlsnpiClientInjectedPackets;
            ULONG64 InFlsnpiClientClonedPackets;
            ULONG64 OutFlsnpiIndicatedPackets;
            ULONG64 OutFlsnpiClientReturnedPackets;
            ULONG64 OutFlsnpiClientDroppedPackets;
            ULONG64 OutFlsnpiClientSilentlyDroppedPackets;
            ULONG64 OutFlsnpiClientInjectedPackets;
            ULONG64 OutFlsnpiClientClonedPackets;
            ULONG64 OutFlsnpiClientClonedPacketsForNbSplit;
        } DUMMYSTRUCTNAME2;
    } DUMMYUNIONNAME2;
} NSI_FL_VIRTUAL_INTERFACE_ROD, *PNSI_FL_VIRTUAL_INTERFACE_ROD;

static_assert(sizeof(NSI_FL_VIRTUAL_INTERFACE_ROD) == 136, "NSI_FL_VIRTUAL_INTERFACE_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters32) == 4, "NSI_FL_VIRTUAL_INTERFACE_ROD.Counters32 offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Reserved) == 0x0C, "NSI_FL_VIRTUAL_INTERFACE_ROD.Reserved offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) == 0x10, "NSI_FL_VIRTUAL_INTERFACE_ROD.Counters64 offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, AttachedFlsnpiClients) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters32) + 0 * sizeof(ULONG), "NSI_FL_VIRTUAL_INTERFACE_ROD.AttachedFlsnpiClients offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, FlsnpiClientConfigErrors) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters32) + 1 * sizeof(ULONG), "NSI_FL_VIRTUAL_INTERFACE_ROD.FlsnpiClientConfigErrors offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, FlsnpiClientInjectErrors) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 0 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.FlsnpiClientInjectErrors offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, FlsnpiClientCloneErrors) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 1 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.FlsnpiClientCloneErrors offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, InFlsnpiIndicatedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 2 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.InFlsnpiIndicatedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, InFlsnpiClientReturnedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 3 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.InFlsnpiClientReturnedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, InFlsnpiClientSilentlyDroppedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 4 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.InFlsnpiClientSilentlyDroppedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, InFlsnpiClientDroppedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 5 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.InFlsnpiClientDroppedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, InFlsnpiClientInjectedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 6 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.InFlsnpiClientInjectedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, InFlsnpiClientClonedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 7 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.InFlsnpiClientClonedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, OutFlsnpiIndicatedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 8 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.OutFlsnpiIndicatedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, OutFlsnpiClientReturnedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 9 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.OutFlsnpiClientReturnedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, OutFlsnpiClientDroppedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 10 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.OutFlsnpiClientDroppedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, OutFlsnpiClientSilentlyDroppedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 11 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.OutFlsnpiClientSilentlyDroppedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, OutFlsnpiClientInjectedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 12 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.OutFlsnpiClientInjectedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, OutFlsnpiClientClonedPackets) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 13 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.OutFlsnpiClientClonedPackets offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, OutFlsnpiClientClonedPacketsForNbSplit) == FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, Counters64) + 14 * sizeof(ULONG64), "NSI_FL_VIRTUAL_INTERFACE_ROD.OutFlsnpiClientClonedPacketsForNbSplit offset mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROD, VirtualInterfaceIndex) == 0x0, "NSI_FL_VIRTUAL_INTERFACE_ROD.VirtualInterfaceIndex offset mismatch");

/**
 * The NSI_FL_VIRTUAL_INTERFACE_ROS structure is the read-only static block of a framing-layer virtual interface.
 */
typedef struct _NSI_FL_VIRTUAL_INTERFACE_ROS
{
    NET_LUID VirtualInterfaceLuid;                                      // Best-effort name: LUID FlIfCreateVirtualInterface returned for the virtual interface.
    NET_FL_VIRTUAL_INTERFACE_ORIGIN VirtualInterfaceType;               // Best-effort name: 2 for the default client interface.
    ULONG Reserved;                                                     // alignment padding; nothing reads or writes it
} NSI_FL_VIRTUAL_INTERFACE_ROS, *PNSI_FL_VIRTUAL_INTERFACE_ROS;

static_assert(sizeof(NSI_FL_VIRTUAL_INTERFACE_ROS) == 16, "NSI_FL_VIRTUAL_INTERFACE_ROS size mismatch");
static_assert(FIELD_OFFSET(NSI_FL_VIRTUAL_INTERFACE_ROS, VirtualInterfaceType) == 0x8, "NSI_FL_VIRTUAL_INTERFACE_ROS.VirtualInterfaceType offset mismatch");

/**
 * The NSI_FL_GLOBAL_RW structure is the read/write block of NsiFlObjectGlobal (no key; tcpip!FlGetAllGlobalParameters).
 * The values exist only when the framing-layer module has an optional callback registered; otherwise GetAll returns zeros
 * and SetAll fails with STATUS_NOT_SUPPORTED. SetAll requires NsiSetCreateOrSet and notifies the module's interfaces.
 */
typedef struct _NSI_FL_GLOBAL_RW
{
    UCHAR PacketCoalescingEnabled;          // Bit 0 controls the interface packet-coalescing filter enable flag.
    UCHAR PacketCoalescingMediaMask;        // Bit 0 bypasses the physical-medium check for eligible adapters.
} NSI_FL_GLOBAL_RW, *PNSI_FL_GLOBAL_RW;

static_assert(sizeof(NSI_FL_GLOBAL_RW) == 2, "NSI_FL_GLOBAL_RW size mismatch");

/**
 * The NSI_FL_GLOBAL_ROD structure is the read-only dynamic block of NsiFlObjectGlobal.
 */
typedef struct _NSI_FL_GLOBAL_ROD
{
    ULONG InterfaceCount;                   // Number of entries in the framing-layer provider interface set.
    UCHAR BindsComplete;                    // Set on the provider-wide NetEventBindsComplete notification.
    UCHAR Reserved[3];
} NSI_FL_GLOBAL_ROD, *PNSI_FL_GLOBAL_ROD;

static_assert(sizeof(NSI_FL_GLOBAL_ROD) == 8, "NSI_FL_GLOBAL_ROD size mismatch");

/**
 * The NSI_FL_INTERFACE_RW structure is the read/write block of NsiFlObjectInterface (key: NET_LUID;
 * tcpip!FlGetAllInterfaceParameters). GetAll copies the interface's address bytes, up to the interface's own address
 * length (at most 32); the rest is left as passed in.
 */
typedef struct _NSI_FL_INTERFACE_RW
{
    UCHAR Address[32];                      // GetAll copies the framing interface address, up to its reported address length (maximum 32 bytes).
} NSI_FL_INTERFACE_RW, *PNSI_FL_INTERFACE_RW;

static_assert(sizeof(NSI_FL_INTERFACE_RW) == 0x20, "NSI_FL_INTERFACE_RW size mismatch");

/**
 * The NSI_WOL_PATTERN_DATA is the 0x98-byte pattern payload shared by the framing-layer and IP wake-pattern keys.
 * FlpSetWolPattern treats it as a 128-bit mask, 128-byte pattern buffer, one-byte active pattern length, and NDIS pattern ID.
 */
typedef struct _NSI_WOL_PATTERN_DATA
{
    UCHAR Mask[16];                      // Bitmap selecting significant bytes in Pattern.
    UCHAR Pattern[128];                  // Pattern bytes.
    UCHAR PatternSize;                   // Number of active bytes in Pattern (0..128).
    UCHAR Reserved91[3];
    ULONG PatternId;                     // NDIS pattern identifier carried into the NDIS WoL pattern.
} NSI_WOL_PATTERN_DATA, *PNSI_WOL_PATTERN_DATA;

static_assert(sizeof(NSI_WOL_PATTERN_DATA) == 0x98, "NSI_WOL_PATTERN_DATA size mismatch");
static_assert(FIELD_OFFSET(NSI_WOL_PATTERN_DATA, Pattern) == 0x10, "NSI_WOL_PATTERN_DATA.Pattern offset mismatch");
static_assert(FIELD_OFFSET(NSI_WOL_PATTERN_DATA, PatternSize) == 0x90, "NSI_WOL_PATTERN_DATA.PatternSize offset mismatch");
static_assert(FIELD_OFFSET(NSI_WOL_PATTERN_DATA, PatternId) == 0x94, "NSI_WOL_PATTERN_DATA.PatternId offset mismatch");

/**
 * The NSI_FL_WOL_PATTERN_KEY structure is the key of NsiFlObjectWolPattern (SetAll only, tcpip!FlSetAllWolPatternParameters).
 * The whole key is passed to FlpSetWolPattern; NsiSetCreateOnly adds the pattern and NsiSetDelete removes it.
 */
typedef struct _NSI_FL_WOL_PATTERN_KEY
{
    NET_LUID InterfaceLuid;
    union
    {
        UCHAR Pattern[0x98];
        NSI_WOL_PATTERN_DATA PatternData;
    } DUMMYUNIONNAME;
} NSI_FL_WOL_PATTERN_KEY, *PNSI_FL_WOL_PATTERN_KEY;

static_assert(sizeof(NSI_FL_WOL_PATTERN_KEY) == 0xA0, "NSI_FL_WOL_PATTERN_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_FL_WOL_PATTERN_KEY, PatternData) == 8, "NSI_FL_WOL_PATTERN_KEY.PatternData offset mismatch");

/**
 * The NSI_FL_NETBT_GLOBAL_TRIAGE_KEY structure is the key of NsiFlObjectNetBTGlobalTriage (NPI_MS_FL48_MODULEID only;
 * SetAll only, tcpip!FlSetAllFlNetBTGlobalTriageParameters). NsiSetCreateOnly stores the value in tcpip's
 * gNetBTGlobalTriageBlock and NsiSetDelete clears it; both require NsiActive.
 */
typedef struct _NSI_FL_NETBT_GLOBAL_TRIAGE_KEY
{
    ULONG64 TriageBlock;                    // Address of NetBT's triage block (kernel callers).
} NSI_FL_NETBT_GLOBAL_TRIAGE_KEY, *PNSI_FL_NETBT_GLOBAL_TRIAGE_KEY;

static_assert(sizeof(NSI_FL_NETBT_GLOBAL_TRIAGE_KEY) == 8, "NSI_FL_NETBT_GLOBAL_TRIAGE_KEY size mismatch");

//
// Teredo framing layer (NPI_MS_FL6T_MODULEID) object blocks; tcpip!Fl*Teredo*/Fl*Tunnel* handlers.
//

/**
 * The NSI_FL6T_TUNNEL_RW structure is the read/write block of NsiFl6tObjectTunnel (no key).
 */
typedef struct _NSI_FL6T_TUNNEL_RW
{
    BOOLEAN TriggerClient;                  // tcpip!TeredoTriggerClient.
} NSI_FL6T_TUNNEL_RW, *PNSI_FL6T_TUNNEL_RW;

static_assert(sizeof(NSI_FL6T_TUNNEL_RW) == 1, "NSI_FL6T_TUNNEL_RW size mismatch");

/**
 * The NSI_FL6T_TUNNEL_ROD structure is the read-only dynamic block of NsiFl6tObjectTunnel.
 */
typedef struct _NSI_FL6T_TUNNEL_ROD
{
    ULONG State;                            // tcpip!Fl6tTunnelReadOnlyDynamic.
    ULONG Reserved;                         // Not written.
} NSI_FL6T_TUNNEL_ROD, *PNSI_FL6T_TUNNEL_ROD;

static_assert(sizeof(NSI_FL6T_TUNNEL_ROD) == 8, "NSI_FL6T_TUNNEL_ROD size mismatch");

/**
 * The NSI_FL6T_TEREDO_RW structure is the read/write block of NsiFl6tObjectTeredo (no key).
 */
typedef struct _NSI_FL6T_TEREDO_RW
{
    ULONG State;                            // tcpip!Fl6tTeredoStateReadWrite.
    ULONG NatType;                          // NAT classification determined during Teredo qualification.
    UCHAR PortPreserved;                    // Set when the local and global UDP port numbers match.
    UCHAR ExternalMappingState;             // External port-mapping state from the Teredo client.
    USHORT Reserved;
} NSI_FL6T_TEREDO_RW, *PNSI_FL6T_TEREDO_RW;

static_assert(sizeof(NSI_FL6T_TEREDO_RW) == 0xC, "NSI_FL6T_TEREDO_RW size mismatch");

/**
 * The NSI_FL6T_CLIENT_PORT_RW structure is the read/write block of NsiFl6tObjectClientPort (no key). GetAll fails with
 * STATUS_DEVICE_NOT_READY until the Teredo client has a port.
 */
typedef struct _NSI_FL6T_CLIENT_PORT_RW
{
    USHORT Port;                            // tcpip!Fl6tTeredoPortReadWrite.
} NSI_FL6T_CLIENT_PORT_RW, *PNSI_FL6T_CLIENT_PORT_RW;

static_assert(sizeof(NSI_FL6T_CLIENT_PORT_RW) == 2, "NSI_FL6T_CLIENT_PORT_RW size mismatch");

/**
 * The NSI_FL6T_INTERFACE_REMOTE_ADDRESS_RW structure is the read/write block of NsiFl6tObjectInterfaceRemoteAddress
 * (key: NET_LUID). GetAll copies the bytes that follow the interface's local address (NSI_FL_INTERFACE_RW), up to the
 * same address length (at most 32).
 */
typedef struct _NSI_FL6T_INTERFACE_REMOTE_ADDRESS_RW
{
    UCHAR RemoteAddress[32];                // GetAll copies the address bytes following the framing interface's local address, up to that address length (maximum 32 bytes).
} NSI_FL6T_INTERFACE_REMOTE_ADDRESS_RW, *PNSI_FL6T_INTERFACE_REMOTE_ADDRESS_RW;

static_assert(sizeof(NSI_FL6T_INTERFACE_REMOTE_ADDRESS_RW) == 0x20, "NSI_FL6T_INTERFACE_REMOTE_ADDRESS_RW size mismatch");

/**
 * The NSI_FL6T_TUNNEL_PHYSICAL_INTERFACE_ASSOCIATION_RW structure is the read/write block of
 * NsiFl6tObjectTunnelPhysicalInterfaceAssociation (key: NET_LUID; SetAll only, NsiSetDefault). tcpip forwards it
 * unchanged to the interface as NDIS OID 0x0F010106.
 */
typedef struct _NSI_FL6T_TUNNEL_PHYSICAL_INTERFACE_ASSOCIATION_RW
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // Network compartment that owns the tunnel association.
    NET_IFINDEX PhysicalInterfaceIndex;    // Index of the physical IPv4 interface.
    IN_ADDR LocalAddress;                  // Local IPv4 address in network byte order.
    BOOLEAN Remove;                        // Set when removing the association.
    UCHAR Reserved0D[3];                   // IP Helper writes zeros.
    LONG AddressPreference;                // Address preference passed by IP Helper, or -1 on initial association.
} NSI_FL6T_TUNNEL_PHYSICAL_INTERFACE_ASSOCIATION_RW, *PNSI_FL6T_TUNNEL_PHYSICAL_INTERFACE_ASSOCIATION_RW;

static_assert(sizeof(NSI_FL6T_TUNNEL_PHYSICAL_INTERFACE_ASSOCIATION_RW) == 0x14, "NSI_FL6T_TUNNEL_PHYSICAL_INTERFACE_ASSOCIATION_RW size mismatch");

/**
 * The NSI_FL6T_TUNNEL_POTENTIAL_ROUTER_RW structure is the read/write block of NsiFl6tObjectTunnelPotentialRouter
 * (key: NET_LUID; SetAll only). NsiSetCreateOrSet with the block, or NsiSetReset without it, is forwarded to the interface
 * as NDIS OID 0x0F010117.
 */
typedef struct _NSI_FL6T_TUNNEL_POTENTIAL_ROUTER_RW
{
    IN_ADDR RouterAddress;                  // IPv4 address of the ISATAP potential router, in network byte order.
} NSI_FL6T_TUNNEL_POTENTIAL_ROUTER_RW, *PNSI_FL6T_TUNNEL_POTENTIAL_ROUTER_RW;

static_assert(sizeof(NSI_FL6T_TUNNEL_POTENTIAL_ROUTER_RW) == 4, "NSI_FL6T_TUNNEL_POTENTIAL_ROUTER_RW size mismatch");

/**
 * The NSI_FL6T_TEREDO_SHUNT_RW structure is the read/write block of NsiFl6tObjectTeredoShunt (no key).
 */
typedef struct _NSI_FL6T_TEREDO_SHUNT_RW
{
    BOOLEAN Enabled;                        // The only field consumed by FlSetAllTeredoShuntParameters.
    UCHAR Reserved[7];
    ULONG64 ReceiveCount;                   // One per NET_BUFFER_LIST processed by Fl6tpShuntReceiveNetBufferList.
    ULONG64 SendCount;                      // Incremented by Fl6tpTeredoShuntSendPackets on the shunted send path.
} NSI_FL6T_TEREDO_SHUNT_RW, *PNSI_FL6T_TEREDO_SHUNT_RW;

static_assert(sizeof(NSI_FL6T_TEREDO_SHUNT_RW) == 0x18, "NSI_FL6T_TEREDO_SHUNT_RW size mismatch");

//
// tcpip RDMA framing-layer provider (tcpip!FlRdmaNsi*).
//

/**
 * The NSI_FL_RDMA_INTERFACE_ROD structure is the read-only dynamic block of NsiFlRdmaObjectInterface (key: NET_IFINDEX).
 */
typedef struct _NSI_FL_RDMA_INTERFACE_ROD
{
    BOOLEAN NdkOperational;                 // TRUE when the interface's NDK state flags allow RDMA.
} NSI_FL_RDMA_INTERFACE_ROD, *PNSI_FL_RDMA_INTERFACE_ROD;

static_assert(sizeof(NSI_FL_RDMA_INTERFACE_ROD) == 1, "NSI_FL_RDMA_INTERFACE_ROD size mismatch");

/**
 * The NSI_FL_RDMA_INTERFACE_ROS structure is the read-only static block of NsiFlRdmaObjectInterface.
 */
typedef struct _NSI_FL_RDMA_INTERFACE_ROS
{
    NET_LUID InterfaceLuid;                 // LUID copied from the framing-layer interface.
} NSI_FL_RDMA_INTERFACE_ROS, *PNSI_FL_RDMA_INTERFACE_ROS;

static_assert(sizeof(NSI_FL_RDMA_INTERFACE_ROS) == 8, "NSI_FL_RDMA_INTERFACE_ROS size mismatch");

/**
 * The NSI_FL_RDMA_GLOBAL_RW structure is the read/write block of NsiFlRdmaObjectGlobal (no key).
 */
typedef struct _NSI_FL_RDMA_GLOBAL_RW
{
    BOOLEAN NdkEnabled;                     // !FlRdmaIsGlobalNDKDisabled().
} NSI_FL_RDMA_GLOBAL_RW, *PNSI_FL_RDMA_GLOBAL_RW;

static_assert(sizeof(NSI_FL_RDMA_GLOBAL_RW) == 1, "NSI_FL_RDMA_GLOBAL_RW size mismatch");

/**
 * The NSI_FL_RDMA_LOCAL_ENDPOINT_KEY structure is the key of NsiFlRdmaObjectLocalEndpoint (enumeration only, tcpip!FlRdmaNsiEnumerateNdkItemsCommon).
 */
typedef struct _NSI_FL_RDMA_LOCAL_ENDPOINT_KEY
{
    NET_IFINDEX InterfaceIndex;
    SOCKADDR_INET LocalAddress;
} NSI_FL_RDMA_LOCAL_ENDPOINT_KEY, *PNSI_FL_RDMA_LOCAL_ENDPOINT_KEY;

static_assert(sizeof(NSI_FL_RDMA_LOCAL_ENDPOINT_KEY) == 0x20, "NSI_FL_RDMA_LOCAL_ENDPOINT_KEY size mismatch");

/**
 * The NSI_FL_RDMA_CONNECTION_KEY structure is the key of NsiFlRdmaObjectConnection (enumeration only).
 */
typedef struct _NSI_FL_RDMA_CONNECTION_KEY
{
    NET_IFINDEX InterfaceIndex;
    SOCKADDR_INET LocalAddress;
    SOCKADDR_INET RemoteAddress;
} NSI_FL_RDMA_CONNECTION_KEY, *PNSI_FL_RDMA_CONNECTION_KEY;

static_assert(sizeof(NSI_FL_RDMA_CONNECTION_KEY) == 0x3C, "NSI_FL_RDMA_CONNECTION_KEY size mismatch");

/**
 * The NSI_FL_RDMA_ENDPOINT_ROS structure is the read-only static block of NsiFlRdmaObjectConnection and NsiFlRdmaObjectLocalEndpoint.
 */
typedef struct _NSI_FL_RDMA_ENDPOINT_ROS
{
    BOOLEAN HasMappedTcpRow;                // A corresponding TCP address row immediately follows.
    BOOLEAN UserModeOwner;                  // Copied from the NDK entry. Unwritten on the mapped TCP row.
    BOOLEAN Listener;                       // Written for NDK local endpoints. Unwritten for connections and mapped TCP rows.
    UCHAR Reserved03;                       // Not written.
    ULONG OwnerPid;                         // Process ID from the NDK entry. Unwritten on the mapped TCP row.
} NSI_FL_RDMA_ENDPOINT_ROS, *PNSI_FL_RDMA_ENDPOINT_ROS;

static_assert(sizeof(NSI_FL_RDMA_ENDPOINT_ROS) == 8, "NSI_FL_RDMA_ENDPOINT_ROS size mismatch");

/**
 * The read-only dynamic block of NsiRawObjectGlobal (key: ADDRESS_FAMILY; tcpip!RawGetAllGlobalParameters) has the
 * MIB_UDPSTATS2 layout: the raw transport's per-processor datagram counters summed over all processors.
 */
typedef MIB_UDPSTATS2 NSI_RAW_GLOBAL_ROD, *PNSI_RAW_GLOBAL_ROD;

/**
 * The NSI_RSS_INTERFACE_ROD structure is the read-only dynamic block of NsiRssObjectInterface (key: NET_IFINDEX; tcpip!RssGetAllInterfaceParameters).
 */
typedef struct _NSI_RSS_INTERFACE_ROD
{
    BOOLEAN RssEnabled;                     // At least one adapter in the interface binding has RSS enabled.
} NSI_RSS_INTERFACE_ROD, *PNSI_RSS_INTERFACE_ROD;

static_assert(sizeof(NSI_RSS_INTERFACE_ROD) == 1, "NSI_RSS_INTERFACE_ROD size mismatch");

//
// TCP module (NPI_MS_TCP_MODULEID) object blocks not covered elsewhere.
//

/**
 * The NSI_TCP_INTERFACE_RW structure is the read/write block of NsiTcpObjectInterface (key: NET_LUID; the per-interface
 * TCP settings of tcpip's offload/OLM interface; tcpip!OlmQueryTcpInterfaceParametersByLuid,
 * OlmSetTcpInterfaceParametersByLuid). On set, 0xFFFF leaves a field unchanged; SetAll accepts NsiSetDefault and
 * NsiSetCreateOrSet, and OlmValidateTcpInterfaceParameters rejects out-of-range values without failing the request.
 */
typedef struct _NSI_TCP_INTERFACE_RW
{
    USHORT DelayedAckFrequency;              // 1-255. Overrides the applicable template when explicitly configured.
    USHORT DelayedAckInterval;               // SetAll scales by 100 before validating the stored value against 1-600.
    USHORT Value04;                         // OLM initializes this to 0 and stores/returns the NSI value (0 or 1); 0xFFFF leaves it unchanged. NetioRegSyncInterface maps only the other two fields; no OLM runtime consumer was found.
} NSI_TCP_INTERFACE_RW, *PNSI_TCP_INTERFACE_RW;

static_assert(sizeof(NSI_TCP_INTERFACE_RW) == 6, "NSI_TCP_INTERFACE_RW size mismatch");

/**
 * The NSI_TCP_INTERFACE_ROS structure is the optional read-only static block of NsiTcpObjectInterface: a copy of 16 bytes
 * of the OLM interface (+0x58) that begin with the "explicitly configured" flags of NSI_TCP_INTERFACE_RW.
 */
typedef struct _NSI_TCP_INTERFACE_ROS
{
    BOOLEAN DelayedAckIntervalConfigured;   // Set when DelayedAckInterval was set explicitly.
    UCHAR Reserved01;
    USHORT PhysicalMediumType;              // Low 16 bits of the framing interface physical medium type.
    BOOLEAN DelayedAckFrequencyConfigured;  // Set when DelayedAckFrequency was set explicitly.
    BOOLEAN PatternCoalescingSupported;      // TcpIsCoalescedPatternRequired checks this before querying NETIO.
    UCHAR Unknown06[2];                    // Copied from OLM +0x5E..+0x5F. Starts zero in the OLM allocation.
    ULONG PatternCoalescingValue;           // NETIO requires coalescing when enabled and this value is below its base supported slot count.
    NET_IFINDEX InterfaceIndex;             // Interface index passed to TCP_INTERFACE_RSC_STATE_CHANGE.
} NSI_TCP_INTERFACE_ROS, *PNSI_TCP_INTERFACE_ROS;

static_assert(sizeof(NSI_TCP_INTERFACE_ROS) == 0x10, "NSI_TCP_INTERFACE_ROS size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_INTERFACE_ROS, PhysicalMediumType) == 0x02, "NSI_TCP_INTERFACE_ROS.PhysicalMediumType offset mismatch");

/**
 * The NSI_TCP_INTERFACE_CONNECTION_OFFLOAD_ROD structure is the read-only dynamic block of
 * NsiTcpObjectInterfaceConnectionOffload (key: NET_LUID). The current getter writes zero to Value00 and Value04, clears
 * only bits 0-2 of Flags08 and bits 0-3 of Flags0C, and leaves all other bits as supplied in the output buffer. It does not
 * populate these legacy fields from live connection-offload state.
 */
typedef struct _NSI_TCP_INTERFACE_CONNECTION_OFFLOAD_ROD
{
    ULONG Value00;
    ULONG Value04;
    UCHAR Flags08;                          // Bits 0-2.
    UCHAR Reserved09[3];
    ULONG Flags0C;                          // Bits 0-3.
} NSI_TCP_INTERFACE_CONNECTION_OFFLOAD_ROD, *PNSI_TCP_INTERFACE_CONNECTION_OFFLOAD_ROD;

static_assert(sizeof(NSI_TCP_INTERFACE_CONNECTION_OFFLOAD_ROD) == 0x10, "NSI_TCP_INTERFACE_CONNECTION_OFFLOAD_ROD size mismatch");

/**
 * The NSI_TCP_SECURITY_RW structure is the read/write block of NsiTcpObjectSecurity (no key): the settings of
 * "netsh interface tcp set security mpp=... profiles=..." (tcpip!TcpGetAllSecurityParameters, TcpSecuritySetAllParameters,
 * TcpMppSetAllParameters). On set, -1 leaves a field unchanged; NsiSetReset restores MemoryPressureProtection = 2 and
 * Profiles = 1. GetAll returns each field as a boolean (1 when enabled).
 */
typedef struct _NSI_TCP_SECURITY_RW
{
    UCHAR Reserved00;                       // Always 0 on read; not read on set.
    UCHAR Reserved01[3];
    ULONG MemoryPressureProtection;         // 0 disabled, 1 enabled, 2 default (treated as enabled); values above 2 fail.
    ULONG Profiles;                         // 0 disabled, 1 enabled; values above 1 fail.
} NSI_TCP_SECURITY_RW, *PNSI_TCP_SECURITY_RW;

static_assert(sizeof(NSI_TCP_SECURITY_RW) == 0xC, "NSI_TCP_SECURITY_RW size mismatch");

/**
 * The NSI_TCP_SECURITY_ROD structure is the read-only dynamic block of NsiTcpObjectSecurity: a copy of tcpip!SecurityRod,
 * counters updated by SYN-attack and memory-pressure-protection (MPP) code. The comments identify the observed update routines.
 */
typedef struct _NSI_TCP_SECURITY_ROD
{
    ULONG SynRcvdLimitHits;                 // TcpCheckSynRcvdLimit.
    ULONG ReassemblyQuotaHits;              // TcpTcbReassemblyCheckQuota, TcpTcbReassemblyInsertNetBufferList.
    ULONG64 Reserved08;                     // Not updated by any function found.
    ULONG CarefulDatagramDrops;             // TcpSynTcbReceive, TcpTcbCarefulDatagram.
    ULONG Reserved14;
    ULONG64 MppEpisodes;                    // TcpMppStartEpisode.
    ULONG64 MppAbortedConnections;          // Connections aborted during TcpPartitionStartOrContinueMppEvaluation.
    ULONG64 MppTimeouts;                    // TcpTimerMppTimeoutHandler, TcpMppCheckNewEpisode.
} NSI_TCP_SECURITY_ROD, *PNSI_TCP_SECURITY_ROD;

static_assert(sizeof(NSI_TCP_SECURITY_ROD) == 0x30, "NSI_TCP_SECURITY_ROD size mismatch");

/**
 * The NSI_TCP_RSC_FAILURE_REASON values are rendered by netiohlp!NhpGetRscFailureResource. Values not listed here are
 * also rendered as Unknown.
 */
typedef enum _NSI_TCP_RSC_FAILURE_REASON
{
    NsiTcpRscFailureReasonNoFailure = 0,                  // "No Failure" (resource 70112).
    NsiTcpRscFailureReasonUnknown = 1,                    // "Unknown" (resource 70113).
    NsiTcpRscFailureReasonSystemPolicy = 2,               // "System Policy" (resource 70114).
    NsiTcpRscFailureReasonNicCapacityReached = 3,         // "NIC Capacity Reached" (resource 70115).
    NsiTcpRscFailureReasonSystemLowOnMemory = 4,          // "System Low On Memory" (resource 70116).
    NsiTcpRscFailureReasonWfpDriver = 5,                  // "WFP driver" (resource 70117).
    NsiTcpRscFailureReasonForwardingEnabled = 7,          // "Forwarding Enabled" (resource 70118).
    NsiTcpRscFailureReasonHardwareCapability = 8,         // "Hardware capability" (resource 70119).
    NsiTcpRscFailureReasonNdisFilterOrNicProperty = 9     // "NDIS filter/NIC property" (resource 70120).
} NSI_TCP_RSC_FAILURE_REASON;

static_assert(sizeof(NSI_TCP_RSC_FAILURE_REASON) == sizeof(ULONG), "NSI_TCP_RSC_FAILURE_REASON size mismatch");

/**
 * The NSI_TCP_RSC_STATS_ROD structure is the read-only dynamic block of NsiTcpObjectRscStats (key: NET_LUID, exactly
 * 8 bytes; tcpip!OlmTcpRscGetAllStats): the receive segment coalescing state of the interface (Get-NetAdapterRsc) and its
 * statistics. The NDIS counters come from OID_TCP_RSC_STATISTICS (NDIS_RSC_STATISTICS_INFO) of the IPv4 or IPv6
 * interface on which RSC is operational, and are zero otherwise.
 */
typedef struct _NSI_TCP_RSC_STATS_ROD
{
    BOOLEAN IPv4Enabled;                    // Non-zero if receive segment coalescing is enabled for IPv4.
    BOOLEAN IPv6Enabled;                    // Non-zero if receive segment coalescing is enabled for IPv6.
    BOOLEAN IPv4OperationalState;           // Non-zero if receive segment coalescing is operational for IPv4.
    BOOLEAN IPv6OperationalState;           // Non-zero if receive segment coalescing is operational for IPv6.
    ULONG RscConnectionCount;               // Tracks connections counted by OlmIncrementRscConnectionCount.
    ULONG64 IndicatedScuBytes;              // Total size in bytes of indicated SCUs; sums IPv4 and IPv6 TCP per-processor +0x18 (tcpip!TcpQueryRscPerformanceCounters). netiohlp!NhpTcpShowRscStats passes +0x08 as %9!u! ("Total size of all indicated SCUs").
    ULONG64 IndicatedScuCount;              // Total SCUs indicated; sums IPv4 and IPv6 TCP per-processor +0x20 (tcpip!TcpQueryRscPerformanceCounters). netiohlp!NhpTcpShowRscStats passes +0x10 as %8!u! ("Total number of SCUs indicated").
    NSI_TCP_RSC_FAILURE_REASON IPv4FailureReason; // netiohlp maps this code to the localized RSC failure reason.
    NSI_TCP_RSC_FAILURE_REASON IPv6FailureReason; // netiohlp maps this code to the localized RSC failure reason.
    ULONG64 CoalescedPkts;                  // NDIS_RSC_STATISTICS_INFO.CoalescedPkts.
    ULONG64 CoalescedOctets;                // NDIS_RSC_STATISTICS_INFO.CoalescedOctets.
    ULONG64 CoalesceEvents;                 // NDIS_RSC_STATISTICS_INFO.CoalesceEvents.
    ULONG64 Aborts;                         // NDIS_RSC_STATISTICS_INFO.Aborts.
} NSI_TCP_RSC_STATS_ROD, *PNSI_TCP_RSC_STATS_ROD;

static_assert(sizeof(NSI_TCP_RSC_STATS_ROD) == 0x40, "NSI_TCP_RSC_STATS_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_RSC_STATS_ROD, IndicatedScuBytes) == 0x08, "NSI_TCP_RSC_STATS_ROD.IndicatedScuBytes offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_RSC_STATS_ROD, IndicatedScuCount) == 0x10, "NSI_TCP_RSC_STATS_ROD.IndicatedScuCount offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_RSC_STATS_ROD, IPv4FailureReason) == 0x18, "NSI_TCP_RSC_STATS_ROD.IPv4FailureReason offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_RSC_STATS_ROD, IPv6FailureReason) == 0x1C, "NSI_TCP_RSC_STATS_ROD.IPv6FailureReason offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_RSC_STATS_ROD, CoalescedPkts) == 0x20, "NSI_TCP_RSC_STATS_ROD.CoalescedPkts offset mismatch");

/**
 * The NSI_TCP_NC_CONTEXT_KEY structure is the key of NsiTcpObjectNcContext (exactly 16 bytes): a netio notification
 * channel context (NCM). ncbservice.dll creates/updates this TCP NSI object for its Windows Push Notification Manager
 * context; the semantics of its opaque client-supplied payloads are not established. Only the process registered with
 * netio's notification channel manager may query it; others get STATUS_ACCESS_DENIED.
 */
typedef struct _NSI_TCP_NC_CONTEXT_KEY
{
    ULONG ChannelId;                        // Hash table key of the notification channel.
    ULONG Reserved;
    ULONG64 ContextId;                      // Context within the channel.
} NSI_TCP_NC_CONTEXT_KEY, *PNSI_TCP_NC_CONTEXT_KEY;

static_assert(sizeof(NSI_TCP_NC_CONTEXT_KEY) == 0x10, "NSI_TCP_NC_CONTEXT_KEY size mismatch");

/**
 * The NSI_TCP_NC_CONTEXT_RW structure is the read/write block of NsiTcpObjectNcContext.
 * TcpSetAllNcContextParameters requires at least 0x2C8 bytes for creation and passes the block to netio!NetioNcmNotificationChannelContextRequest.
 */
typedef struct _NSI_TCP_NC_CONTEXT_RW
{
    UCHAR ContextData00[0x80];              // First 128 bytes of the 144-byte BiSignalEvent arguments buffer.
    ULONG ChannelId;                        // Selects the channel; stored as context +0x1C and used in the channel hash.
    WCHAR ChannelName[260];                 // UTF-16 channel name; hashed and compared during context lookup (up to 260 code units).
    UCHAR Reserved28C[4];                   // Aligns EventCookie. NETIO create and update skip these bytes.
    ULONG64 EventCookie;                       // On update, replaces the transport-match cookie and resets the context event if changed.
    ULONG Value298;                         // Stored at channel +0x228 on creation. Must match when reusing ChannelId.
    ULONG Value29C;                         // Stored at channel +0x22C on creation. Must match when reusing ChannelId.
    union
    {
        UCHAR ContextData2A0[0x10];
        GUID EventGuid;                    // A nonzero GUID enables signaling at creation when Flag2C0 bit 0 is clear.
    } DUMMYUNIONNAME;
    union
    {
        UCHAR ContextData2B0[0x10];
        GUID ArgumentsClassId;                 // Arguments class GUID passed to BiSignalEvent.
    } DUMMYUNIONNAME2;
    UCHAR Flag2C0;                         // Low bit becomes context flag 0x01 and is passed to the transport pattern callback.
    UCHAR TcpOnly;                          // Nonzero sets context flag 0x40 and rejects UDP transport attachment.
    UCHAR RequiresHardware;                         // NCB supplies its effective-slot hardware requirement. Sets context flag 0x10 for the transport capability path.
    UCHAR DetachTransports;                         // Sets context flag 0x20, bypassing plumb for new transports. A zero-to-nonzero update detaches existing transports.
    ULONG TransportDetachResult;                       // Returned by transport request operation 2 after forced detach or a state-7 plumb exit.
} NSI_TCP_NC_CONTEXT_RW, *PNSI_TCP_NC_CONTEXT_RW;

static_assert(sizeof(NSI_TCP_NC_CONTEXT_RW) == 0x2C8, "NSI_TCP_NC_CONTEXT_RW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, ChannelId) == 0x80, "NSI_TCP_NC_CONTEXT_RW.ChannelId offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, ChannelName) == 0x84, "NSI_TCP_NC_CONTEXT_RW.ChannelName offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, Value298) == 0x298, "NSI_TCP_NC_CONTEXT_RW.Value298 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, Value29C) == 0x29C, "NSI_TCP_NC_CONTEXT_RW.Value29C offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, EventCookie) == 0x290, "NSI_TCP_NC_CONTEXT_RW.EventCookie offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, Flag2C0) == 0x2C0, "NSI_TCP_NC_CONTEXT_RW.Flag2C0 offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, EventGuid) == 0x2A0, "NSI_TCP_NC_CONTEXT_RW.EventGuid offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, ArgumentsClassId) == 0x2B0, "NSI_TCP_NC_CONTEXT_RW.ArgumentsClassId offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, RequiresHardware) == 0x2C2, "NSI_TCP_NC_CONTEXT_RW.RequiresHardware offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, DetachTransports) == 0x2C3, "NSI_TCP_NC_CONTEXT_RW.DetachTransports offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_RW, TransportDetachResult) == 0x2C4, "NSI_TCP_NC_CONTEXT_RW.TransportDetachResult offset mismatch");

/**
 * The NSI_TCP_NC_CONTEXT_ROD structure is the read-only dynamic block of NsiTcpObjectNcContext
 * (netio!NetioNcmGetAllNotificationChannelContextParameters).
 * The three counters at offsets 0x04, 0x08, and 0x0C wrap modulo 16.
 */
typedef struct _NSI_TCP_NC_CONTEXT_ROD
{
    ULONG AttachedTransportCount;          // Number of transport objects currently attached to this context.
    ULONG PlumbNotSupportedCount;                          // Bits 4-7 of context +0x12C; NcmPlumbTlObject increments it on STATUS_NOT_SUPPORTED (0xC00000BB).
    ULONG PlumbLimitReachedCount;            // Bits 8-11 of context +0x12C. Counts state-2 exits at a global or per-interface limit.
    ULONG PlumbOtherFailureCount;                          // Bits 16-19 of context +0x12C; counts failures that select state 6.
    USHORT PhysicalMediumType;              // Low 16 bits of the framing interface physical medium type.
    UCHAR FirstTransportIsTcp;              // TCP supplies 1 and UDP supplies 0. Zero when no object is attached.
    UCHAR Reserved13;                       // Zeroed by GetAll before context lookup.
    NET_IFINDEX AttachedInterfaceIndex;     // TCP supplies its interface index and UDP supplies zero. Saved on attachment to an empty context.
} NSI_TCP_NC_CONTEXT_ROD, *PNSI_TCP_NC_CONTEXT_ROD;

static_assert(sizeof(NSI_TCP_NC_CONTEXT_ROD) == 0x18, "NSI_TCP_NC_CONTEXT_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_ROD, PhysicalMediumType) == 0x10, "NSI_TCP_NC_CONTEXT_ROD.PhysicalMediumType offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_ROD, PlumbNotSupportedCount) == 0x04, "NSI_TCP_NC_CONTEXT_ROD.PlumbNotSupportedCount offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_ROD, PlumbLimitReachedCount) == 0x08, "NSI_TCP_NC_CONTEXT_ROD.PlumbLimitReachedCount offset mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_NC_CONTEXT_ROD, PlumbOtherFailureCount) == 0x0C, "NSI_TCP_NC_CONTEXT_ROD.PlumbOtherFailureCount offset mismatch");

/**
 * The NSI_TCP_PORT_PROPERTY_KEY structure is the key of NsiTcpObjectPortProperty. GetAll matches it exactly; other
 * lookups match any port in [StartPort, StartPort + NumberOfPorts).
 */
typedef struct _NSI_TCP_PORT_PROPERTY_KEY
{
    USHORT StartPort;                       // Network byte order.
    USHORT NumberOfPorts;                   // Number of ports in the range.
} NSI_TCP_PORT_PROPERTY_KEY, *PNSI_TCP_PORT_PROPERTY_KEY;

static_assert(sizeof(NSI_TCP_PORT_PROPERTY_KEY) == 4, "NSI_TCP_PORT_PROPERTY_KEY size mismatch");

/**
 * The NSI_TCP_PORT_PROPERTY_RW structure is the read/write block of NsiTcpObjectPortProperty. tcpip!TcpMppIsCandidate
 * treats an absent range entry as eligible for memory-pressure protection and returns this field's nonzero state for
 * a matching port; SetAll normalizes the value 2 to 1.
 */
typedef struct _NSI_TCP_PORT_PROPERTY_RW
{
    ULONG MppCandidate;                     // Nonzero keeps matching ports eligible; zero excludes the range. Absent entries are eligible by default.
} NSI_TCP_PORT_PROPERTY_RW, *PNSI_TCP_PORT_PROPERTY_RW;

static_assert(sizeof(NSI_TCP_PORT_PROPERTY_RW) == 4, "NSI_TCP_PORT_PROPERTY_RW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_PORT_PROPERTY_RW, MppCandidate) == 0, "NSI_TCP_PORT_PROPERTY_RW.MppCandidate offset mismatch");

/**
 * The NSI_TCP_TEMPLATE_RW structure is the read/write block of NsiTcpObjectTemplate (key: ULONG template index 0-4,
 * NSI_TCP_APPLIED_SETTING; tcpip!TcpGetAllTemplateParameters returns the populated fields of one 20-byte tcpip!TcpTemplates entry).
 */
typedef struct _NSI_TCP_TEMPLATE_RW
{
    ULONG MinRto;                           // Minimum retransmission timeout.
    ULONG InitialCongestionWindow;          // In MSS-sized segments. The TCB multiplies this by its MSS.
    ULONG DelayedAckTicks;                  // TcpTcbSelectDelAckParameters copies the low 16 bits to the TCB.
    UCHAR CongestionProvider;               // Selects the congestion-control provider. Zero restores the template default.
    UCHAR DelayedAckFrequency;              // Copied to the TCB unless the connection overrides it.
    UCHAR Reserved0E[2];                    // GetAll leaves these bytes untouched. SetAll skips them.
    UCHAR EnableCwndRestart;                // Enables congestion window restart.
    UCHAR EnableRack;                       // netiohlp supplemental "rack" setting. SetAll accepts 0 or 1 on Server, or 0xFF for no change; stored and returned, but no operational consumer was found.
    UCHAR TailLossProbe;                    // Enables Tail Loss Probe.
    UCHAR Reserved13;                       // GetAll leaves this byte untouched. SetAll skips it.
} NSI_TCP_TEMPLATE_RW, *PNSI_TCP_TEMPLATE_RW;

static_assert(sizeof(NSI_TCP_TEMPLATE_RW) == 0x14, "NSI_TCP_TEMPLATE_RW size mismatch");

/**
 * The NSI_TCP_DEFAULT_TEMPLATE_RW structure is the read/write block of NsiTcpObjectDefaultTemplate. The key is a ULONG
 * that must be 6.
 */
typedef struct _NSI_TCP_DEFAULT_TEMPLATE_RW
{
    NSI_TCP_APPLIED_SETTING DefaultTemplate; // tcpip!TcpGlobalDefaultTemplate.
} NSI_TCP_DEFAULT_TEMPLATE_RW, *PNSI_TCP_DEFAULT_TEMPLATE_RW;

static_assert(sizeof(NSI_TCP_DEFAULT_TEMPLATE_RW) == 4, "NSI_TCP_DEFAULT_TEMPLATE_RW size mismatch");

/**
 * The NSI_TCP_GLOBAL_EX_RW structure is the read/write block of NsiTcpObjectGlobalEx (key: ADDRESS_FAMILY, AF_INET or
 * AF_INET6; tcpip!TcpGetAllGlobalExParameters). The read-only static block, when requested, is 1 byte.
 */
typedef struct _NSI_TCP_GLOBAL_EX_RW
{
    USHORT InitialRto;                      // Initial retransmission timeout in milliseconds. SetAll accepts 300-3000 or MAXUSHORT for no change.
    USHORT Reserved02;
    UCHAR UseCustomAutomaticTemplates;      // Selects custom Internet and Datacenter templates in automatic mode when set.
    UCHAR Reserved05[3];
    UCHAR NonSackRttResiliency;               // Non-SACK RTT resiliency (netsh tag "nonsackrttresiliency"); normalized to Boolean.
    UCHAR ForceWindowScaling;               // netiohlp's "forcews" heuristic setting; normalized to a Boolean.
    UCHAR MaximumSynRetransmissions;         // Maximum SYN retransmissions (netsh tag "maxsynretransmissions"); validated as 2-8 or 0xFF.
    UCHAR FastOpenEnabled;                  // TCP Fast Open (netsh tag "fastopen"); normalized to Boolean and invokes the fallback-flush callback when changed.
    UCHAR FastOpenFallbackEnabled;           // TCP Fast Open fallback (netsh tag "fastopenfallback"); normalized to Boolean.
    UCHAR HyStartEnabled;                    // HyStart (netsh tag "hystart"); normalized to Boolean.
    UCHAR ProportionalRateReductionEnabled;  // Proportional Rate Reduction (netsh tag "prr"); accepts 0, 1, or 0xFF.
    UCHAR Reserved0F;
} NSI_TCP_GLOBAL_EX_RW, *PNSI_TCP_GLOBAL_EX_RW;

static_assert(sizeof(NSI_TCP_GLOBAL_EX_RW) == 0x10, "NSI_TCP_GLOBAL_EX_RW size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_EX_RW, ForceWindowScaling) == 0x09, "NSI_TCP_GLOBAL_EX_RW.ForceWindowScaling offset mismatch");

/**
 * The NSI_TCP_GLOBAL_EX_ROS structure is the one-byte read-only static block of NsiTcpObjectGlobalEx.
 */
typedef struct _NSI_TCP_GLOBAL_EX_ROS
{
    BOOLEAN InitialRtoConfigured;               // Set when InitialRto is explicitly configured; tcpip returns this state.
} NSI_TCP_GLOBAL_EX_ROS, *PNSI_TCP_GLOBAL_EX_ROS;

static_assert(sizeof(NSI_TCP_GLOBAL_EX_ROS) == 1, "NSI_TCP_GLOBAL_EX_ROS size mismatch");
static_assert(FIELD_OFFSET(NSI_TCP_GLOBAL_EX_ROS, InitialRtoConfigured) == 0, "NSI_TCP_GLOBAL_EX_ROS.InitialRtoConfigured offset mismatch");

/**
 * The NSI_IP_STATISTICS_ROD structure is the read-only dynamic parameter block of the IP global object
 * (NPI_MS_IPV4_MODULEID or NPI_MS_IPV6_MODULEID, NsiIpObjectGlobal; no key). Tcpip sums its per-processor IP statistics
 * into it. The read-only static block is a ULONG (MIB_IPSTATS.dwReasmTimeout, seconds).
 * \remarks  The counters follow the RFC 4293 ipSystemStatsTable
 *          order: the 64-bit block at 0x10 is ipSystemStatsHCInReceives..HCOutBcastPkts, and the writers checked
 *          (IppReceiveHeaderBatch, IppPacketizeDatagrams, IppReceiveUdpEspInternal, IppAddUdpEspHeader) match. When the CLAT
 *          DHCP option 108 feature is enabled tcpip appends a BOOLEAN (IPv6-only capable, RFC 8925) at 0xD0 if the
 *          buffer is at least 0xD8 bytes.
 */
typedef struct _NSI_IP_STATISTICS_ROD
{
    ULONG NumCompartments;          // netsh "Number of Compartments" (IppInsertCompartment/IppRemoveCompartment).
    ULONG NumNlClients;             // netsh "Number of NL clients" (attached transport-layer clients).
    ULONG NumFlProviders;           // netsh "Number of FL providers" (Ipv4/Ipv6AttachFlProvider).
    ULONG NumInterfaces;            // IP interfaces (IppCreateInterface/IpFlcDeleteInterface).
    ULONG64 InReceives;             // MIB_IPSTATS.dwInReceives
    ULONG64 InOctets;               // RFC 4293 ipSystemStatsHCInOctets
    ULONG64 ForwDatagrams;          // MIB_IPSTATS.dwForwDatagrams
    ULONG64 InDelivers;             // MIB_IPSTATS.dwInDelivers
    ULONG64 OutRequests;            // MIB_IPSTATS.dwOutRequests
    ULONG64 OutForwDatagrams;       // RFC 4293 ipSystemStatsHCOutForwDatagrams
    ULONG64 OutTransmits;           // RFC 4293 ipSystemStatsHCOutTransmits
    ULONG64 OutOctets;              // RFC 4293 ipSystemStatsHCOutOctets
    ULONG64 InMcastPkts;            // RFC 4293 ipSystemStatsHCInMcastPkts
    ULONG64 InMcastOctets;          // RFC 4293 ipSystemStatsHCInMcastOctets
    ULONG64 OutMcastPkts;           // RFC 4293 ipSystemStatsHCOutMcastPkts
    ULONG64 OutMcastOctets;         // RFC 4293 ipSystemStatsHCOutMcastOctets
    ULONG64 InBcastPkts;            // RFC 4293 ipSystemStatsHCInBcastPkts
    ULONG64 OutBcastPkts;           // RFC 4293 ipSystemStatsHCOutBcastPkts
    ULONG InHdrErrors;              // MIB_IPSTATS.dwInHdrErrors
    ULONG Reserved;                 // alignment padding; nothing reads or writes it
    ULONG InAddrErrors;             // MIB_IPSTATS.dwInAddrErrors
    ULONG InUnknownProtos;          // MIB_IPSTATS.dwInUnknownProtos
    ULONG InTruncatedPkts;          // RFC 4293 ipSystemStatsInTruncatedPkts.
    ULONG ReasmReqds;               // MIB_IPSTATS.dwReasmReqds
    ULONG ReasmOks;                 // MIB_IPSTATS.dwReasmOks
    ULONG ReasmFails;               // MIB_IPSTATS.dwReasmFails
    ULONG InDiscards;               // MIB_IPSTATS.dwInDiscards
    ULONG OutNoRoutes;              // MIB_IPSTATS.dwOutNoRoutes
    ULONG OutDiscards;              // MIB_IPSTATS.dwOutDiscards
    ULONG FragReqds;                // FragOks + FragFails (RFC 4293 ipSystemStatsOutFragReqds);
    ULONG FragOks;                  // MIB_IPSTATS.dwFragOks
    ULONG FragFails;                // MIB_IPSTATS.dwFragFails
    ULONG FragCreates;              // MIB_IPSTATS.dwFragCreates
    ULONG RoutingDiscards;          // MIB_IPSTATS.dwRoutingDiscards
    ULONG TemporaryRandomTime;      // Seconds. Random offset currently subtracted from the temporary (privacy) address preferred lifetime; picked in 0..NSI_IP_GLOBAL_RW.MaxTemporaryRandomTime.
    ULONG InUdpEspPackets;          // UDP-encapsulated ESP packets received (RFC 3948; IppReceiveUdpEspInternal).
    ULONG OutUdpEspPackets;         // UDP-encapsulated ESP packets sent (IppAddUdpEspHeader).
    ULONG Reserved1;                // alignment padding; nothing reads or writes it
} NSI_IP_STATISTICS_ROD, *PNSI_IP_STATISTICS_ROD;

static_assert(sizeof(NSI_IP_STATISTICS_ROD) == 208, "NSI_IP_STATISTICS_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_STATISTICS_ROD, InHdrErrors) == 0x80, "NSI_IP_STATISTICS_ROD.InHdrErrors offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_STATISTICS_ROD, RoutingDiscards) == 0xBC, "NSI_IP_STATISTICS_ROD.RoutingDiscards offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_STATISTICS_ROD, TemporaryRandomTime) == 0xC0, "NSI_IP_STATISTICS_ROD.TemporaryRandomTime offset mismatch");

// rev
/**
 * The NSI_IP_SOURCE_ROUTING_BEHAVIOR enumeration selects how source-routed packets are handled. Names are the netsh keywords.
 */
typedef enum _NSI_IP_SOURCE_ROUTING_BEHAVIOR
{
    NsiIpSourceRoutingForward = 0,
    NsiIpSourceRoutingDontForward = 1,
    NsiIpSourceRoutingDrop = 2
} NSI_IP_SOURCE_ROUTING_BEHAVIOR;

// rev
/**
 * The NSI_IP_MLD_LEVEL enumeration selects the level of multicast group support. Names are the netsh keywords.
 */
typedef enum _NSI_IP_MLD_LEVEL
{
    NsiIpMldLevelNone = 0,
    NsiIpMldLevelSendOnly = 1,
    NsiIpMldLevelAll = 2
} NSI_IP_MLD_LEVEL;

// rev
/**
 * The NSI_IP_MLD_VERSION enumeration selects the IGMP or MLD version. Names are the netsh keywords.
 */
typedef enum _NSI_IP_MLD_VERSION
{
    NsiIpMldVersion1 = 2, // IPv4 only
    NsiIpMldVersion2 = 3,
    NsiIpMldVersion3 = 4
} NSI_IP_MLD_VERSION;

// rev
/**
 * The NSI_IP_LOOPBACK_EXECUTION_MODE enumeration selects how loopback packets are delivered. Names are the netsh keywords.
 */
typedef enum _NSI_IP_LOOPBACK_EXECUTION_MODE
{
    NsiIpLoopbackExecutionInline = 0,
    NsiIpLoopbackExecutionWorker = 1,
    NsiIpLoopbackExecutionAdaptive = 2
} NSI_IP_LOOPBACK_EXECUTION_MODE;

/**
 * The NSI_IP_GLOBAL_RW structure is the read/write parameter block of the IP global object (NPI_MS_IPV4_MODULEID or
 * NPI_MS_IPV6_MODULEID, NsiIpObjectGlobal). It holds the "netsh interface ipv4|ipv6 set global" and "set privacy"
 * settings (MSFT_NetIPv4Protocol / MSFT_NetIPv6Protocol in WMI). On a set, 0xFF (BOOLEAN/UCHAR), 0xFFFF (USHORT) or
 * 0xFFFFFFFF (ULONG) leaves a field unchanged. Times are in seconds; tcpip stores them as 500 ms ticks.
 * \remarks  Names in quotes are the netsh labels/tokens; fields netsh and WMI do not expose have best-effort names from their tcpip readers.
 */
typedef struct _NSI_IP_GLOBAL_RW
{
    ULONG UseTemporaryAddresses;                // netsh privacy "state" (RFC 4941 temporary addresses). IPv4 accepts only 0. Default 1.
    ULONG MaxTemporaryRandomTime;               // netsh privacy "maxrandomtime" (WMI MaxTemporaryDesyncTime). Default 600.
    ULONG MaxTemporaryValidLifetime;            // netsh privacy "maxvalidlifetime". Default 604800.
    ULONG MaxTemporaryPreferredLifetime;        // netsh privacy "maxpreferredlifetime"; at most MaxTemporaryValidLifetime. Default 86400.
    ULONG MaxTemporaryDadAttempts;              // netsh privacy "maxdadattempts" (IppDadFailed, IppRestartDad). Default 3.
    ULONG TemporaryRegenerateTime;              // netsh privacy "regeneratetime"; TemporaryRegenerateTime + MaxTemporaryRandomTime must be below MaxTemporaryPreferredLifetime. Default 5.
    ULONG DefaultHopLimit;                      // "defaultcurhoplimit", 1..255 (stored as a UCHAR). MIB_IPSTATS.dwDefaultTTL when the compartment has none.
    ULONG NeighborCacheLimit;                   // "neighborcachelimit", entries per interface.
    ULONG RouteCacheLimit;                      // "routecachelimit", entries per compartment.
    ULONG ReassemblyLimit;                      // "reassemblylimit", bytes.
    ULONG Reserved28;                           // alignment padding; nothing reads or writes it
    BOOLEAN RetiredSetting2C;                   // Retired setting: IppValidateGlobalRwParameters rejects any value but 0xFF and a get returns 0.
    UCHAR Reserved2D[3];                        // alignment padding; nothing reads or writes it
    ULONG DeadRouteProbeTimeout;                // Seconds a dead-gateway-detection probe state lasts before the route returns to dead (IppGetRouteState). Best-effort name.
    ULONG DeadRouteTimeout;                     // Seconds a route stays dead before it is probed again (IppGetRouteState). Best-effort name.
    ULONG PathUnreachabilityWindow;             // Seconds within which PathUnreachabilityThreshold indications must arrive before a path's route is suspected (IpNlpSuspectPathReachability). Best-effort name.
    ULONG DeadRouteProbePercent;                // 1..100 (stored as a UCHAR): share of traffic sent to a probed dead route (IppIsRouteDead). Best-effort name.
    NL_LINK_LOCAL_ADDRESS_BEHAVIOR DefaultLinkLocalAddressBehavior; // NL_LINK_LOCAL_ADDRESS_BEHAVIOR used for new interfaces whose framing layer supports it (IpFlcAddInterface). IPv6 accepts only 2 (always on).
    union
    {
        ULONG LinkLayerSuffixPrefix[4];         // IPv4 only, write-only (a get returns 0). The prefix occupies the first ULONG; the remaining three ULONGs retain their original storage.
        IPAddr LinkLayerSuffixPrefixV4;
        IN_ADDR LinkLayerSuffixPrefixAddress;   // Unicast prefix for addresses formed from the link-layer suffix.
    } DUMMYUNIONNAME;
    ULONG LinkLayerSuffixPrefixLength;          // IPv4 only, write-only: 1..32.
    ULONG SourceRoutingBehavior;                // "sourceroutingbehavior" (NSI_IP_SOURCE_ROUTING_BEHAVIOR).
    ULONG MldLevel;                             // "mldlevel" (NSI_IP_MLD_LEVEL).
    ULONG MldVersion;                           // "mldversion" (NSI_IP_MLD_VERSION).
    ULONG DefaultDadTransmits;                  // 0..3: duplicate address detection transmits for new interfaces (IpFlcAddInterface); 0xFFFFFFFF uses the framing layer's value. Server SKUs start at 0.
    BOOLEAN DefaultForwardingDisabled;          // TRUE when new compartments start with NSI_IP_COMPARTMENT_RW.Forwarding = 0 (IppCreateCompartment). Best-effort name.
    BOOLEAN IcmpRedirects;                      // "icmpredirects"
    BOOLEAN AddressMaskReply;                   // "addressmaskreply"
    BOOLEAN DisableTaskOffload;                 // netsh "taskoffload" shows the inverse.
    BOOLEAN NeighborUpdateRequiresLinkLayerAddress; // IppUpdateNeighbor applies an unsolicited update only when it carries a link-layer address. Best-effort name.
    BOOLEAN DisableDhcpMediaSense;              // netsh "dhcpmediasense" shows the inverse (IppSetDhcpOperationalStatus).
    BOOLEAN DisableMediaSenseEventLog;          // netsh "mediasenseeventlog" shows the inverse.
    BOOLEAN MulticastForwarding;                // "multicastforwarding" (default for NSI_IP_COMPARTMENT_RW.MulticastForwarding).
    BOOLEAN GroupForwardedFragments;            // "groupforwardedfragments" (default for the compartment field).
    BOOLEAN RandomizeIdentifiers;               // "randomizeidentifiers"
    UCHAR Reserved72;                           // alignment padding; nothing reads or writes it
    BOOLEAN DisablePrefixLengthSorting;         // Write-only (a get returns 0): address sorting ignores the common prefix length (IppFillSortingElement). Best-effort name.
    BOOLEAN LimitAddressesPerInterface;         // Write-only (a get returns 0): IppFindOrCreateLocalAddress stops creating addresses of origin 68 on an interface after 100 and logs an event. Best-effort name.
    UCHAR Reserved75[3];                        // alignment padding; nothing reads or writes it
    ULONG MinMtu;                               // "minmtu", IPv4 only, 352..576 (stored as a USHORT).
    BOOLEAN DeadGatewayDetection;               // WMI DeadGatewayDetection (IppGetRouteState, IpNlpSuspectPathReachability).
    UCHAR PathUnreachabilityThreshold;          // Unreachability indications needed within PathUnreachabilityWindow (IpNlpSuspectPathReachability). Best-effort name.
    UCHAR DeadRouteMaxProbes;                   // Probes sent on a dead route per probe state (IppIsRouteDead). Best-effort name.
    UCHAR Reserved7F;                           // alignment padding; nothing reads or writes it
    BOOLEAN FlowLabel;                          // "flowlabel". IPv4 accepts only 0.
    BOOLEAN LoopbackLargeMtu;                   // "loopbacklargemtu"
    UCHAR LoopbackWorkerCount;                  // "loopbackworkercount", 1..16.
    UCHAR Reserved83;                           // alignment padding; nothing reads or writes it
    ULONG LoopbackExecutionMode;                // "loopbackexecutionmode" (NSI_IP_LOOPBACK_EXECUTION_MODE).
    BOOLEAN SourceBasedEcmp;                    // "SourceBasedEcmp"
    UCHAR Reserved89;                           // alignment padding; nothing reads or writes it
    USHORT ReassemblyOutOfOrderLimit;           // "reassemblyoutoforderlimit", fragments.
    BOOLEAN MultipleArpAnnouncements;           // "multiplearpannouncements", IPv4 only.
    UCHAR Reserved8D[3];                        // alignment padding; nothing reads or writes it
    ULONG SlaacPrivacyLevel;                    // "slaacprivacylevel", 0..2, applied for IPv6 only; when both are set, 1 requires RandomizeIdentifiers TRUE and 0 requires FALSE.
    ULONG SlaacMaxDadAttempts;                  // "slaacmaxdadattempts", non-zero.
    BOOLEAN RoutePolicies;                      // "routepolicies"
    BOOLEAN RecursiveReassembly;                // "recursivereassembly", IPv6 only.
    BOOLEAN IcmpJumbograms;                     // "icmpjumbograms", IPv6 only.
    BOOLEAN ReceiveAddressSetLookup;            // Receive paths look destinations up in the local address set first (IppDispatchReceivePacketHelper, IpFlcReceivePreValidatedPackets). Best-effort name.
} NSI_IP_GLOBAL_RW, *PNSI_IP_GLOBAL_RW;

static_assert(sizeof(NSI_IP_GLOBAL_RW) == 156, "NSI_IP_GLOBAL_RW size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, DefaultHopLimit) == 0x18, "NSI_IP_GLOBAL_RW.DefaultHopLimit offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, DeadRouteProbeTimeout) == 0x30, "NSI_IP_GLOBAL_RW.DeadRouteProbeTimeout offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, LinkLayerSuffixPrefixLength) == 0x54, "NSI_IP_GLOBAL_RW.LinkLayerSuffixPrefixLength offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, SourceRoutingBehavior) == 0x58, "NSI_IP_GLOBAL_RW.SourceRoutingBehavior offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, DefaultForwardingDisabled) == 0x68, "NSI_IP_GLOBAL_RW.DefaultForwardingDisabled offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, RandomizeIdentifiers) == 0x71, "NSI_IP_GLOBAL_RW.RandomizeIdentifiers offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, MinMtu) == 0x78, "NSI_IP_GLOBAL_RW.MinMtu offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, DeadGatewayDetection) == 0x7C, "NSI_IP_GLOBAL_RW.DeadGatewayDetection offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, FlowLabel) == 0x80, "NSI_IP_GLOBAL_RW.FlowLabel offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, LoopbackExecutionMode) == 0x84, "NSI_IP_GLOBAL_RW.LoopbackExecutionMode offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, ReassemblyOutOfOrderLimit) == 0x8A, "NSI_IP_GLOBAL_RW.ReassemblyOutOfOrderLimit offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, SlaacPrivacyLevel) == 0x90, "NSI_IP_GLOBAL_RW.SlaacPrivacyLevel offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, RoutePolicies) == 0x98, "NSI_IP_GLOBAL_RW.RoutePolicies offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, ReceiveAddressSetLookup) == 0x9B, "NSI_IP_GLOBAL_RW.ReceiveAddressSetLookup offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, LinkLayerSuffixPrefixV4) == FIELD_OFFSET(NSI_IP_GLOBAL_RW, LinkLayerSuffixPrefix), "NSI_IP_GLOBAL_RW.LinkLayerSuffixPrefixV4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, LinkLayerSuffixPrefixAddress) == FIELD_OFFSET(NSI_IP_GLOBAL_RW, LinkLayerSuffixPrefix), "NSI_IP_GLOBAL_RW.LinkLayerSuffixPrefixAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, DefaultLinkLocalAddressBehavior) == 0x40, "NSI_IP_GLOBAL_RW.DefaultLinkLocalAddressBehavior offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_GLOBAL_RW, LinkLayerSuffixPrefix) == 0x44, "NSI_IP_GLOBAL_RW.LinkLayerSuffixPrefix offset mismatch");

/**
 * The NSI_IP_COMPARTMENT_RW structure is the read/write parameter block of an IP compartment (NPI_MS_IPV4_MODULEID or
 * NPI_MS_IPV6_MODULEID, NsiIpObjectCompartment; key: NET_IF_COMPARTMENT_ID, 0 = the caller's compartment). On a set,
 * 0xFF (BOOLEAN) or 0xFFFFFFFF (ULONG) leaves a field unchanged.
 */
typedef struct _NSI_IP_COMPARTMENT_RW
{
    ULONG Forwarding;               // 0..2; IP Helper reports MIB_IP_FORWARDING only for 1.
    BOOLEAN WeakHostSend;           // Compartment flag 0x02. Updates interface WeakHostSend and invalidates destination caches.
    BOOLEAN WeakHostReceive;        // Compartment flag 0x04. Updates interface WeakHostReceive and sends an interface-change notification.
    UCHAR Reserved[2];              // alignment padding; nothing reads or writes it
    ULONG DefaultHopLimit;          // 1..255 (stored as a UCHAR). IP Helper falls back to NSI_IP_GLOBAL_RW.DefaultHopLimit when it reads 0xFFFFFFFF, which tcpip does not return.
    BOOLEAN MulticastForwarding;    // Compartment flag 0x08: multicast forwarding (IppCreateCompartment seeds it from NSI_IP_GLOBAL_RW.MulticastForwarding).
    BOOLEAN GroupForwardedFragments; // Compartment flag 0x10: IppFragmentPackets groups forwarded fragments (IppGroupFragments).
    BOOLEAN ForwardLayer2Packets;   // Compartment flag 0x20: received packets for other sub-interfaces are forwarded at layer 2 (IppDispatchReceivePacketHelper -> IppForwardLayer2Packets).
    UCHAR Reserved1;                // alignment padding; nothing reads or writes it
} NSI_IP_COMPARTMENT_RW, *PNSI_IP_COMPARTMENT_RW;

static_assert(sizeof(NSI_IP_COMPARTMENT_RW) == 16, "NSI_IP_COMPARTMENT_RW size mismatch");

/**
 * The NSI_IP_COMPARTMENT_ROD structure is the read-only dynamic parameter block of an IP compartment (NsiIpObjectCompartment).
 */
typedef struct _NSI_IP_COMPARTMENT_ROD
{
    ULONG NumIf;                    // MIB_IPSTATS.dwNumIf
    ULONG NumRoutes;                // MIB_IPSTATS.dwNumRoutes (nodes in the compartment's route table)
    ULONG NumPaths;                 // Path (destination cache) entries in the compartment (+0x4AC; IppAllocatePathUnderLock, Ipv4/Ipv6EnumerateAllPaths).
    ULONG NumAddr;                  // MIB_IPSTATS.dwNumAddr
} NSI_IP_COMPARTMENT_ROD, *PNSI_IP_COMPARTMENT_ROD;

static_assert(sizeof(NSI_IP_COMPARTMENT_ROD) == 16, "NSI_IP_COMPARTMENT_ROD size mismatch");

/**
 * The NSI_IP_PATH_KEY_V4 structure is the key of an IPv4 path (NPI_MS_IPV4_MODULEID, NsiIpObjectPath): the
 * destination cache entry for one source/destination pair in a compartment. Its read-only dynamic row is NSI_IP_PATH_ROD_V4.
 * \remarks The IPv4 path key occupies 24 bytes.
 */
typedef struct _NSI_IP_PATH_KEY_V4
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment of the path.
    ULONG Reserved;                         // alignment padding; nothing reads or writes it
    NET_LUID InterfaceLuid;                 // Interface of the path.
    union
    {
        IN_ADDR Destination;
        IPAddr DestinationValue;
    } DUMMYUNIONNAME;
    union
    {
        IN_ADDR Source;
        IPAddr SourceValue;
    } DUMMYUNIONNAME2;
} NSI_IP_PATH_KEY_V4, *PNSI_IP_PATH_KEY_V4;

static_assert(sizeof(NSI_IP_PATH_KEY_V4) == 24, "NSI_IP_PATH_KEY_V4 size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_KEY_V4, SourceValue) == FIELD_OFFSET(NSI_IP_PATH_KEY_V4, Source), "NSI_IP_PATH_KEY_V4.SourceValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_KEY_V4, DestinationValue) == FIELD_OFFSET(NSI_IP_PATH_KEY_V4, Destination), "NSI_IP_PATH_KEY_V4.DestinationValue offset mismatch");

/**
 * The NSI_IP_PATH_KEY_V6 structure is the IPv6 counterpart of NSI_IP_PATH_KEY_V4 (48 bytes).
 */
typedef struct _NSI_IP_PATH_KEY_V6
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // Compartment of the path.
    ULONG Reserved;                         // alignment padding; nothing reads or writes it
    NET_LUID InterfaceLuid;                 // Interface of the path.
    union
    {
        IN6_ADDR Destination;
        IPv6Addr DestinationValue;
    } DUMMYUNIONNAME;
    union
    {
        IN6_ADDR Source;
        IPv6Addr SourceValue;
    } DUMMYUNIONNAME2;
} NSI_IP_PATH_KEY_V6, *PNSI_IP_PATH_KEY_V6;

static_assert(sizeof(NSI_IP_PATH_KEY_V6) == 0x30, "NSI_IP_PATH_KEY_V6 size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_KEY_V6, SourceValue) == FIELD_OFFSET(NSI_IP_PATH_KEY_V6, Source), "NSI_IP_PATH_KEY_V6.SourceValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_KEY_V6, DestinationValue) == FIELD_OFFSET(NSI_IP_PATH_KEY_V6, Destination), "NSI_IP_PATH_KEY_V6.DestinationValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_KEY_V6, DestinationValue) == 0x10, "NSI_IP_PATH_KEY_V6.DestinationValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_KEY_V6, SourceValue) == 0x20, "NSI_IP_PATH_KEY_V6.SourceValue offset mismatch");

/**
 * The NSI_IP_PATH_ROD_V4 structure is the read-only dynamic row of an IPv4 path (NPI_MS_IPV4_MODULEID, NsiIpObjectPath;
 * key: NSI_IP_PATH_KEY_V4). IP Helper converts it to MIB_IPPATH_ROW.
 * \remarks The dynamic path row occupies 104 bytes for IPv4 and 112 bytes for IPv6.
 */
typedef struct _NSI_IP_PATH_ROD_V4
{
    ULONG PathMtu;                          // MIB_IPPATH_ROW.PathMtu
    ULONG UpperLayerMtu;                    // PathMtu minus the IP header size.
    ULONG RttMean;                          // microseconds (IP Helper divides by 1000 for MIB_IPPATH_ROW.RttMean)
    ULONG RttDeviation;                     // microseconds (MIB_IPPATH_ROW.RttDeviation)
    ULONG ReachabilityTime;                 // milliseconds (MIB_IPPATH_ROW.LastReachable / LastUnreachable)
    BOOLEAN IsReachable;                    // MIB_IPPATH_ROW.IsReachable
    BOOLEAN ConnectionFailed;              // Set when a connection-failure report still matches the cached next hop.
    UCHAR Reserved[2];                      // alignment padding; nothing reads or writes it
    NL_BANDWIDTH_INFORMATION InboundBandwidthInformation; // Inbound bandwidth estimate of the path.
    NL_BANDWIDTH_INFORMATION OutboundBandwidthInformation; // Outbound bandwidth estimate of the path.
    ULONG64 LinkTransmitSpeed;              // MIB_IPPATH_ROW.LinkTransmitSpeed
    ULONG64 LinkReceiveSpeed;               // MIB_IPPATH_ROW.LinkReceiveSpeed
    ULONG PathState;                        // IppAllocatePathUnderLock zero-initializes this value; the inspected path routines only copy it to NSI. No state transitions were identified.
    ULONG PathFlags;                        // Path validation (IppValidatePathUnderLock) refreshes bits 0-2 from IppFindNextHopAndSource (1 = selected source differs from requested source; 2 = source matches but selected interface differs), sets bit 0x01 if the source address is not preferred (DAD state < 3), and clears bits 0x08/0x10 when clearing or changing the cached next hop. IppUpdatePathMtu sets/clears bit 0x08 when updating PathMtu. Bit 0x20 marks a matching-next-hop black-hole confirmation request; bit 0x40 marks a matching-next-hop connection-failure request.
    union
    {
        IN_ADDR CurrentNextHop;             // MIB_IPPATH_ROW.CurrentNextHop
        IPAddr CurrentNextHopValue;
    } DUMMYUNIONNAME;
    ULONG Reserved1;                        // alignment padding; nothing reads or writes it
} NSI_IP_PATH_ROD_V4, *PNSI_IP_PATH_ROD_V4;

static_assert(sizeof(NSI_IP_PATH_ROD_V4) == 104, "NSI_IP_PATH_ROD_V4 size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_ROD_V4, CurrentNextHop) == 0x60, "NSI_IP_PATH_ROD_V4.CurrentNextHop offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_ROD_V4, CurrentNextHopValue) == FIELD_OFFSET(NSI_IP_PATH_ROD_V4, CurrentNextHop), "NSI_IP_PATH_ROD_V4.CurrentNextHopValue offset mismatch");

/**
 * The NSI_IP_PATH_ROD_V6 structure is the IPv6 counterpart of NSI_IP_PATH_ROD_V4 (112 bytes).
 */
typedef struct _NSI_IP_PATH_ROD_V6
{
    ULONG PathMtu;                      // Path MTU in bytes.
    ULONG UpperLayerMtu;                // MTU available to the upper layer in bytes.
    ULONG RttMean;                      // microseconds
    ULONG RttDeviation;                 // microseconds
    ULONG ReachabilityTime;             // milliseconds
    BOOLEAN IsReachable;                // Non-zero if the path is reachable.
    BOOLEAN ConnectionFailed;           // Same path flag as in NSI_IP_PATH_ROD_V4.
    UCHAR Reserved[2];
    NL_BANDWIDTH_INFORMATION InboundBandwidthInformation; // Inbound bandwidth estimate of the path.
    NL_BANDWIDTH_INFORMATION OutboundBandwidthInformation; // Outbound bandwidth estimate of the path.
    ULONG64 LinkTransmitSpeed;          // Link transmit speed in bits per second.
    ULONG64 LinkReceiveSpeed;           // Link receive speed in bits per second.
    ULONG PathState;                    // Same initialized/copied value as in NSI_IP_PATH_ROD_V4.
    ULONG PathFlags;                    // Same observed bit behavior as NSI_IP_PATH_ROD_V4.PathFlags.
    union
    {
        IN6_ADDR CurrentNextHop;
        IPv6Addr CurrentNextHopValue;
    } DUMMYUNIONNAME;
} NSI_IP_PATH_ROD_V6, *PNSI_IP_PATH_ROD_V6;

static_assert(sizeof(NSI_IP_PATH_ROD_V6) == 112, "NSI_IP_PATH_ROD_V6 size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_ROD_V6, CurrentNextHopValue) == FIELD_OFFSET(NSI_IP_PATH_ROD_V6, CurrentNextHop), "NSI_IP_PATH_ROD_V6.CurrentNextHopValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_PATH_ROD_V6, CurrentNextHopValue) == 0x60, "NSI_IP_PATH_ROD_V6.CurrentNextHopValue offset mismatch");

/**
 * The NSI_IP_BEST_ROUTE_KEY4 structure is the key of the IPv4 best-route object (NPI_MS_IPV4_MODULEID,
 * NsiIpObjectBestRoute). The provider selects the route and source address it would use to reach DestinationAddress,
 * optionally constrained to SourceAddress and InterfaceLuid. GetBestRoute2 and GetBestInterfaceEx use it.
 */
typedef struct _NSI_IP_BEST_ROUTE_KEY4
{
    NET_IF_COMPARTMENT_ID CompartmentId; // Compartment of the lookup.
    union
    {
        IN_ADDR DestinationAddress;
        IPAddr DestinationAddressValue;
    } DUMMYUNIONNAME;
    SCOPE_ID DestinationScopeId;        // Scope of the destination address.
    union
    {
        IN_ADDR SourceAddress;
        IPAddr SourceAddressValue;
    } DUMMYUNIONNAME2;
    SCOPE_ID SourceScopeId;             // Scope of the source address.
    NET_LUID InterfaceLuid;             // Interface of the lookup.
} NSI_IP_BEST_ROUTE_KEY4, *PNSI_IP_BEST_ROUTE_KEY4;

static_assert(sizeof(NSI_IP_BEST_ROUTE_KEY4) == 32, "IPv4 best-route key size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY4, SourceAddressValue) == FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY4, SourceAddress), "NSI_IP_BEST_ROUTE_KEY4.SourceAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY4, DestinationAddressValue) == FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY4, DestinationAddress), "NSI_IP_BEST_ROUTE_KEY4.DestinationAddressValue offset mismatch");

/**
 * The NSI_IP_BEST_ROUTE_KEY6 structure is the IPv6 counterpart of NSI_IP_BEST_ROUTE_KEY4.
 */
typedef struct _NSI_IP_BEST_ROUTE_KEY6
{
    NET_IF_COMPARTMENT_ID CompartmentId; // Compartment of the lookup.
    union
    {
        IN6_ADDR DestinationAddress;
        IPv6Addr DestinationAddressValue;
    } DUMMYUNIONNAME;
    SCOPE_ID DestinationScopeId;        // Scope of the destination address.
    union
    {
        IN6_ADDR SourceAddress;
        IPv6Addr SourceAddressValue;
    } DUMMYUNIONNAME2;
    SCOPE_ID SourceScopeId;             // Scope of the source address.
    NET_LUID InterfaceLuid;             // Interface of the lookup.
} NSI_IP_BEST_ROUTE_KEY6, *PNSI_IP_BEST_ROUTE_KEY6;

static_assert(sizeof(NSI_IP_BEST_ROUTE_KEY6) == 56, "IPv6 best-route key size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY6, SourceAddressValue) == FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY6, SourceAddress), "NSI_IP_BEST_ROUTE_KEY6.SourceAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY6, DestinationAddressValue) == FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY6, DestinationAddress), "NSI_IP_BEST_ROUTE_KEY6.DestinationAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY6, DestinationAddressValue) == 0x4, "NSI_IP_BEST_ROUTE_KEY6.DestinationAddressValue offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_BEST_ROUTE_KEY6, SourceAddressValue) == 0x18, "NSI_IP_BEST_ROUTE_KEY6.SourceAddressValue offset mismatch");

/**
 * The NSI_IP_ECHO_REQUEST_ROD structure is the read-only dynamic block of NsiIpObjectEchoRequest. IPv4 and IPv6 GetAll
 * copy these 0x1C bytes from the echo request's completion record; tcpip fills them when processing an echo reply or error.
 */
typedef struct _NSI_IP_ECHO_REQUEST_ROD
{
    ICMP_NOTIFICATION_HEADER Header;    // Completion status, whether the result was an ICMP error, and its type and code.
    ULONG DataLength;                   // Number of bytes returned in the echo data.
    UCHAR HopLimit;                     // Reply TTL for IPv4 or Hop Limit for IPv6.
    UCHAR TrafficClass;                 // Reply TOS for IPv4 or traffic class for IPv6.
    UCHAR Reserved16[2];                // Alignment bytes copied from the completion record.
    ULONG RoundTripTime;                // Reply time in milliseconds.
} NSI_IP_ECHO_REQUEST_ROD, *PNSI_IP_ECHO_REQUEST_ROD;

static_assert(sizeof(NSI_IP_ECHO_REQUEST_ROD) == 0x1C, "NSI_IP_ECHO_REQUEST_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ECHO_REQUEST_ROD, DataLength) == 0x10, "NSI_IP_ECHO_REQUEST_ROD.DataLength offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ECHO_REQUEST_ROD, HopLimit) == 0x14, "NSI_IP_ECHO_REQUEST_ROD.HopLimit offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ECHO_REQUEST_ROD, RoundTripTime) == 0x18, "NSI_IP_ECHO_REQUEST_ROD.RoundTripTime offset mismatch");

/**
 * The NSI_IP_ECHO_SEQUENCE_REQUEST_ROD structure is the read-only dynamic block of NsiIpObjectEchoSequenceRequest (no
 * key). Each read returns the next echo sequence number (tcpip!IppGetAllEchoSequenceRequestParameters); the value is
 * always at least 0x10000.
 */
typedef struct _NSI_IP_ECHO_SEQUENCE_REQUEST_ROD
{
    ULONG Sequence;                     // ICMP echo sequence number.
} NSI_IP_ECHO_SEQUENCE_REQUEST_ROD, *PNSI_IP_ECHO_SEQUENCE_REQUEST_ROD;

static_assert(sizeof(NSI_IP_ECHO_SEQUENCE_REQUEST_ROD) == 0x4, "NSI_IP_ECHO_SEQUENCE_REQUEST_ROD size mismatch");

/**
 * The key of NsiIpObjectMulticastAddress and NsiIpObjectProxyNeighbor has the anycast address key layout.
 */
typedef MIB_IP_ANYCAST_KEY_ROW_V4 NSI_IP_MULTICAST_ADDRESS_KEY_V4, *PNSI_IP_MULTICAST_ADDRESS_KEY_V4;
typedef MIB_IP_ANYCAST_KEY_ROW_V6 NSI_IP_MULTICAST_ADDRESS_KEY_V6, *PNSI_IP_MULTICAST_ADDRESS_KEY_V6;
typedef MIB_IP_ANYCAST_KEY_ROW_V4 NSI_IP_PROXY_NEIGHBOR_KEY_V4, *PNSI_IP_PROXY_NEIGHBOR_KEY_V4;
typedef MIB_IP_ANYCAST_KEY_ROW_V6 NSI_IP_PROXY_NEIGHBOR_KEY_V6, *PNSI_IP_PROXY_NEIGHBOR_KEY_V6;

/**
 * The NSI_IP_MULTICAST_ADDRESS_ROD structure is the read-only dynamic block of NsiIpObjectMulticastAddress (tcpip!IppFillMulticastAddressRod).
 */
typedef struct _NSI_IP_MULTICAST_ADDRESS_ROD
{
    SCOPE_ID ScopeId;                       // External scope ID of the address.
    ULONG ExcludeFilterCount;               // Number of session filters in MCAST_EXCLUDE mode.
    UCHAR LastReporter;                     // In discovery version 2, set when preparing a report and cleared on hearing a peer report. Otherwise 1.
    UCHAR Reserved[3];
} NSI_IP_MULTICAST_ADDRESS_ROD, *PNSI_IP_MULTICAST_ADDRESS_ROD;

static_assert(sizeof(NSI_IP_MULTICAST_ADDRESS_ROD) == 0xC, "NSI_IP_MULTICAST_ADDRESS_ROD size mismatch");

/**
 * The NSI_IP_MULTICAST_ADDRESS_ROS structure is the read-only static block of NsiIpObjectMulticastAddress.
 */
typedef struct _NSI_IP_MULTICAST_ADDRESS_ROS
{
    NET_IFINDEX InterfaceIndex;         // Index of the interface that joined the multicast group.
} NSI_IP_MULTICAST_ADDRESS_ROS, *PNSI_IP_MULTICAST_ADDRESS_ROS;

/**
 * The NSI_IP_POTENTIAL_ROUTER_KEY structure is the key of NsiIpObjectPotentialRouter (IPv6 only).
 */
typedef struct _NSI_IP_POTENTIAL_ROUTER_KEY
{
    NET_LUID InterfaceLuid;             // Interface the potential router is on.
    IN6_ADDR Address;                   // Address of the potential router.
} NSI_IP_POTENTIAL_ROUTER_KEY, *PNSI_IP_POTENTIAL_ROUTER_KEY;

static_assert(sizeof(NSI_IP_POTENTIAL_ROUTER_KEY) == 0x18, "NSI_IP_POTENTIAL_ROUTER_KEY size mismatch");

/**
 * The NSI_IP_POTENTIAL_ROUTER_ROD structure is the read-only dynamic block of NsiIpObjectPotentialRouter.
 */
typedef struct _NSI_IP_POTENTIAL_ROUTER_ROD
{
    ULONG RouterDiscoveryState;          // 1 at creation, 5 on receipt of a router advertisement, 0 after solicitation retries expire.
} NSI_IP_POTENTIAL_ROUTER_ROD, *PNSI_IP_POTENTIAL_ROUTER_ROD;

static_assert(sizeof(NSI_IP_POTENTIAL_ROUTER_ROD) == 4, "NSI_IP_POTENTIAL_ROUTER_ROD size mismatch");

/**
 * The NSI_IP_PREFIX_POLICY_KEY structure is the key of NsiIpObjectPrefixPolicy (IPv6 only; the RFC 6724 policy table).
 */
typedef struct _NSI_IP_PREFIX_POLICY_KEY
{
    IN6_ADDR Prefix;                    // Prefix the policy applies to.
    ULONG PrefixLength;                 // Length in bits of Prefix.
} NSI_IP_PREFIX_POLICY_KEY, *PNSI_IP_PREFIX_POLICY_KEY;

static_assert(sizeof(NSI_IP_PREFIX_POLICY_KEY) == 0x14, "NSI_IP_PREFIX_POLICY_KEY size mismatch");

/**
 * The NSI_IP_PREFIX_POLICY_RW structure is the read/write block of NsiIpObjectPrefixPolicy.
 */
typedef struct _NSI_IP_PREFIX_POLICY_RW
{
    ULONG Precedence;                   // Precedence of the policy.
    ULONG Label;                        // Label of the policy.
} NSI_IP_PREFIX_POLICY_RW, *PNSI_IP_PREFIX_POLICY_RW;

static_assert(sizeof(NSI_IP_PREFIX_POLICY_RW) == 0x8, "NSI_IP_PREFIX_POLICY_RW size mismatch");

/**
 * The NSI_IP_PROXY_NEIGHBOR_RW structure is the read/write block of NsiIpObjectProxyNeighbor.
 */
typedef struct _NSI_IP_PROXY_NEIGHBOR_RW
{
    UCHAR PrefixLength;                 // Prefix length in bits. SetAll defaults to the full address width if the RW block is absent.
} NSI_IP_PROXY_NEIGHBOR_RW, *PNSI_IP_PROXY_NEIGHBOR_RW;

static_assert(sizeof(NSI_IP_PROXY_NEIGHBOR_RW) == 1, "NSI_IP_PROXY_NEIGHBOR_RW size mismatch");

// rev
/**
 * The NSI_IP_SITE_PREFIX_KIND enumeration identifies the kind of a site prefix entry. Names are inferred.
 */
typedef enum _NSI_IP_SITE_PREFIX_KIND
{
    NsiIpSitePrefixKindSite = 0,
    NsiIpSitePrefixKindSharedAutonomous = 1
} NSI_IP_SITE_PREFIX_KIND;

/**
 * The NSI_IP_SITE_PREFIX_KEY structure is the key of NsiIpObjectSitePrefix (IPv6 only; tcpip!IppFindSitePrefixEntryUnderSpinLock).
 */
typedef struct _NSI_IP_SITE_PREFIX_KEY
{
    ULONG PrefixKind;                   // NSI_IP_SITE_PREFIX_KIND
    ULONG Reserved04;                    // Not compared by IppFindSitePrefixEntryUnderSpinLock.
    NET_LUID InterfaceLuid;             // Interface of the site prefix.
    IN6_ADDR Prefix;                    // Site prefix.
    ULONG PrefixLength;                 // Length in bits of Prefix.
    ULONG Reserved24;                    // Not compared by IppFindSitePrefixEntryUnderSpinLock.
} NSI_IP_SITE_PREFIX_KEY, *PNSI_IP_SITE_PREFIX_KEY;

static_assert(sizeof(NSI_IP_SITE_PREFIX_KEY) == 0x28, "NSI_IP_SITE_PREFIX_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SITE_PREFIX_KEY, PrefixLength) == 0x20, "NSI_IP_SITE_PREFIX_KEY.PrefixLength offset mismatch");

/**
 * The NSI_IP_SITE_PREFIX_ROD structure is the read-only dynamic block of NsiIpObjectSitePrefix (tcpip!IppFillSitePrefixRod).
 */
typedef struct _NSI_IP_SITE_PREFIX_ROD
{
    ULONG ValidLifetime;                    // Seconds.
    ULONG PreferredLifetime;                // Seconds.
} NSI_IP_SITE_PREFIX_ROD, *PNSI_IP_SITE_PREFIX_ROD;

static_assert(sizeof(NSI_IP_SITE_PREFIX_ROD) == 0x8, "NSI_IP_SITE_PREFIX_ROD size mismatch");

/**
 * The NSI_IP_SUB_INTERFACE_KEY structure is the key of NsiIpObjectSubInterface.
 */
typedef struct _NSI_IP_SUB_INTERFACE_KEY
{
    NET_LUID InterfaceLuid;             // Interface that owns the sub-interface.
    NET_LUID SubInterfaceLuid;          // Sub-interface.
} NSI_IP_SUB_INTERFACE_KEY, *PNSI_IP_SUB_INTERFACE_KEY;

static_assert(sizeof(NSI_IP_SUB_INTERFACE_KEY) == 0x10, "NSI_IP_SUB_INTERFACE_KEY size mismatch");

/**
 * The NSI_IP_SUB_INTERFACE_RW structure is the read/write block of NsiIpObjectSubInterface.
 */
typedef struct _NSI_IP_SUB_INTERFACE_RW
{
    ULONG NlMtu;                            // Network-layer MTU. Reducing it also clamps cached path MTUs.
} NSI_IP_SUB_INTERFACE_RW, *PNSI_IP_SUB_INTERFACE_RW;

static_assert(sizeof(NSI_IP_SUB_INTERFACE_RW) == 4, "NSI_IP_SUB_INTERFACE_RW size mismatch");

/**
 * The NSI_IP_SUB_INTERFACE_ROD structure is the read-only dynamic block of NsiIpObjectSubInterface.
 * IpGetAllSubInterfaceParameters returns link status and sums the statistics, counting the shared processor-zero block once.
 * The six 32-bit totals are summed from each per-processor statistics block at source offsets +0x40 through +0x54
 * (tcpip!IpGetAllSubInterfaceParameters, 0x1400c3cff-0x1400c3d1d). netiohlp!NhpIpShowSubInterface and its message resource
 * identify the fields at +0x28, +0x30, and +0x34..+0x3C. IppDiscardReceivedPackets increments the per-processor source at +0x44
 * (the row's +0x2C) for discard reason 5, which its callers use for undersized IPv4, IPv6, and ESP headers. The same branch
 * increments the global InTruncatedPkts source counter. The netiohlp formatter omits the sub-interface count.
 */
typedef struct _NSI_IP_SUB_INTERFACE_ROD
{
    ULONG LinkStatus;                       // Set by IppSetSubInterfaceLinkStatusUnderLock.
    ULONG Reserved04;
    ULONG64 InOctets;                       // Receive-path bytes after subtracting the link header.
    ULONG64 OutOctets;                      // Transmit-path bytes, adjusted for segmentation.
    ULONG64 InReceives;                     // Packets counted by the receive path.
    ULONG64 OutTransmits;                   // Packets counted by the transmit path.
    ULONG InHeaderErrors;                   // "In Header Errors" in netiohlp.
    ULONG InTruncatedPkts;                  // Counts receive discards with reason 5 (e.g. short IP/ESP headers and malformed IPv6 option data). Also counted in the global InTruncatedPkts total.
    ULONG InDiscards;                       // "In Discards" in netiohlp.
    ULONG FragOks;                          // "Fragment Oks" in netiohlp.
    ULONG FragFails;                        // "Fragment Fails" in netiohlp.
    ULONG FragCreates;                      // "Fragment Creates" in netiohlp.
    ULONG64 LsoSendCount;                   // Large-send offload submissions before segmentation.
    ULONG64 LsoOutOctets;                   // Octets accounted to large-send offload submissions.
    ULONG64 UsoSendCount;                   // UDP segmentation offload submissions before segmentation.
    ULONG64 UsoOutOctets;                   // Octets accounted to UDP segmentation offload submissions.
} NSI_IP_SUB_INTERFACE_ROD, *PNSI_IP_SUB_INTERFACE_ROD;

static_assert(sizeof(NSI_IP_SUB_INTERFACE_ROD) == 0x60, "NSI_IP_SUB_INTERFACE_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SUB_INTERFACE_ROD, InHeaderErrors) == 0x28, "NSI_IP_SUB_INTERFACE_ROD.InHeaderErrors offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SUB_INTERFACE_ROD, InTruncatedPkts) == 0x2C, "NSI_IP_SUB_INTERFACE_ROD.InTruncatedPkts offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SUB_INTERFACE_ROD, InDiscards) == 0x30, "NSI_IP_SUB_INTERFACE_ROD.InDiscards offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SUB_INTERFACE_ROD, FragOks) == 0x34, "NSI_IP_SUB_INTERFACE_ROD.FragOks offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SUB_INTERFACE_ROD, FragFails) == 0x38, "NSI_IP_SUB_INTERFACE_ROD.FragFails offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SUB_INTERFACE_ROD, FragCreates) == 0x3C, "NSI_IP_SUB_INTERFACE_ROD.FragCreates offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SUB_INTERFACE_ROD, LsoSendCount) == 0x40, "NSI_IP_SUB_INTERFACE_ROD.LsoSendCount offset mismatch");

/**
 * The NSI_IP_WAKE_UP_PATTERN_KEY structure is the key of NsiIpObjectWakeUpPattern (SetAll only). tcpip passes the whole
 * key to the framing layer; NsiSetCreateOrSet adds the pattern and NsiSetDelete removes it.
 */
typedef struct _NSI_IP_WAKE_UP_PATTERN_KEY
{
    NET_LUID InterfaceLuid;             // Interface the wake-up pattern applies to.
    union
    {
        UCHAR Pattern[0x98];
        NSI_WOL_PATTERN_DATA PatternData;
    } DUMMYUNIONNAME;
} NSI_IP_WAKE_UP_PATTERN_KEY, *PNSI_IP_WAKE_UP_PATTERN_KEY;

static_assert(sizeof(NSI_IP_WAKE_UP_PATTERN_KEY) == 0xA0, "NSI_IP_WAKE_UP_PATTERN_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_WAKE_UP_PATTERN_KEY, PatternData) == 8, "NSI_IP_WAKE_UP_PATTERN_KEY.PatternData offset mismatch");

/**
 * NsiIpObjectResolveNeighbor (ResolveIpNetEntry2) uses the NsiIpObjectNeighbor blocks. A local address resolves to
 * State 6 with the interface's own link-layer address.
 */
typedef MIB_IP_NEIGHBOR_KEY_ROW_V4 NSI_IP_RESOLVE_NEIGHBOR_KEY_V4, *PNSI_IP_RESOLVE_NEIGHBOR_KEY_V4;
typedef MIB_IP_NEIGHBOR_KEY_ROW_V6 NSI_IP_RESOLVE_NEIGHBOR_KEY_V6, *PNSI_IP_RESOLVE_NEIGHBOR_KEY_V6;

#define NSI_IP_SORTED_ADDRESS_MAX 500

/**
 * The NSI_IP_SORTED_ADDRESS_KEY structure is the key of NsiIpObjectSortedAddress (IPv6 only; CreateSortedAddressPairs).
 * tcpip!IpGetAllSortedAddressParameters rejects more than NSI_IP_SORTED_ADDRESS_MAX destinations.
 */
typedef struct _NSI_IP_SORTED_ADDRESS_KEY
{
    NET_IF_COMPARTMENT_ID CompartmentId;    // 0 or a compartment accessible by the caller.
    SOCKADDR_IN6 DestinationAddresses[NSI_IP_SORTED_ADDRESS_MAX];
    ULONG DestinationAddressCount;          // Number of valid entries in DestinationAddresses.
    ULONG Options;                          // Sort options.
} NSI_IP_SORTED_ADDRESS_KEY, *PNSI_IP_SORTED_ADDRESS_KEY;

static_assert(sizeof(NSI_IP_SORTED_ADDRESS_KEY) == 0x36BC, "NSI_IP_SORTED_ADDRESS_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SORTED_ADDRESS_KEY, DestinationAddressCount) == 0x36B4, "NSI_IP_SORTED_ADDRESS_KEY.DestinationAddressCount offset mismatch");

/**
 * The NSI_IP_SORTED_ADDRESS_PAIR structure indexes a source in the output and a destination in the input.
 */
typedef struct _NSI_IP_SORTED_ADDRESS_PAIR
{
    ULONG SourceIndex;                     // Index into NSI_IP_SORTED_ADDRESS_ROD.SortedAddresses.
    ULONG DestinationIndex;                // Index into NSI_IP_SORTED_ADDRESS_KEY.DestinationAddresses.
} NSI_IP_SORTED_ADDRESS_PAIR, *PNSI_IP_SORTED_ADDRESS_PAIR;

static_assert(sizeof(NSI_IP_SORTED_ADDRESS_PAIR) == 8, "NSI_IP_SORTED_ADDRESS_PAIR size mismatch");

/**
 * The NSI_IP_SORTED_ADDRESS_ROD structure is the read-only dynamic block of NsiIpObjectSortedAddress (tcpip!IppCreateSortedAddressPairsEx).
 */
typedef struct _NSI_IP_SORTED_ADDRESS_ROD
{
    SOCKADDR_IN6 SortedAddresses[NSI_IP_SORTED_ADDRESS_MAX];
    ULONG SortedAddressCount;           // Number of valid entries in SortedAddresses.
    NSI_IP_SORTED_ADDRESS_PAIR SortData[NSI_IP_SORTED_ADDRESS_MAX];
    ULONG SortDataCount;               // Number of valid pairs in SortData.
} NSI_IP_SORTED_ADDRESS_ROD, *PNSI_IP_SORTED_ADDRESS_ROD;

static_assert(sizeof(NSI_IP_SORTED_ADDRESS_ROD) == 0x4658, "NSI_IP_SORTED_ADDRESS_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SORTED_ADDRESS_ROD, SortData) == 0x36B4, "NSI_IP_SORTED_ADDRESS_ROD.SortData offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_SORTED_ADDRESS_ROD, SortDataCount) == 0x4654, "NSI_IP_SORTED_ADDRESS_ROD.SortDataCount offset mismatch");

/**
 * The NSI_IP_MULTICAST_FORWARDING_KEY_V4/V6 structures are the keys of NsiIpObjectMulticastForwarding (one multicast
 * forwarding entry). tcpip!IppGetAllMulticastForwardingParameters passes the Group address before the Source address to
 * IppFindMfeUnderLock for both address families.
 */
typedef struct _NSI_IP_MULTICAST_FORWARDING_KEY_V4
{
    NET_IF_COMPARTMENT_ID CompartmentId; // Compartment of the multicast forwarding entry.
    IN_ADDR Group;                      // Multicast group address.
    IN_ADDR Source;                     // Source address.
    ULONG Reserved;
} NSI_IP_MULTICAST_FORWARDING_KEY_V4, *PNSI_IP_MULTICAST_FORWARDING_KEY_V4;

static_assert(sizeof(NSI_IP_MULTICAST_FORWARDING_KEY_V4) == 0x10, "NSI_IP_MULTICAST_FORWARDING_KEY_V4 size mismatch");

typedef struct _NSI_IP_MULTICAST_FORWARDING_KEY_V6
{
    NET_IF_COMPARTMENT_ID CompartmentId; // Compartment of the multicast forwarding entry.
    IN6_ADDR Group;                     // Multicast group address.
    IN6_ADDR Source;                    // Source address.
    ULONG Reserved;
} NSI_IP_MULTICAST_FORWARDING_KEY_V6, *PNSI_IP_MULTICAST_FORWARDING_KEY_V6;

static_assert(sizeof(NSI_IP_MULTICAST_FORWARDING_KEY_V6) == 0x28, "NSI_IP_MULTICAST_FORWARDING_KEY_V6 size mismatch");

#define NSI_IP_MULTICAST_FORWARDING_MAX_OUT 256

/**
 * The NSI_IP_MULTICAST_FORWARDING_RW structure is the read/write block of NsiIpObjectMulticastForwarding
 * (tcpip!IppGetAllMulticastForwardingParameters).
 */
typedef struct _NSI_IP_MULTICAST_FORWARDING_RW
{
    NET_IFINDEX IncomingInterfaceIndex;     // Forwarding entry +0x28.
    ULONG TimeoutTicks;                     // Entry timeout in 500 ms ticks. Zero selects the default of 360 ticks.
    ULONG OutgoingInterfaceCount;           // Number of outgoing interfaces.
    struct
    {
        NET_IFINDEX InterfaceIndex;
        NET_IFINDEX SubInterfaceIndex;        // Resolved within InterfaceIndex by IppCommitSetAllMfeParameters.
    } OutgoingInterfaces[NSI_IP_MULTICAST_FORWARDING_MAX_OUT];
} NSI_IP_MULTICAST_FORWARDING_RW, *PNSI_IP_MULTICAST_FORWARDING_RW;

static_assert(sizeof(NSI_IP_MULTICAST_FORWARDING_RW) == 0x80C, "NSI_IP_MULTICAST_FORWARDING_RW size mismatch");

/**
 * The NSI_IP_MULTICAST_FORWARDING_ROD structure is the read-only dynamic block of NsiIpObjectMulticastForwarding.
 */
typedef struct _NSI_IP_MULTICAST_FORWARDING_ROD
{
    NET_IFINDEX IncomingInterfaceIndex;     // Index of the incoming interface.
    ULONG OutgoingInterfaceCount;           // Number of outgoing interfaces.
    ULONG PacketCount;                      // Includes packets dropped for an incoming-interface mismatch.
    ULONG Reserved0C;
    ULONG64 OctetCount;                      // Sum of NET_BUFFER data lengths for packets accounted to the entry.
    ULONG WrongInterfaceCount;              // Packets received on an interface other than IncomingInterfaceIndex.
    ULONG OutgoingPacketCounts[NSI_IP_MULTICAST_FORWARDING_MAX_OUT]; // One count per outgoing interface, in RW list order.
    ULONG Reserved41C;                      // Tail alignment. GetAll writes only the counts for the configured interfaces.
} NSI_IP_MULTICAST_FORWARDING_ROD, *PNSI_IP_MULTICAST_FORWARDING_ROD;

static_assert(sizeof(NSI_IP_MULTICAST_FORWARDING_ROD) == 0x420, "NSI_IP_MULTICAST_FORWARDING_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_MULTICAST_FORWARDING_ROD, OutgoingPacketCounts) == 0x1C, "NSI_IP_MULTICAST_FORWARDING_ROD.OutgoingPacketCounts offset mismatch");

/**
 * The NSI_IP_INTERFACE_HOP_ROD structure is the read-only dynamic block of NsiIpObjectInterfaceHop (key: NET_LUID).
 * Reading it resets the interface's tracked value (tcpip!IpGetAllInterfaceHopParameters).
 */
typedef struct _NSI_IP_INTERFACE_HOP_ROD
{
    UCHAR HopValue;                         // (-minimum) & 0x1F, where minimum tracks nonzero received TTL or Hop Limit low five bits.
                                            // The getter resets the minimum to 32, which encodes as zero.
} NSI_IP_INTERFACE_HOP_ROD, *PNSI_IP_INTERFACE_HOP_ROD;

static_assert(sizeof(NSI_IP_INTERFACE_HOP_ROD) == 1, "NSI_IP_INTERFACE_HOP_ROD size mismatch");

/**
 * The NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY structure is the key of NsiIpObjectTunnelPhysicalInterface: a request to find
 * the physical interface that carries traffic from SourceAddress to DestinationAddress (tcpip!IpGetAllTunnelPhysicalInterface,
 * IppCreatePhysicalInterfaceRequest, IppProcessPhysicalInterfaceRequest). Only NsiGetExact is accepted.
 * \remarks DestinationAddress.ss_family must match the module and ProcessId must be the caller's; a duplicate outstanding
 * request fails with STATUS_DUPLICATE_OBJECTID. SourceAddress may be unspecified; otherwise it must have the same family and
 * be a unicast address of this computer. Requests time out after 120 timer ticks.
 *
 * IP Helper generates RequestId by incrementing a 64-bit counter and uses it to match outstanding requests.
 * Both synchronous and asynchronous InternalGetIPPhysicalInterfaceForDestination calls pass the key and ROD to
 * NsiGetAllParameters with a NULL RW pointer and zero RW length. The action-3 NsiSetAllParameters call also
 * omits the RW buffer. The provider registers an 8-byte RW block, which its GetAll and SetAll handlers ignore.
 *
 * In the real-next-hop inspection path, IppProcessPhysicalInterfaceRequest sets the ROD status to
 * STATUS_CANT_WAIT if AllowPending is FALSE. Otherwise, it can call IppInspectQueryRealNextHopInterfaceInternal,
 * which may pend the request.
 */
typedef struct _NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY
{
    SOCKADDR_STORAGE DestinationAddress;    // SOCKADDR_IN or SOCKADDR_IN6.
    SOCKADDR_STORAGE SourceAddress;         // SOCKADDR_IN or SOCKADDR_IN6; may be the unspecified address.
    NET_LUID InterfaceLuid;                 // Optional (0); constrains the route lookup to this interface.
    ULONG64 RequestId;                      // The low DWORD is XORed with ProcessId for hashing. The full value is compared.
    ULONG ProcessId;                        // Must be the calling process ID.
    BOOLEAN AllowPending;                   // IP Helper sets this for asynchronous requests.
    UCHAR Reserved115[3];                   // Zeroed by IP Helper and included in the full-key comparison.
} NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY, *PNSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY;

static_assert(sizeof(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY) == 0x118, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY, ProcessId) == 0x110, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY.ProcessId offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY, SourceAddress) == 0x80, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY.SourceAddress offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY, InterfaceLuid) == 0x100, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY.InterfaceLuid offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY, RequestId) == 0x108, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY.RequestId offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY, AllowPending) == 0x114, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_KEY.AllowPending offset mismatch");

/**
 * The NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD structure is the read-only dynamic block of NsiIpObjectTunnelPhysicalInterface.
 * It must be exactly 16 bytes (STATUS_INVALID_BUFFER_SIZE otherwise).
 */
typedef struct _NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD
{
    NTSTATUS Status;                        // Result of the lookup; STATUS_PENDING while the request is outstanding.
    ULONG Reserved04;
    NET_LUID InterfaceLuid;                 // Interface of the next hop toward DestinationAddress.
} NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD, *PNSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD;

static_assert(sizeof(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD) == 0x10, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD, InterfaceLuid) == 0x8, "NSI_IP_TUNNEL_PHYSICAL_INTERFACE_ROD.InterfaceLuid offset mismatch");

/**
 * The read-only dynamic block of NsiIpObjectIcmp (no key; tcpip!IpGetAllIcmpParameters) is a copy of the module's
 * MIB_ICMP_EX_XPSP1 counters (inbound then outbound MIBICMPSTATS_EX). NsiGetExact and NsiGetFirst return it; NsiGetNext
 * returns STATUS_NO_MORE_ENTRIES.
 */
typedef MIB_ICMP_EX_XPSP1 NSI_IP_ICMP_ROD, *PNSI_IP_ICMP_ROD;

#define NSI_IP_MULTICAST_FORWARDING_CHANGE_MAX_PACKET 256
#define NSI_IP_MULTICAST_FORWARDING_CHANGE_KEYS 20

/**
 * The NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4/V6 structures are the notification payload of
 * NsiIpObjectMulticastForwardingChange (no key; change notifications only, tcpip!IppNotifyMfeChange /
 * IppNotifyMfeChangeWorker). The object's notification key is the compartment ID.
 * \remarks NotificationType 0 is emitted when forwarding traffic causes a new multicast forwarding entry to be created;
 * 1 reports expired forwarding entries being removed; and 2 reports a packet received on the wrong interface for an
 * existing entry. Types 0 and 2 carry the triggering packet prefix; type 1 carries KeyCount
 * NSI_IP_MULTICAST_FORWARDING_KEY entries. With more than NSI_IP_MULTICAST_FORWARDING_CHANGE_KEYS keys the payload grows
 * to 8 + KeyCount * sizeof(key). (tcpip!IppForwardMulticastPackets, IppNotifyMfeChange call sites.)
 */
typedef struct _NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4
{
    ULONG NotificationType;
    union
    {
        NET_IFINDEX InterfaceIndex;         // Types 0 and 2.
        ULONG KeyCount;                     // Type 1.
    } DUMMYUNIONNAME;
    union
    {
        struct
        {
            ULONG Reserved;
            ULONG PacketLength;             // At most NSI_IP_MULTICAST_FORWARDING_CHANGE_MAX_PACKET.
            UCHAR Packet[NSI_IP_MULTICAST_FORWARDING_CHANGE_MAX_PACKET];
        } DUMMYSTRUCTNAME;
        NSI_IP_MULTICAST_FORWARDING_KEY_V4 Keys[NSI_IP_MULTICAST_FORWARDING_CHANGE_KEYS];
    } DUMMYUNIONNAME2;
} NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4, *PNSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4;

static_assert(sizeof(NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4) == 0x148, "NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4 size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4, Packet) == 0x10, "NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4.Packet offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4, Keys) == 0x8, "NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V4.Keys offset mismatch");

typedef struct _NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V6
{
    ULONG NotificationType;
    union
    {
        NET_IFINDEX InterfaceIndex;         // Types 0 and 2.
        ULONG KeyCount;                     // Type 1.
    } DUMMYUNIONNAME;
    union
    {
        struct
        {
            ULONG Reserved;
            ULONG PacketLength;             // At most NSI_IP_MULTICAST_FORWARDING_CHANGE_MAX_PACKET.
            UCHAR Packet[NSI_IP_MULTICAST_FORWARDING_CHANGE_MAX_PACKET];
        } DUMMYSTRUCTNAME;
        NSI_IP_MULTICAST_FORWARDING_KEY_V6 Keys[NSI_IP_MULTICAST_FORWARDING_CHANGE_KEYS];
    } DUMMYUNIONNAME2;
} NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V6, *PNSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V6;

static_assert(sizeof(NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V6) == 0x328, "NSI_IP_MULTICAST_FORWARDING_CHANGE_ROD_V6 size mismatch");

/**
 * The NSI_IP_FEATURE_FALLBACK_KEY and NSI_IP_FEATURE_FALLBACK_ROD structures are the rows of NsiIpObjectFeatureFallback
 * (IPv6 only; enumeration only, tcpip!IpEnumerateFeatureFallbackParameters).
 */
typedef struct _NSI_IP_FEATURE_FALLBACK_KEY
{
    GUID NetworkId;                         // 16-byte key shared with the IPv6 address-manager persistent table.
    ULONG Reserved;
} NSI_IP_FEATURE_FALLBACK_KEY, *PNSI_IP_FEATURE_FALLBACK_KEY;

static_assert(sizeof(NSI_IP_FEATURE_FALLBACK_KEY) == 0x14, "NSI_IP_FEATURE_FALLBACK_KEY size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_FEATURE_FALLBACK_KEY, NetworkId) == 0, "NSI_IP_FEATURE_FALLBACK_KEY.NetworkId offset mismatch");

/**
 * The NSI_IP_FEATURE_FALLBACK_REASON values are rendered by netiohlp!NhIpHandleShowTfoFallback using string ID 5398 + value.
 */
typedef enum _NSI_IP_FEATURE_FALLBACK_REASON
{
    NsiIpFeatureFallbackReasonNone = 0,
    NsiIpFeatureFallbackReasonSuddenRttIncrease = 1,
    NsiIpFeatureFallbackReasonSynTimeout = 2,
    NsiIpFeatureFallbackReasonReset = 3,
    NsiIpFeatureFallbackReasonConnectionTimeout = 4,
    NsiIpFeatureFallbackReasonZeroBytesReceived = 5,
    NsiIpFeatureFallbackReasonAborted = 6,
    NsiIpFeatureFallbackReasonSynAckCookieRequest = 7
} NSI_IP_FEATURE_FALLBACK_REASON;

// rev
/**
 * The NSI_IP_FEATURE_FALLBACK_FLAGS enumeration describes the recorded fallback attempt. Names are inferred.
 */
typedef _Enum_is_bitflag_ enum _NSI_IP_FEATURE_FALLBACK_FLAGS
{
    NSI_IP_FEATURE_FALLBACK_FAILURE_RECORDED = 0x00000001, // FailureReason holds a recorded failure
    NSI_IP_FEATURE_FALLBACK_SUCCEEDED        = 0x00000002 // An attempt succeeded
} NSI_IP_FEATURE_FALLBACK_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(NSI_IP_FEATURE_FALLBACK_FLAGS);

typedef struct _NSI_IP_FEATURE_FALLBACK_ROD
{
    ULONG PendingAttemptCount;              // FallbackCheck starts an attempt and FallbackUpdate consumes it.
    UCHAR Flags;                            // NSI_IP_FEATURE_FALLBACK_FLAGS
    UCHAR FailureReason;                    // Low byte rendered as a TFO fallback reason (NSI_IP_FEATURE_FALLBACK_REASON).
    USHORT Reserved;
} NSI_IP_FEATURE_FALLBACK_ROD, *PNSI_IP_FEATURE_FALLBACK_ROD;

static_assert(sizeof(NSI_IP_FEATURE_FALLBACK_ROD) == 0x8, "NSI_IP_FEATURE_FALLBACK_ROD size mismatch");

/**
 * The NSI_IP_LOCALITY_PRIVATE_RW structure is the read/write block of NsiIpObjectLocalityPrivate (IPv6 only; SetAll only,
 * tcpip!IpSetAllLocalityPrivateParameters).
 */
typedef struct _NSI_IP_LOCALITY_PRIVATE_RW
{
    ULONG Operation;                        // 0 loads or creates the network's location table; 1 persists and deletes it.
    GUID NetworkId;                     // Network identifier of the locality.
} NSI_IP_LOCALITY_PRIVATE_RW, *PNSI_IP_LOCALITY_PRIVATE_RW;

static_assert(sizeof(NSI_IP_LOCALITY_PRIVATE_RW) == 0x14, "NSI_IP_LOCALITY_PRIVATE_RW size mismatch");

/**
 * The NSI_IP_ADDRESS_MANAGER_RW structure is the read/write block of NsiIpObjectAddressManager: the IPv6 per-network
 * locality data that tcpip.sys keeps for each network it has connected to.
 *
 * \remarks The object is IPv6 only and persistent-store only: tcpip.sys registers no handlers and the IPv4 table entry is
 * empty. tcpip writes one entry per network with NsiSetAllParameters(NsiPersistent) when the network goes away
 * (tcpip!IppPersistAndDeleteLocationTableForNetwork) and reloads them at startup (tcpip!IppPopulateNetworkTable). The key
 * is the 16-byte network GUID. Entries whose LastSeenTime is more than 30 days old are deleted on load. If
 * AddressConfigTime is more than 30 days old, the RA flags are reset to 0xFF and the time to 0. NSI stores each entry under
 * HKLM\SYSTEM\CurrentControlSet\Control\Nsi\{EB004A01-9B1A-11D4-9123-0050047759BC}\28, as this block followed by a same-size field mask.
 */
typedef struct _NSI_IP_ADDRESS_MANAGER_RW
{
    ULONG64 Reserved1;                      // Always zero.
    LARGE_INTEGER LastSeenTime;             // System time the network was last connected.
    UCHAR Reserved2[0xBB80];                // Always zero; not read or written by current tcpip.sys.
    UCHAR ManagedAddressConfiguration;      // Router advertisement M flag seen on the network (1), or 0xFF if not known.
    UCHAR OtherStatefulConfiguration;       // Router advertisement O flag seen on the network (1), or 0xFF if not known.
    UCHAR Reserved3[6];
    LARGE_INTEGER AddressConfigTime;        // System time the M/O flags were last updated, or 0.
    UCHAR Reserved4[8];
    UCHAR FeatureFallbackFlags;             // Bit 2: feature fallback enabled (tcpip!FallbackLoad).
    UCHAR FeatureFallbackPreviouslyDisabled;// Nonzero if feature fallback was previously disabled (tcpip!FallbackLoad).
    UCHAR Reserved5[0x26];
} NSI_IP_ADDRESS_MANAGER_RW, *PNSI_IP_ADDRESS_MANAGER_RW;

static_assert(sizeof(NSI_IP_ADDRESS_MANAGER_RW) == 0xBBD0, "NSI_IP_ADDRESS_MANAGER_RW size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ADDRESS_MANAGER_RW, ManagedAddressConfiguration) == 0xBB90, "NSI_IP_ADDRESS_MANAGER_RW.ManagedAddressConfiguration offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ADDRESS_MANAGER_RW, AddressConfigTime) == 0xBB98, "NSI_IP_ADDRESS_MANAGER_RW.AddressConfigTime offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ADDRESS_MANAGER_RW, FeatureFallbackFlags) == 0xBBA8, "NSI_IP_ADDRESS_MANAGER_RW.FeatureFallbackFlags offset mismatch");

/**
 * The NSI_IP_BANDWIDTH_KEY structure is the key of NsiIpObjectBandwidth. tcpip.sys keeps one bandwidth estimate per
 * connected network and interface (tcpip!IppInterfaceBwPersistParameters, IppInterfaceBwQueryParameters).
 */
typedef struct _NSI_IP_BANDWIDTH_KEY
{
    GUID NetworkId;                         // IP interface +0x398; set from NSI_IP_INTERFACE_RW+0xC0 (all 0xFF: not supplied), cleared on media reconnect.
    NET_LUID InterfaceLuid;                 // IP interface +0x10.
} NSI_IP_BANDWIDTH_KEY, *PNSI_IP_BANDWIDTH_KEY;

static_assert(sizeof(NSI_IP_BANDWIDTH_KEY) == 0x18, "NSI_IP_BANDWIDTH_KEY size mismatch");

/**
 * The NSI_IP_BANDWIDTH_RW structure is the read/write block of NsiIpObjectBandwidth: the interface bandwidth estimates
 * (IP interface +0x3B0). tcpip.sys writes them to the persistent store with NsiSetAllParameters(NsiPersistent,
 * NsiSetCreateOrSet) when a sub-interface disconnects or is deleted, and reads them back with NsiGetAllParameters when
 * the interface's network changes (IppCommitSetAllInterfaceParameters). The same values are returned in
 * NSI_IP_INTERFACE_ROD.InboundBandwidthInformation and OutboundBandwidthInformation (IppFillInterfaceData).
 */
typedef struct _NSI_IP_BANDWIDTH_RW
{
    NL_BANDWIDTH_INFORMATION InboundBandwidthInformation;
    NL_BANDWIDTH_INFORMATION OutboundBandwidthInformation;
} NSI_IP_BANDWIDTH_RW, *PNSI_IP_BANDWIDTH_RW;

static_assert(sizeof(NSI_IP_BANDWIDTH_RW) == 0x30, "NSI_IP_BANDWIDTH_RW size mismatch");

/**
 * The NSI_IP_TIMER_PROTOCOL_STATS structure is one 0xA8-byte per-family timer diagnostic region copied by
 * IpTimerGetAllParameters from Ipv4Global+0x5930 or Ipv6Global+0x5930. Per-timer timeout handlers (for example,
 * tcpip!IppMfeSetTimeOut at 0x14006592f writing Protocol+0x5964 = index 13 alongside IppTimerProtocolTimersProcessed)
 * accumulate processed timer counts in ProcessedTimerCounts[21], while IppProtocolMarkScheduledTimersSpurious walks
 * the 21 scheduled-timer bits and increments the corresponding counter in SpuriousScheduledTimerCounts[21].
 */
typedef struct _NSI_IP_TIMER_PROTOCOL_STATS
{
    ULONG ProcessedTimerCounts[21];          // Per-timer-type processed timer counts (e.g., index 13 = MFE timeout).
    ULONG SpuriousScheduledTimerCounts[21];  // Per-timer-type scheduled bits found set when a timeout processes no timers.
} NSI_IP_TIMER_PROTOCOL_STATS, *PNSI_IP_TIMER_PROTOCOL_STATS;

static_assert(sizeof(NSI_IP_TIMER_PROTOCOL_STATS) == 0xA8, "NSI_IP_TIMER_PROTOCOL_STATS size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TIMER_PROTOCOL_STATS, ProcessedTimerCounts) == 0x00, "NSI_IP_TIMER_PROTOCOL_STATS.ProcessedTimerCounts offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TIMER_PROTOCOL_STATS, SpuriousScheduledTimerCounts) == 0x54, "NSI_IP_TIMER_PROTOCOL_STATS.SpuriousScheduledTimerCounts offset mismatch");

/**
 * The NSI_IP_TIMER_ROD structure is the read-only dynamic block of NsiIpObjectTimer (tcpip!IpTimerGetAllParameters).
 * The getter copies one protocol diagnostic region for each IP version, followed by three stack-wide timer totals.
 */
typedef struct _NSI_IP_TIMER_ROD
{
    NSI_IP_TIMER_PROTOCOL_STATS IPv4;       // Ipv4Global+0x5930.
    NSI_IP_TIMER_PROTOCOL_STATS IPv6;       // Ipv6Global+0x5930.
    ULONG Expirations;                      // IppTimerExpirations.
    ULONG SpuriousExpirations;              // Wakeups in which IppTimeout processed no protocol timers.
    ULONG ForcedRescheduleEpisodes;         // Wakeups preceded by more than two reschedules.
} NSI_IP_TIMER_ROD, *PNSI_IP_TIMER_ROD;

static_assert(sizeof(NSI_IP_TIMER_ROD) == 0x15C, "NSI_IP_TIMER_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TIMER_ROD, IPv4) == 0, "NSI_IP_TIMER_ROD.IPv4 offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TIMER_ROD, IPv6) == 0xA8, "NSI_IP_TIMER_ROD.IPv6 offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_TIMER_ROD, Expirations) == 0x150, "NSI_IP_TIMER_ROD.Expirations offset mismatch");

/**
 * The NSI_IP_DISCONNECT_INTERFACE_KEY structure is the key of NsiIpObjectDisconnectInterface (SetAll only, NsiSetReset).
 * tcpip enumerates network-layer clients for the interface, invokes their disconnect callbacks with request bits 0 and 1,
 * then emits address-change and interface-change notifications. Client-specific interpretations of those bits are not known.
 */
typedef struct _NSI_IP_DISCONNECT_INTERFACE_KEY
{
    NET_LUID InterfaceLuid;             // Interface to disconnect.
    ULONG Flags;                       // Bit 0 skips software loopback. Bits 0 and 1 are passed to network-layer clients.
    ULONG Reserved;
} NSI_IP_DISCONNECT_INTERFACE_KEY, *PNSI_IP_DISCONNECT_INTERFACE_KEY;

static_assert(sizeof(NSI_IP_DISCONNECT_INTERFACE_KEY) == 0x10, "NSI_IP_DISCONNECT_INTERFACE_KEY size mismatch");

/**
 * The NSI_IP_ROUTER_INFORMATION_ROD structure is the read-only dynamic block of NsiIpObjectRouterInformation (IPv6 only;
 * key: NET_LUID; tcpip!Ipv6GetAllRouterInformation). The two lists are the router advertisement DNS options (RFC 8106);
 * lifetimes are remaining seconds. If CLAT PREF64-from-RA is enabled and the caller supplies at least 0x410 bytes, an
 * NSI_IP_ROUTER_INFORMATION_PREF64_DATA extension follows at offset 0x34C; it contains up to eight normalized PREF64
 * entries and is not part of this fixed-size structure.
 */
typedef struct _NSI_IP_ROUTER_INFORMATION_ROD
{
    USHORT DnsServerCount;              // Number of DNS servers advertised.
    USHORT DnsSearchListCount;          // Number of DNS search list entries advertised.
    ULONG Reserved04;
    struct
    {
        IN6_ADDR Address;
        ULONG Lifetime;
    } DnsServers[2];
    UCHAR Reserved30[0x10];                 // Zeroed with the fixed block; not used for PREF64 data.
    struct
    {
        ULONG Lifetime;
        CHAR Name[256];
    } DnsSearchList[3];
} NSI_IP_ROUTER_INFORMATION_ROD, *PNSI_IP_ROUTER_INFORMATION_ROD;

static_assert(sizeof(NSI_IP_ROUTER_INFORMATION_ROD) == 0x34C, "NSI_IP_ROUTER_INFORMATION_ROD size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ROUTER_INFORMATION_ROD, DnsSearchList) == 0x40, "NSI_IP_ROUTER_INFORMATION_ROD.DnsSearchList offset mismatch");

/**
 * The NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY structure is one normalized PREF64-from-router-advertisement record appended
 * after NSI_IP_ROUTER_INFORMATION_ROD. tcpip!Ipv6GetAllRouterInformation writes lifetime in seconds, the 16-byte prefix,
 * and prefix length; three trailing bytes are padding.
 */
typedef struct _NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY
{
    ULONG Lifetime;                         // Remaining lifetime in seconds.
    IN6_ADDR Prefix;                        // IPv6 PREF64 prefix.
    UCHAR PrefixLength;                     // Prefix length in bits.
    UCHAR Reserved15[3];
} NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY, *PNSI_IP_ROUTER_INFORMATION_PREF64_ENTRY;

static_assert(sizeof(NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY) == 0x18, "NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY, Prefix) == 4, "NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY.Prefix offset mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY, PrefixLength) == 0x14, "NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY.PrefixLength offset mismatch");

/**
 * The NSI_IP_ROUTER_INFORMATION_PREF64_DATA structure is the variable extension at output offset 0x34C, present when
 * CLAT PREF64-from-RA is enabled and the caller supplies a 0x410-byte output buffer. The count is followed by two bytes of
 * alignment padding and up to eight 24-byte records (tcpip!Ipv6GetAllRouterInformation, 0x1400821c6..0x1400822a5, 0x1401c586e..0x1401c58ba).
 */
typedef struct _NSI_IP_ROUTER_INFORMATION_PREF64_DATA
{
    USHORT Pref64Count;
    USHORT Reserved02;
    NSI_IP_ROUTER_INFORMATION_PREF64_ENTRY Entries[8];
} NSI_IP_ROUTER_INFORMATION_PREF64_DATA, *PNSI_IP_ROUTER_INFORMATION_PREF64_DATA;

static_assert(sizeof(NSI_IP_ROUTER_INFORMATION_PREF64_DATA) == 0xC4, "NSI_IP_ROUTER_INFORMATION_PREF64_DATA size mismatch");
static_assert(FIELD_OFFSET(NSI_IP_ROUTER_INFORMATION_PREF64_DATA, Entries) == 4, "NSI_IP_ROUTER_INFORMATION_PREF64_DATA.Entries offset mismatch");
static_assert(sizeof(NSI_IP_ROUTER_INFORMATION_ROD) + sizeof(NSI_IP_ROUTER_INFORMATION_PREF64_DATA) == 0x410, "NSI_IP_ROUTER_INFORMATION_PREF64_DATA output size mismatch");

/**
 * The NSI_IP_SLAAC_SECRET_KEY_RW structure is the read/write block of NsiIpObjectSlaacSecretKey (IPv6 only).
 */
typedef struct _NSI_IP_SLAAC_SECRET_KEY_RW
{
    UCHAR SecretKey[16];                    // Secret used for stable privacy addresses (RFC 7217).
} NSI_IP_SLAAC_SECRET_KEY_RW, *PNSI_IP_SLAAC_SECRET_KEY_RW;

static_assert(sizeof(NSI_IP_SLAAC_SECRET_KEY_RW) == 0x10, "NSI_IP_SLAAC_SECRET_KEY_RW size mismatch");

/**
 * The NSI_IP_ROUTING_EPOCH_ROD structure is the read-only dynamic block of NsiIpObjectRoutingEpoch (no key; change notifications only).
 */
typedef struct _NSI_IP_ROUTING_EPOCH_ROD
{
    ULONG Epoch;                        // Routing epoch counter.
} NSI_IP_ROUTING_EPOCH_ROD, *PNSI_IP_ROUTING_EPOCH_ROD;

static_assert(sizeof(NSI_IP_ROUTING_EPOCH_ROD) == 0x4, "NSI_IP_ROUTING_EPOCH_ROD size mismatch");

/**
 * The NSI_NMR_MODULE_KEY structure is the key of NsiNmrObjectProvider and NsiNmrObjectClient: the NPI and the module registered for it.
 */
typedef struct _NSI_NMR_MODULE_KEY
{
    NPIID NpiId;                        // NPI identifier of the module.
    NPI_MODULEID ModuleId;              // NPI module identifier.
} NSI_NMR_MODULE_KEY, *PNSI_NMR_MODULE_KEY;

static_assert(sizeof(NSI_NMR_MODULE_KEY) == 0x28, "NSI_NMR_MODULE_KEY size mismatch");

/**
 * The NSI_NMR_BINDING_KEY structure is the key of NsiNmrObjectBinding and NsiNmrObjectFilter: the NPI, the client module
 * and the provider module.
 */
typedef struct _NSI_NMR_BINDING_KEY
{
    NPIID NpiId;                        // NPI identifier of the binding.
    NPI_MODULEID ClientModuleId;        // NPI module identifier of the client.
    NPI_MODULEID ProviderModuleId;      // NPI module identifier of the provider.
} NSI_NMR_BINDING_KEY, *PNSI_NMR_BINDING_KEY;

static_assert(sizeof(NSI_NMR_BINDING_KEY) == 0x40, "NSI_NMR_BINDING_KEY size mismatch");

/**
 * The NSI_AFD_PROCESS_DIAGNOSTICS_ROD structure is the read-only dynamic block of NsiAfdObjectProcessDiagnostics: per-process
 * AFD endpoint counts in the caller's compartments.
 */
typedef struct _NSI_AFD_PROCESS_DIAGNOSTICS_ROD
{
    ULONG EndpointCount;
    ULONG CleanupEndpointCount;              // Endpoints with the cleanup flag (0x800) set by AfdCleanupCore.
} NSI_AFD_PROCESS_DIAGNOSTICS_ROD, *PNSI_AFD_PROCESS_DIAGNOSTICS_ROD;

static_assert(sizeof(NSI_AFD_PROCESS_DIAGNOSTICS_ROD) == 8, "NSI_AFD_PROCESS_DIAGNOSTICS_ROD size mismatch");

/**
 * The NSI_TDX_GLOBAL_ROD structure is the read-only dynamic block of NsiTdxObjectGlobal: tdx.sys TDI activity counters.
 */
typedef struct _NSI_TDX_GLOBAL_ROD
{
    ULONG ActiveTransportCount;             // TdxActivateTransport / TdxDeactivateTransport.
    ULONG ConnectionFileCount;              // Open TDI connection files (FsContext2 TDI_CONNECTION_FILE).
    ULONG TransportAddressFileCount;        // Open TDI transport address files (FsContext2 TDI_TRANSPORT_ADDRESS_FILE).
    ULONG ControlChannelFileCount;          // Open TDI control channel files (FsContext2 TDI_CONTROL_CHANNEL_FILE).
} NSI_TDX_GLOBAL_ROD, *PNSI_TDX_GLOBAL_ROD;

static_assert(sizeof(NSI_TDX_GLOBAL_ROD) == 0x10, "NSI_TDX_GLOBAL_ROD size mismatch");

/**
 * The NSI_WINNAT_ADDRESS union holds an IPv4 or IPv6 address in the WinNAT keys and blocks; the family is given by a
 * separate ADDRESS_FAMILY field (AF_INET uses the first four bytes).
 */
typedef union _NSI_WINNAT_ADDRESS
{
    IN_ADDR Ipv4;                       // IPv4 address.
    IN6_ADDR Ipv6;                      // IPv6 address.
} NSI_WINNAT_ADDRESS, *PNSI_WINNAT_ADDRESS;

static_assert(sizeof(NSI_WINNAT_ADDRESS) == 0x10, "NSI_WINNAT_ADDRESS size mismatch");

/**
 * The NSI_WINNAT_INSTANCE_KEY structure is the key of NsiWinNatObjectInstance (and the first field of the packet filter
 * and address pool keys): the NAT instance name (Get-NetNat Name).
 */
typedef struct _NSI_WINNAT_INSTANCE_KEY
{
    WCHAR InstanceName[261];            // Name of the WinNAT instance.
} NSI_WINNAT_INSTANCE_KEY, *PNSI_WINNAT_INSTANCE_KEY;

static_assert(sizeof(NSI_WINNAT_INSTANCE_KEY) == 0x20A, "NSI_WINNAT_INSTANCE_KEY size mismatch");

/**
 * The NSI_WINNAT_INSTANCE_RW structure is the read/write block of NsiWinNatObjectInstance (winnat!WinNatSetInstance,
 * WinNatLibSetAddressPool). Field names are from the WinNat instance ETW event (1010). On a set, zero timeouts and
 * filtering behaviors of -1 leave the current value unchanged.
 */
typedef struct _NSI_WINNAT_INSTANCE_RW
{
    ULONG UdpIdleSessionTimeout;            // Seconds.
    BOOLEAN UdpInboundRefresh;              // Non-zero to refresh UDP mappings on inbound traffic.
    UCHAR Reserved5[3];
    ULONG UdpFilteringBehavior;             // UDP filtering behavior of the instance.
    ULONG TcpTransientConnectionTimeout;    // Seconds.
    ULONG TcpEstablishedConnectionTimeout;  // Seconds.
    ULONG TcpFilteringBehavior;             // TCP filtering behavior of the instance.
    ULONG IcmpQueryTimeout;                 // Seconds.
    BOOLEAN Enabled;                        // Instance +0x362; WinNatSetInstanceState applies changes.
    UCHAR Reserved1D[3];
} NSI_WINNAT_INSTANCE_RW, *PNSI_WINNAT_INSTANCE_RW;

static_assert(sizeof(NSI_WINNAT_INSTANCE_RW) == 0x20, "NSI_WINNAT_INSTANCE_RW size mismatch");

/**
 * The NSI_WINNAT_PACKET_FILTER_KEY structure is the key of NsiWinNatObjectPacketFilter (winnat!WinNatSetPacketFilter).
 * Field names are from the WinNat packet filter ETW event (1011). Family AF_INET6 selects NAT64, which also adds
 * Ipv4Prefix/Ipv4PrefixLength to the instance.
 */
typedef struct _NSI_WINNAT_PACKET_FILTER_KEY
{
    WCHAR InstanceName[261];                // Name of the WinNAT instance.
    UCHAR Reserved20A[2];
    NSI_WINNAT_ADDRESS SourcePrefix;        // Source prefix the filter matches.
    UCHAR SourcePrefixLength;               // Length in bits of SourcePrefix.
    UCHAR Reserved21D;
    ADDRESS_FAMILY Family;                  // AF_INET or AF_INET6 (NAT64).
    NSI_WINNAT_ADDRESS DestinationPrefix;   // Destination prefix the filter matches.
    UCHAR DestinationPrefixLength;          // Length in bits of DestinationPrefix.
    UCHAR Reserved231[7];
    NET_LUID InterfaceLuid;                 // Interface the filter applies to.
    IN_ADDR Ipv4Prefix;                     // NAT64 IPv4 prefix.
    UCHAR Ipv4PrefixLength;                 // Length in bits of the IPv4 prefix.
    UCHAR Reserved245[3];
} NSI_WINNAT_PACKET_FILTER_KEY, *PNSI_WINNAT_PACKET_FILTER_KEY;

static_assert(sizeof(NSI_WINNAT_PACKET_FILTER_KEY) == 0x248, "NSI_WINNAT_PACKET_FILTER_KEY size mismatch");

/**
 * The NSI_WINNAT_ADDRESS_POOL_KEY structure is the key of NsiWinNatObjectAddressPool (winnat!WinNatSetAddressPool).
 * Field names are from the WinNat address pool ETW event (1013). An unspecified Address creates or deletes entries for
 * every address on the interface. The read-only dynamic block is one BOOLEAN that is TRUE when the address was not a
 * unicast address of the interface when the entry was created (pool entry flag bit 0).
 */
typedef struct _NSI_WINNAT_ADDRESS_POOL_KEY
{
    WCHAR InstanceName[261];            // Name of the WinNAT instance.
    UCHAR Reserved20A[6];
    NET_LUID InterfaceLuid;             // Interface that owns the address pool.
    IN_ADDR Address;                    // Address in the pool.
    USHORT StartingPort;                // First port of the pool range.
    USHORT EndingPort;                  // Last port of the pool range.
} NSI_WINNAT_ADDRESS_POOL_KEY, *PNSI_WINNAT_ADDRESS_POOL_KEY;

static_assert(sizeof(NSI_WINNAT_ADDRESS_POOL_KEY) == 0x220, "NSI_WINNAT_ADDRESS_POOL_KEY size mismatch");

/**
 * The NSI_WINNAT_BINDING_KEY structure is the key of NsiWinNatObjectBindingEntry (winnat!WinNatLibEnumerateBindings).
 * Field names are from the WinNat binding ETW events (1006-1008).
 */
typedef struct _NSI_WINNAT_BINDING_KEY
{
    SOCKADDR_INET InternalAddress;          // Binding +0x60.
    UCHAR TransportProtocol;                // Binding +0x44: IPPROTO_*.
    UCHAR Reserved[3];
} NSI_WINNAT_BINDING_KEY, *PNSI_WINNAT_BINDING_KEY;

static_assert(sizeof(NSI_WINNAT_BINDING_KEY) == 0x20, "NSI_WINNAT_BINDING_KEY size mismatch");

/**
 * The NSI_WINNAT_BINDING_ROD structure is the read-only dynamic block of NsiWinNatObjectBindingEntry.
 */
typedef struct _NSI_WINNAT_BINDING_ROD
{
    SOCKADDR_INET ExternalAddress;          // Binding +0x68: pool address and port from WinNatAllocatePort.
    BOOLEAN Configured;                     // Binding flag bit 0: static binding (NsiWinNatObjectStaticBinding).
    UCHAR Reserved[3];
} NSI_WINNAT_BINDING_ROD, *PNSI_WINNAT_BINDING_ROD;

static_assert(sizeof(NSI_WINNAT_BINDING_ROD) == 0x20, "NSI_WINNAT_BINDING_ROD size mismatch");

/**
 * The NSI_WINNAT_SESSION_KEY structure is the key of NsiWinNatObjectSessionEntry and NsiWinNatObjectSlbSession
 * (winnat!WinNatLibEnumerateSessions): the flow on the internal side. Field names are from the WinNat session ETW events (1001-1005).
 */
typedef struct _NSI_WINNAT_SESSION_KEY
{
    SOCKADDR_INET InternalSourceAddress;        // Session +0x58.
    SOCKADDR_INET InternalDestinationAddress;   // Session +0x60.
    UCHAR TransportProtocol;                    // Session +0x78: IPPROTO_*.
    UCHAR Reserved[3];
    ULONG InternalCompartmentId;                // Session +0x08 (1 when the session has no instance context).
} NSI_WINNAT_SESSION_KEY, *PNSI_WINNAT_SESSION_KEY;

static_assert(sizeof(NSI_WINNAT_SESSION_KEY) == 0x40, "NSI_WINNAT_SESSION_KEY size mismatch");

/**
 * The NSI_WINNAT_SESSION_ROD structure is the read-only dynamic block of NsiWinNatObjectSessionEntry and
 * NsiWinNatObjectSlbSession: the translated flow on the external side and the session timers.
 */
/**
 * The NSI_WINNAT_TCP_SESSION_STATE values are the WinNAT TCP session FSM states (winnat!WinNatUpdateTcpSessionState,
 * Microsoft-Windows-WinNat ETW valueMap in winnat.sys.mui for events 1001-1005 and 1048).
 */
typedef enum _NSI_WINNAT_TCP_SESSION_STATE
{
    NsiWinNatTcpSessionStateClosed = 0,                 // "Closed/NA"
    NsiWinNatTcpSessionStateInternalSynReceived = 1,    // "Internal SYN received"
    NsiWinNatTcpSessionStateExternalSynReceived = 2,    // "External SYN received"
    NsiWinNatTcpSessionStateEstablished = 3,            // "Established"
    NsiWinNatTcpSessionStateInternalFinReceived = 4,    // "Internal FIN received"
    NsiWinNatTcpSessionStateExternalFinReceived = 5,    // "External FIN received"
    NsiWinNatTcpSessionStateBothFinReceived = 6,        // "Both FIN received"
    NsiWinNatTcpSessionStateFailoverNonSyn = 7          // "TcpFailoverNonSyn"
} NSI_WINNAT_TCP_SESSION_STATE;

typedef struct _NSI_WINNAT_SESSION_ROD
{
    SOCKADDR_INET ExternalSourceAddress;        // Session +0x68.
    SOCKADDR_INET ExternalDestinationAddress;   // Session +0x70.
    ULONG TcpSessionState;                      // Session +0xF8 (NSI_WINNAT_TCP_SESSION_STATE, 0-7).
    ULONG Lifetime;                             // Seconds until the session expires (session +0x88 minus the current tick in seconds).
    LARGE_INTEGER CreationTime;                 // Session +0x118 (KeQuerySystemTimePrecise in WinNatCreateSessionEntry).
    ULONG64 AddressPoolInstanceId;              // Copied from the address pool at session creation. Zero for a non-SLB pool.
} NSI_WINNAT_SESSION_ROD, *PNSI_WINNAT_SESSION_ROD;

static_assert(sizeof(NSI_WINNAT_SESSION_ROD) == 0x50, "NSI_WINNAT_SESSION_ROD size mismatch");

/**
 * The NSI_WINNAT_STATIC_BINDING_KEY structure is the key of NsiWinNatObjectStaticBinding (winnat!WinNatSetStaticBinding).
 * Field names are from the WinNat static binding ETW event (1015). Only TCP and UDP are accepted.
 */
typedef struct _NSI_WINNAT_STATIC_BINDING_KEY
{
    SOCKADDR_INET InternalSourceAddress;    // Internal source address of the static binding.
    SOCKADDR_INET ExternalSourceAddress;    // External source address of the static binding.
    UCHAR Protocol;                         // IPPROTO_TCP or IPPROTO_UDP.
    UCHAR Reserved[3];                      // alignment padding; nothing reads or writes it
} NSI_WINNAT_STATIC_BINDING_KEY, *PNSI_WINNAT_STATIC_BINDING_KEY;

static_assert(sizeof(NSI_WINNAT_STATIC_BINDING_KEY) == 0x3C, "NSI_WINNAT_STATIC_BINDING_KEY size mismatch");

/**
 * The NSI_WINNAT_SLB_INSTANCE_KEY structure is the key of NsiWinNatObjectSlbInstance (and the first field of the SLB
 * external address and static mapping keys).
 */
typedef struct _NSI_WINNAT_SLB_INSTANCE_KEY
{
    WCHAR InstanceName[40];             // Name of the SLB instance.
} NSI_WINNAT_SLB_INSTANCE_KEY, *PNSI_WINNAT_SLB_INSTANCE_KEY;

static_assert(sizeof(NSI_WINNAT_SLB_INSTANCE_KEY) == 0x50, "NSI_WINNAT_SLB_INSTANCE_KEY size mismatch");

// rev
/**
 * The NSI_WINNAT_ROUTING_DOMAIN_TYPE enumeration selects the compartment of an SLB instance. Names are inferred.
 */
typedef enum _NSI_WINNAT_ROUTING_DOMAIN_TYPE
{
    NsiWinNatRoutingDomainCompartment1 = 1, // Compartment 1
    NsiWinNatRoutingDomainCompartment0 = 2, // Compartment 0
    NsiWinNatRoutingDomainId           = 3 // The compartment of InternalRoutingDomainId
} NSI_WINNAT_ROUTING_DOMAIN_TYPE;

/**
 * The NSI_WINNAT_SLB_INSTANCE_RW structure is the read/write block of NsiWinNatObjectSlbInstance (winnat!SlbNatCreateInstance).
 * Field names are from the WinNat SLB instance ETW events (1019, 1023). Exactly one of the internal and external prefix
 * lengths is non-zero (1-32), and one of the prefixes must be AF_INET. An UdpIdleSessionTimeout of 300 is replaced by the SLB global default.
 */
typedef struct _NSI_WINNAT_SLB_INSTANCE_RW
{
    ULONG RoutingDomainType;                // NSI_WINNAT_ROUTING_DOMAIN_TYPE
    GUID InternalRoutingDomainId;           // Routing domain of the internal side.
    ADDRESS_FAMILY InternalPrefixFamily;    // Address family of the internal prefix.
    UCHAR InternalPrefixLength;             // Length in bits of InternalPrefix.
    UCHAR Reserved17;
    NSI_WINNAT_ADDRESS InternalPrefix;      // Internal prefix of the instance.
    ULONG UdpIdleSessionTimeout;            // UDP idle session timeout in seconds.
    BOOLEAN UdpInboundRefresh;              // Non-zero to refresh UDP mappings on inbound traffic.
    UCHAR Reserved2D[3];
    ULONG UdpFilteringBehavior;             // UDP filtering behavior of the instance.
    ULONG TcpTransientConnectionTimeout;    // TCP transient connection timeout in seconds.
    ULONG TcpEstablishedConnectionTimeout;  // TCP established connection timeout in seconds.
    ULONG TcpFilteringBehavior;             // TCP filtering behavior of the instance.
    ULONG IcmpQueryTimeout;                 // ICMP query timeout in seconds.
    ADDRESS_FAMILY ExternalPrefixFamily;    // Address family of the external prefix.
    UCHAR ExternalPrefixLength;             // Length in bits of the external prefix.
    UCHAR Reserved47;
    NSI_WINNAT_ADDRESS ExternalPrefix;      // ExternalIPInterfaceAddressPrefix.
    ULONG TcapId;                           // Passed to interface mapping. Nonzero selects association through SlbNatIpsAddTCAP.
} NSI_WINNAT_SLB_INSTANCE_RW, *PNSI_WINNAT_SLB_INSTANCE_RW;

static_assert(sizeof(NSI_WINNAT_SLB_INSTANCE_RW) == 0x5C, "NSI_WINNAT_SLB_INSTANCE_RW size mismatch");

/**
 * The NSI_WINNAT_SLB_INSTANCE_ROD structure is the read-only dynamic block of NsiWinNatObjectSlbInstance
 * (winnat!SlbNatEnumerateInstances; instance +0x100).
 */
typedef struct _NSI_WINNAT_SLB_INSTANCE_ROD
{
    ULONG NextExternalAddressId;            // Starts at zero. Advanced when an external address ID is assigned.
    ULONG NextStaticMappingId;              // Starts at zero. Advanced when a static mapping ID is assigned.
    NET_LUID ExternalInterfaceLuid;          // LUID of the associated external interface. Cleared when it is removed.
    ULONG ExternalInterfaceIndex;           // Index of the external interface.
    ULONG Reserved14;
    ULONG64 InstanceSequenceNumber;         // Global counter value assigned at creation.
} NSI_WINNAT_SLB_INSTANCE_ROD, *PNSI_WINNAT_SLB_INSTANCE_ROD;

static_assert(sizeof(NSI_WINNAT_SLB_INSTANCE_ROD) == 0x20, "NSI_WINNAT_SLB_INSTANCE_ROD size mismatch");

/**
 * The NSI_WINNAT_SLB_EXTERNAL_ADDRESS_KEY structure is the key of NsiWinNatObjectSlbExternalAddress (winnat!SlbNatFindAndReturnExternalAddress).
 */
typedef struct _NSI_WINNAT_SLB_EXTERNAL_ADDRESS_KEY
{
    WCHAR InstanceName[40];                 // Name of the SLB instance.
    ULONG ExternalAddressId;                // External address entry +0x30.
} NSI_WINNAT_SLB_EXTERNAL_ADDRESS_KEY, *PNSI_WINNAT_SLB_EXTERNAL_ADDRESS_KEY;

static_assert(sizeof(NSI_WINNAT_SLB_EXTERNAL_ADDRESS_KEY) == 0x54, "NSI_WINNAT_SLB_EXTERNAL_ADDRESS_KEY size mismatch");

/**
 * The NSI_WINNAT_SLB_EXTERNAL_ADDRESS_RW structure is the read/write block of NsiWinNatObjectSlbExternalAddress. Field
 * names are from the WinNat external address ETW events (1024-1026).
 */
typedef struct _NSI_WINNAT_SLB_EXTERNAL_ADDRESS_RW
{
    ADDRESS_FAMILY Family;              // Address family of the external address.
    UCHAR Reserved2[2];
    NSI_WINNAT_ADDRESS IPAddress;       // External address.
    USHORT PortStart;                   // First port of the external port range.
    USHORT PortEnd;                     // Last port of the external port range.
} NSI_WINNAT_SLB_EXTERNAL_ADDRESS_RW, *PNSI_WINNAT_SLB_EXTERNAL_ADDRESS_RW;

static_assert(sizeof(NSI_WINNAT_SLB_EXTERNAL_ADDRESS_RW) == 0x18, "NSI_WINNAT_SLB_EXTERNAL_ADDRESS_RW size mismatch");

/**
 * The NSI_WINNAT_SLB_STATIC_MAPPING_KEY structure is the key of NsiWinNatObjectSlbStaticMapping (winnat!SlbNatEnumerateStaticMappings).
 */
typedef struct _NSI_WINNAT_SLB_STATIC_MAPPING_KEY
{
    WCHAR InstanceName[40];                 // Name of the SLB instance.
    ULONG StaticMappingId;                  // Static mapping entry +0x20.
} NSI_WINNAT_SLB_STATIC_MAPPING_KEY, *PNSI_WINNAT_SLB_STATIC_MAPPING_KEY;

static_assert(sizeof(NSI_WINNAT_SLB_STATIC_MAPPING_KEY) == 0x54, "NSI_WINNAT_SLB_STATIC_MAPPING_KEY size mismatch");

// rev
/**
 * The NSI_WINNAT_STATIC_MAPPING_TYPE enumeration selects how a static mapping matches. Names are inferred.
 */
typedef enum _NSI_WINNAT_STATIC_MAPPING_TYPE
{
    NsiWinNatStaticMappingAnyRemote    = 1, // No remote-prefix match
    NsiWinNatStaticMappingRemotePrefix = 2 // Match RemoteAddressPrefix
} NSI_WINNAT_STATIC_MAPPING_TYPE;

/**
 * The NSI_WINNAT_SLB_STATIC_MAPPING_RW structure is the read/write block of NsiWinNatObjectSlbStaticMapping (static
 * mapping entry +0x24). Field names are from the WinNat static mapping ETW events (1027-1029); ports are in network byte order.
 */
typedef struct _NSI_WINNAT_SLB_STATIC_MAPPING_RW
{
    UCHAR TransportProtocol;                // Transport protocol of the mapping (IPPROTO value).
    UCHAR Reserved1;
    ADDRESS_FAMILY Family;                  // Address family of the mapping.
    ULONG MappingType;                      // NSI_WINNAT_STATIC_MAPPING_TYPE
    NSI_WINNAT_ADDRESS ExternalAddress;     // External address of the mapping.
    NSI_WINNAT_ADDRESS InternalAddress;     // Internal address of the mapping.
    USHORT ExternalPort;                    // External port of the mapping.
    USHORT InternalPort;                    // Internal port of the mapping.
    GUID InternalRoutingDomainId;           // Routing domain of the internal side.
    UCHAR RemoteAddressPrefixLength;        // Length in bits of RemoteAddressPrefix.
    UCHAR Reserved3D[3];
    NSI_WINNAT_ADDRESS RemoteAddressPrefix; // Remote address prefix the mapping applies to.
    ULONG BindingSelector;                  // Copied to the binding. Zero matches any lookup selector; nonzero requires equality.
} NSI_WINNAT_SLB_STATIC_MAPPING_RW, *PNSI_WINNAT_SLB_STATIC_MAPPING_RW;

static_assert(sizeof(NSI_WINNAT_SLB_STATIC_MAPPING_RW) == 0x54, "NSI_WINNAT_SLB_STATIC_MAPPING_RW size mismatch");

/**
 * The NSI_WINNAT_SLB_GLOBAL_RW structure is the read/write block of NsiWinNatObjectSlbGlobal.
 *
 * SlbNatIpsCheckHairpinning sets packet-context bits 0x02 and 0x04 for a matching binding, or just 0x02 if no
 * binding matches. When the resolved binding differs from the source binding, it adds 0x08, then adds 0x10
 * in mode 0 or 0x20 in mode 1. SlbNatIpsHandleIncomingUnicastDatagram sends mode-0 packets through
 * SlbNatIpsShuntHairpinnedDatagram for translation. For mode-1 packets with 0x20, it updates the external
 * hairpin next hop through SlbNatIpsUpdateExternalHairpinNexthop before ordinary forwarding.
 */
typedef struct _NSI_WINNAT_SLB_GLOBAL_RW
{
    ULONG HairpinMode; // 0 or 1. SetAll accepts MAXULONG to leave the mode unchanged.
} NSI_WINNAT_SLB_GLOBAL_RW, *PNSI_WINNAT_SLB_GLOBAL_RW;

static_assert(sizeof(NSI_WINNAT_SLB_GLOBAL_RW) == 0x4, "NSI_WINNAT_SLB_GLOBAL_RW size mismatch");

/**
 * The key of NsiWinNatObjectIPxlatInstance (winnat!WinNatGet/SetIPxlatInstanceHandler). The handler passes this
 * NET_LUID to the IPxlat instance lookup/create/delete routines.
 */
typedef struct _NSI_WINNAT_IPXLAT_INSTANCE_KEY
{
    NET_LUID InterfaceLuid;
} NSI_WINNAT_IPXLAT_INSTANCE_KEY, *PNSI_WINNAT_IPXLAT_INSTANCE_KEY;

static_assert(sizeof(NSI_WINNAT_IPXLAT_INSTANCE_KEY) == 8, "NSI_WINNAT_IPXLAT_INSTANCE_KEY size mismatch");

/**
 * Version 1 read/write payload for NsiWinNatObjectIPxlatInstance. Fields match the Microsoft-Windows-WinNat IPxlat
 * instance events 1041-1043. When the CLAT_Preview2_RandomLocalAddress feature is disabled, SyntheticIPv6Address is
 * derived from SyntheticIPv4Address and LocalPrefix.
 */
typedef struct _NSI_WINNAT_IPXLAT_INSTANCE_RW_V1
{
    IN_ADDR SyntheticIPv4Address;             // Event 1041 SyntheticIPv4Address; used for the IPv4-to-IPv6 synthesis.
    IN_ADDR FallbackIPv4Address;              // Event 1041 FallbackIPv4Address.
    IN6_ADDR LocalPrefix;                     // Event 1041 LocalPrefix.
    UCHAR LocalPrefixLength;                  // Event 1041 LocalPrefixLength.
    UCHAR Value19;                            // Stored with the local-prefix record; the inspected code does not interpret it.
    IN6_ADDR RemotePrefix;                    // Event 1041 RemotePrefix.
    UCHAR RemotePrefixLength;                 // Event 1041 RemotePrefixLength.
    UCHAR Value2B;                            // Stored with the remote-prefix record; the inspected code does not interpret it.
} NSI_WINNAT_IPXLAT_INSTANCE_RW_V1, *PNSI_WINNAT_IPXLAT_INSTANCE_RW_V1;

static_assert(sizeof(NSI_WINNAT_IPXLAT_INSTANCE_RW_V1) == 0x2C, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V1 size mismatch");
static_assert(FIELD_OFFSET(NSI_WINNAT_IPXLAT_INSTANCE_RW_V1, LocalPrefix) == 0x08, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V1.LocalPrefix offset mismatch");
static_assert(FIELD_OFFSET(NSI_WINNAT_IPXLAT_INSTANCE_RW_V1, LocalPrefixLength) == 0x18, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V1.LocalPrefixLength offset mismatch");
static_assert(FIELD_OFFSET(NSI_WINNAT_IPXLAT_INSTANCE_RW_V1, Value19) == 0x19, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V1.Value19 offset mismatch");
static_assert(FIELD_OFFSET(NSI_WINNAT_IPXLAT_INSTANCE_RW_V1, RemotePrefix) == 0x1A, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V1.RemotePrefix offset mismatch");
static_assert(FIELD_OFFSET(NSI_WINNAT_IPXLAT_INSTANCE_RW_V1, RemotePrefixLength) == 0x2A, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V1.RemotePrefixLength offset mismatch");
static_assert(FIELD_OFFSET(NSI_WINNAT_IPXLAT_INSTANCE_RW_V1, Value2B) == 0x2B, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V1.Value2B offset mismatch");

/**
 * Version 2 read/write payload for NsiWinNatObjectIPxlatInstance. The handler uses this 0x3C-byte form when
 * CLAT_Preview2_RandomLocalAddress is enabled and the caller supplies enough space. A non-unspecified
 * SyntheticIPv6Address overrides the address derived from SyntheticIPv4Address and LocalPrefix.
 */
typedef struct _NSI_WINNAT_IPXLAT_INSTANCE_RW_V2
{
    NSI_WINNAT_IPXLAT_INSTANCE_RW_V1 V1;
    IN6_ADDR SyntheticIPv6Address;            // Explicit synthesized IPv6 address; zero requests derivation from V1.
} NSI_WINNAT_IPXLAT_INSTANCE_RW_V2, *PNSI_WINNAT_IPXLAT_INSTANCE_RW_V2;

static_assert(sizeof(NSI_WINNAT_IPXLAT_INSTANCE_RW_V2) == 0x3C, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V2 size mismatch");
static_assert(FIELD_OFFSET(NSI_WINNAT_IPXLAT_INSTANCE_RW_V2, SyntheticIPv6Address) == 0x2C, "NSI_WINNAT_IPXLAT_INSTANCE_RW_V2.SyntheticIPv6Address offset mismatch");

//
// NSI Functions
//

/**
 * Allocates separate NSI key, read-write, dynamic and static tables; entry sizes are bytes and Count is the
 * row count. Release returned allocations with NsiFreeTable. The thirteenth ULONG argument is required by the
 * x86 ABI (52 stack bytes); inspected callers pass both 0 and 1. It is not read by the inspected
 * implementations, so no flag meaning or must-be-zero rule is asserted. A zero-sized table can leave its
 * output slot untouched; initialize optional slots before calling. This routine performs NSI device I/O.
 */
NTSYSAPI
ULONG
NTAPI
NsiAllocateAndGetTable(
    _In_ NSI_STORE Store,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _Outptr_opt_result_bytebuffer_maybenull_(*Count * KeyEntrySize) PVOID* KeyTable,
    _In_ ULONG KeyEntrySize,
    _Outptr_opt_result_bytebuffer_maybenull_(*Count * ReadWriteEntrySize) PVOID* ReadWriteTable,
    _In_ ULONG ReadWriteEntrySize,
    _Outptr_opt_result_bytebuffer_maybenull_(*Count * DynamicEntrySize) PVOID* DynamicTable,
    _In_ ULONG DynamicEntrySize,
    _Outptr_opt_result_bytebuffer_maybenull_(*Count * StaticEntrySize) PVOID* StaticTable,
    _In_ ULONG StaticEntrySize,
    _Out_ PULONG Count,
    _In_ ULONG Unused
    );

/**
 * The NsiAllocateAndGetPersistentDataWithMaskTable routine enumerates the persistent store of an NSI object and returns
 * heap-allocated key, data and mask tables (one row per persisted instance). Used to read back configuration that has been
 * written with NsiSetAllPersistentParametersWithMask, e.g. Persisted interface or route settings.
 *
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object to query.
 * \param[out] KeyTable Optional; receives the allocated key table (*Count rows of KeyEntrySize bytes). Not allocated when KeyEntrySize is 0.
 * \param[in] KeyEntrySize The size of each key entry in bytes.
 * \param[out] ParameterDataTable Optional; receives the allocated parameter data table (*Count rows of ParameterDataEntrySize bytes).
 * \param[out] ParameterMaskTable Optional; receives the allocated mask table. It has the same row size as the data table.
 * \param[in] ParameterDataEntrySize The size of each data row and each mask row in bytes. Neither table is allocated when 0.
 * \param[out] Count Receives the number of rows returned.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 * \remarks Free the tables with NsiFreePersistentDataWithMaskTable. The routine sizes the tables with a count query and retries
 * up to three times while the store keeps growing (ERROR_MORE_DATA). 
 */
NTSYSAPI
ULONG
NTAPI
NsiAllocateAndGetPersistentDataWithMaskTable(
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _Outptr_opt_result_bytebuffer_maybenull_(*Count * KeyEntrySize) PVOID* KeyTable,
    _In_ ULONG KeyEntrySize,
    _Outptr_opt_result_bytebuffer_maybenull_(*Count * ParameterDataEntrySize) PVOID* ParameterDataTable,
    _Outptr_opt_result_bytebuffer_maybenull_(*Count * ParameterDataEntrySize) PVOID* ParameterMaskTable,
    _In_ ULONG ParameterDataEntrySize,
    _Out_ PULONG Count
    );

/**
 * The NsiDeregisterChangeNotification routine unregisters an NSI change notification callback.
 *
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] NotificationHandle Optional handle to the notification registration to deregister.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiDeregisterChangeNotification(
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_opt_ HANDLE NotificationHandle
    );

/**
 * The NsiCancelChangeNotification routine cancels a pending NSI change notification request.
 *
 * \param[in] NotificationHandle Optional handle to the change notification to cancel.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiCancelChangeNotification(
    _In_opt_ HANDLE NotificationHandle
    );

/**
 * The NsiDeregisterChangeNotificationEx routine unregisters an extended NSI change notification callback.
 *
 * \param[in,out] Request A pointer to the extended deregistration request structure.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiDeregisterChangeNotificationEx(
    _Inout_ PNSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST Request
    );

/**
 * The NsiEnumerateObjectsAllParameters routine enumerates all objects and parameters for an NSI module object.
 *
 * \param[in] Store The NSI store to query (active or persistent).
 * \param[in] Action NsiGetFirst to enumerate from the beginning (what NsiAllocateAndGetTable and IP Helper pass) or NsiGetNext to
 *        continue after the key in KeyTable[0]. netio.sys rejects any other value with STATUS_INVALID_PARAMETER.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object to enumerate.
 * \param[in,out] KeyTable Optional buffer receiving the array of key entries.
 * \param[in] KeyEntrySize The size of each key entry in bytes.
 * \param[in,out] ReadWriteTable Optional buffer receiving read-write entries.
 * \param[in] ReadWriteEntrySize The size of each read-write entry in bytes.
 * \param[in,out] DynamicTable Optional buffer receiving dynamic read-only entries.
 * \param[in] DynamicEntrySize The size of each dynamic read-only entry in bytes.
 * \param[in,out] StaticTable Optional buffer receiving static read-only entries.
 * \param[in] StaticEntrySize The size of each static read-only entry in bytes.
 * \param[in,out] Count A pointer specifying capacity and receiving the number of entries returned.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiEnumerateObjectsAllParameters(
    _In_ NSI_STORE Store,
    _In_ NSI_GET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _Inout_updates_bytes_opt_(*Count * KeyEntrySize) PVOID KeyTable,
    _In_ ULONG KeyEntrySize,
    _Inout_updates_bytes_opt_(*Count * ReadWriteEntrySize) PVOID ReadWriteTable,
    _In_ ULONG ReadWriteEntrySize,
    _Inout_updates_bytes_opt_(*Count * DynamicEntrySize) PVOID DynamicTable,
    _In_ ULONG DynamicEntrySize,
    _Inout_updates_bytes_opt_(*Count * StaticEntrySize) PVOID StaticTable,
    _In_ ULONG StaticEntrySize,
    _Inout_ PULONG Count
    );

/**
 * The NsiEnumerateObjectsAllParametersEx routine enumerates all objects and parameters using an extended request structure.
 *
 * \param[in,out] Request A pointer to the extended enumeration request structure.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiEnumerateObjectsAllParametersEx(
    _Inout_ PNSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX Request
    );

/**
 * The NsiEnumerateObjectsAllPersistentParametersWithMask routine enumerates the persistent store of an NSI object into
 * caller-supplied key, data and mask tables (IOCTL 0x120047). Pass NULL tables to obtain the row count only.
 *
 * \param[in] Action Must be NsiGetFirst (the value NsiAllocateAndGetPersistentDataWithMaskTable passes). nsiproxy.sys forwards it
 *        to the same netio.sys check that validates NSI_ENUMERATE_OBJECTS_ALL_PARAMETERS_EX.Action for persistent enumeration,
 *        which fails anything else with STATUS_NOT_IMPLEMENTED.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object to enumerate.
 * \param[out] KeyTable Optional buffer receiving *Count key entries.
 * \param[in] KeyEntrySize The size of each key entry in bytes.
 * \param[out] ParameterDataTable Optional buffer receiving *Count parameter data rows.
 * \param[out] ParameterMaskTable Optional buffer receiving *Count parameter mask rows.
 * \param[in] ParameterDataEntrySize The size of each data row and each mask row in bytes.
 * \param[in,out] Count On input, the capacity of the tables in rows; on output, the number of rows (also on ERROR_MORE_DATA).
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiEnumerateObjectsAllPersistentParametersWithMask(
    _In_ NSI_GET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _Out_writes_bytes_opt_(*Count * KeyEntrySize) PVOID KeyTable,
    _In_ ULONG KeyEntrySize,
    _Out_writes_bytes_opt_(*Count * ParameterDataEntrySize) PVOID ParameterDataTable,
    _Out_writes_bytes_opt_(*Count * ParameterDataEntrySize) PVOID ParameterMaskTable,
    _In_ ULONG ParameterDataEntrySize,
    _Inout_ PULONG Count
    );

/**
 * The NsiGetParameter routine reads one field of one NSI object instance, e.g. The interface index for an interface LUID
 * (ConvertInterfaceLuidToIndex) or the alias of an interface (ConvertInterfaceLuidToAlias).
 *
 * \param[in] Store The NSI store to query.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[in] ParameterType The row that contains the field (read-write, read-only dynamic or read-only static).
 * \param[out] ParameterBuffer Optional buffer receiving the field value.
 * \param[in] ParameterBufferSize The size of ParameterBuffer in bytes (the number of bytes copied from the row).
 * \param[in] ParameterOffset The byte offset of the field within the ParameterType row (e.g. FIELD_OFFSET of the row struct).
 * \return A Win32 error code. ERROR_SUCCESS on success.
 * \remarks For example, ParameterType 2, ParameterOffset 536 for the
 * interface GUID in the NDIS interface static row.
 */
NTSYSAPI
ULONG
NTAPI
NsiGetParameter(
    _In_ NSI_STORE Store,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_opt_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _In_ NSI_PARAMETER_TYPE ParameterType,
    _Out_writes_bytes_opt_(ParameterBufferSize) PVOID ParameterBuffer,
    _In_ ULONG ParameterBufferSize,
    _In_ ULONG ParameterOffset
    );

/**
 * The NsiGetParameterEx routine retrieves a single parameter using an extended request structure.
 *
 * \param[in,out] Request A pointer to the extended parameter retrieval request structure.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiGetParameterEx(
    _Inout_ PNSI_GET_PARAMETER_EX_REQUEST Request
    );

/**
 * The NsiGetAllParameters routine retrieves all parameters for a single NSI object instance.
 *
 * \param[in] Store The NSI store to query.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[out] ReadWriteBuffer Optional buffer receiving read-write parameters.
 * \param[in] ReadWriteBufferSize The size of the read-write buffer in bytes.
 * \param[out] DynamicBuffer Optional buffer receiving dynamic read-only parameters.
 * \param[in] DynamicBufferSize The size of the dynamic read-only buffer in bytes.
 * \param[out] StaticBuffer Optional buffer receiving static read-only parameters.
 * \param[in] StaticBufferSize The size of the static read-only buffer in bytes.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiGetAllParameters(
    _In_ NSI_STORE Store,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _Out_writes_bytes_opt_(ReadWriteBufferSize) PVOID ReadWriteBuffer,
    _In_ ULONG ReadWriteBufferSize,
    _Out_writes_bytes_opt_(DynamicBufferSize) PVOID DynamicBuffer,
    _In_ ULONG DynamicBufferSize,
    _Out_writes_bytes_opt_(StaticBufferSize) PVOID StaticBuffer,
    _In_ ULONG StaticBufferSize
    );

/**
 * The NsiGetAllParametersEx routine retrieves all parameters using an extended request structure.
 *
 * \param[in,out] Request A pointer to the extended request structure.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiGetAllParametersEx(
    _Inout_ PNSI_GET_ALL_PARAMETERS_EX_REQUEST Request
    );

/**
 * The NsiSetParameter routine writes one field of one NSI object instance, e.g. The administrative status of
 * an interface (SetIfEntry) or the extended TCP statistics collection switches of a connection (SetPerTcpConnectionEStats).
 *
 * \param[in] Store The NSI store to update.
 * \param[in] Action The set action (NSI_SET_ACTION): NsiSetDefault to update an existing instance,
 * NsiSetCreateOnly, NsiSetCreateOrSet, NsiSetDelete, NsiSetReset (flush), NsiSetClear, or the
 * reference-counted NsiSetCreateOrSetWithReference/NsiSetDeleteWithReference (used by EnableRouter/UnenableRouter).
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[in] ParameterType The row that contains the field (normally NsiParameterTypeReadWrite).
 * \param[in] ParameterBuffer Optional buffer containing the new field value.
 * \param[in] ParameterBufferSize The size of ParameterBuffer in bytes.
 * \param[in] ParameterOffset The byte offset of the field within the ParameterType row.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiSetParameter(
    _In_ NSI_STORE Store,
    _In_ NSI_SET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_opt_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _In_ NSI_PARAMETER_TYPE ParameterType,
    _In_reads_bytes_opt_(ParameterBufferSize) PVOID ParameterBuffer,
    _In_ ULONG ParameterBufferSize,
    _In_ ULONG ParameterOffset
    );

/**
 * The NsiSetParameterEx routine sets a single parameter using an extended request structure.
 *
 * \param[in,out] Request A pointer to the extended parameter set request structure.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiSetParameterEx(
    _Inout_ PNSI_SET_PARAMETER_EX_REQUEST Request
    );

/**
 * The NsiSetAllParameters routine creates, updates, deletes or flushes an NSI object instance by writing its whole read-write
 * row. This is how iphlpapi implements CreateIpForwardEntry2/DeleteIpForwardEntry2, CreateIpNetEntry/DeleteIpNetEntry,
 * AddIPAddress/DeleteIPAddress, SetIpInterfaceEntry, FlushIpNetTable and SetTcpEntry (closing a TCP connection).
 *
 * \param[in] Store The NSI store to update (NsiPersistent, NsiActive or NsiBoth).
 * \param[in] Action The set action (NSI_SET_ACTION): NsiSetDefault to update an existing instance, NsiSetCreateOnly,
 *        NsiSetCreateOrSet, NsiSetDelete, NsiSetReset (flush), NsiSetClear, or the reference-counted
 *        NsiSetCreateOrSetWithReference/NsiSetDeleteWithReference (used by EnableRouter/UnenableRouter).
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key Optional pointer to the key identifying the object instance (e.g. The interface LUID, or LUID + address).
 * \param[in] KeySize The size of the key in bytes.
 * \param[in] ReadWriteBuffer Optional read-write row to write. Usually NULL for NsiSetDelete and NsiSetReset.
 * \param[in] ReadWriteBufferSize The size of ReadWriteBuffer in bytes.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiSetAllParameters(
    _In_ NSI_STORE Store,
    _In_ NSI_SET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_opt_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _In_reads_bytes_opt_(ReadWriteBufferSize) PVOID ReadWriteBuffer,
    _In_ ULONG ReadWriteBufferSize
    );

/**
 * The NsiSetAllParametersEx routine sets all parameters using an extended request structure.
 *
 * \param[in,out] Request A pointer to the extended request structure.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiSetAllParametersEx(
    _Inout_ PNSI_SET_ALL_PARAMETERS_EX_REQUEST Request
    );

/**
 * The NsiRegisterChangeNotification routine registers a callback to receive NSI change notifications.
 *
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object to observe.
 * \param[in] ChangeCallback Must be NULL in user mode: nsi.dll fails the request with ERROR_INVALID_PARAMETER when a callback is
 *        supplied (callbacks are only honoured for kernel-mode NSI clients). User-mode callers should use
 *        NsiRpcRegisterChangeNotification or NsiRequestChangeNotification instead.
 * \param[in] NotifyCurrent TRUE to notify immediately of current state; FALSE otherwise.
 * \param[in] CallerContext Optional context value passed to the callback function.
 * \param[out] NotificationHandle Receives a handle to the change notification registration.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiRegisterChangeNotification(
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_opt_ PNSI_CHANGE_CALLBACK ChangeCallback,
    _In_ BOOLEAN NotifyCurrent,
    _In_opt_ PVOID CallerContext,
    _Outptr_result_maybenull_ PHANDLE NotificationHandle
    );

/**
 * The NsiRegisterChangeNotificationEx routine registers an extended change notification (IOCTL 0x12001F, 0x48-byte request).
 *
 * \param[in,out] Request A pointer to the extended registration request structure. ChangeCallback must be NULL in user mode (ERROR_INVALID_PARAMETER otherwise).
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiRegisterChangeNotificationEx(
    _Inout_ PNSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST Request
    );

/**
 * The NsiRequestChangeNotification routine requests asynchronous change notifications for an NSI object.
 *
 * \param[in] ModuleHandle The NSI module handle, or 0 to identify the module by ModuleId (IP Helper always passes 0).
 *        This is not a flags value: nsiproxy.sys copies it into the module identity of the kernel registration, and netio.sys
 *        resolves a non-zero value through its module handle table (the value NsiGetModuleHandle returns in kernel mode).
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The object index to monitor.
 * \param[in] Overlapped Optional pointer to an OVERLAPPED structure for asynchronous completion.
 * \param[out] NotificationHandle Receives a notification handle.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiRequestChangeNotification(
    _In_ ULONG ModuleHandle,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_opt_ LPOVERLAPPED Overlapped,
    _Out_ PHANDLE NotificationHandle
    );

/**
 * The NsiRequestChangeNotificationEx routine requests an asynchronous change notification for an NSI object
 * (IOCTL 0x12003F). The request completes through Request->Overlapped when the object changes, which lets user-mode
 * callers wait for changes without a callback.
 *
 * \param[in,out] Request A pointer to the notification request (0x28 bytes). When Request->Overlapped is not NULL and
 *        Request->NotificationHandle is not NULL, the NSI device handle used for the request is stored in
 *        *Request->NotificationHandle so it can be passed to NsiCancelChangeNotification or GetOverlappedResult.
 * \return A Win32 error code (ERROR_IO_PENDING for an overlapped request that has not completed yet).
 */
NTSYSAPI
ULONG
NTAPI
NsiRequestChangeNotificationEx(
    _Inout_ PNSI_REQUEST_CHANGE_NOTIFICATION_EX_REQUEST Request
    );

/**
 * The NsiGetAllPersistentParametersWithMask routine reads the persisted (registry-backed) configuration of
 * one NSI object instance together with a mask that marks which fields have actually been persisted, e.g. The
 * persisted settings of an IP interface.
 *
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[out] ParameterData Optional buffer receiving the persisted row.
 * \param[out] ParameterMask Optional buffer receiving the field mask (same size as ParameterData; 0xFF bytes mark persisted fields).
 * \param[in] ParameterDataSize The size of ParameterData and of ParameterMask in bytes.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiGetAllPersistentParametersWithMask(
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _Out_writes_bytes_opt_(ParameterDataSize) PVOID ParameterData,
    _Out_writes_bytes_opt_(ParameterDataSize) PVOID ParameterMask,
    _In_ ULONG ParameterDataSize
    );

/**
 * The NsiSetAllPersistentParametersWithMask routine writes the persisted (registry-backed) configuration of one NSI object
 * instance, merging only the fields selected by the mask, e.g. SetIpInterfaceEntry persisting changed interface settings.
 *
 * \param[in] Action The set action (NSI_SET_ACTION): NsiSetDefault to update an existing instance, NsiSetCreateOnly,
 *        NsiSetCreateOrSet, NsiSetDelete, NsiSetReset (flush), NsiSetClear, or the reference-counted
 *        NsiSetCreateOrSetWithReference/NsiSetDeleteWithReference (used by EnableRouter/UnenableRouter).
 *        netio.sys validates the value (NsiSetReset and NsiSetClear are handled specially); iphlpapi passes NsiSetCreateOrSet.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[in] ParameterData Optional buffer containing the row to persist.
 * \param[in] ParameterMask Optional field mask (same size as ParameterData; 0xFF bytes select the fields to persist).
 * \param[in] ParameterDataSize The size of ParameterData and of ParameterMask in bytes.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiSetAllPersistentParametersWithMask(
    _In_ NSI_SET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _In_reads_bytes_opt_(ParameterDataSize) PVOID ParameterData,
    _In_reads_bytes_opt_(ParameterDataSize) PVOID ParameterMask,
    _In_ ULONG ParameterDataSize
    );

/**
 * The NsiGetObjectSecurity routine queries an NSI information object's security descriptor through IOCTL 0x120037.
 *
 * \param[in,out] Request The input/output security request.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiGetObjectSecurity(
    _Inout_ PNSI_OBJECT_SECURITY_REQUEST Request
    );

/**
 * The NsiSetObjectSecurity routine changes an NSI information object's security descriptor through IOCTL 0x12003B.
 *
 * \param[in,out] Request The input/output security request.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
NTAPI
NsiSetObjectSecurity(
    _Inout_ PNSI_OBJECT_SECURITY_REQUEST Request
    );

/**
 * The NsiConnectToServer routine creates and configures a local ncalrpc binding for NSI RPC calls. A
 * non-NULL Reserved argument returns NULL before binding creation without setting a new last error.
 * Binding-creation failures do set last error. Release successful bindings with NsiDisconnectFromServer.
 * Binding creation alone does not query an NSI table.
 *
 * \param[in] Reserved Must be NULL.
 * \return An RPC binding handle, or NULL on failure.
 */
NTSYSAPI
RPC_BINDING_HANDLE
WINAPI
NsiConnectToServer(
    _Reserved_ PVOID Reserved
    );

/**
 * The NsiDisconnectFromServer routine releases the RPC binding value through RpcBindingFree using a
 * temporary local slot. The caller variable is not cleared; discard its value after successful cleanup. This
 * releases a binding, not the remote server.
 *
 * \param[in] RpcHandle Optional RPC binding handle to release.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiDisconnectFromServer(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle
    );

/**
 * The NsiFreePersistentDataWithMaskTable routine frees the key, data and mask allocations from the
 * persistent-table allocator using the NSI heap. Each pointer is optional. Pass allocation values, not
 * output-slot addresses. Caller variables are not cleared, and there is no status result.
 *
 * \param[in] KeyTable Optional key-table allocation to free.
 * \param[in] ParameterDataTable Optional parameter-data allocation to free.
 * \param[in] ParameterMaskTable Optional parameter-mask allocation to free.
 */
NTSYSAPI
VOID
NTAPI
NsiFreePersistentDataWithMaskTable(
    _Frees_ptr_opt_ PVOID KeyTable,
    _Frees_ptr_opt_ PVOID ParameterDataTable,
    _Frees_ptr_opt_ PVOID ParameterMaskTable
    );

/**
 * The NsiFreeTable routine frees up to four independent NSI table allocations using the NSI heap. NULL
 * entries are skipped. Pass allocation values returned by NsiAllocateAndGetTable, not output-slot addresses.
 * Caller variables are not cleared, and there is no status result. Repeated allocation values would cause repeated frees.
 *
 * \param[in] KeyTable Optional key-table allocation to free.
 * \param[in] ReadWriteTable Optional read/write table allocation to free.
 * \param[in] DynamicTable Optional read-only dynamic table allocation to free.
 * \param[in] StaticTable Optional read-only static table allocation to free.
 */
NTSYSAPI
VOID
NTAPI
NsiFreeTable(
    _Frees_ptr_opt_ PVOID KeyTable,
    _Frees_ptr_opt_ PVOID ReadWriteTable,
    _Frees_ptr_opt_ PVOID DynamicTable,
    _Frees_ptr_opt_ PVOID StaticTable
    );

/**
 * The NsiRpcDeregisterChangeNotification routine unregisters an NSI change notification that was registered over RPC.
 *
 * \param[in] RpcHandle The RPC binding handle used for the registration (required; NULL fails with ERROR_INVALID_PARAMETER).
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] NotificationHandle The handle returned by NsiRpcRegisterChangeNotification.
 * \return A Win32 error code. ERROR_SUCCESS on success; ERROR_INVALID_PARAMETER if the handle is unknown.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcDeregisterChangeNotification(
    _In_ RPC_BINDING_HANDLE RpcHandle,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_opt_ HANDLE NotificationHandle
    );

/**
 * The NsiRpcDeregisterChangeNotificationEx routine unregisters a change notification that was registered over RPC.
 *
 * \param[in] RpcHandle The RPC binding handle used for the registration (required; NULL fails with ERROR_INVALID_PARAMETER).
 * \param[in,out] Request The deregistration request; NotificationHandle is the handle returned at registration.
 * \return A Win32 error code. ERROR_SUCCESS on success; ERROR_INVALID_PARAMETER if the handle is unknown.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcDeregisterChangeNotificationEx(
    _In_ RPC_BINDING_HANDLE RpcHandle,
    _Inout_ PNSI_DEREGISTER_CHANGE_NOTIFICATION_EX_REQUEST Request
    );

/**
 * The NsiRpcEnumerateObjectsAllParameters routine enumerates all instances of an NSI object, locally or through the NSI RPC
 * server. Same parameters and results as NsiEnumerateObjectsAllParameters.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally
 *        through the matching nsi.dll routine (no RPC).
 * \param[in] Store The NSI store to query. NsiBoth is rejected over RPC (ERROR_INVALID_PARAMETER).
 * \param[in] Action NsiGetFirst to enumerate from the beginning (what NsiAllocateAndGetTable and IP Helper pass) or NsiGetNext to
 *        continue after the key in KeyTable[0]. netio.sys rejects any other value with STATUS_INVALID_PARAMETER.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object to enumerate.
 * \param[in,out] KeyTable Optional buffer receiving key entries.
 * \param[in] KeyEntrySize The size of each key entry in bytes.
 * \param[in,out] ReadWriteTable Optional buffer receiving read-write entries.
 * \param[in] ReadWriteEntrySize The size of each read-write entry in bytes.
 * \param[in,out] DynamicTable Optional buffer receiving dynamic read-only entries.
 * \param[in] DynamicEntrySize The size of each dynamic read-only entry in bytes.
 * \param[in,out] StaticTable Optional buffer receiving static read-only entries.
 * \param[in] StaticEntrySize The size of each static read-only entry in bytes.
 * \param[in,out] Count A pointer specifying capacity and receiving the number of entries returned.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcEnumerateObjectsAllParameters(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _In_ NSI_STORE Store,
    _In_ NSI_GET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _Inout_updates_bytes_opt_(*Count * KeyEntrySize) PVOID KeyTable,
    _In_ ULONG KeyEntrySize,
    _Inout_updates_bytes_opt_(*Count * ReadWriteEntrySize) PVOID ReadWriteTable,
    _In_ ULONG ReadWriteEntrySize,
    _Inout_updates_bytes_opt_(*Count * DynamicEntrySize) PVOID DynamicTable,
    _In_ ULONG DynamicEntrySize,
    _Inout_updates_bytes_opt_(*Count * StaticEntrySize) PVOID StaticTable,
    _In_ ULONG StaticEntrySize,
    _Inout_ PULONG Count
    );

/**
 * The NsiRpcGetAllParameters routine retrieves all parameters of one NSI object instance, locally or through the NSI RPC
 * server. Same parameters and results as NsiGetAllParameters.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in] Store The NSI store to query. NsiBoth is rejected over RPC (ERROR_INVALID_PARAMETER).
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[out] ReadWriteBuffer Optional buffer receiving read-write parameters.
 * \param[in] ReadWriteBufferSize The size of the read-write buffer in bytes.
 * \param[out] DynamicBuffer Optional buffer receiving dynamic read-only parameters.
 * \param[in] DynamicBufferSize The size of the dynamic read-only buffer in bytes.
 * \param[out] StaticBuffer Optional buffer receiving static read-only parameters.
 * \param[in] StaticBufferSize The size of the static read-only buffer in bytes.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcGetAllParameters(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _In_ NSI_STORE Store,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _Out_writes_bytes_opt_(ReadWriteBufferSize) PVOID ReadWriteBuffer,
    _In_ ULONG ReadWriteBufferSize,
    _Out_writes_bytes_opt_(DynamicBufferSize) PVOID DynamicBuffer,
    _In_ ULONG DynamicBufferSize,
    _Out_writes_bytes_opt_(StaticBufferSize) PVOID StaticBuffer,
    _In_ ULONG StaticBufferSize
    );

/**
 * The NsiRpcGetAllParametersEx routine is the request-structure form of NsiRpcGetAllParameters.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in,out] Request A pointer to the request (passed to NsiGetAllParametersEx when RpcHandle is NULL).
 * \return A Win32 error code. ERROR_SUCCESS on success.
 * \remarks Over RPC the request must have MustBeZero == 0 (else ERROR_CALL_NOT_IMPLEMENTED) and a ModuleHandle or
 * ModuleId (else ERROR_INVALID_PARAMETER).
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcGetAllParametersEx(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _Inout_ PNSI_GET_ALL_PARAMETERS_EX_REQUEST Request
    );

/**
 * The NsiRpcGetParameter routine reads one field of one NSI object instance, locally or through the NSI RPC server.
 * Same parameters and results as NsiGetParameter.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in] Store The NSI store to query. NsiBoth is rejected over RPC (ERROR_INVALID_PARAMETER).
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[in] ParameterType The row that contains the field.
 * \param[out] ParameterBuffer Optional buffer receiving the field value.
 * \param[in] ParameterBufferSize The size of ParameterBuffer in bytes.
 * \param[in] ParameterOffset The byte offset of the field within the ParameterType row.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcGetParameter(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _In_ NSI_STORE Store,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_opt_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _In_ NSI_PARAMETER_TYPE ParameterType,
    _Out_writes_bytes_opt_(ParameterBufferSize) PVOID ParameterBuffer,
    _In_ ULONG ParameterBufferSize,
    _In_ ULONG ParameterOffset
    );

/**
 * The NsiRpcGetParameterEx routine is the request-structure form of NsiRpcGetParameter.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in,out] Request A pointer to the request (passed to NsiGetParameterEx when RpcHandle is NULL).
 * \return A Win32 error code. ERROR_SUCCESS on success.
 * \remarks Over RPC the request must have MustBeZero == 0 (else ERROR_CALL_NOT_IMPLEMENTED) and a ModuleHandle or
 * ModuleId (else ERROR_INVALID_PARAMETER).
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcGetParameterEx(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _Inout_ PNSI_GET_PARAMETER_EX_REQUEST Request
    );

/**
 * The NsiRpcRegisterChangeNotification routine registers a user-mode callback for NSI change notifications. Unlike
 * NsiRegisterChangeNotification it accepts a callback, because the notification is delivered by the NSI RPC server and
 * dispatched in the caller's process by winnsi.dll (used by System Informer for ICMP echo/ping notifications).
 *
 * \param[in] RpcHandle An RPC binding handle from NsiConnectToServer (required; NULL fails with ERROR_INVALID_PARAMETER).
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object to observe (for ICMP, NsiIpObjectEchoRequest).
 * \param[in] ChangeCallback Optional pointer to the callback routine.
 * \param[in] NotifyCurrent TRUE to notify immediately of current state; FALSE otherwise.
 * \param[in] CallerContext Optional context value passed to the callback routine.
 * \param[out] NotificationHandle Optional pointer receiving a notification handle for NsiRpcDeregisterChangeNotification.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcRegisterChangeNotification(
    _In_ RPC_BINDING_HANDLE RpcHandle,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_opt_ PNSI_CHANGE_CALLBACK ChangeCallback,
    _In_ BOOLEAN NotifyCurrent,
    _In_opt_ PVOID CallerContext,
    _Out_opt_ PHANDLE NotificationHandle
    );

/**
 * The NsiRpcRegisterChangeNotificationEx routine is the request-structure form of NsiRpcRegisterChangeNotification.
 *
 * \param[in] RpcHandle An RPC binding handle from NsiConnectToServer (required; NULL fails with ERROR_INVALID_PARAMETER).
 * \param[in,out] Request The registration request. When both ScopeOrCompartment fields are 0, winnsi.dll fills them in by querying the NDIS module (object 8) before registering.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcRegisterChangeNotificationEx(
    _In_ RPC_BINDING_HANDLE RpcHandle,
    _Inout_ PNSI_REGISTER_CHANGE_NOTIFICATION_EX_REQUEST Request
    );

/**
 * The NsiRpcSetAllParameters routine creates, updates, deletes or flushes an NSI object instance, locally or through the NSI
 * RPC server. Same parameters and results as NsiSetAllParameters.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in] Store The NSI store to update. NsiCurrent is rejected over RPC (ERROR_INVALID_PARAMETER).
 * \param[in] Action The set action (NSI_SET_ACTION); see NsiSetAllParameters.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key Optional pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[in] ReadWriteBuffer Optional read-write row to write.
 * \param[in] ReadWriteBufferSize The size of ReadWriteBuffer in bytes.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcSetAllParameters(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _In_ NSI_STORE Store,
    _In_ NSI_SET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_opt_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _In_reads_bytes_opt_(ReadWriteBufferSize) PVOID ReadWriteBuffer,
    _In_ ULONG ReadWriteBufferSize
    );

/**
 * The NsiRpcSetAllParametersEx routine is the request-structure form of NsiRpcSetAllParameters.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in,out] Request A pointer to the request (passed to NsiSetAllParametersEx when RpcHandle is NULL). Store NsiCurrent is rejected over RPC.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 * \remarks Over RPC the request must have MustBeZero == 0 (else ERROR_CALL_NOT_IMPLEMENTED) and a ModuleHandle or
 * ModuleId (else ERROR_INVALID_PARAMETER).
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcSetAllParametersEx(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _Inout_ PNSI_SET_ALL_PARAMETERS_EX_REQUEST Request
    );

/**
 * The NsiRpcSetParameter routine writes one field of one NSI object instance, locally or through the NSI RPC server.
 * Same parameters and results as NsiSetParameter.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in] Store The NSI store to update. NsiCurrent is rejected over RPC (ERROR_INVALID_PARAMETER).
 * \param[in] Action The set action (NSI_SET_ACTION); see NsiSetParameter.
 * \param[in] ModuleId A pointer to the NPI module identifier.
 * \param[in] ObjectId The identifier of the NSI object.
 * \param[in] Key A pointer to the key identifying the object instance.
 * \param[in] KeySize The size of the key in bytes.
 * \param[in] ParameterType The row that contains the field.
 * \param[in] ParameterBuffer Optional buffer containing the new field value.
 * \param[in] ParameterBufferSize The size of ParameterBuffer in bytes.
 * \param[in] ParameterOffset The byte offset of the field within the ParameterType row.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcSetParameter(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _In_ NSI_STORE Store,
    _In_ NSI_SET_ACTION Action,
    _In_ PNPI_MODULEID ModuleId,
    _In_ NSI_OBJECT_ID ObjectId,
    _In_reads_bytes_opt_(KeySize) PVOID Key,
    _In_ ULONG KeySize,
    _In_ NSI_PARAMETER_TYPE ParameterType,
    _In_reads_bytes_opt_(ParameterBufferSize) PVOID ParameterBuffer,
    _In_ ULONG ParameterBufferSize,
    _In_ ULONG ParameterOffset
    );

/**
 * The NsiRpcSetParameterEx routine is the request-structure form of NsiRpcSetParameter.
 *
 * \param[in] RpcHandle Optional RPC binding handle from NsiConnectToServer. NULL performs the request locally through the matching nsi.dll routine (no RPC).
 * \param[in,out] Request A pointer to the request (passed to NsiSetParameterEx when RpcHandle is NULL). Store NsiCurrent is rejected over RPC.
 * \return A Win32 error code. ERROR_SUCCESS on success.
 * \remarks Over RPC the request must have MustBeZero == 0 (else ERROR_CALL_NOT_IMPLEMENTED) and a ModuleHandle or
 * ModuleId (else ERROR_INVALID_PARAMETER).
 */
NTSYSAPI
ULONG
WINAPI
NsiRpcSetParameterEx(
    _In_opt_ RPC_BINDING_HANDLE RpcHandle,
    _Inout_ PNSI_SET_PARAMETER_EX_REQUEST Request
    );

#endif

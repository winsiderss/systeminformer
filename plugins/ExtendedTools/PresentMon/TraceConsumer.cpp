// Copyright (C) 2017-2021 Intel Corporation
// SPDX-License-Identifier: MIT

#include "..\exttools.h"
#include <utility>

#include <tdh.h>

#include <string>
#include <unordered_map>
#include <vector>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <tuple>
#include <set>

#include <numeric>
#include <algorithm>
#include <thread>
#include <initializer_list>

#include "TraceConsumer.hpp"
#include "ETW/Microsoft_Windows_EventMetadata.h"

namespace {

ULONG GetPropertyDataOffset(TRACE_EVENT_INFO const& tei, EVENT_RECORD const& eventRecord, ULONG index);

ULONG GetEventPointerSize(EVENT_RECORD const& eventRecord)
{
    return (eventRecord.EventHeader.Flags & EVENT_HEADER_FLAG_64_BIT_HEADER) ? 8 : 4;
}

// If ((epi.Flags & PropertyParamLength) != 0), the epi.lengthPropertyIndex
// field contains the index of the property that contains the number of
// CHAR/WCHARs in the string.
//
// Else if ((epi.Flags & PropertyLength) != 0 || epi.length != 0), the
// epi.length field contains number of CHAR/WCHARs in the string.
//
// Else the string is terminated by (CHAR/WCHAR)0.
//
// Note that some event providers do not correctly null-terminate the last
// string field in the event. While this is technically invalid, event decoders
// may silently tolerate such behavior instead of rejecting the event as
// invalid.

template<typename T>
uint32_t GetStringPropertySize(TRACE_EVENT_INFO const& tei, EVENT_RECORD const& eventRecord, ULONG index, ULONG offset, ULONG* propStatus)
{
    uint32_t remaining;
    uint32_t size;
    T character;

    auto const& epi = tei.EventPropertyInfoArray[index];

    if (std::cmp_not_equal((epi.Flags & PropertyParamLength), 0)) {
        assert(false); // TODO: just not implemented yet
        return 0;
    }

    if (std::cmp_not_equal(epi.length, 0)) {
        return epi.length * sizeof(T);
    }

    if (std::cmp_equal(offset, UINT32_MAX)) {
        offset = GetPropertyDataOffset(tei, eventRecord, index);
        assert(std::cmp_less_equal(offset, eventRecord.UserDataLength));
    }

    if (offset > eventRecord.UserDataLength)
        return 0;

    remaining = eventRecord.UserDataLength - offset;
    for (size = 0; size + sizeof(T) <= remaining; size += sizeof(T)) {
        RtlCopyMemory(&character, (const uint8_t*)eventRecord.UserData + offset + size, sizeof(character));
        if (character == 0) {
            *propStatus |= PROP_STATUS_NULL_TERMINATED;
            return size + sizeof(T);
        }
    }

    return size;
}

void GetPropertySize(
    TRACE_EVENT_INFO const& tei,
    EVENT_RECORD const& eventRecord,
    ULONG index,
    ULONG offset,
    ULONG* outSize,
    ULONG* outCount,
    ULONG* propStatus)
{
    // We don't handle all flags yet, these are the ones we do:
    auto const& epi = tei.EventPropertyInfoArray[index];
    assert(std::cmp_equal((epi.Flags & ~(PropertyStruct | PropertyParamCount | PropertyParamFixedCount)), 0));

    // Use the epi length and count by default.  There are cases where the count
    // is valid but (epi.Flags & PropertyParamFixedCount) == 0.
    ULONG size = epi.length;
    ULONG count = epi.count;

    if (epi.Flags & PropertyStruct)
    {
        size = 0;

        for (USHORT i = 0; std::cmp_less(i, epi.structType.NumOfStructMembers); ++i)
        {
            ULONG memberSize = 0;
            ULONG memberCount = 0;
            ULONG memberStatus = 0;
            GetPropertySize(tei, eventRecord, epi.structType.StructStartIndex + i, UINT32_MAX, &memberSize, &memberCount, &memberStatus);
            size += memberSize * memberCount;
        }
    }
    else
    {
        switch (epi.nonStructType.InType)
        {
        case TDH_INTYPE_UNICODESTRING:
            *propStatus |= PROP_STATUS_WCHAR_STRING;
            size = GetStringPropertySize<wchar_t>(tei, eventRecord, index, offset, propStatus);
            break;
        case TDH_INTYPE_ANSISTRING:
            *propStatus |= PROP_STATUS_CHAR_STRING;
            size = GetStringPropertySize<char>(tei, eventRecord, index, offset, propStatus);
            break;

        case TDH_INTYPE_POINTER:    // TODO: Not sure this is needed, epi.length seems to be correct?
        case TDH_INTYPE_SIZET:
            *propStatus |= PROP_STATUS_POINTER_SIZE;
            size = GetEventPointerSize(eventRecord);
            break;

        case TDH_INTYPE_SID:
        case TDH_INTYPE_WBEMSID:
            {
                PROPERTY_DATA_DESCRIPTOR descriptor;
                TDHSTATUS status;

                RtlZeroMemory(&descriptor, sizeof(descriptor));
                descriptor.PropertyName = (ULONGLONG)&tei + epi.NameOffset;
                descriptor.ArrayIndex = UINT32_MAX;
                status = TdhGetPropertySize(const_cast<EVENT_RECORD*>(&eventRecord), 0, nullptr, 1, &descriptor, &size);
                if (status != ERROR_SUCCESS)
                    size = 0;
            }
            break;
        }
    }

    if (epi.Flags & PropertyParamCount)
    {
        auto countIdx = epi.countPropertyIndex;
        auto addr = (uintptr_t) eventRecord.UserData + GetPropertyDataOffset(tei, eventRecord, countIdx);

        assert(tei.EventPropertyInfoArray[countIdx].Flags == 0);
        switch (tei.EventPropertyInfoArray[countIdx].nonStructType.InType) {
        case TDH_INTYPE_INT8:   count = *(int8_t const*) addr; break;
        case TDH_INTYPE_UINT8:  count = *(uint8_t const*) addr; break;
        case TDH_INTYPE_INT16:  count = *(int16_t const*) addr; break;
        case TDH_INTYPE_UINT16: count = *(uint16_t const*) addr; break;
        case TDH_INTYPE_INT32:  count = *(int32_t const*) addr; break;
        case TDH_INTYPE_UINT32: count = *(uint32_t const*) addr; break;
        default: assert(!"INTYPE not yet implemented for count.");
        }
    }

    *outSize = size;
    *outCount = count;
}

ULONG GetPropertyDataOffset(TRACE_EVENT_INFO const& tei, EVENT_RECORD const& eventRecord, ULONG index)
{
    assert(std::cmp_less(index, tei.TopLevelPropertyCount));
    ULONG size = 0;
    ULONG count = 0;
    ULONG offset = 0;
    ULONG status = 0;

    for (ULONG i = 0; std::cmp_less(i, index); ++i)
    {
        GetPropertySize(tei, eventRecord, i, offset, &size, &count, &status);
        offset += size * count;
    }

    return offset;
}

}

size_t EventMetadataKeyHash::operator()(EventMetadataKey const& key) const
{
    static_assert(std::cmp_equal((sizeof(key) % sizeof(size_t)), 0), "sizeof(EventMetadataKey) must be multiple of sizeof(size_t)");
    auto p = (size_t const*) &key;
    auto h = (size_t) 0;

    for (size_t i = 0; std::cmp_less(i, sizeof(key) / sizeof(size_t)); ++i)
    {
        h ^= p[i];
    }

    return h;
}

bool EventMetadataKeyEqual::operator()(EventMetadataKey const& lhs, EventMetadataKey const& rhs) const
{
    return std::cmp_equal(memcmp(&lhs, &rhs, sizeof(EventMetadataKey)), 0);
}

void EventMetadata::AddMetadata(EVENT_RECORD* eventRecord)
{
    if (std::cmp_equal(eventRecord->EventHeader.EventDescriptor.Opcode, Microsoft_Windows_EventMetadata::EventInfo::Opcode))
    {
        auto userData = (uint8_t const*)eventRecord->UserData;
        auto tei = (TRACE_EVENT_INFO const*)userData;

        if (tei->DecodingSource == DecodingSourceTlg || std::cmp_equal(tei->EventDescriptor.Channel, 0xB))
        {
            return; // Don't store tracelogging metadata
        }

        // Store metadata (overwriting any previous)
        EventMetadataKey key;
        key.guid_ = tei->ProviderGuid;
        key.desc_ = tei->EventDescriptor;
        metadata_[key].assign(userData, userData + eventRecord->UserDataLength);
    }
}

// Look up metadata for this provider/event and use it to look up the property.
// If the metadata isn't found look it up using TDH.  Then, look up each
// property in the metadata to obtain it's data pointer and size.
void EventMetadata::GetEventData(EVENT_RECORD* eventRecord, EventDataDesc* desc, uint32_t descCount, uint32_t optionalCount /*=0*/)
{
    (void)optionalCount;
    GetEventDataWithCount(eventRecord, desc, descCount);
}

uint32_t EventMetadata::GetEventDataWithCount(EVENT_RECORD* eventRecord, EventDataDesc* desc, uint32_t descCount)
{
    // Look up stored metadata.  If not found, look up metadata using TDH and cache it for future events.
    EventMetadataKey key;
    key.guid_ = eventRecord->EventHeader.ProviderId;
    key.desc_ = eventRecord->EventHeader.EventDescriptor;

    auto ii = metadata_.find(key);
    if (ii == metadata_.end())
    {
        ULONG bufferSize = 0;
        TDHSTATUS status;

        status = TdhGetEventInformation(eventRecord, 0, nullptr, nullptr, &bufferSize);

        if (std::cmp_equal(status, ERROR_INSUFFICIENT_BUFFER))
        {
            std::vector<uint8_t> buffer;

            buffer.resize(bufferSize);
            status = TdhGetEventInformation(eventRecord, 0, nullptr, (TRACE_EVENT_INFO*)buffer.data(), &bufferSize);
            if (status != ERROR_SUCCESS)
                return 0;

            ii = metadata_.emplace(key, std::move(buffer)).first;
        }
        else
        {
            // No schema registered with system, nor ETL-embedded metadata.
            return 0;
        }
    }

    auto tei = (TRACE_EVENT_INFO*)ii->second.data();

    // Lookup properties in metadata
    ULONG foundCount = 0;

#if 0 /* Helper to see all property names while debugging */
    std::vector<wchar_t const*> props(tei->TopLevelPropertyCount, nullptr);
    for (ULONG i = 0; std::cmp_less(i, tei->TopLevelPropertyCount); ++i) {
        props[i] = TEI_PROPERTY_NAME(tei, &tei->EventPropertyInfoArray[i]);
    }
#endif

    for (ULONG i = 0, offset = 0; std::cmp_less(i, tei->TopLevelPropertyCount); ++i)
    {
        ULONG size = 0;
        ULONG count = 0;
        ULONG status = PROP_STATUS_FOUND;

        if (offset > eventRecord->UserDataLength)
            break;

        GetPropertySize(*tei, *eventRecord, i, offset, &size, &count, &status);

        if (size != 0 && count > (eventRecord->UserDataLength - offset) / size)
            break;

        PWSTR propName = TEI_PROPERTY_NAME(tei, &tei->EventPropertyInfoArray[i]);
        if (!propName)
        {
            offset += size * count;
            continue;
        }

        PH_STRINGREF propertyName;
        PhInitializeStringRef(&propertyName, propName);

        for (ULONG j = 0; std::cmp_less(j, descCount); ++j)
        {
            if (desc[j].status_ == PROP_STATUS_NOT_FOUND && PhEqualStringRef2(&propertyName, desc[j].name_, FALSE))
            {
                desc[j].data_ = (void*)((uintptr_t)eventRecord->UserData + offset);
                desc[j].size_ = size;
                desc[j].count_ = count;
                desc[j].status_ = status;

                foundCount += 1;

                if (std::cmp_equal(foundCount, descCount))
                {
                    return foundCount;
                }
            }
        }

        offset += size * count;
    }

    return foundCount;
}

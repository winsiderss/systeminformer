/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2017-2026
 *
 */

#include <ph.h>
#include <phbasesup.h>
#include <phutil.h>
#include <phintrin.h>
#include <json.h>
#include <thirdparty.h>

/**
 * Retrieves the value of a member of a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member.
 * \return The member value, or NULL if the member does not exist.
 */
static PVOID json_get_object(
    _In_ PVOID Object,
    _In_ PCSTR Key
    )
{
    json_object* returnObj;

    if (json_object_object_get_ex(Object, Key, &returnObj))
    {
        return returnObj;
    }

    return NULL;
}

/**
 * Converts a JSON tokener error to an NTSTATUS value.
 *
 * \param JsonError The JSON tokener error.
 * \return The corresponding NTSTATUS value.
 */
static NTSTATUS PhJsonErrorToNtStatus(
    _In_ enum json_tokener_error JsonError
    )
{
    switch (JsonError)
    {
    case json_tokener_success:
        return STATUS_SUCCESS;
    case json_tokener_continue:
        return STATUS_MORE_ENTRIES;
    case json_tokener_error_depth:
        return STATUS_PARTIAL_COPY;
    case json_tokener_error_parse_eof:
    case json_tokener_error_parse_unexpected:
    case json_tokener_error_parse_null:
    case json_tokener_error_parse_boolean:
    case json_tokener_error_parse_number:
    case json_tokener_error_parse_array:
    case json_tokener_error_parse_object_key_name:
    case json_tokener_error_parse_object_key_sep:
    case json_tokener_error_parse_object_value_sep:
    case json_tokener_error_parse_string:
    case json_tokener_error_parse_comment:
    case json_tokener_error_parse_utf8_string:
        return STATUS_FAIL_CHECK;
    case json_tokener_error_memory:
        return STATUS_NO_MEMORY;
    case json_tokener_error_size:
        return STATUS_BUFFER_TOO_SMALL;
    }

    return STATUS_UNSUCCESSFUL;
}

/**
 * Parses a JSON string.
 *
 * \param JsonObject A variable which receives the root JSON object.
 * Call PhFreeJsonObject() when you no longer need it.
 * \param JsonString A null-terminated UTF-8 JSON string.
 * \return Successful or errant status.
 */
NTSTATUS PhCreateJsonParser(
    _Out_ PVOID* JsonObject,
    _In_ PCSTR JsonString
    )
{
    if (*JsonObject = json_tokener_parse(JsonString))
        return STATUS_SUCCESS;

    return STATUS_UNSUCCESSFUL;
}

/**
 * Parses a JSON string using strict mode and UTF-8 validation.
 *
 * \param JsonObject A variable which receives the root JSON object.
 * Call PhFreeJsonObject() when you no longer need it.
 * \param JsonString A PPH_STRING (UTF-16) if Unicode is TRUE, otherwise a PPH_BYTES (UTF-8).
 * \param Unicode TRUE if JsonString is a UTF-16 string, otherwise FALSE.
 * \return Successful or errant status.
 */
NTSTATUS PhCreateJsonParserEx(
    _Out_ PVOID* JsonObject,
    _In_ PVOID JsonString,
    _In_ BOOLEAN Unicode
    )
{
    json_tokener* tokenerObject;
    json_object* jsonObject;
    enum json_tokener_error jsonStatus;

    if (Unicode)
    {
        PPH_STRING jsonStringUtf16 = JsonString;
        PPH_BYTES jsonStringUtf8;

        if (!jsonStringUtf16)
            return STATUS_FAIL_CHECK;
        if (jsonStringUtf16->Length / sizeof(WCHAR) >= INT32_MAX)
            return STATUS_INVALID_BUFFER_SIZE;
        if (!(tokenerObject = json_tokener_new()))
            return STATUS_NO_MEMORY;

        json_tokener_set_flags(
            tokenerObject,
            JSON_TOKENER_STRICT | JSON_TOKENER_VALIDATE_UTF8
            );

        jsonStringUtf8 = PhConvertUtf16ToUtf8Ex(
            jsonStringUtf16->Buffer,
            jsonStringUtf16->Length
            );

        if (!jsonStringUtf8)
        {
            json_tokener_free(tokenerObject);
            return STATUS_FAIL_CHECK;
        }

        jsonObject = json_tokener_parse_ex(
            tokenerObject,
            jsonStringUtf8->Buffer,
            (LONG)jsonStringUtf8->Length
            );

        PhDereferenceObject(jsonStringUtf8);

        if (!jsonObject)
        {
            json_tokener_free(tokenerObject);
            return STATUS_FAIL_CHECK;
        }
    }
    else
    {
        PPH_BYTES jsonStringUtf8 = JsonString;

        if (!jsonStringUtf8)
            return STATUS_FAIL_CHECK;
        if (jsonStringUtf8->Length >= INT32_MAX)
            return STATUS_INVALID_BUFFER_SIZE;
        if (!(tokenerObject = json_tokener_new()))
            return STATUS_NO_MEMORY;

        json_tokener_set_flags(
            tokenerObject,
            JSON_TOKENER_STRICT | JSON_TOKENER_VALIDATE_UTF8
            );

        jsonObject = json_tokener_parse_ex(
            tokenerObject,
            jsonStringUtf8->Buffer,
            (LONG)jsonStringUtf8->Length
            );

        if (!jsonObject)
        {
            json_tokener_free(tokenerObject);
            return STATUS_FAIL_CHECK;
        }
    }

    jsonStatus = json_tokener_get_error(tokenerObject);
    if (jsonStatus != json_tokener_success)
    {
        json_tokener_free(tokenerObject);
        return PhJsonErrorToNtStatus(jsonStatus);
    }

    json_tokener_free(tokenerObject);
    *JsonObject = jsonObject;
    return STATUS_SUCCESS;
}

/**
 * Releases a reference to a JSON object.
 *
 * \param Object A JSON object.
 */
VOID PhFreeJsonObject(
    _In_ PVOID Object
    )
{
    json_object_put(Object);
}

/**
 * Retrieves the value of a member of a JSON object as a string.
 *
 * \param Object A JSON object.
 * \param Key The name of the member.
 * \return The member value as a string, or NULL if the member does not exist or is empty.
 */
PPH_STRING PhGetJsonValueAsString(
    _In_ PVOID Object,
    _In_ PCSTR Key
    )
{
    PVOID object;
    PCSTR value;
    size_t length;

    if (object = json_get_object(Object, (PCSTR)Key))
    {
        if (
            (length = json_object_get_string_len(object)) &&
            (value = json_object_get_string(object))
            )
        {
            return PhConvertUtf8ToUtf16Ex(value, length);
        }
    }

    return NULL;
}

/**
 * Retrieves the string value of a JSON object.
 *
 * \param Object A JSON object.
 * \return The value as a string, or NULL if the value is empty.
 */
PPH_STRING PhGetJsonObjectString(
    _In_ PVOID Object
    )
{
    PCSTR value;
    size_t length;

    if (
        (length = json_object_get_string_len(Object)) &&
        (value = json_object_get_string(Object))
        )
    {
        return PhConvertUtf8ToUtf16Ex(value, length);
    }

    return PhReferenceEmptyString();
}

/**
 * Retrieves the value of a member of a JSON object as a signed 64-bit integer.
 *
 * \param Object A JSON object.
 * \param Key The name of the member.
 * \return The member value, or zero if the member does not exist.
 */
LONGLONG PhGetJsonValueAsInt64(
    _In_ PVOID Object,
    _In_ PCSTR Key
    )
{
    return json_object_get_int64(json_get_object(Object, Key));
}

/**
 * Retrieves the value of a member of a JSON object as an unsigned 64-bit integer.
 *
 * \param Object A JSON object.
 * \param Key The name of the member.
 * \return The member value, or zero if the member does not exist.
 */
ULONGLONG PhGetJsonValueAsUInt64(
    _In_ PVOID Object,
    _In_ PCSTR Key
    )
{
    return json_object_get_uint64(json_get_object(Object, Key));
}

/**
 * Retrieves the value of a JSON object as a 32-bit integer.
 *
 * \param Object A JSON object.
 * \return The value.
 */
ULONG PhGetJsonUInt32Object(
    _In_ PVOID Object
    )
{
    return json_object_get_int(Object);
}

/**
 * Retrieves the value of a JSON object as an unsigned 64-bit integer.
 *
 * \param Object A JSON object.
 * \return The value.
 */
ULONGLONG PhGetJsonUInt64Object(
    _In_ PVOID Object
    )
{
    return json_object_get_uint64(Object);
}

/**
 * Retrieves the value of a JSON object as a signed 64-bit integer.
 *
 * \param Object A JSON object.
 * \return The value.
 */
LONGLONG PhGetJsonInt64Object(
    _In_ PVOID Object
    )
{
    return json_object_get_int64(Object);
}

/**
 * Retrieves the value of a JSON object as a double.
 *
 * \param Object A JSON object.
 * \return The value.
 */
DOUBLE PhGetJsonDoubleObject(
    _In_ PVOID Object
    )
{
    return json_object_get_double(Object);
}

/**
 * Creates an empty JSON object.
 *
 * \return The JSON object. Call PhFreeJsonObject() when you no longer need it.
 */
PVOID PhCreateJsonObject(
    VOID
    )
{
    return json_object_new_object();
}

/**
 * Creates a JSON string object.
 *
 * \param Value A null-terminated UTF-8 string.
 * \return The JSON string object.
 */
PVOID PhCreateJsonStringObject(
    _In_ PCSTR Value
    )
{
    return json_object_new_string(Value);
}

/**
 * Retrieves the value of a member of a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member.
 * \return The member value, or NULL if the member does not exist.
 */
PVOID PhGetJsonObject(
    _In_ PVOID Object,
    _In_ PCSTR Key
    )
{
    return json_get_object(Object, Key);
}

/**
 * Retrieves the type of a JSON object.
 *
 * \param Object A JSON object.
 * \return The type of the object.
 */
PH_JSON_OBJECT_TYPE PhGetJsonObjectType(
    _In_ PVOID Object
    )
{
    switch (json_object_get_type(Object))
    {
    case json_type_null:
        return PH_JSON_OBJECT_TYPE_NULL;
    case json_type_boolean:
        return PH_JSON_OBJECT_TYPE_BOOLEAN;
    case json_type_double:
        return PH_JSON_OBJECT_TYPE_DOUBLE;
    case json_type_int:
        return PH_JSON_OBJECT_TYPE_INT;
    case json_type_object:
        return PH_JSON_OBJECT_TYPE_OBJECT;
    case json_type_array:
        return PH_JSON_OBJECT_TYPE_ARRAY;
    case json_type_string:
        return PH_JSON_OBJECT_TYPE_STRING;
    }

    return PH_JSON_OBJECT_TYPE_UNKNOWN;
}

/**
 * Retrieves the number of members in a JSON object.
 *
 * \param Object A JSON object.
 * \return The number of members.
 */
LONG PhGetJsonObjectLength(
    _In_ PVOID Object
    )
{
    return json_object_object_length(Object);
}

/**
 * Retrieves the value of a member of a JSON object as a boolean.
 *
 * \param Object A JSON object.
 * \param Key The name of the member.
 * \return The member value, or FALSE if the member does not exist.
 */
BOOLEAN PhGetJsonObjectBool(
    _In_ PVOID Object,
    _In_ PCSTR Key
    )
{
    return json_object_get_boolean(json_get_object(Object, Key)) == TRUE;
}

/**
 * Adds a member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param Value The member value. Ownership of the value is transferred to the object.
 */
VOID PhAddJsonObjectValue(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ PVOID Value
    )
{
    json_object_object_add_ex(Object, Key, Value, JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Removes a member from a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member.
 */
VOID PhRemoveJsonObject(
    _In_ PVOID Object,
    _In_ PCSTR Key
    )
{
    json_object_object_del(Object, Key);
}

/**
 * Adds a string member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param Value A null-terminated UTF-8 string.
 */
VOID PhAddJsonObject(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ PCSTR Value
    )
{
    json_object_object_add_ex(Object, Key, json_object_new_string(Value), JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Adds a string member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param Value A UTF-8 string.
 * \param Length The length of the string, in bytes.
 */
VOID PhAddJsonObject2(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ PCSTR Value,
    _In_ SIZE_T Length
    )
{
    PVOID string = json_object_new_string_len(Value, (UINT32)Length);

    json_object_object_add_ex(Object, Key, string, JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Adds a string member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param String A UTF-8 string.
 */
VOID PhAddJsonObjectUtf8(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ PPH_BYTES String
    )
{
    PVOID string = json_object_new_string_len(String->Buffer, (UINT32)String->Length);

    json_object_object_add_ex(Object, Key, string, JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Adds a boolean member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param Value The value.
 */
VOID PhAddJsonObjectBoolean(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ BOOLEAN Value
    )
{
    json_object_object_add_ex(Object, Key, json_object_new_boolean(Value), JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Adds a signed 64-bit integer member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param Value The value.
 */
VOID PhAddJsonObjectInt64(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ LONGLONG Value
    )
{
    json_object_object_add_ex(Object, Key, json_object_new_int64(Value), JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Adds an unsigned 64-bit integer member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param Value The value.
 */
VOID PhAddJsonObjectUInt64(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ ULONGLONG Value
    )
{
    json_object_object_add_ex(Object, Key, json_object_new_uint64(Value), JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Adds a double member to a JSON object.
 *
 * \param Object A JSON object.
 * \param Key The name of the member. The key must be new and must remain valid for the lifetime of the object.
 * \param Value The value.
 */
VOID PhAddJsonObjectDouble(
    _In_ PVOID Object,
    _In_ PCSTR Key,
    _In_ DOUBLE Value
    )
{
    json_object_object_add_ex(Object, Key, json_object_new_double(Value), JSON_C_OBJECT_ADD_KEY_IS_NEW | JSON_C_OBJECT_ADD_CONSTANT_KEY);
}

/**
 * Creates an empty JSON array.
 *
 * \return The JSON array. Call PhFreeJsonObject() when you no longer need it.
 */
PVOID PhCreateJsonArray(
    VOID
    )
{
    return json_object_new_array();
}

/**
 * Appends an element to a JSON array.
 *
 * \param Object A JSON array.
 * \param Value The element. Ownership of the element is transferred to the array.
 */
VOID PhAddJsonArrayObject(
    _In_ PVOID Object,
    _In_ PVOID Value
    )
{
    json_object_array_add(Object, Value);
}

/**
 * Serializes a JSON object to a plain JSON string.
 *
 * \param Object A JSON object.
 * \param Unicode TRUE to return a PPH_STRING (UTF-16), otherwise a PPH_BYTES (UTF-8).
 * \return The JSON string, or NULL on failure.
 */
PVOID PhGetJsonArrayString(
    _In_ PVOID Object,
    _In_ BOOLEAN Unicode
    )
{
    PCSTR value;
    size_t length;

    if (value = json_object_to_json_string_length(Object, JSON_C_TO_STRING_PLAIN, &length)) // json_object_get_string(Object))
    {
        if (Unicode)
            return PhConvertUtf8ToUtf16Ex(value, length);
        else
            return PhCreateBytesEx(value, length);
    }

    return NULL;
}

/**
 * Retrieves an element of a JSON array as a signed 64-bit integer.
 *
 * \param Object A JSON array.
 * \param Index The index of the element.
 * \return The element value, or zero if the index is out of range.
 */
INT64 PhGetJsonArrayLong64(
    _In_ PVOID Object,
    _In_ ULONG Index
    )
{
    return json_object_get_int64(json_object_array_get_idx(Object, Index));
}

/**
 * Retrieves the number of elements in a JSON array.
 *
 * \param Object A JSON array.
 * \return The number of elements.
 */
ULONG PhGetJsonArrayLength(
    _In_ PVOID Object
    )
{
    return (ULONG)json_object_array_length(Object);
}

/**
 * Retrieves an element of a JSON array.
 *
 * \param Object A JSON array.
 * \param Index The index of the element.
 * \return The element, or NULL if the index is out of range.
 */
PVOID PhGetJsonArrayIndexObject(
    _In_ PVOID Object,
    _In_ ULONG Index
    )
{
    return json_object_array_get_idx(Object, Index);
}

/**
 * Enumerates the members of a JSON object.
 *
 * \param Object A JSON object.
 * \param Callback A callback function invoked for each member. Return FALSE from the callback to stop enumeration.
 * \param Context A user-defined value to pass to the callback function.
 */
VOID PhEnumJsonArrayObject(
    _In_ PVOID Object,
    _In_ PPH_ENUM_JSON_OBJECT_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    if (PhGetJsonObjectType(Object) == PH_JSON_OBJECT_TYPE_OBJECT)
    {
        json_object_iter iter = { 0 };

        json_object_object_foreachC(Object, iter)
        {
            if (!Callback(Object, iter.key, iter.val, Context))
                break;
        }
    }
}

/**
 * Creates a list of the members of a JSON object.
 *
 * \param Object A JSON object.
 * \return A list of JSON_ARRAY_LIST_OBJECT entries, or NULL if Object is not a JSON object.
 */
PVOID PhGetJsonObjectAsArrayList(
    _In_ PVOID Object
    )
{
    PPH_LIST listArray = NULL;

    if (PhGetJsonObjectType(Object) == PH_JSON_OBJECT_TYPE_OBJECT)
    {
        json_object_iter iter = { 0 };

        listArray = PhCreateList(1);

        json_object_object_foreachC(Object, iter)
        {
            PJSON_ARRAY_LIST_OBJECT object;

            object = PhAllocateZero(sizeof(JSON_ARRAY_LIST_OBJECT));
            object->Key = iter.key;
            object->Entry = iter.val;

            PhAddItemList(listArray, object);
        }
    }

    return listArray;
}

/**
 * Loads and parses a JSON file.
 *
 * \param JsonObject A variable which receives the root JSON object.
 * Call PhFreeJsonObject() when you no longer need it.
 * \param FileName The file name.
 * \return Successful or errant status. STATUS_END_OF_FILE is returned if the file is empty.
 */
NTSTATUS PhLoadJsonObjectFromFile(
    _Out_ PVOID* JsonObject,
    _In_ PCPH_STRINGREF FileName
    )
{
    NTSTATUS status;
    PPH_BYTES content;

    if (NT_SUCCESS(status = PhFileReadAllText(&content, FileName, FALSE)))
    {
        if (content->Length == 0)
        {
            // A blank file is OK.
            PhDereferenceObject(content);
            return STATUS_END_OF_FILE;
        }

        status = PhCreateJsonParserEx(JsonObject, content, FALSE);
        PhDereferenceObject(content);
    }

    return status;
}

static CONST PH_FLAG_MAPPING PhJsonFormatFlagMappings[] =
{
    { PH_JSON_TO_STRING_PLAIN, JSON_C_TO_STRING_PLAIN },
    { PH_JSON_TO_STRING_SPACED, JSON_C_TO_STRING_SPACED },
    { PH_JSON_TO_STRING_PRETTY, JSON_C_TO_STRING_PRETTY },
};

/**
 * Appends indentation to a JSON string builder.
 *
 * \param StringBuilder A bytes builder.
 * \param level The indentation level.
 * \param flags JSON_C_TO_STRING_* flags. Indentation is only appended for pretty output.
 */
static VOID PhJsonObjectToJsonStringIndent(
    _In_ PPH_BYTES_BUILDER StringBuilder,
    _In_ ULONG level,
    _In_ ULONG flags
    )
{
    if (FlagOn(flags, JSON_C_TO_STRING_PRETTY))
    {
        // Print the indentation 'level' times
        for (ULONG i = 0; i < level; i++)
        {
            if (FlagOn(flags, JSON_C_TO_STRING_PRETTY_TAB))
            {
                PhAppendBytesBuilder2(StringBuilder, "\t");
            }
            else
            {
                // Standard 2-space indentation
                //PhAppendBytesBuilder2(StringBuilder, "  ");
            }
        }
    }
}

/**
 * Appends an escaped JSON string to a string builder.
 *
 * \param StringBuilder A bytes builder.
 * \param JsonString The string to escape.
 * \param Length The length of the string, in bytes.
 * \param Flags JSON_C_TO_STRING_* flags.
 */
static void PhJsonObjectToJsonStringEscape(
    _In_ PPH_BYTES_BUILDER StringBuilder,
    _In_ PCSTR JsonString,
    _In_ SIZE_T Length,
    _In_ ULONG Flags
    )
{
    SIZE_T pos = 0;
    SIZE_T offset = 0;
    UCHAR c;
    BOOLEAN noSlashEscape = (Flags & JSON_C_TO_STRING_NOSLASHESCAPE) != 0;

    while (pos < Length)
    {
        SIZE_T remaining = Length - pos;

#ifndef _ARM64_
        if (PhHasAVX512 && remaining >= 64)
        {
            __m512i vSpace = _mm512_set1_epi8(0x20);
            __m512i vQuote = _mm512_set1_epi8('"');
            __m512i vBackslash = _mm512_set1_epi8('\\');
            __m512i vSlash = noSlashEscape ? vQuote : _mm512_set1_epi8('/');

            while (Length - pos >= 64)
            {
                __m512i v = _mm512_loadu_si512(JsonString + pos);
                __mmask64 mask =
                    _mm512_cmplt_epu8_mask(v, vSpace) |
                    _mm512_cmpeq_epi8_mask(v, vQuote) |
                    _mm512_cmpeq_epi8_mask(v, vBackslash) |
                    _mm512_cmpeq_epi8_mask(v, vSlash);

                if (mask != 0)
                {
                    ULONG idx;
                    PhBitScanForward64(&idx, mask);
                    pos += idx;
                    break;
                }

                pos += 64;
            }

            PhZeroUpper();

            if (pos >= Length)
                break;
        }
        else if (PhHasAVX && remaining >= 32)
        {
            __m256i vCtrlMax = _mm256_set1_epi8(0x1f);
            __m256i vQuote = _mm256_set1_epi8('"');
            __m256i vBackslash = _mm256_set1_epi8('\\');
            __m256i vSlash = noSlashEscape ? vQuote : _mm256_set1_epi8('/');

            while (Length - pos >= 32)
            {
                __m256i v = _mm256_loadu_si256((__m256i const*)(JsonString + pos));
                __m256i ctrl = _mm256_cmpeq_epi8(_mm256_max_epu8(v, vCtrlMax), vCtrlMax);
                __m256i spec = _mm256_or_si256(
                    _mm256_or_si256(_mm256_cmpeq_epi8(v, vQuote), _mm256_cmpeq_epi8(v, vBackslash)),
                    _mm256_cmpeq_epi8(v, vSlash)
                    );
                ULONG mask = (ULONG)_mm256_movemask_epi8(_mm256_or_si256(ctrl, spec));

                if (mask != 0)
                {
                    ULONG idx;
                    _BitScanForward(&idx, mask);
                    pos += idx;
                    break;
                }

                pos += 32;
            }

            PhZeroUpper();

            if (pos >= Length)
                break;
        }
        else if (PhHasIntrinsics && remaining >= 16)
        {
            __m128i vCtrlMax = _mm_set1_epi8(0x1f);
            __m128i vQuote = _mm_set1_epi8('"');
            __m128i vBackslash = _mm_set1_epi8('\\');
            __m128i vSlash = noSlashEscape ? vQuote : _mm_set1_epi8('/');

            while (Length - pos >= 16)
            {
                __m128i v = _mm_loadu_si128((__m128i const*)(JsonString + pos));
                __m128i ctrl = _mm_cmpeq_epi8(_mm_max_epu8(v, vCtrlMax), vCtrlMax);
                __m128i spec = _mm_or_si128(
                    _mm_or_si128(_mm_cmpeq_epi8(v, vQuote), _mm_cmpeq_epi8(v, vBackslash)),
                    _mm_cmpeq_epi8(v, vSlash)
                    );
                ULONG mask = (ULONG)_mm_movemask_epi8(_mm_or_si128(ctrl, spec));

                if (mask != 0)
                {
                    ULONG idx;
                    _BitScanForward(&idx, mask);
                    pos += idx;
                    break;
                }

                pos += 16;
            }

            if (pos >= Length)
                break;
        }
#else
        if (remaining >= 16)
        {
            uint8x16_t vSpace = vdupq_n_u8(0x20);
            uint8x16_t vQuote = vdupq_n_u8('"');
            uint8x16_t vBackslash = vdupq_n_u8('\\');
            uint8x16_t vSlash = noSlashEscape ? vQuote : vdupq_n_u8('/');

            while (Length - pos >= 16)
            {
                uint8x16_t v = vld1q_u8((const uint8_t*)(JsonString + pos));
                uint8x16_t hit = vorrq_u8(
                    vorrq_u8(vcltq_u8(v, vSpace), vceqq_u8(v, vQuote)),
                    vorrq_u8(vceqq_u8(v, vBackslash), vceqq_u8(v, vSlash))
                    );

                if (vmaxvq_u8(hit) != 0)
                {
                    ULONG mask = (ULONG)PhMoveMaskINT128by8(vreinterpretq_s32_u8(hit));
                    ULONG idx;
                    _BitScanForward(&idx, mask);
                    pos += idx;
                    break;
                }

                pos += 16;
            }

            if (pos >= Length)
                break;
        }
#endif

        c = (UCHAR)JsonString[pos];

        switch (c)
        {
        case '\b':
        case '\n':
        case '\r':
        case '\t':
        case '\f':
        case '"':
        case '\\':
        case '/':
            {
                if (noSlashEscape && c == '/')
                {
                    pos++;
                    break;
                }

                if (pos > offset)
                {
                    PH_BYTESREF string;
                    string.Buffer = (PCH)(JsonString + offset);
                    string.Length = pos - offset;
                    PhAppendBytesBuilder(StringBuilder, &string);
                }

                if (c == '\b') PhAppendBytesBuilder2(StringBuilder, "\\b");
                else if (c == '\n') PhAppendBytesBuilder2(StringBuilder, "\\n");
                else if (c == '\r') PhAppendBytesBuilder2(StringBuilder, "\\r");
                else if (c == '\t') PhAppendBytesBuilder2(StringBuilder, "\\t");
                else if (c == '\f') PhAppendBytesBuilder2(StringBuilder, "\\f");
                else if (c == '"') PhAppendBytesBuilder2(StringBuilder, "\\\"");
                else if (c == '\\') PhAppendBytesBuilder2(StringBuilder, "\\\\");
                else if (c == '/') PhAppendBytesBuilder2(StringBuilder, "\\/");

                offset = ++pos;
            }
            break;
        default:
            {
                if (c < ' ')
                {
                    if (pos > offset)
                    {
                        PH_BYTESREF string;
                        string.Buffer = (PCH)(JsonString + offset);
                        string.Length = pos - offset;
                        PhAppendBytesBuilder(StringBuilder, &string);
                    }

                    char buffer[7];
                    const char* json_hex_chars = "0123456789abcdef";
                    buffer[0] = '\\';
                    buffer[1] = 'u';
                    buffer[2] = '0';
                    buffer[3] = '0';
                    buffer[4] = json_hex_chars[(c >> 4) & 0xf];
                    buffer[5] = json_hex_chars[c & 0xf];
                    buffer[6] = ANSI_NULL;

                    PH_BYTESREF string;
                    string.Buffer = buffer;
                    string.Length = 6;
                    PhAppendBytesBuilder(StringBuilder, &string);
                    offset = ++pos;
                }
                else
                {
                    pos++;
                }
            }
            break;
        }
    }

    if (pos > offset)
    {
        PH_BYTESREF string;
        string.Buffer = (PCH)(JsonString + offset);
        string.Length = pos - offset;
        PhAppendBytesBuilder(StringBuilder, &string);
    }
}

/**
 * Serializes a JSON object and its members to a string builder.
 *
 * \param StringBuilder A bytes builder.
 * \param Object A JSON object.
 * \param Level The current indentation level.
 * \param Flags JSON_C_TO_STRING_* flags.
 * \return TRUE if successful, otherwise FALSE.
 */
static BOOLEAN PhInternalJsonObjectObjectToString(
    _In_ PPH_BYTES_BUILDER StringBuilder,
    _In_ PVOID Object,
    _In_ ULONG Level,
    _In_ ULONG Flags
    )
{
    struct json_object_iterator it = json_object_iter_begin(Object);
    struct json_object_iterator itEnd = json_object_iter_end(Object);
    BOOLEAN had_children = FALSE;

    PhAppendBytesBuilder2(StringBuilder, "{");

    while (!json_object_iter_equal(&it, &itEnd)) 
    {
        const char* key = json_object_iter_peek_name(&it);
        struct json_object* val = json_object_iter_peek_value(&it);

        if (had_children)
        {
            PhAppendBytesBuilder2(StringBuilder, ",");
        }

        if (FlagOn(Flags, JSON_C_TO_STRING_PRETTY))
        {
            PhAppendBytesBuilder2(StringBuilder, "\n");
        }

        had_children = TRUE;

        if ((Flags & JSON_C_TO_STRING_SPACED) && !(Flags & JSON_C_TO_STRING_PRETTY))
        {
            PhAppendBytesBuilder2(StringBuilder, " ");
        }

        PhJsonObjectToJsonStringIndent(StringBuilder, Level + 1, Flags);

        PhAppendBytesBuilder2(StringBuilder, "\"");
        PhJsonObjectToJsonStringEscape(StringBuilder, key, strlen(key), Flags);
        PhAppendBytesBuilder2(StringBuilder, "\"");

        if (FlagOn(Flags, JSON_C_TO_STRING_SPACED))
            PhAppendBytesBuilder2(StringBuilder, ": ");
        else
            PhAppendBytesBuilder2(StringBuilder, ":");

        if (val == NULL)
        {
            PhAppendBytesBuilder2(StringBuilder, "null");
        }
        else if (!PhJsonObjectToString(StringBuilder, val, Level + 1, Flags))
        {
            return FALSE;
        }

        json_object_iter_next(&it);
    }

    if (FlagOn(Flags, JSON_C_TO_STRING_PRETTY) && had_children)
    {
        PhAppendBytesBuilder2(StringBuilder, "\n");
        PhJsonObjectToJsonStringIndent(StringBuilder, Level, Flags);
    }

    if (FlagOn(Flags, JSON_C_TO_STRING_SPACED) && !(Flags & JSON_C_TO_STRING_PRETTY))
    {
        PhAppendBytesBuilder2(StringBuilder, " }");
    }
    else
    {
        PhAppendBytesBuilder2(StringBuilder, "}");
    }

    return TRUE;
}

/**
 * Serializes a JSON array and its elements to a string builder.
 *
 * \param StringBuilder A bytes builder.
 * \param Object A JSON array.
 * \param Level The current indentation level.
 * \param Flags JSON_C_TO_STRING_* flags.
 * \return TRUE if successful, otherwise FALSE.
 */
static BOOLEAN PhInternalJsonObjectArrayToString(
    _In_ PPH_BYTES_BUILDER StringBuilder,
    _In_ PVOID Object,
    _In_ ULONG Level,
    _In_ ULONG Flags
    )
{
    SIZE_T length = json_object_array_length(Object);
    SIZE_T i;

    PhAppendBytesBuilder2(StringBuilder, "[");

    for (i = 0; i < length; i++)
    {
        struct json_object* value = json_object_array_get_idx(Object, i);

        if (i > 0)
        {
            PhAppendBytesBuilder2(StringBuilder, ",");
        }

        if (FlagOn(Flags, JSON_C_TO_STRING_PRETTY))
        {
            PhAppendBytesBuilder2(StringBuilder, "\n");
        }

        if ((Flags & JSON_C_TO_STRING_SPACED) && !(Flags & JSON_C_TO_STRING_PRETTY))
        {
            PhAppendBytesBuilder2(StringBuilder, " ");
        }

        PhJsonObjectToJsonStringIndent(StringBuilder, Level + 1, Flags);

        if (value == NULL) // Should not happen in json-c arrays
        {
             PhAppendBytesBuilder2(StringBuilder, "null");
        }
        else
        {
            if (!PhJsonObjectToString(StringBuilder, value, Level + 1, Flags))
                return FALSE;
        }
    }

    if (FlagOn(Flags, JSON_C_TO_STRING_PRETTY) && length > 0)
    {
        PhAppendBytesBuilder2(StringBuilder, "\n");
        PhJsonObjectToJsonStringIndent(StringBuilder, Level, Flags);
    }

    if (FlagOn(Flags, JSON_C_TO_STRING_SPACED) && !(Flags & JSON_C_TO_STRING_PRETTY))
        PhAppendBytesBuilder2(StringBuilder, " ]");
    else
        PhAppendBytesBuilder2(StringBuilder, "]");

    return TRUE;
}

/**
 * Serializes a JSON value to a string builder.
 *
 * \param StringBuilder A bytes builder.
 * \param Object A JSON value.
 * \param Level The current indentation level.
 * \param Flags JSON_C_TO_STRING_* flags.
 * \return TRUE if successful, otherwise FALSE.
 */
BOOLEAN PhJsonObjectToString(
    _In_ PPH_BYTES_BUILDER StringBuilder,
    _In_ PVOID Object,
    _In_ ULONG Level,
    _In_ ULONG Flags
    )
{
    switch (json_object_get_type(Object))
    {
    case json_type_null:
        {
            PhAppendBytesBuilder2(StringBuilder, "null");
        }
        break;
    case json_type_boolean:
        {
            if (json_object_get_boolean(Object))
                PhAppendBytesBuilder2(StringBuilder, "true");
            else
                PhAppendBytesBuilder2(StringBuilder, "false");
        }
        break;
    case json_type_double:
        {
            SIZE_T returnLength;
            CHAR formatBuffer[_CVTBUFSIZE + 1];

            if (NT_SUCCESS(PhFormatDoubleToUtf8(
                json_object_get_double(Object),
                FormatStandardForm,
                -1,
                formatBuffer,
                sizeof(formatBuffer),
                &returnLength
                )))
            {
                PH_BYTESREF stringFormat;

                stringFormat.Buffer = formatBuffer;
                stringFormat.Length = returnLength;

                PhAppendBytesBuilder(StringBuilder, &stringFormat);
            }
        }
        break;
    case json_type_int:
        {
            SIZE_T returnLength;
            CHAR formatBuffer[65];

            if (NT_SUCCESS(PhIntegerToUtf8Buffer(
                json_object_get_int64(Object),
                10,
                TRUE,
                formatBuffer,
                sizeof(formatBuffer),
                &returnLength
                )))
            {
                PH_BYTESREF stringFormat;

                stringFormat.Buffer = formatBuffer;
                stringFormat.Length = returnLength;

                PhAppendBytesBuilder(StringBuilder, &stringFormat);
            }
        }
        break;
    case json_type_object:
        {
            return PhInternalJsonObjectObjectToString(StringBuilder, Object, Level, Flags);
        }
        break;
    case json_type_array:
        {
            return PhInternalJsonObjectArrayToString(StringBuilder, Object, Level, Flags);
        }
        break;
    case json_type_string:
        {
            PhAppendBytesBuilder2(StringBuilder, "\"");
            PhJsonObjectToJsonStringEscape(
                StringBuilder,
                json_object_get_string(Object),
                (size_t)json_object_get_string_len(Object),
                Flags
                );
            PhAppendBytesBuilder2(StringBuilder, "\"");
        }
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

/**
 * Serializes a JSON value to a UTF-8 string.
 *
 * \param Object A JSON value.
 * \param Flags JSON_C_TO_STRING_* flags.
 * \return The JSON string, or NULL on failure.
 */
PPH_BYTES PhJsonObjectToJsonString(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PH_BYTES_BUILDER stringBuilder;

    PhInitializeBytesBuilder(&stringBuilder, 25 * 1000);

    if (PhJsonObjectToString(&stringBuilder, Object, 0, Flags))
    {
        return PhFinalBytesBuilderBytes(&stringBuilder);
    }

    PhDeleteBytesBuilder(&stringBuilder);
    return NULL;
}

/**
 * Writes a buffer to a file, replacing any existing file.
 *
 * \param FileName The file name.
 * \param Buffer The buffer to write.
 * \param BufferLength The length of the buffer, in bytes.
 * \return Successful or errant status.
 */
static NTSTATUS PhpSaveBufferToFile(
    _In_ PCPH_STRINGREF FileName,
    _In_reads_bytes_(BufferLength) PVOID Buffer,
    _In_ ULONG BufferLength
    )
{
    NTSTATUS status;
    HANDLE fileHandle;
    LARGE_INTEGER allocationSize;

    allocationSize.QuadPart = BufferLength;

    status = PhCreateFileEx(
        &fileHandle,
        FileName,
        FILE_GENERIC_WRITE,
        NULL,
        &allocationSize,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_DELETE,
        FILE_OVERWRITE_IF,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhWriteFile(
        fileHandle,
        Buffer,
        BufferLength,
        NULL,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PhFlushBuffersFile(fileHandle);
    }

    NtClose(fileHandle);

    return status;
}

/**
 * Serializes a JSON object and saves it to a file.
 *
 * \param FileName The file name.
 * \param Object A JSON object.
 * \param Flags PH_JSON_TO_STRING_* flags.
 * \return Successful or errant status.
 * \remarks The content is written to a temporary file which is then renamed over the target file.
 * If the rename fails, the content is written directly to the target file.
 */
NTSTATUS PhSaveJsonObjectToFile(
    _In_ PCPH_STRINGREF FileName,
    _In_ PVOID Object,
    _In_opt_ ULONG Flags
    )
{
    static CONST PH_STRINGREF extension = PH_STRINGREF_INIT(L".backup");
    NTSTATUS status;
    ULONG json_flags = 0;
    HANDLE fileHandle = NULL;
    PPH_STRING fileName;
    IO_STATUS_BLOCK ioStatusBlock;
    LARGE_INTEGER allocationSize;
    PPH_BYTES jsonStringUtf8;
    //SIZE_T json_length;
    //PCSTR json_string;

    json_flags = 0;
    PhMapFlags1(&json_flags, Flags, PhJsonFormatFlagMappings, RTL_NUMBER_OF(PhJsonFormatFlagMappings));

    jsonStringUtf8 = PhJsonObjectToJsonString(Object, json_flags);

    //json_string = json_object_to_json_string_length(
    //    Object,
    //    json_flags,
    //    &json_length
    //    );

    if (!jsonStringUtf8 || jsonStringUtf8->Length == 0)
        return STATUS_UNSUCCESSFUL;

    // Preallocate the file size.

    allocationSize.QuadPart = jsonStringUtf8->Length;

    // Create the directory if it does not exist.

    status = PhCreateDirectoryFullPath(FileName);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Create a temporary filename.

    fileName = PhGetBaseNameChangeExtension(FileName, &extension);

    // Create the temporary file.

    status = PhCreateFileEx(
        &fileHandle,
        &fileName->sr,
        FILE_GENERIC_WRITE | DELETE,
        NULL,
        &allocationSize,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_NONE,
        FILE_OVERWRITE_IF,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    // Cleanup the temporary filename.

    PhDereferenceObject(fileName);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Write the buffer to the temporary file.

    status = NtWriteFile(
        fileHandle,
        NULL,
        NULL,
        NULL,
        &ioStatusBlock,
        (PVOID)jsonStringUtf8->Buffer,
        (ULONG)jsonStringUtf8->Length,
        NULL,
        NULL
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Flush the temporary file.

    PhFlushBuffersFile(fileHandle);

    // Atomically update the target file:
    // https://learn.microsoft.com/en-us/windows/win32/fileio/deprecation-of-txf#applications-updating-a-single-file-with-document-like-data

    status = PhSetFileRename(
        fileHandle,
        NULL,
        TRUE,
        FileName
        );

    if (!NT_SUCCESS(status))
    {
        status = PhpSaveBufferToFile(
            FileName,
            (PVOID)jsonStringUtf8->Buffer,
            (ULONG)jsonStringUtf8->Length
            );
    }

CleanupExit:
    if (fileHandle)
    {
        NtClose(fileHandle);
    }

    if (jsonStringUtf8)
    {
        PhDereferenceObject(jsonStringUtf8);
    }

    return status;
}

// XML support

/**
 * Parses an XML string using opaque node values.
 *
 * \param String A null-terminated UTF-8 XML string.
 * \return The root XML node, or NULL on failure.
 */
static mxml_node_t* PhXmlLoadString(
    _In_ PCSTR String
    )
{
    mxml_options_t* options;
    mxml_node_t* currentNode;

    options = mxmlOptionsNew();
    mxmlOptionsSetTypeValue(options, MXML_TYPE_OPAQUE);

    currentNode = mxmlLoadString(NULL, options, String);

    mxmlOptionsDelete(options);

    return currentNode;
}

/**
 * Serializes an XML node to a UTF-8 string.
 *
 * \param XmlRootObject The XML node.
 * \param XmlSaveCallback An optional whitespace callback.
 * \return The XML string, or NULL on failure.
 */
static PPH_BYTES PhXmlSaveString(
    _In_ PVOID XmlRootObject,
    _In_opt_ mxml_ws_cb_t XmlSaveCallback
    )
{
    mxml_options_t* options;
    PPH_BYTES string;
    char* buffer;

    options = mxmlOptionsNew();
    mxmlOptionsSetTypeValue(options, MXML_TYPE_OPAQUE);

    if (XmlSaveCallback)
    {
        mxmlOptionsSetWhitespaceCallback(options, XmlSaveCallback, NULL);
    }

    buffer = mxmlSaveAllocString(XmlRootObject, options);
    mxmlOptionsDelete(options);

    if (!buffer)
        return NULL;

    string = PhCreateBytes(buffer);
    free(buffer);

    return string;
}

/**
 * Parses an XML string.
 *
 * \param String A null-terminated UTF-8 XML string.
 * \return The root XML element, or NULL if parsing failed or the root node is not an element.
 * Call PhFreeXmlObject() when you no longer need it.
 */
PVOID PhLoadXmlObjectFromString(
    _In_ PCSTR String
    )
{
    mxml_node_t* currentNode;

    if (currentNode = PhXmlLoadString(String))
    {
        if (mxmlGetType(currentNode) == MXML_TYPE_ELEMENT)
        {
            return currentNode;
        }

        mxmlDelete(currentNode);
    }

    return NULL;
}

/**
 * Parses an XML string.
 *
 * \param String A null-terminated UTF-8 XML string.
 * \return The root XML node, or NULL on failure. Call PhFreeXmlObject() when you no longer need it.
 */
PVOID PhLoadXmlObjectFromString2(
    _In_ PCSTR String
    )
{
    mxml_node_t* currentNode;

    if (currentNode = PhXmlLoadString(String))
    {
        return currentNode;
    }

    return NULL;
}

/**
 * Loads and parses an XML file.
 *
 * \param FileName The file name.
 * \param XmlRootObject A variable which receives the root XML node.
 * Call PhFreeXmlObject() when you no longer need it.
 * \return Successful or errant status.
 */
NTSTATUS PhLoadXmlObjectFromFile(
    _In_ PCPH_STRINGREF FileName,
    _Out_opt_ PVOID* XmlRootObject
    )
{
    NTSTATUS status;
    HANDLE fileHandle;
    LARGE_INTEGER fileSize;
    PPH_BYTES fileContent;
    mxml_node_t* currentNode = NULL;

    status = PhCreateFile(
        &fileHandle,
        FileName,
        FILE_GENERIC_READ,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
        );

    if (!NT_SUCCESS(status))
        return status;

    if (NT_SUCCESS(PhGetFileSize(fileHandle, &fileSize)) && PhLargeIntegerEqualToZero(fileSize))
    {
        // A blank file is OK.
        NtClose(fileHandle);
        return STATUS_END_OF_FILE;
    }

    if (NT_SUCCESS(status = PhGetFileText(&fileContent, fileHandle, FALSE)))
    {
        currentNode = PhXmlLoadString(fileContent->Buffer);
        PhDereferenceObject(fileContent);
    }

    NtClose(fileHandle);

    if (currentNode)
    {
        if (mxmlGetType(currentNode) == MXML_TYPE_ELEMENT)
        {
            if (XmlRootObject)
                *XmlRootObject = currentNode;

            return STATUS_SUCCESS;
        }

        mxmlDelete(currentNode);
    }

    return STATUS_FILE_CORRUPT_ERROR;
}

/**
 * Serializes an XML node and saves it to a file.
 *
 * \param FileName The file name.
 * \param XmlRootObject The XML node.
 * \param XmlSaveCallback An optional whitespace callback (mxml_ws_cb_t).
 * \return Successful or errant status.
 * \remarks The content is written to a temporary file which is then renamed over the target file.
 * If the rename fails, the content is written directly to the target file.
 */
NTSTATUS PhSaveXmlObjectToFile(
    _In_ PCPH_STRINGREF FileName,
    _In_ PVOID XmlRootObject,
    _In_opt_ PVOID XmlSaveCallback
    )
{
    static CONST PH_STRINGREF extension = PH_STRINGREF_INIT(L".tmp");
    NTSTATUS status;
    PPH_STRING fileName;
    HANDLE fileHandle = NULL;
    LARGE_INTEGER allocationSize;
    PPH_BYTES string;

    string = PhXmlSaveString(XmlRootObject, (mxml_ws_cb_t)XmlSaveCallback);

    if (!string)
    {
        status = STATUS_UNSUCCESSFUL;
        goto CleanupExit;
    }

    allocationSize.QuadPart = string->Length;

    // Create the directory if it does not exist.

    status = PhCreateDirectoryFullPath(FileName);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Create a temporary filename.

    fileName = PhGetBaseNameChangeExtension(FileName, &extension);

    // Create the temporary file.

    status = PhCreateFileEx(
        &fileHandle,
        &fileName->sr,
        FILE_GENERIC_WRITE | DELETE,
        NULL,
        &allocationSize,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_NONE,
        FILE_OVERWRITE_IF,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
        NULL
        );

    // Cleanup the temporary filename.

    PhDereferenceObject(fileName);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Write the buffer to the temporary file.

    status = PhWriteFile(
        fileHandle,
        (PVOID)string->Buffer,
        (ULONG)string->Length,
        NULL,
        NULL
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Flush the temporary file.

    PhFlushBuffersFile(fileHandle);

    // Atomically update the target file:
    // https://learn.microsoft.com/en-us/windows/win32/fileio/deprecation-of-txf#applications-updating-a-single-file-with-document-like-data

    status = PhSetFileRename(
        fileHandle,
        NULL,
        TRUE,
        FileName
        );

    if (!NT_SUCCESS(status))
    {
        status = PhpSaveBufferToFile(
            FileName,
            (PVOID)string->Buffer,
            (ULONG)string->Length
            );
    }

CleanupExit:
    if (fileHandle)
    {
        NtClose(fileHandle);
    }

    if (string)
    {
        PhDereferenceObject(string);
    }

    return status;
}

/**
 * Frees an XML node and its children.
 *
 * \param XmlRootObject The XML node.
 */
VOID PhFreeXmlObject(
    _In_ PVOID XmlRootObject
    )
{
    mxmlDelete(XmlRootObject);
}

/**
 * Finds the XML element at the specified path.
 *
 * \param XmlNodeObject The XML node to search.
 * \param Path The element path, for example "a/b/c".
 * \return The XML element, or NULL if no element was found.
 */
PVOID PhGetXmlObject(
    _In_ PVOID XmlNodeObject,
    _In_ PCSTR Path
    )
{
    mxml_node_t* currentNode;
    mxml_node_t* realNode;

    if (currentNode = mxmlFindPath(XmlNodeObject, Path))
    {
        if (realNode = mxmlGetParent(currentNode))
            return realNode;

        return currentNode;
    }

    return NULL;
}

/**
 * Creates an XML element node.
 *
 * \param ParentNode An optional parent node.
 * \param Name The name of the element.
 * \return The new XML node.
 */
PVOID PhCreateXmlNode(
    _In_opt_ PVOID ParentNode,
    _In_ PCSTR Name
    )
{
    return mxmlNewElement(ParentNode, Name);
}

/**
 * Creates an XML opaque (text) node.
 *
 * \param ParentNode An optional parent node.
 * \param Value The text of the node.
 * \return The new XML node.
 */
PVOID PhCreateXmlOpaqueNode(
    _In_opt_ PVOID ParentNode,
    _In_ PCSTR Value
    )
{
    return mxmlNewOpaque(ParentNode, Value);
}

/**
 * Finds an XML element, descending into child nodes.
 *
 * \param XmlNodeObject The node at which to start the search.
 * \param XmlTopObject The top node of the search.
 * \param Element An optional element name to match.
 * \param Attribute An optional attribute name to match.
 * \param Value An optional attribute value to match.
 * \return The XML element, or NULL if no element was found.
 */
PVOID PhFindXmlObject(
    _In_ PVOID XmlNodeObject,
    _In_opt_ PVOID XmlTopObject,
    _In_opt_ PCSTR Element,
    _In_opt_ PCSTR Attribute,
    _In_opt_ PCSTR Value
    )
{
    return mxmlFindElement(XmlNodeObject, XmlTopObject, Element, Attribute, Value, MXML_DESCEND_ALL);
}

/**
 * Retrieves the first child of an XML node.
 *
 * \param XmlNodeObject The XML node.
 * \return The first child node, or NULL if the node has no children.
 */
PVOID PhGetXmlNodeFirstChild(
    _In_ PVOID XmlNodeObject
    )
{
    return mxmlGetFirstChild(XmlNodeObject);
}

/**
 * Retrieves the next sibling of an XML node.
 *
 * \param XmlNodeObject The XML node.
 * \return The next sibling node, or NULL if there are no more siblings.
 */
PVOID PhGetXmlNodeNextChild(
    _In_ PVOID XmlNodeObject
    )
{
    return mxmlGetNextSibling(XmlNodeObject);
}

/**
 * Retrieves the opaque text of an XML node.
 *
 * \param XmlNodeObject The XML node.
 * \return The text of the node, or an empty string if the node has no opaque text.
 */
PPH_STRING PhGetXmlNodeOpaqueText(
    _In_ PVOID XmlNodeObject
    )
{
    PCSTR string;

    if (string = mxmlGetOpaque(XmlNodeObject))
    {
        return PhConvertUtf8ToUtf16(string);
    }
    else
    {
        return PhReferenceEmptyString();
    }
}

/**
 * Retrieves the element name of an XML node.
 *
 * \param XmlNodeObject The XML node.
 * \return The element name, or NULL if the node is not an element.
 */
PCSTR PhGetXmlNodeElementText(
    _In_ PVOID XmlNodeObject
    )
{
    return mxmlGetElement(XmlNodeObject);
}

/**
 * Retrieves the CDATA text of an XML node.
 *
 * \param XmlNodeObject The XML node.
 * \return The CDATA text, or NULL if the node is not a CDATA node.
 */
PCSTR PhGetXmlNodeCDATAText(
    _In_ PVOID XmlNodeObject
    )
{
    return mxmlGetCDATA(XmlNodeObject);
}

/**
 * Retrieves the value of an attribute of an XML element.
 *
 * \param XmlNodeObject The XML element.
 * \param AttributeName The name of the attribute.
 * \return The attribute value, or NULL if the attribute does not exist.
 */
PPH_STRING PhGetXmlNodeAttributeText(
    _In_ PVOID XmlNodeObject,
    _In_ PCSTR AttributeName
    )
{
    PCSTR string;

    if (string = mxmlElementGetAttr(XmlNodeObject, AttributeName))
    {
        return PhConvertUtf8ToUtf16(string);
    }

    return NULL;
}

/**
 * Retrieves an attribute of an XML element by index.
 *
 * \param XmlNodeObject The XML element.
 * \param Index The index of the attribute.
 * \param AttributeName A variable which receives the name of the attribute.
 * \return The attribute value, or NULL if the index is out of range.
 */
PCSTR PhGetXmlNodeAttributeByIndex(
    _In_ PVOID XmlNodeObject,
    _In_ SIZE_T Index,
    _Out_ PCSTR* AttributeName
    )
{
    return mxmlElementGetAttrByIndex(XmlNodeObject, Index, AttributeName);
}

/**
 * Sets the value of an attribute of an XML element.
 *
 * \param XmlNodeObject The XML element.
 * \param Name The name of the attribute.
 * \param Value The value of the attribute.
 */
VOID PhSetXmlNodeAttributeText(
    _In_ PVOID XmlNodeObject,
    _In_ PCSTR Name,
    _In_ PCSTR Value
    )
{
    mxmlElementSetAttr(XmlNodeObject, Name, Value);
}

/**
 * Retrieves the number of attributes of an XML element.
 *
 * \param XmlNodeObject The XML element.
 * \return The number of attributes.
 */
SIZE_T PhGetXmlNodeAttributeCount(
    _In_ PVOID XmlNodeObject
    )
{
    return mxmlElementGetAttrCount(XmlNodeObject);
}

typedef _Function_class_(PH_ENUM_XML_NODE_CALLBACK)
BOOLEAN NTAPI PH_ENUM_XML_NODE_CALLBACK(
    _In_ PVOID XmlNodeObject,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_XML_NODE_CALLBACK* PPH_ENUM_XML_NODE_CALLBACK;

/**
 * Enumerates the child nodes of an XML node.
 *
 * \param XmlNodeObject The XML node.
 * \param Callback A callback function invoked for each child node. Return TRUE from the callback to stop enumeration.
 * \param Context A user-defined value to pass to the callback function.
 * \return TRUE.
 */
BOOLEAN PhEnumXmlNode(
    _In_ PVOID XmlNodeObject,
    _In_ PPH_ENUM_XML_NODE_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PVOID currentNode;

    currentNode = PhGetXmlNodeFirstChild(XmlNodeObject);

    while (currentNode)
    {
        if (Callback(currentNode, Context))
            break;

        currentNode = PhGetXmlNodeNextChild(currentNode);
    }

    return TRUE;
}

/**
 * Retrieves the XML interface.
 *
 * \param Version The requested interface version.
 * \return The XML interface, or NULL if the requested version is not supported.
 */
PPH_XML_INTERFACE PhGetXmlInterface(
    _In_ ULONG Version
    )
{
    static PH_XML_INTERFACE PhXmlInterface =
    {
        PH_XML_INTERFACE_VERSION,
        PhLoadXmlObjectFromString,
        PhLoadXmlObjectFromFile,
        PhSaveXmlObjectToFile,
        PhFreeXmlObject,
        PhGetXmlObject,
        PhCreateXmlNode,
        PhCreateXmlOpaqueNode,
        PhFindXmlObject,
        PhGetXmlNodeFirstChild,
        PhGetXmlNodeNextChild,
        PhGetXmlNodeOpaqueText,
        PhGetXmlNodeElementText,
        PhGetXmlNodeAttributeText,
        PhGetXmlNodeAttributeByIndex,
        PhSetXmlNodeAttributeText,
        PhGetXmlNodeAttributeCount
    };

    if (Version < PH_XML_INTERFACE_VERSION)
        return NULL;

    return &PhXmlInterface;
}

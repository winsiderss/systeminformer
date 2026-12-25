/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     jxy-s   2025-2026
 *
 */

#include <kphlibbase.h>
#include <kphringbuff.h>

/**
 * \brief Processes the ring buffer.
 *
 * \details The callback routine will continue to be invoked with new buffers
 * as long as the callback routine returns FALSE. Control is returned to the
 * caller once the callback routine returns TRUE or if there are no more buffer
 * to process.
 *
 * When KphRingDrained is returned the ring remains marked as processing and the
 * producer does not signal the event for new buffers. The caller may wait for a
 * short time to let more buffers accumulate but must call this routine again.
 * Only wait indefinitely on the event when KphRingIdle is returned.
 *
 * \param[in] Ring Pointer to the user ring buffer block.
 * \param[in] Callback Routine to process the ring buffer entries. The routine
 * should return FALSE to continue to processing, otherwise TRUE to stop.
 * \param[in] Context The context to pass to the callback routine.
 *
 * \return KphRingMore if there are more buffers to process, KphRingDrained if
 * buffers were processed and there are no more, KphRingIdle if there were none.
 */
KPH_RING_RESULT KphProcessRingBuffer(
    _In_ PKPH_RING_BUFFER_USER Ring,
    _In_ PKPH_RING_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    BOOLEAN more;
    BOOLEAN processed;
    ULONG consumerPos;
    ULONG producerPos;
    PKPH_RING_HEADER headerPointer;
    KPH_RING_HEADER header;

    more = TRUE;
    processed = FALSE;

    WriteULongRelease(&Ring->Consumer->Processing, TRUE);

    consumerPos = ReadULongAcquire(&Ring->Consumer->Position);
    producerPos = consumerPos;

    for (BOOLEAN done = FALSE; !done; NOTHING)
    {
        PVOID buffer;

        producerPos = ReadULongAcquire(&Ring->Producer->Position);

        if (consumerPos == producerPos)
        {
            more = FALSE;
            goto Exit;
        }

        headerPointer = Add2Ptr(Ring->Producer->Buffer, consumerPos);

        header.Value = ReadULong64Acquire(&headerPointer->Value);

        if (header.Reset)
        {
            //
            // Producer wrapped, reset to start.
            //
            WriteULongRelease(&Ring->Consumer->Position, 0);
            consumerPos = 0;
            continue;
        }

        //
        // Check if the producer is busy at this position. If it is then it
        // hasn't committed or discarded this region yet.
        //
        if (header.Busy)
        {
            more = FALSE;
            goto Exit;
        }

        consumerPos += KPH_RING_BUFFER_HEADER_SIZE;
        consumerPos += (ULONG)header.Length;
        consumerPos += (ULONG)header.Alignment;

        if (!header.Discard)
        {
            buffer = Add2Ptr(headerPointer, KPH_RING_BUFFER_HEADER_SIZE);
            done = Callback(Context, buffer, (ULONG)header.Length);
        }

        WriteULongRelease(&Ring->Consumer->Position, consumerPos);
        processed = TRUE;
    }

Exit:

    if (!more && processed)
    {
        return KphRingDrained;
    }

    InterlockedExchange((LONG*)&Ring->Consumer->Processing, FALSE);

    if (!more)
    {
        if (producerPos != ReadULongAcquire(&Ring->Producer->Position))
        {
            more = TRUE;
        }
        else if (consumerPos != producerPos)
        {
            headerPointer = Add2Ptr(Ring->Producer->Buffer, consumerPos);

            header.Value = ReadULong64Acquire(&headerPointer->Value);

            if (!header.Busy)
            {
                more = TRUE;
            }
        }
    }

    return (more ? KphRingMore : KphRingIdle);
}

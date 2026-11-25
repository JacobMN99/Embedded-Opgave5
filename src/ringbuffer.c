/**
 * @file ringbuffer.c
 * @author jma
 * @date 2026-11-23
 * @brief Ring buffer for bytes with one producer (an ISR) and one consumer (the main loop)
 */
#include "ringbuffer/ringbuffer.h"

void RingBuffer_Init(RingBuffer_t *Buffer)
{
    for (uint8_t i = 0; i < RINGBUFFER_SIZE; i++)
    {
        Buffer->Data[i] = 0;
    }
    Buffer->Head = 0;
    Buffer->Tail = 0;
}

uint8_t RingBuffer_Put(RingBuffer_t *Buffer, uint8_t Value)
{
    uint8_t Head = Buffer->Head;
    uint8_t NextHead = (uint8_t)((Head + 1) & RINGBUFFER_MASK);

    if (NextHead == Buffer->Tail)
    {
        return 0;   // Full: Head would overtake Tail -> buffer overrun
    }

    Buffer->Data[Head] = Value;
    Buffer->Head = NextHead;   // Head is moved last, so the byte is in place before the consumer can see it
    return 1;
}

uint8_t RingBuffer_Get(RingBuffer_t *Buffer, uint8_t *Value)
{
    uint8_t Tail = Buffer->Tail;

    if (Tail == Buffer->Head)
    {
        return 0;   // Empty
    }

    *Value = Buffer->Data[Tail];
    Buffer->Tail = (uint8_t)((Tail + 1) & RINGBUFFER_MASK);   // Moved last, so the slot is not reused before it is read
    return 1;
}

uint8_t RingBuffer_Count(const RingBuffer_t *Buffer)
{
    return (uint8_t)((Buffer->Head - Buffer->Tail) & RINGBUFFER_MASK);
}

void RingBuffer_Flush(RingBuffer_t *Buffer)
{
    Buffer->Tail = Buffer->Head;
}

void RingBuffer_GetLatest(const RingBuffer_t *Buffer, uint8_t *Dest, uint8_t Count)
{
    uint8_t Head = Buffer->Head;   // Read once, so all bytes are taken from the same point in time

    for (uint8_t i = 0; i < Count; i++)
    {
        Dest[i] = Buffer->Data[(uint8_t)(Head - Count + i) & RINGBUFFER_MASK];
    }
}

/**
 * @file ringbuffer.c
 * @author jma
 * @date 2026-11-30
 * @brief Byte ring buffer with one producer and one consumer
 */
#include "ringbuffer/ringbuffer.h"

void RingBuffer_Init(RingBuffer_t *Buffer, uint8_t *Storage, uint8_t Size)
{
    Buffer->Data = Storage;
    Buffer->Mask = (uint8_t)(Size - 1);
    Buffer->Head = 0;
    Buffer->Tail = 0;
}

uint8_t RingBuffer_Put(RingBuffer_t *Buffer, uint8_t Value)
{
    uint8_t Head = Buffer->Head;
    uint8_t NextHead = (uint8_t)((Head + 1) & Buffer->Mask);

    if (NextHead == Buffer->Tail)
    {
        return 0;   // Full
    }

    // The data is written BEFORE Head is moved, so the reader never sees a byte that is not there yet
    Buffer->Data[Head] = Value;
    Buffer->Head = NextHead;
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
    Buffer->Tail = (uint8_t)((Tail + 1) & Buffer->Mask);
    return 1;
}

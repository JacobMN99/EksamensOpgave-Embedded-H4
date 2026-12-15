/**
 * @file ringbuffer.h
 * @author jma
 * @date 2026-11-30
 * @brief Byte ring buffer with one producer and one consumer (fx an ISR and the main loop)
 *
 * Head and Tail are 8 bit, so they are read and written in one instruction and
 * no interrupt lock is needed as long as only one side writes each of them:
 *   Put() only writes Head, Get() only writes Tail.
 * The size must be a power of 2 (2, 4, 8 ... 128). One place is always kept free,
 * so a buffer of size N holds N - 1 bytes.
 */
#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <stdint.h>

typedef struct
{
    uint8_t *Data;           // Points to the storage array given to RingBuffer_Init()
    uint8_t Mask;            // Size - 1 (used instead of modulo)
    volatile uint8_t Head;   // Next place to write
    volatile uint8_t Tail;   // Next place to read
} RingBuffer_t;

// Size must be a power of 2 and max. 128
void RingBuffer_Init(RingBuffer_t *Buffer, uint8_t *Storage, uint8_t Size);

// Returns 1 if the byte was put in the buffer, 0 if the buffer is full
uint8_t RingBuffer_Put(RingBuffer_t *Buffer, uint8_t Value);

// Returns 1 and the oldest byte in *Value, or 0 if the buffer is empty
uint8_t RingBuffer_Get(RingBuffer_t *Buffer, uint8_t *Value);

#endif // RINGBUFFER_H

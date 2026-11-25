/**
 * @file ringbuffer.h
 * @author jma
 * @date 2026-11-23
 * @brief Ring buffer for bytes with one producer (an ISR) and one consumer (the main loop)
 *
 * The producer writes at Head, the consumer reads at Tail:
 *
 *     Tail                 Head
 *      v                    v
 *   [ . | 7 | 8 | 9 | 10 | . | . | . ]   <- 4 bytes waiting
 *
 * One slot is always kept empty, so Head == Tail means "empty" and
 * Head + 1 == Tail means "full". The buffer can therefore hold RINGBUFFER_SIZE - 1 bytes.
 *
 * Only the producer changes Head, and only the consumer changes Tail. Both are 8 bit,
 * so they are read and written in one instruction. That makes it safe to share the
 * buffer between an ISR and the main loop without disabling interrupts.
 */
#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <stdint.h>

// Must be a power of 2 (2, 4, 8, ..., 128), because the index wraps around using "& (size - 1)"
#define RINGBUFFER_SIZE 64
#define RINGBUFFER_MASK (RINGBUFFER_SIZE - 1)

#if (RINGBUFFER_SIZE & RINGBUFFER_MASK) != 0 || RINGBUFFER_SIZE > 128
#error "RINGBUFFER_SIZE must be a power of 2 and at most 128"
#endif

typedef struct
{
    volatile uint8_t Data[RINGBUFFER_SIZE];
    volatile uint8_t Head;   // Next free slot. Changed only by the producer.
    volatile uint8_t Tail;   // Oldest unread byte. Changed only by the consumer.
} RingBuffer_t;

// Empties the buffer and clears the data. Call before interrupts use the buffer.
void RingBuffer_Init(RingBuffer_t *Buffer);

// Producer: puts a byte at Head. Returns 1 if OK, 0 if the buffer is full (buffer overrun).
uint8_t RingBuffer_Put(RingBuffer_t *Buffer, uint8_t Value);

// Consumer: takes the oldest byte from Tail. Returns 1 if there was a byte, 0 if empty.
uint8_t RingBuffer_Get(RingBuffer_t *Buffer, uint8_t *Value);

// Number of bytes waiting in the buffer
uint8_t RingBuffer_Count(const RingBuffer_t *Buffer);

// Consumer: throws away all waiting bytes (Tail is moved up to Head)
void RingBuffer_Flush(RingBuffer_t *Buffer);

// Copies the last Count bytes put in the buffer to Dest, oldest first.
// The bytes are copied even if they have already been read.
void RingBuffer_GetLatest(const RingBuffer_t *Buffer, uint8_t *Dest, uint8_t Count);

#endif // RINGBUFFER_H

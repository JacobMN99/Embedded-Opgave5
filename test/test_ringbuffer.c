/**
 * @file test_ringbuffer.c
 * @brief Unit tests for ringbuffer.c (compiled unchanged from src/)
 *
 * RB-01 .. RB-09 test the functions one at a time and against a reference model.
 * RB-10 runs a real producer thread (plays the UART1 ISR) and a consumer thread
 * (plays the main loop) at the same time, to show that Head/Tail work without locks.
 */
#include "test_framework.h"
#include "ringbuffer/ringbuffer.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define CAPACITY (RINGBUFFER_SIZE - 1)

static RingBuffer_t Rb;

// Moves Head and Tail to Offset by putting and getting Offset bytes
static void MoveTo(uint8_t Offset)
{
    uint8_t Dummy;
    RingBuffer_Init(&Rb);
    for (uint8_t i = 0; i < Offset; i++)
    {
        RingBuffer_Put(&Rb, 0xEE);
        RingBuffer_Get(&Rb, &Dummy);
    }
}

static void Test_Init(void)
{
    uint8_t Value = 0x55;

    TEST_BEGIN("RB-01", "Init giver en tom buffer med nulstillede data");
    memset((void *)&Rb, 0xAA, sizeof(Rb));
    RingBuffer_Init(&Rb);
    CHECK_EQ(Rb.Head, 0);
    CHECK_EQ(Rb.Tail, 0);
    CHECK_EQ(RingBuffer_Count(&Rb), 0);
    CHECK_EQ(RingBuffer_Get(&Rb, &Value), 0);
    CHECK_EQ(Value, 0x55);   // Get must not write *Value when the buffer is empty
    for (int i = 0; i < RINGBUFFER_SIZE; i++)
    {
        CHECK_EQ(Rb.Data[i], 0);
    }
    TEST_END();
}

static void Test_PutGetOne(void)
{
    uint8_t Value = 0;

    TEST_BEGIN("RB-02", "Put og Get af en enkelt byte");
    RingBuffer_Init(&Rb);
    CHECK_EQ(RingBuffer_Put(&Rb, 42), 1);
    CHECK_EQ(RingBuffer_Count(&Rb), 1);
    CHECK_EQ(RingBuffer_Get(&Rb, &Value), 1);
    CHECK_EQ(Value, 42);
    CHECK_EQ(RingBuffer_Count(&Rb), 0);
    CHECK_EQ(RingBuffer_Get(&Rb, &Value), 0);
    TEST_END();
}

static void Test_Fifo(void)
{
    uint8_t Value;

    TEST_BEGIN("RB-03", "FIFO: 63 bytes kommer ud i samme raekkefoelge, Count passer hele vejen");
    RingBuffer_Init(&Rb);
    for (int i = 0; i < CAPACITY; i++)
    {
        CHECK_EQ(RingBuffer_Put(&Rb, (uint8_t)(100 + i)), 1);
        CHECK_EQ(RingBuffer_Count(&Rb), i + 1);
    }
    for (int i = 0; i < CAPACITY; i++)
    {
        CHECK_EQ(RingBuffer_Get(&Rb, &Value), 1);
        CHECK_EQ(Value, 100 + i);
        CHECK_EQ(RingBuffer_Count(&Rb), CAPACITY - 1 - i);
    }
    TEST_END();
}

static void Test_Full(void)
{
    uint8_t Value;

    TEST_BEGIN("RB-04", "Fuld buffer (overrun): byte 64 afvises, de 63 gemte er uroerte");
    RingBuffer_Init(&Rb);
    for (int i = 0; i < CAPACITY; i++)
    {
        RingBuffer_Put(&Rb, (uint8_t)i);
    }
    CHECK_EQ(RingBuffer_Count(&Rb), CAPACITY);
    CHECK_EQ(RingBuffer_Put(&Rb, 0xAB), 0);   // Head would overtake Tail
    CHECK_EQ(RingBuffer_Put(&Rb, 0xCD), 0);
    CHECK_EQ(RingBuffer_Count(&Rb), CAPACITY);
    for (int i = 0; i < CAPACITY; i++)
    {
        CHECK_EQ(RingBuffer_Get(&Rb, &Value), 1);
        CHECK_EQ(Value, i);
    }
    CHECK_EQ(RingBuffer_Get(&Rb, &Value), 0);   // The rejected bytes never show up
    TEST_END();

    TEST_BEGIN("RB-05", "Efter en Get paa fuld buffer er der plads til praecis en byte igen");
    RingBuffer_Init(&Rb);
    for (int i = 0; i < CAPACITY; i++)
    {
        RingBuffer_Put(&Rb, (uint8_t)i);
    }
    CHECK_EQ(RingBuffer_Get(&Rb, &Value), 1);
    CHECK_EQ(RingBuffer_Put(&Rb, 200), 1);
    CHECK_EQ(RingBuffer_Put(&Rb, 201), 0);
    TEST_END();
}

static void Test_WrapAtEveryOffset(void)
{
    uint8_t Value;

    TEST_BEGIN("RB-06", "Wrap-around: fyld, overrun og toem ved alle 64 start-positioner");
    for (int Offset = 0; Offset < RINGBUFFER_SIZE; Offset++)
    {
        MoveTo((uint8_t)Offset);
        for (int i = 0; i < CAPACITY; i++)
        {
            CHECK_EQ(RingBuffer_Put(&Rb, (uint8_t)(Offset + i)), 1);
        }
        CHECK_EQ(RingBuffer_Count(&Rb), CAPACITY);
        CHECK_EQ(RingBuffer_Put(&Rb, 0xFF), 0);
        CHECK(Rb.Head < RINGBUFFER_SIZE && Rb.Tail < RINGBUFFER_SIZE);
        for (int i = 0; i < CAPACITY; i++)
        {
            CHECK_EQ(RingBuffer_Get(&Rb, &Value), 1);
            CHECK_EQ(Value, (uint8_t)(Offset + i));
        }
        CHECK_EQ(RingBuffer_Count(&Rb), 0);
    }
    TEST_END();
}

static void Test_Flush(void)
{
    uint8_t Value;

    TEST_BEGIN("RB-07", "Flush smider ventende bytes vaek; bufferen virker bagefter");
    MoveTo(60);   // So the data wraps around the end of the array
    for (int i = 0; i < 10; i++)
    {
        RingBuffer_Put(&Rb, (uint8_t)i);
    }
    uint8_t HeadBefore = Rb.Head;
    RingBuffer_Flush(&Rb);
    CHECK_EQ(RingBuffer_Count(&Rb), 0);
    CHECK_EQ(Rb.Head, HeadBefore);   // Flush only moves Tail (consumer side)
    CHECK_EQ(Rb.Tail, HeadBefore);
    CHECK_EQ(RingBuffer_Get(&Rb, &Value), 0);
    CHECK_EQ(RingBuffer_Put(&Rb, 77), 1);
    CHECK_EQ(RingBuffer_Get(&Rb, &Value), 1);
    CHECK_EQ(Value, 77);
    TEST_END();
}

static void Test_GetLatest(void)
{
    uint8_t Latest[5];
    uint8_t Value;

    TEST_BEGIN("RB-08", "GetLatest: de 5 seneste bytes, aeldste foerst (ogsaa efter laesning, flush og wrap)");
    RingBuffer_Init(&Rb);
    RingBuffer_GetLatest(&Rb, Latest, 5);
    for (int i = 0; i < 5; i++)
    {
        CHECK_EQ(Latest[i], 0);   // Nothing received yet: 000 000 000 000 000
    }

    RingBuffer_Put(&Rb, 1);
    RingBuffer_Put(&Rb, 2);
    RingBuffer_Put(&Rb, 3);
    RingBuffer_GetLatest(&Rb, Latest, 5);
    CHECK_EQ(Latest[0], 0);
    CHECK_EQ(Latest[1], 0);
    CHECK_EQ(Latest[2], 1);
    CHECK_EQ(Latest[3], 2);
    CHECK_EQ(Latest[4], 3);

    // Already read bytes are still shown
    while (RingBuffer_Get(&Rb, &Value)) { }
    RingBuffer_GetLatest(&Rb, Latest, 5);
    CHECK_EQ(Latest[4], 3);

    // Across the end of the array
    MoveTo(62);
    for (int i = 10; i <= 16; i++)
    {
        RingBuffer_Put(&Rb, (uint8_t)i);
    }
    RingBuffer_Flush(&Rb);
    RingBuffer_GetLatest(&Rb, Latest, 5);
    for (int i = 0; i < 5; i++)
    {
        CHECK_EQ(Latest[i], 12 + i);
    }
    TEST_END();
}

// --------------------------------------------------------------------------------
// RB-09: model-based random test
// --------------------------------------------------------------------------------

static uint32_t RandomState = 12345;
static uint32_t NextRandom(void)
{
    RandomState = RandomState * 1103515245u + 12345u;   // Fixed seed: the run can be repeated
    return RandomState >> 8;
}

static void Test_RandomAgainstModel(void)
{
    // The reference model: a plain array queue with capacity 63, plus a history of every accepted byte
    static uint8_t ModelQueue[CAPACITY];
    static uint8_t History[256];
    int ModelStart = 0, ModelCount = 0, HistoryCount = 0;
    uint8_t Value, Latest[5];
    const int Operations = 2000000;

    TEST_BEGIN("RB-09", "2.000.000 tilfaeldige Put/Get/Flush/Count/GetLatest sammenlignet med en referencemodel");
    RingBuffer_Init(&Rb);
    memset(History, 0, sizeof(History));

    for (int Op = 0; Op < Operations; Op++)
    {
        uint32_t r = NextRandom() % 100;

        if (r < 50)   // Put (a bit more often than Get, so the buffer is often full)
        {
            uint8_t v = (uint8_t)NextRandom();
            uint8_t Ok = RingBuffer_Put(&Rb, v);
            CHECK_EQ(Ok, ModelCount < CAPACITY);
            if (ModelCount < CAPACITY)
            {
                ModelQueue[(ModelStart + ModelCount) % CAPACITY] = v;
                ModelCount++;
                History[HistoryCount++ & 0xFF] = v;
            }
        }
        else if (r < 95)   // Get
        {
            uint8_t Ok = RingBuffer_Get(&Rb, &Value);
            CHECK_EQ(Ok, ModelCount > 0);
            if (ModelCount > 0)
            {
                CHECK_EQ(Value, ModelQueue[ModelStart]);
                ModelStart = (ModelStart + 1) % CAPACITY;
                ModelCount--;
            }
        }
        else if (r < 96)   // Flush
        {
            RingBuffer_Flush(&Rb);
            ModelCount = 0;
        }
        else   // GetLatest
        {
            RingBuffer_GetLatest(&Rb, Latest, 5);
            if (HistoryCount >= 5)
            {
                for (int i = 0; i < 5; i++)
                {
                    CHECK_EQ(Latest[i], History[(HistoryCount - 5 + i) & 0xFF]);
                }
            }
        }
        CHECK_EQ(RingBuffer_Count(&Rb), ModelCount);
        if (FailuresInTest > 5)
        {
            printf("       Stopped after operation %d\n", Op);
            break;
        }
    }
    TEST_END();
}

// --------------------------------------------------------------------------------
// RB-10: two threads at the same time (producer = ISR, consumer = main loop)
// --------------------------------------------------------------------------------

#define STRESS_BYTES 20000000u

static RingBuffer_t SharedRb;
static volatile LONG ProducerDone;
static volatile uint8_t *Accepted;   // The bytes Put() accepted, in order (written by the producer only)
static volatile uint32_t AcceptedCount;
static uint32_t RejectedCount;
static int RetryOnFull;

static DWORD WINAPI ProducerThread(LPVOID Arg)
{
    (void)Arg;
    for (uint32_t i = 0; i < STRESS_BYTES; i++)
    {
        uint8_t v = (uint8_t)i;   // 0, 1, ..., 255, 0, ... like the PC program
        if (RingBuffer_Put(&SharedRb, v))
        {
            Accepted[AcceptedCount++] = v;
        }
        else if (RetryOnFull)
        {
            i--;   // Try the same byte again
        }
        else
        {
            RejectedCount++;   // Thrown away, as the real ISR does on overrun
        }
    }
    InterlockedExchange(&ProducerDone, 1);
    return 0;
}

static void RunStress(int Retry, uint32_t *Received, uint32_t *Mismatches, uint32_t *MaxSeenCount)
{
    uint8_t Value;
    uint32_t Index = 0;

    RingBuffer_Init(&SharedRb);
    ProducerDone = 0;
    AcceptedCount = 0;
    RejectedCount = 0;
    RetryOnFull = Retry;
    *Mismatches = 0;
    *MaxSeenCount = 0;

    HANDLE Thread = CreateThread(NULL, 0, ProducerThread, NULL, 0, NULL);

    // Consumer: like BufferProtocol_Service(), with a short pause now and then so the buffer also fills up
    for (;;)
    {
        uint8_t Count = RingBuffer_Count(&SharedRb);
        if (Count > *MaxSeenCount)
        {
            *MaxSeenCount = Count;
        }
        if (RingBuffer_Get(&SharedRb, &Value))
        {
            // The producer writes Accepted[i] after Put() returns, so wait for it before comparing
            while (AcceptedCount <= Index && !ProducerDone) { YieldProcessor(); }
            if (Value != Accepted[Index])
            {
                (*Mismatches)++;
            }
            Index++;
            if ((Index & 0x3FFF) == 0)
            {
                for (volatile int d = 0; d < 20000; d++) { }   // Busy main loop (e.g. writing to the display)
            }
        }
        else if (ProducerDone && RingBuffer_Count(&SharedRb) == 0)
        {
            break;
        }
    }
    WaitForSingleObject(Thread, INFINITE);
    CloseHandle(Thread);
    *Received = Index;
}

static void Test_TwoThreads(void)
{
    uint32_t Received, Mismatches, MaxSeen;

    Accepted = (volatile uint8_t *)malloc(STRESS_BYTES);

    TEST_BEGIN("RB-10a", "To samtidige traade, producer venter ved fuld buffer: 20 mio. bytes uden tab/fejl");
    RunStress(1, &Received, &Mismatches, &MaxSeen);
    printf("       modtaget=%u  forkerte=%u  max fyld=%u\n", Received, Mismatches, MaxSeen);
    CHECK_EQ(Received, STRESS_BYTES);
    CHECK_EQ(Mismatches, 0);
    CHECK(MaxSeen <= CAPACITY);
    for (uint32_t i = 0; i < Received; i += 9973)
    {
        CHECK_EQ(Accepted[i], (uint8_t)i);   // The exact sequence 0..255, 0..255, ...
    }
    TEST_END();

    TEST_BEGIN("RB-10b", "To samtidige traade, producer smider vaek ved fuld buffer (som ISR'en)");
    RunStress(0, &Received, &Mismatches, &MaxSeen);
    printf("       accepteret=%u  afvist (overrun)=%u  modtaget=%u  forkerte=%u  max fyld=%u\n",
           AcceptedCount, RejectedCount, Received, Mismatches, MaxSeen);
    CHECK_EQ(AcceptedCount + RejectedCount, STRESS_BYTES);
    CHECK(RejectedCount > 0);            // The test must actually have hit buffer overrun
    CHECK_EQ(Received, AcceptedCount);   // Everything accepted comes out ...
    CHECK_EQ(Mismatches, 0);             // ... in the same order, without duplicates
    CHECK(MaxSeen <= CAPACITY);
    TEST_END();

    free((void *)Accepted);
}

int main(void)
{
    printf("=== Ringbuffer (src/ringbuffer.c), RINGBUFFER_SIZE = %d, kapacitet = %d ===\n\n", RINGBUFFER_SIZE, CAPACITY);
    Test_Init();
    Test_PutGetOne();
    Test_Fifo();
    Test_Full();
    Test_WrapAtEveryOffset();
    Test_Flush();
    Test_GetLatest();
    Test_RandomAgainstModel();
    Test_TwoThreads();
    return TEST_SUMMARY("Ringbuffer");
}

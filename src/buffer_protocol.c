/**
 * @file buffer_protocol.c
 * @author jma
 * @date 2026-11-23
 * @brief Ring buffer test against the PC program (the "opposite party")
 *
 * BufferProtocol_OnReceivedByte() runs in the UART1 receive interrupt. It only changes
 * the state, puts bytes in the buffers and sets flags. Everything that has to be sent
 * is sent by BufferProtocol_Service() in the main loop, so UART0 is only written from one place.
 */
#include "buffer_protocol/buffer_protocol.h"
#include "ringbuffer/ringbuffer.h"
#include "uart/uart.h"
#include "ProjectDefines.h"  // USER_NAME

#include <stdio.h>
#include <avr/interrupt.h>

static RingBuffer_t RxBuffer;     // Received data bytes waiting to be echoed
static RingBuffer_t LostBuffer;   // Bytes lost on buffer overrun, waiting to be reported

static volatile BufferState_t State = BUFFER_STATE_WAIT_FOR_COLON;
static volatile uint8_t ExpectedByte = 0;      // The next number in the sequence
static volatile uint8_t HasExpectedByte = 0;   // 0 until the first data byte has been received

// Flags from the ISR to the main loop
static volatile uint8_t ResetRequest = 0;      // Throw away everything that has not been sent yet
static volatile uint8_t SendNameRequest = 0;   // Send ":Thor:"

// Statistics for the display
static volatile uint32_t ReceivedCount = 0;
static volatile uint16_t OverrunCount = 0;
static volatile uint16_t SyncErrorCount = 0;
static volatile uint8_t  MaxFill = 0;

void BufferProtocol_Init(void)
{
    RingBuffer_Init(&RxBuffer);
    RingBuffer_Init(&LostBuffer);
    State = BUFFER_STATE_WAIT_FOR_COLON;
    HasExpectedByte = 0;
    ResetRequest = 0;
    SendNameRequest = 0;
}

// ISR: goes back to the initial state. The main loop throws away the waiting bytes.
static void GoToInitialState(void)
{
    State = BUFFER_STATE_WAIT_FOR_COLON;
    HasExpectedByte = 0;
    ResetRequest = 1;
}

// ISR: a data byte has been received while the test is running
static void HandleDataByte(uint8_t Value)
{
    ExpectedByte = (uint8_t)(Value + 1);   // 255 + 1 wraps around to 0, just like the PC program
    HasExpectedByte = 1;
    ReceivedCount++;

    if (RingBuffer_Put(&RxBuffer, Value))
    {
        uint8_t Fill = RingBuffer_Count(&RxBuffer);
        if (Fill > MaxFill)
        {
            MaxFill = Fill;
        }
    }
    else
    {
        // Buffer overrun: Head would overtake Tail. The new byte is thrown away, so the
        // bytes already in the buffer are still sent in the right order, and it is reported.
        OverrunCount++;
        RingBuffer_Put(&LostBuffer, Value);   // If this buffer is also full, only the count is kept
    }
}

void BufferProtocol_OnReceivedByte(uint8_t ReceivedByte)
{
    switch (State)
    {
    case BUFFER_STATE_WAIT_FOR_COLON:
        if (ReceivedByte == PROTOCOL_CHAR_START)
        {
            State = BUFFER_STATE_WAIT_FOR_SEMICOLON;
            SendNameRequest = 1;
        }
        // All other bytes are ignored until the test is started
        break;

    case BUFFER_STATE_WAIT_FOR_SEMICOLON:
        if (ReceivedByte == PROTOCOL_CHAR_GO)
        {
            State = BUFFER_STATE_RUNNING;
            HasExpectedByte = 0;
        }
        else if (ReceivedByte == PROTOCOL_CHAR_START)
        {
            SendNameRequest = 1;   // The PC program starts again: send the name again
        }
        break;

    case BUFFER_STATE_RUNNING:
        if (HasExpectedByte && ReceivedByte != ExpectedByte)
        {
            // Not the next number in the sequence: check for control characters
            if (ReceivedByte == PROTOCOL_CHAR_SYNC_ERROR)
            {
                SyncErrorCount++;
                GoToInitialState();
                break;
            }
            if (ReceivedByte == PROTOCOL_CHAR_OVERRUN_ACK || ReceivedByte == PROTOCOL_CHAR_OVERRUN_ACK2)
            {
                GoToInitialState();
                break;
            }
            if (ReceivedByte == PROTOCOL_CHAR_START)
            {
                // The PC program has started a new test without '_' or '-' first
                GoToInitialState();
                State = BUFFER_STATE_WAIT_FOR_SEMICOLON;
                SendNameRequest = 1;
                break;
            }
            // Any other byte is treated as data, and the sequence continues from it
        }
        HandleDataByte(ReceivedByte);
        break;
    }
}

void BufferProtocol_Service(void)
{
    uint8_t Value;
    char Text[8];

    // 1) Back to the initial state: throw away what has not been sent yet.
    //    Only the consumer (here) moves Tail, so this is safe while the ISR is running.
    if (ResetRequest)
    {
        ResetRequest = 0;
        RingBuffer_Flush(&RxBuffer);
        RingBuffer_Flush(&LostBuffer);
    }

    // 2) ':' received -> send the user name on the other UART
    if (SendNameRequest)
    {
        SendNameRequest = 0;
        Uart0_PutString(":" USER_NAME ":");
    }

    // 3) Report bytes lost on buffer overrun as ";<byte>;"
    while (RingBuffer_Get(&LostBuffer, &Value))
    {
        snprintf(Text, sizeof(Text), ";%u;", Value);
        Uart0_PutString(Text);
    }

    // 4) Echo: take the bytes from the tail until the head is reached.
    //    The count is read first, so the loop ends even if the ISR keeps adding bytes,
    //    and the display still gets updated. The loop stops at once on a reset.
    uint8_t Count = RingBuffer_Count(&RxBuffer);
    while (Count-- > 0 && !ResetRequest && RingBuffer_Get(&RxBuffer, &Value))
    {
        Uart0_PutChar(Value);
    }
}

BufferState_t BufferProtocol_GetState(void)
{
    return State;
}

void BufferProtocol_GetStatus(BufferStatus_t *Status)
{
    RingBuffer_GetLatest(&RxBuffer, Status->Latest, BUFFER_PROTOCOL_LATEST_COUNT);

    // The counters are more than 8 bit, so interrupts are disabled while they are read
    uint8_t SavedSREG = SREG;
    cli();
    Status->State          = State;
    Status->ReceivedCount  = ReceivedCount;
    Status->OverrunCount   = OverrunCount;
    Status->SyncErrorCount = SyncErrorCount;
    Status->MaxFill        = MaxFill;
    SREG = SavedSREG;
}

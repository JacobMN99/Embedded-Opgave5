/**
 * @file main.c
 * @author jma
 * @date 2026-11-23
 * @brief Main function - Assignment 5: Ring buffer test + summary of assignments 1-4
 *
 *  - UART1 (CP2102) receives the data bytes into a ring buffer. After ':' the user
 *    name ":Thor:" is sent on UART0, and after ';' the ring buffer test starts.
 *    All bytes are sent back on UART0 (mEDBG). Buffer overrun is reported as ";<byte>;".
 *  - Button on PD2 (INT0): falling and rising edges are counted separately, and
 *    the LED on PB0 toggles on every press.
 *  - Timer 1: every second the LED on PB2 toggles and the display is updated.
 *  - The number of minutes is stored in EEPROM, so the time continues after a restart.
 *
 *  Display (8 lines of 21 characters):
 *    0  # DOWN INT: n          falling edge interrupts
 *    1  # UP INT: n            rising edge interrupts
 *    2  TIME: n S              seconds in total (including the time stored in EEPROM)
 *    3  000 001 002 003 004    the last 5 bytes put in the ring buffer
 *    4  RB: KOERER             state of the ring buffer test
 *    5  RX:n MAX:n             bytes received / highest ring buffer fill
 *    6  OVR:n SYNC:n           buffer overruns / sync errors from the PC program
 *    7  EMBEDDED STYRER !!!
 */
#include "timer/timer.h"
#include "uart/uart.h"
#include "external_interrupt/external_interrupt.h"
#include "display/ssd1306.h"
#include "ringbuffer/ringbuffer.h"
#include "buffer_protocol/buffer_protocol.h"
#include "runtime_storage/runtime_storage.h"

#include <stdio.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#define DISPLAY_COLUMNS 21   // 128 pixels / 6 pixels per character

// Display rows. One bit per row in DirtyRows means "must be redrawn".
enum
{
    ROW_FALLING = 0,
    ROW_RISING,
    ROW_TIME,
    ROW_LATEST,
    ROW_STATE,
    ROW_RECEIVED,
    ROW_ERRORS,
    ROW_TITLE
};

#define ROW_BIT(Row) ((uint8_t)(1 << (Row)))

static uint8_t  DirtyRows = 0xFF;   // All rows are drawn at startup
static uint16_t FallingEdges = 0;
static uint16_t RisingEdges = 0;
static uint32_t TotalSeconds = 0;

// Writes a text on a display row. The text is padded with spaces to the full width,
// so all characters from an older and longer text are overwritten.
static void WriteRow(uint8_t Row, const char *Text)
{
    char Line[DISPLAY_COLUMNS + 1];
    uint8_t Length = (uint8_t)strlen(Text);

    if (Length > DISPLAY_COLUMNS)
    {
        Length = DISPLAY_COLUMNS;
    }
    memcpy(Line, Text, Length);
    memset(&Line[Length], ' ', DISPLAY_COLUMNS - Length);
    Line[DISPLAY_COLUMNS] = '\0';

    Ssd1306_WriteString(0, Row, Line);
}

static const char *StateText(BufferState_t State)
{
    switch (State)
    {
    case BUFFER_STATE_WAIT_FOR_COLON:     return "RB: VENTER PAA :";
    case BUFFER_STATE_WAIT_FOR_SEMICOLON: return "RB: VENTER PAA ;";
    case BUFFER_STATE_RUNNING:            return "RB: KOERER";
    default:                              return "RB: ?";
    }
}

// Redraws ONE row that has changed. Writing a row takes about 3 ms, so only one row is
// written per round in the main loop. In between, the ring buffer is emptied.
static void UpdateNextDisplayRow(void)
{
    char Text[DISPLAY_COLUMNS + 1];
    BufferStatus_t Status;
    uint8_t Row = 0;

    if (DirtyRows == 0)
    {
        return;
    }
    while (!(DirtyRows & ROW_BIT(Row)))
    {
        Row++;
    }
    DirtyRows &= (uint8_t)~ROW_BIT(Row);

    BufferProtocol_GetStatus(&Status);

    switch (Row)
    {
    case ROW_FALLING:
        snprintf(Text, sizeof(Text), "# DOWN INT: %u", FallingEdges);
        break;
    case ROW_RISING:
        snprintf(Text, sizeof(Text), "# UP INT: %u", RisingEdges);
        break;
    case ROW_TIME:
        snprintf(Text, sizeof(Text), "TIME: %lu S", (unsigned long)TotalSeconds);
        break;
    case ROW_LATEST:
        snprintf(Text, sizeof(Text), "%03u %03u %03u %03u %03u",
                 Status.Latest[0], Status.Latest[1], Status.Latest[2],
                 Status.Latest[3], Status.Latest[4]);
        break;
    case ROW_STATE:
        snprintf(Text, sizeof(Text), "%s", StateText(Status.State));
        break;
    case ROW_RECEIVED:
        snprintf(Text, sizeof(Text), "RX:%lu MAX:%u", (unsigned long)Status.ReceivedCount, Status.MaxFill);
        break;
    case ROW_ERRORS:
        snprintf(Text, sizeof(Text), "OVR:%u SYNC:%u", Status.OverrunCount, Status.SyncErrorCount);
        break;
    default:
        snprintf(Text, sizeof(Text), "EMBEDDED STYRER !!!");
        break;
    }

    WriteRow(Row, Text);
}

int main(void)
{
    BufferState_t ShownState = BUFFER_STATE_WAIT_FOR_COLON;

    DDRB |= (1 << TimerLedBit);   // The LED that Timer 1 toggles

    // The time continues from the number of minutes stored in EEPROM
    TotalSeconds = RuntimeStorage_LoadMinutes() * 60UL;

    // Timer 1 gives an interrupt every second, Timer 0 every millisecond (button debounce)
    Timer1_Init_ms(1000);
    Timer0_Init_1ms();

    // UART0 sends (mEDBG), UART1 receives the data bytes (CP2102)
    Uart0_Init();
    Uart1_Init();
    BufferProtocol_Init();
    Uart1_SetReceiveCallback(BufferProtocol_OnReceivedByte);
    Uart1_EnableReceiveInterrupt();

    // Button on PD2: External Interrupt 0
    ExternalInterrupt0_Init();

    sei();

    // If the display does not answer, the rest of the program runs without it
    Ssd1306_Init();

    while (1)
    {
        // 1) Ring buffer: user name, overrun reports and echo on UART0
        BufferProtocol_Service();

        // 2) A new edge on the button
        if (ExternalInterrupt0_GetCounts(&FallingEdges, &RisingEdges))
        {
            DirtyRows |= ROW_BIT(ROW_FALLING) | ROW_BIT(ROW_RISING);
        }

        // 3) One second has passed
        if (Timer1_Flag)
        {
            Timer1_Flag = 0;   // Remember to reset the flag!
            TotalSeconds++;

            if (TotalSeconds % 60 == 0)
            {
                RuntimeStorage_SaveMinutes(TotalSeconds / 60);
            }
            DirtyRows |= ROW_BIT(ROW_TIME) | ROW_BIT(ROW_LATEST) |
                         ROW_BIT(ROW_RECEIVED) | ROW_BIT(ROW_ERRORS);
        }

        // 4) The state of the ring buffer test is shown at once when it changes
        BufferState_t State = BufferProtocol_GetState();
        if (State != ShownState)
        {
            ShownState = State;
            DirtyRows |= ROW_BIT(ROW_STATE);
        }

        // 5) Redraw one row in the display
        UpdateNextDisplayRow();
    }
}

/**
 * @file external_interrupt.c
 * @author jma
 * @date 2026-11-23
 * @brief External Interrupt 0 (INT0 on PD2) - counts falling and rising edges from a push button
 *
 * The interrupt switches between the two edges, so every press gives exactly
 * one falling and one rising edge interrupt:
 *   Falling edge (press)   -> falling count + 1, toggle LED, next interrupt on the rising edge
 *   Rising edge  (release) -> rising count + 1, next interrupt on the falling edge again
 * Edges that come less than BUTTON_DEBOUNCE_MS after the last valid edge are
 * contact bounce and are ignored.
 */
#include "external_interrupt/external_interrupt.h"
#include "timer/timer.h"
#include "ProjectDefines.h"  // ButtonLedBit

#include <avr/io.h>
#include <avr/interrupt.h>

static volatile uint16_t FallingCount = 0;        // Number of presses
static volatile uint16_t RisingCount = 0;         // Number of releases
static volatile uint8_t  NewEdgeFlag = 0;         // Set by the ISR, cleared by ExternalInterrupt0_GetCounts()
static volatile uint8_t  WaitingForRisingEdge = 0;
static volatile uint16_t LastValidEdgeTime = 0;   // Timer 0 milliseconds at the last valid edge

// Selects which edge on INT0 generates the next interrupt.
// The datasheet recommends disabling INT0 while ISC0 is changed, and then clearing
// INTF0, because changing ISC0 can itself set the interrupt flag.
static void SelectEdge(uint8_t RisingEdge)
{
    EIMSK &= ~(1 << INT0);              // Disable INT0

    if (RisingEdge)
    {
        EICRA |= (1 << ISC01) | (1 << ISC00);   // ISC0 = 11: rising edge
    }
    else
    {
        EICRA |= (1 << ISC01);                   // ISC0 = 10: falling edge
        EICRA &= ~(1 << ISC00);
    }

    EIFR = (1 << INTF0);                // Clear the flag by writing 1 (only INTF0 is affected)
    EIMSK |= (1 << INT0);               // Enable INT0 again
}

void ExternalInterrupt0_Init(void)
{
    DDRD  &= ~(1 << DDD2);              // PD2 as input
    PORTD |=  (1 << PORTD2);            // Internal pull-up, so PD2 is high when the button is not pressed

    DDRB  |=  (1 << ButtonLedBit);      // The LED that toggles on every press

    WaitingForRisingEdge = 0;
    SelectEdge(0);                      // First interrupt on the falling edge (press)
}

uint8_t ExternalInterrupt0_GetCounts(uint16_t *Falling, uint16_t *Rising)
{
    if (!NewEdgeFlag)
    {
        return 0;
    }

    // The counters are 16 bit, so interrupts are disabled while they are read
    uint8_t SavedSREG = SREG;
    cli();
    *Falling = FallingCount;
    *Rising  = RisingCount;
    NewEdgeFlag = 0;
    SREG = SavedSREG;
    return 1;
}

ISR(INT0_vect)
{
    uint16_t Now = Timer0_GetMilliseconds();

    // Contact bounce: ignore edges too close to the last valid edge.
    // The subtraction is done in uint16_t, so it also works when the counter wraps around.
    if ((uint16_t)(Now - LastValidEdgeTime) < BUTTON_DEBOUNCE_MS)
    {
        return;
    }
    LastValidEdgeTime = Now;

    if (!WaitingForRisingEdge)
    {
        // Falling edge: the button has been pressed
        FallingCount++;
        PORTB ^= (1 << ButtonLedBit);
        WaitingForRisingEdge = 1;
        SelectEdge(1);
    }
    else
    {
        // Rising edge: the button has been released
        RisingCount++;
        WaitingForRisingEdge = 0;
        SelectEdge(0);
    }
    NewEdgeFlag = 1;
}

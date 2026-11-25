/**
 * @file timer.c
 * @author jma
 * @date 2026-11-18
 * @brief Timer 1 (1 second interrupt) and Timer 0 (1 ms tick used for button debounce)
 */
#include "timer/timer.h"

#include <avr/io.h>
#include <avr/interrupt.h>

// The flag that the interrupt sets and the main loop clears
volatile uint8_t Timer1_Flag = 0;

// Milliseconds counted by the Timer 0 interrupt
static volatile uint16_t Milliseconds = 0;

// =====================================================================
// Timer 1 - 1 second
// =====================================================================

void Timer1_Init_ms(uint16_t timeout_ms) {
    // 1. Reset the registers to be safe
    TCCR1A = 0;
    TCCR1B = 0;
    TCNT1  = 0;

    // 2. Select CTC mode (Clear Timer on Compare Match)
    // WGM13:0 = 0100 -> WGM12 is set in TCCR1B
    TCCR1B |= (1 << WGM12);

    // 3. Select prescaler = 256
    // CS12 = 1, CS11 = 0, CS10 = 0
    TCCR1B |= (1 << CS12);

    // 4. Calculate the OCR1A value from the wanted number of milliseconds
    // Formula: Ticks = (F_CPU / Prescaler / 1000) * timeout_ms
    // At 16 MHz and prescaler 256 the timer frequency is 16,000,000 / 256 = 62,500 Hz (62.5 ticks per ms)
    uint32_t ticks = ((F_CPU / 256UL) * timeout_ms) / 1000UL;

    if (ticks > 0) {
        ticks--; // The comparison starts from 0
    }

    // Make sure the value does not exceed the 16-bit max (65535)
    if (ticks > 65535) {
        ticks = 65535;
    }

    OCR1A = (uint16_t)ticks;

    // 5. Enable the Compare Match A interrupt for Timer 1
    TIMSK1 |= (1 << OCIE1A);
}

// ISR (Interrupt Service Routine) for Timer 1 Compare Match A
ISR(TIMER1_COMPA_vect) {
    // Keep the interrupt short: toggle the LED and set a flag.
    // The printing on UART1 is done in the main loop when it sees the flag.
    PORTB ^= (1 << TimerLedBit);
    Timer1_Flag = 1;
}

// =====================================================================
// Timer 0 - 1 ms tick
// =====================================================================

void Timer0_Init_1ms(void) {
    TCCR0A = 0;
    TCCR0B = 0;
    TCNT0  = 0;

    // CTC mode: WGM02:0 = 010 -> WGM01 is set in TCCR0A
    TCCR0A |= (1 << WGM01);

    // 16 MHz / 64 = 250,000 Hz -> 250 ticks per ms -> OCR0A = 250 - 1
    OCR0A = 249;

    // Prescaler = 64: CS02 = 0, CS01 = 1, CS00 = 1
    TCCR0B |= (1 << CS01) | (1 << CS00);

    // Enable the Compare Match A interrupt for Timer 0
    TIMSK0 |= (1 << OCIE0A);
}

uint16_t Timer0_GetMilliseconds(void) {
    // The counter is 16 bit and is read in two instructions, so interrupts are
    // disabled briefly to make sure the ISR does not change it halfway through.
    uint8_t SavedSREG = SREG;
    cli();
    uint16_t Value = Milliseconds;
    SREG = SavedSREG;
    return Value;
}

// ISR for Timer 0 Compare Match A - called every millisecond
ISR(TIMER0_COMPA_vect) {
    Milliseconds++;
}

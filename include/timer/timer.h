/**
 * @file timer.h
 * @author jma
 * @date 2026-11-18
 * @brief Timer 1 (1 second interrupt) and Timer 0 (1 ms tick used for button debounce)
 */
#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include "ProjectDefines.h"  // F_CPU and TimerLedBit

// Set to 1 by the Timer 1 interrupt on every timeout.
// The main loop must clear the flag itself once it has reacted to it.
// "volatile" because the variable is changed in an interrupt and read in main.
extern volatile uint8_t Timer1_Flag;

// Initializes Timer 1 with a dynamically calculated millisecond timeout
// (max. approx. 1048 ms at 16 MHz and prescaler 256)
void Timer1_Init_ms(uint16_t timeout_ms);

// Initializes Timer 0 to give an interrupt every millisecond
void Timer0_Init_1ms(void);

// Returns the number of milliseconds since Timer 0 was started (wraps around after 65535 ms).
// Safe to call from both the main loop and from interrupts.
uint16_t Timer0_GetMilliseconds(void);

#endif // TIMER_H

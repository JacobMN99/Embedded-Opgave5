/**
 * @file external_interrupt.h
 * @author jma
 * @date 2026-11-23
 * @brief External Interrupt 0 (INT0 on PD2) - counts falling and rising edges from a push button
 *
 * The button connects PD2 to GND when pressed. PD2 is pulled up to 5 V
 * (external resistor and/or the internal pull-up), so a press gives a falling edge
 * and a release gives a rising edge.
 */
#ifndef EXTERNAL_INTERRUPT_H
#define EXTERNAL_INTERRUPT_H

#include <stdint.h>

// Edges closer together than this (in ms) are treated as contact bounce and ignored
#define BUTTON_DEBOUNCE_MS 30

// Sets up PD2 as input with pull-up and enables INT0 on the falling edge.
// Requires Timer0_Init_1ms() for the debounce time.
void ExternalInterrupt0_Init(void);

// Returns 1 if there has been a new valid edge since the last call, and puts the
// number of falling (press) and rising (release) edges in *Falling and *Rising.
// Returns 0 if nothing has changed.
uint8_t ExternalInterrupt0_GetCounts(uint16_t *Falling, uint16_t *Rising);

#endif // EXTERNAL_INTERRUPT_H

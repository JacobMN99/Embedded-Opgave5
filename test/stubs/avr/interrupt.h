/**
 * @file interrupt.h (test stub)
 * @brief Replaces <avr/interrupt.h> on the PC. ISR(x) becomes a normal function x(),
 *        so a test can "fire" an interrupt by calling it.
 */
#ifndef TEST_STUB_AVR_INTERRUPT_H
#define TEST_STUB_AVR_INTERRUPT_H

#include <avr/io.h>

#define cli() (SREG &= (uint8_t)~0x80)
#define sei() (SREG |= 0x80)
#define ISR(vector) void vector(void)

#endif

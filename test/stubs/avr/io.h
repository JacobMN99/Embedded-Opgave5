/**
 * @file io.h (test stub)
 * @brief Replaces <avr/io.h> when the modules are compiled and tested on a PC.
 *        The registers are plain variables (defined in test_stubs.c), so the tests
 *        can read what the code has written to them.
 */
#ifndef TEST_STUB_AVR_IO_H
#define TEST_STUB_AVR_IO_H

#include <stdint.h>

extern volatile uint8_t SREG;
extern volatile uint8_t DDRB, PORTB, DDRD, PORTD;
extern volatile uint8_t EIMSK, EICRA, EIFR;

#define PORTB0 0
#define PORTB1 1
#define PORTB2 2
#define DDD2   2
#define PORTD2 2
#define INT0   0
#define INTF0  0
#define ISC00  0
#define ISC01  1

// Timer 0 and Timer 1
extern volatile uint8_t  TCCR0A, TCCR0B, TCNT0, OCR0A, TIMSK0;
extern volatile uint8_t  TCCR1A, TCCR1B, TIMSK1;
extern volatile uint16_t TCNT1, OCR1A;
#define WGM01  1
#define CS00   0
#define CS01   1
#define CS02   2
#define OCIE0A 1
#define WGM12  3
#define CS10   0
#define CS11   1
#define CS12   2
#define OCIE1A 1

#endif

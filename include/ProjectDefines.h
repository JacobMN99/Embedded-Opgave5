/**
 * @file ProjectDefines.h
 * @author jma
 * @date 2026-11-23
 * @brief Project-wide defines: clock frequency, LED pins and user name
 */

#ifndef PROJECTDEFINES_H_
#define PROJECTDEFINES_H_

#define F_CPU 16000000UL  // 16 MHz clock on the ATmega328PB Xplained Mini

#include <avr/io.h>
#include <avr/interrupt.h>

// The three LEDs on the Kramer board are connected to PB0, PB1 and PB2.
// PB3 and PB4 are TXD1/RXD1 (UART1), so they cannot be used for LEDs.
#define Led0Bit         PORTB0
#define Led1Bit         PORTB1
#define Led2Bit         PORTB2

// The LED that toggles on every press on the button (External Interrupt 0)
#define ButtonLedBit    Led0Bit

// The LED that Timer 1 toggles every second
#define TimerLedBit     Led2Bit

// The user name that is sent as ":Thor:" when ':' is received (see the table in the assignment)
#define USER_NAME       "Thor"

#endif /* PROJECTDEFINES_H_ */

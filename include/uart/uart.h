/**
 * @file uart.h
 * @author jma
 * @date 2026-11-23
 * @brief Driver for both UARTs on the ATmega328PB
 *
 *   UART0 (PD0 = RXD0, PD1 = TXD0) -> PC via the mEDBG virtual COM port.
 *                                     Only used for sending (user name, echo and overrun reports).
 *   UART1 (PB4 = RXD1, PB3 = TXD1) -> PC via the CP2102 USB-to-serial module.
 *                                     Receives the data bytes; every byte is passed to a callback.
 */
#ifndef UART_H_
#define UART_H_

#include <stdint.h>
#include "ProjectDefines.h"  // F_CPU

// Baud rate for both UARTs. Must be the same as selected in the PC program.
// The UARTs run in double speed mode (U2X), which gives these errors at 16 MHz:
//   9600: 0.2 %   38400: 0.2 %   57600: -0.8 %   76800: 0.2 %   115200: 2.1 % (too much)
#define BAUD 9600UL

// UBRR for double speed mode (U2X = 1), rounded to the nearest value
#define UBRR_VALUE ((uint16_t)(((F_CPU + 4UL * BAUD) / (8UL * BAUD)) - 1))

// Function that the UART1 receive interrupt calls with every received byte
typedef void (*Uart_ReceiveCallback_t)(uint8_t ReceivedByte);

// ---------- UART0 (send only) ----------
void Uart0_Init(void);
void Uart0_PutChar(uint8_t ch);
void Uart0_PutString(const char *str);

// ---------- UART1 (receive with interrupt) ----------
void Uart1_Init(void);
void Uart1_SetReceiveCallback(Uart_ReceiveCallback_t Callback);
void Uart1_EnableReceiveInterrupt(void);

#endif /* UART_H_ */

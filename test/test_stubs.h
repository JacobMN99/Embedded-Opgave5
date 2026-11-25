/**
 * @file test_stubs.h
 * @brief See test_stubs.c
 */
#ifndef TEST_STUBS_H
#define TEST_STUBS_H

#include <stdint.h>
#include <avr/io.h>

#define UART_OUT_SIZE (1u << 20)

extern uint8_t  UartOut[UART_OUT_SIZE];    // Everything sent on UART0
extern uint32_t UartOutLength;
extern uint8_t  UartEcho[UART_OUT_SIZE];   // Only the bytes sent with Uart0_PutChar() (the echo)
extern uint32_t UartEchoLength;
extern void (*UartOnPutChar)(uint8_t Sent);

void UartOut_Clear(void);
int  UartOut_Equals(const void *Expected, uint32_t Length);

#endif

/**
 * @file test_stubs.c
 * @brief PC replacements for the AVR registers and for UART0.
 *
 * UART0 output is captured in UartOut, so a test can compare exactly what the target
 * would have sent to the PC program. Bytes sent with Uart0_PutChar() (the echo) and with
 * Uart0_PutString() (user name and overrun reports) are also stored separately.
 *
 * UartOnPutChar, if set, is called after every byte. A test uses it to "fire" the UART1
 * receive interrupt while the main loop is blocked in Uart0_PutChar(), as it is on the target.
 */
#include "test_stubs.h"

#include <string.h>

volatile uint8_t SREG = 0;
volatile uint8_t DDRB = 0, PORTB = 0, DDRD = 0, PORTD = 0;
volatile uint8_t EIMSK = 0, EICRA = 0, EIFR = 0;
volatile uint8_t  TCCR0A = 0, TCCR0B = 0, TCNT0 = 0, OCR0A = 0, TIMSK0 = 0;
volatile uint8_t  TCCR1A = 0, TCCR1B = 0, TIMSK1 = 0;
volatile uint16_t TCNT1 = 0, OCR1A = 0;

uint8_t  UartOut[UART_OUT_SIZE];
uint32_t UartOutLength = 0;
uint8_t  UartEcho[UART_OUT_SIZE];
uint32_t UartEchoLength = 0;
void (*UartOnPutChar)(uint8_t Sent) = 0;

static int InString = 0;

void UartOut_Clear(void)
{
    UartOutLength = 0;
    UartEchoLength = 0;
}

void Uart0_PutChar(uint8_t ch)
{
    if (UartOutLength < UART_OUT_SIZE)
    {
        UartOut[UartOutLength++] = ch;
    }
    if (!InString && UartEchoLength < UART_OUT_SIZE)
    {
        UartEcho[UartEchoLength++] = ch;
    }
    if (UartOnPutChar)
    {
        UartOnPutChar(ch);
    }
}

void Uart0_PutString(const char *str)
{
    InString = 1;
    while (*str != '\0')
    {
        Uart0_PutChar((uint8_t)*str++);
    }
    InString = 0;
}

int UartOut_Equals(const void *Expected, uint32_t Length)
{
    return UartOutLength == Length && memcmp(UartOut, Expected, Length) == 0;
}

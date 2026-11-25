/**
 * @file uart.c
 * @author jma
 * @date 2026-11-23
 * @brief Driver for both UARTs on the ATmega328PB
 */
#include "uart/uart.h"

#include <stddef.h>
#include <avr/io.h>
#include <avr/interrupt.h>

static volatile Uart_ReceiveCallback_t Uart1_ReceiveCallback = NULL;

// =====================================================================
// UART0  (TXD0 = PD1 -> mEDBG)
// =====================================================================

void Uart0_Init(void)
{
    UBRR0H = (uint8_t)(UBRR_VALUE >> 8);
    UBRR0L = (uint8_t)(UBRR_VALUE & 0xFF);
    UCSR0A = (1 << U2X0);                    // Double speed mode
    UCSR0B = (1 << TXEN0);                   // Only the transmitter is used
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);  // 8 data bit, no parity, 1 stop bit
}

void Uart0_PutChar(uint8_t ch)
{
    while (!(UCSR0A & (1 << UDRE0)))
    {
        // Wait until the transmit register is empty
    }
    UDR0 = ch;
}

void Uart0_PutString(const char *str)
{
    while (*str != '\0')
    {
        Uart0_PutChar((uint8_t)*str++);
    }
}

// =====================================================================
// UART1  (RXD1 = PB4 <- CP2102, TXD1 = PB3 -> CP2102)
// =====================================================================

void Uart1_Init(void)
{
    UBRR1H = (uint8_t)(UBRR_VALUE >> 8);
    UBRR1L = (uint8_t)(UBRR_VALUE & 0xFF);
    UCSR1A = (1 << U2X1);                    // Double speed mode
    // The transmitter is enabled too, so TXD1 idles high instead of floating
    UCSR1B = (1 << RXEN1) | (1 << TXEN1);
    UCSR1C = (1 << UCSZ11) | (1 << UCSZ10);  // 8 data bit, no parity, 1 stop bit
}

void Uart1_SetReceiveCallback(Uart_ReceiveCallback_t Callback)
{
    Uart1_ReceiveCallback = Callback;
}

void Uart1_EnableReceiveInterrupt(void)
{
    UCSR1B |= (1 << RXCIE1);
}

ISR(USART1_RX_vect)
{
    uint8_t ReceivedByte = UDR1;  // Reading UDR1 clears the interrupt flag

    if (Uart1_ReceiveCallback != NULL)
    {
        Uart1_ReceiveCallback(ReceivedByte);  // BufferProtocol_OnReceivedByte() in buffer_protocol.c
    }
}

/**
 * @file twi.c
 * @author jma
 * @date 2026-11-18
 * @brief TWI0 (I2C) master driver - SDA0 = PC4, SCL0 = PC5
 */
#include "twi/twi.h"
#include "ProjectDefines.h"  // F_CPU

#include <avr/io.h>

// Status codes from TWSR0 (master transmitter), see the TWI chapter in the datasheet
#define TWI_STATUS_START          0x08
#define TWI_STATUS_REPEATED_START 0x10
#define TWI_STATUS_SLA_W_ACK      0x18
#define TWI_STATUS_DATA_ACK       0x28
#define TWI_STATUS_MASK           0xF8   // The lowest 3 bits are prescaler and reserved

// Max. number of loop rounds to wait for TWINT (approx. 20-40 ms at 16 MHz)
#define TWI_TIMEOUT 0xFFFF

// Waits until the current TWI operation is done (TWINT is set).
// Returns 1 when done, 0 on timeout.
static uint8_t WaitForTwint(void)
{
    uint16_t Timeout = TWI_TIMEOUT;
    while (!(TWCR0 & (1 << TWINT)))
    {
        if (--Timeout == 0)
        {
            return 0;
        }
    }
    return 1;
}

void Twi0_Init(void)
{
    // Internal pull-ups on SDA/SCL as a fallback. The display module normally has its own.
    PORTC |= (1 << PORTC4) | (1 << PORTC5);

    // SCL frequency = F_CPU / (16 + 2 * TWBR * Prescaler). Prescaler = 1 (TWPS = 00).
    // 16 MHz / (16 + 2 * 12) = 400 kHz
    TWSR0 = 0;
    TWBR0 = (uint8_t)(((F_CPU / TWI_FREQUENCY) - 16) / 2);

    TWCR0 = (1 << TWEN);
}

uint8_t Twi0_StartWrite(uint8_t SlaveAddress)
{
    uint8_t Status;

    // Send START
    TWCR0 = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
    if (!WaitForTwint())
    {
        return 0;
    }
    Status = TWSR0 & TWI_STATUS_MASK;
    if (Status != TWI_STATUS_START && Status != TWI_STATUS_REPEATED_START)
    {
        return 0;
    }

    // Send the slave address with R/W bit = 0 (write)
    TWDR0 = (uint8_t)(SlaveAddress << 1);
    TWCR0 = (1 << TWINT) | (1 << TWEN);
    if (!WaitForTwint())
    {
        return 0;
    }
    return ((TWSR0 & TWI_STATUS_MASK) == TWI_STATUS_SLA_W_ACK);
}

uint8_t Twi0_Write(uint8_t Data)
{
    TWDR0 = Data;
    TWCR0 = (1 << TWINT) | (1 << TWEN);
    if (!WaitForTwint())
    {
        return 0;
    }
    return ((TWSR0 & TWI_STATUS_MASK) == TWI_STATUS_DATA_ACK);
}

void Twi0_Stop(void)
{
    uint16_t Timeout = TWI_TIMEOUT;

    TWCR0 = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);

    // TWSTO is cleared by hardware when STOP has been sent
    while ((TWCR0 & (1 << TWSTO)) && --Timeout)
    {
    }
}

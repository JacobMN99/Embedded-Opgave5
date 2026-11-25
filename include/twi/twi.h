/**
 * @file twi.h
 * @author jma
 * @date 2026-11-18
 * @brief TWI0 (I2C) master driver - SDA0 = PC4, SCL0 = PC5
 *
 * All functions wait with a timeout, so the program does not hang
 * if nothing is connected to the bus.
 */
#ifndef TWI_H
#define TWI_H

#include <stdint.h>

// I2C clock frequency (SSD1306 supports up to 400 kHz)
#define TWI_FREQUENCY 400000UL

// Initializes TWI0 as master at TWI_FREQUENCY
void Twi0_Init(void);

// Sends START and the 7-bit slave address with the write bit.
// Returns 1 if the slave answered with ACK, otherwise 0.
uint8_t Twi0_StartWrite(uint8_t SlaveAddress);

// Sends one data byte. Returns 1 if the slave answered with ACK, otherwise 0.
uint8_t Twi0_Write(uint8_t Data);

// Sends STOP and releases the bus
void Twi0_Stop(void);

#endif // TWI_H

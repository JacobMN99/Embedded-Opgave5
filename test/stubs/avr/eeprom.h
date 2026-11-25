/**
 * @file eeprom.h (test stub)
 * @brief Replaces <avr/eeprom.h> on the PC with a 1 KB EEPROM in RAM (test_runtime_storage.c).
 */
#ifndef TEST_STUB_AVR_EEPROM_H
#define TEST_STUB_AVR_EEPROM_H

#include <stddef.h>

void eeprom_read_block(void *Dest, const void *EepromAddress, size_t Size);
void eeprom_update_block(const void *Source, void *EepromAddress, size_t Size);

#endif

/**
 * @file runtime_storage.h
 * @author jma
 * @date 2026-11-23
 * @brief Stores the number of minutes the program has run in EEPROM
 *
 * The value is saved once a minute. An EEPROM cell can only be written about
 * 100,000 times, which would only last about 69 days at one write per minute.
 * The value is therefore spread over RUNTIME_SLOT_COUNT slots (wear leveling):
 * minute m is written to slot m % RUNTIME_SLOT_COUNT, so each slot is only
 * written every 16 minutes (about 3 years of continuous running).
 *
 * Each slot holds the minutes and the minutes inverted. A slot is only valid if
 * the two match, so erased EEPROM (0xFF) and half-written slots are ignored.
 * At startup the highest valid value is used.
 */
#ifndef RUNTIME_STORAGE_H
#define RUNTIME_STORAGE_H

#include <stdint.h>

#define RUNTIME_EEPROM_ADDRESS 0x0000   // First EEPROM address used
#define RUNTIME_SLOT_COUNT     16       // 16 slots x 8 bytes = 128 bytes of the 1 KB EEPROM

// Returns the stored number of minutes, or 0 if nothing valid is stored
uint32_t RuntimeStorage_LoadMinutes(void);

// Stores the number of minutes. Blocks for a few ms while the EEPROM is written.
void RuntimeStorage_SaveMinutes(uint32_t Minutes);

#endif // RUNTIME_STORAGE_H

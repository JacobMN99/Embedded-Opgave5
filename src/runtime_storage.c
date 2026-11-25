/**
 * @file runtime_storage.c
 * @author jma
 * @date 2026-11-23
 * @brief Stores the number of minutes the program has run in EEPROM
 */
#include "runtime_storage/runtime_storage.h"

#include <avr/eeprom.h>

typedef struct
{
    uint32_t Minutes;
    uint32_t MinutesInverted;   // ~Minutes, used to check that the slot is valid
} RuntimeSlot_t;

// EEPROM address of a slot
static void *SlotAddress(uint8_t Slot)
{
    return (void *)(RUNTIME_EEPROM_ADDRESS + (uint16_t)Slot * sizeof(RuntimeSlot_t));
}

uint32_t RuntimeStorage_LoadMinutes(void)
{
    uint32_t Highest = 0;
    RuntimeSlot_t Slot;

    for (uint8_t i = 0; i < RUNTIME_SLOT_COUNT; i++)
    {
        eeprom_read_block(&Slot, SlotAddress(i), sizeof(Slot));

        if (Slot.Minutes == (uint32_t)~Slot.MinutesInverted && Slot.Minutes > Highest)
        {
            Highest = Slot.Minutes;
        }
    }
    return Highest;
}

void RuntimeStorage_SaveMinutes(uint32_t Minutes)
{
    RuntimeSlot_t Slot;

    Slot.Minutes = Minutes;
    Slot.MinutesInverted = ~Minutes;

    // eeprom_update_block() only writes the bytes that have changed, which saves EEPROM wear and time
    eeprom_update_block(&Slot, SlotAddress((uint8_t)(Minutes % RUNTIME_SLOT_COUNT)), sizeof(Slot));
}

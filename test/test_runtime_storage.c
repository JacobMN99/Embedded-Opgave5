/**
 * @file test_runtime_storage.c
 * @brief Tests of runtime_storage.c (compiled unchanged from src/) with a simulated 1 KB EEPROM.
 *
 * The fake EEPROM counts how many times every byte is written, and can simulate a power
 * failure after a given number of byte writes (the EEPROM is written one byte at a time).
 */
#include "test_framework.h"
#include "runtime_storage/runtime_storage.h"

#include <avr/eeprom.h>
#include <stdint.h>
#include <string.h>

#define EEPROM_SIZE 1024

static uint8_t  Eeprom[EEPROM_SIZE];
static uint32_t WriteCount[EEPROM_SIZE];
static int      HighestAddressUsed = -1;
static int      WritesBeforePowerFail = -1;   // -1 = no power failure
static int      OutOfRange = 0;

void eeprom_read_block(void *Dest, const void *EepromAddress, size_t Size)
{
    uintptr_t Address = (uintptr_t)EepromAddress;
    if (Address + Size > EEPROM_SIZE) { OutOfRange = 1; return; }
    memcpy(Dest, &Eeprom[Address], Size);
}

void eeprom_update_block(const void *Source, void *EepromAddress, size_t Size)
{
    uintptr_t Address = (uintptr_t)EepromAddress;
    const uint8_t *Bytes = (const uint8_t *)Source;
    if (Address + Size > EEPROM_SIZE) { OutOfRange = 1; return; }

    for (size_t i = 0; i < Size; i++)
    {
        if (Eeprom[Address + i] != Bytes[i])   // update = only bytes that have changed are written
        {
            if (WritesBeforePowerFail == 0)
            {
                return;   // Power is gone: the rest of the block is never written
            }
            if (WritesBeforePowerFail > 0)
            {
                WritesBeforePowerFail--;
            }
            Eeprom[Address + i] = Bytes[i];
            WriteCount[Address + i]++;
            if ((int)(Address + i) > HighestAddressUsed)
            {
                HighestAddressUsed = (int)(Address + i);
            }
        }
    }
}

static void EraseEeprom(void)
{
    memset(Eeprom, 0xFF, sizeof(Eeprom));   // Erased EEPROM reads 0xFF (as after chip erase)
    memset(WriteCount, 0, sizeof(WriteCount));
    HighestAddressUsed = -1;
    WritesBeforePowerFail = -1;
    OutOfRange = 0;
}

static void Test_Erased(void)
{
    TEST_BEGIN("RS-01", "Slettet EEPROM (0xFF) -> 0 minutter");
    EraseEeprom();
    CHECK_EQ(RuntimeStorage_LoadMinutes(), 0);
    TEST_END();

    TEST_BEGIN("RS-02", "EEPROM fyldt med 0x00 -> 0 minutter (0 == ~0 er falsk, saa slots er ugyldige)");
    memset(Eeprom, 0x00, sizeof(Eeprom));
    CHECK_EQ(RuntimeStorage_LoadMinutes(), 0);
    TEST_END();
}

static void Test_SaveLoad(void)
{
    TEST_BEGIN("RS-03", "Gem minut 1..1000 -> Load giver altid den senest gemte vaerdi");
    EraseEeprom();
    for (uint32_t m = 1; m <= 1000; m++)
    {
        RuntimeStorage_SaveMinutes(m);
        CHECK_EQ(RuntimeStorage_LoadMinutes(), m);
    }
    CHECK_EQ(OutOfRange, 0);
    TEST_END();

    TEST_BEGIN("RS-04", "Genstart: tiden fortsaetter (Load * 60 = sekunder i displayet)");
    uint32_t Seconds = RuntimeStorage_LoadMinutes() * 60UL;
    CHECK_EQ(Seconds, 60000);
    for (int i = 0; i < 120; i++)   // 2 more minutes, as in main()
    {
        Seconds++;
        if (Seconds % 60 == 0) RuntimeStorage_SaveMinutes(Seconds / 60);
    }
    CHECK_EQ(RuntimeStorage_LoadMinutes(), 1002);
    TEST_END();

    TEST_BEGIN("RS-05", "Store vaerdier: 65536 (over 16 bit) og 0xFFFFFFFE gemmes korrekt");
    EraseEeprom();
    RuntimeStorage_SaveMinutes(65536);
    CHECK_EQ(RuntimeStorage_LoadMinutes(), 65536);
    RuntimeStorage_SaveMinutes(0xFFFFFFFEu);
    CHECK_EQ(RuntimeStorage_LoadMinutes(), 0xFFFFFFFEu);
    TEST_END();
}

static void Test_WearLeveling(void)
{
    uint32_t MaxWrites = 0;
    const uint32_t Minutes = 16000;

    TEST_BEGIN("RS-06", "Wear-leveling: 16.000 minutter fordeles over 16 slots i adresse 0..127");
    EraseEeprom();
    for (uint32_t m = 1; m <= Minutes; m++)
    {
        RuntimeStorage_SaveMinutes(m);
    }
    for (int a = 0; a < EEPROM_SIZE; a++)
    {
        if (WriteCount[a] > MaxWrites) MaxWrites = WriteCount[a];
    }
    printf("       hoejeste adresse=%d  max skrivninger paa en byte=%u (uden wear-leveling: %u)\n",
           HighestAddressUsed, MaxWrites, Minutes);
    printf("       levetid ved 100.000 skrivninger pr. celle: ca. %.1f aar\n",
           100000.0 * Minutes / MaxWrites / 60 / 24 / 365);
    // Slot 15 starts at 120. Its top 2 bytes (~Minutes >> 16 = 0xFFFF) equal erased EEPROM,
    // so eeprom_update_block() never needs to write them.
    CHECK(HighestAddressUsed >= 15 * 8 && HighestAddressUsed < 16 * 8);
    CHECK(MaxWrites <= Minutes / 16);
    CHECK_EQ(RuntimeStorage_LoadMinutes(), Minutes);
    TEST_END();
}

static void Test_PowerFail(void)
{
    int Bad = 0, Cases = 0;

    TEST_BEGIN("RS-07", "Stroemsvigt efter 0..7 byte-skrivninger: Load giver gammel eller ny vaerdi, aldrig skrald");
    for (uint32_t Start = 1; Start < 2000; Start += 7)
    {
        for (int FailAfter = 0; FailAfter < 8; FailAfter++)
        {
            EraseEeprom();
            for (uint32_t m = 1; m <= Start; m++)
            {
                RuntimeStorage_SaveMinutes(m);
            }
            WritesBeforePowerFail = FailAfter;
            RuntimeStorage_SaveMinutes(Start + 1);   // Interrupted
            WritesBeforePowerFail = -1;

            uint32_t Loaded = RuntimeStorage_LoadMinutes();
            Cases++;
            if (Loaded != Start && Loaded != Start + 1)
            {
                Bad++;
                if (Bad <= 3) printf("       Start=%u FailAfter=%d -> Load=%u\n", Start, FailAfter, Loaded);
            }
        }
    }
    printf("       %d scenarier, %d med forkert vaerdi\n", Cases, Bad);
    CHECK_EQ(Bad, 0);
    TEST_END();

    TEST_BEGIN("RS-08", "Et beskadiget slot (bitfejl) ignoreres");
    EraseEeprom();
    for (uint32_t m = 1; m <= 20; m++)
    {
        RuntimeStorage_SaveMinutes(m);
    }
    Eeprom[(20 % 16) * 8 + 1] ^= 0x40;   // Bit error in the slot that holds minute 20
    CHECK_EQ(RuntimeStorage_LoadMinutes(), 19);
    TEST_END();
}

int main(void)
{
    printf("=== EEPROM-lagring af minutter (src/runtime_storage.c) ===\n\n");
    Test_Erased();
    Test_SaveLoad();
    Test_WearLeveling();
    Test_PowerFail();
    return TEST_SUMMARY("EEPROM");
}

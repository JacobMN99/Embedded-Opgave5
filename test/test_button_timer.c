/**
 * @file test_button_timer.c
 * @brief Tests of external_interrupt.c and timer.c (both compiled unchanged from src/).
 *
 * Time is moved forward by calling the real Timer 0 ISR (1 ms per call), and a button edge
 * is simulated by calling the INT0 ISR. As on the target, INT0 only fires on the edge that
 * is selected in EICRA, so the test checks EICRA before it "fires" an edge.
 */
#include "test_framework.h"
#include "test_stubs.h"
#include "external_interrupt/external_interrupt.h"
#include "timer/timer.h"
#include "uart/uart.h"
#include "twi/twi.h"
#include "ProjectDefines.h"

void INT0_vect(void);
void TIMER0_COMPA_vect(void);
void TIMER1_COMPA_vect(void);

static int PinLevel = 1;   // PD2: 1 = released (pull-up), 0 = pressed
static uint32_t Ms = 0;

static void WaitMs(uint32_t Count)
{
    for (uint32_t i = 0; i < Count; i++)
    {
        TIMER0_COMPA_vect();
        Ms++;
    }
}

static int RisingSelected(void)  { return (EICRA & 0x03) == 0x03; }
static int FallingSelected(void) { return (EICRA & 0x03) == 0x02; }

// Changes the level on PD2. INT0 fires only if the edge matches the selected edge.
static void SetPin(int Level)
{
    if (Level == PinLevel) return;
    int Fire = (Level == 0 && FallingSelected()) || (Level == 1 && RisingSelected());
    PinLevel = Level;
    if (Fire && (EIMSK & (1 << INT0)))
    {
        INT0_vect();
    }
}

// A press with contact bounce: Bounces extra edges 1 ms apart on both press and release
static void Press(uint32_t HoldMs, int Bounces)
{
    SetPin(0);
    for (int b = 0; b < Bounces; b++) { WaitMs(1); SetPin(1); WaitMs(1); SetPin(0); }
    WaitMs(HoldMs);
    SetPin(1);
    for (int b = 0; b < Bounces; b++) { WaitMs(1); SetPin(0); WaitMs(1); SetPin(1); }
    WaitMs(200);
}

static void Test_Timers(void)
{
    TEST_BEGIN("TM-01", "Timer 1: Timer1_Init_ms(1000) -> CTC, prescaler 256, OCR1A = 62499 = praecis 1,000000 s");
    Timer1_Init_ms(1000);
    CHECK_EQ(OCR1A, 62499);
    CHECK_EQ(TCCR1B, (1 << WGM12) | (1 << CS12));
    CHECK_EQ(TIMSK1 & (1 << OCIE1A), 1 << OCIE1A);
    double Period = (OCR1A + 1.0) * 256.0 / F_CPU;
    printf("       periode = %.6f s\n", Period);
    CHECK(Period > 0.9999999 && Period < 1.0000001);
    TEST_END();

    TEST_BEGIN("TM-02", "Timer 0: CTC, prescaler 64, OCR0A = 249 -> 1,000 ms");
    Timer0_Init_1ms();
    CHECK_EQ(OCR0A, 249);
    CHECK_EQ(TCCR0A, 1 << WGM01);
    CHECK_EQ(TCCR0B, (1 << CS01) | (1 << CS00));
    CHECK_EQ(TIMSK0 & (1 << OCIE0A), 1 << OCIE0A);
    TEST_END();

    TEST_BEGIN("TM-03", "Timer 1 ISR: toggler LED paa PB2 og saetter flaget");
    PORTB = 0;
    Timer1_Flag = 0;
    TIMER1_COMPA_vect();
    CHECK_EQ(PORTB, 1 << PORTB2);
    CHECK_EQ(Timer1_Flag, 1);
    TIMER1_COMPA_vect();
    CHECK_EQ(PORTB, 0);
    TEST_END();

    TEST_BEGIN("TM-04", "UART: UBRR og baudrate-fejl (U2X) ved 16 MHz");
    double Actual = F_CPU / (8.0 * (UBRR_VALUE + 1));
    double Error = (Actual - BAUD) / BAUD * 100.0;
    printf("       BAUD=%lu  UBRR=%u  faktisk=%.1f baud  fejl=%+.2f %%\n", (unsigned long)BAUD, UBRR_VALUE, Actual, Error);
    CHECK_EQ(UBRR_VALUE, 207);
    CHECK(Error > -1.0 && Error < 1.0);
    TEST_END();

    TEST_BEGIN("TM-05", "TWI: TWBR0 = 12 giver 400 kHz til displayet");
    unsigned Twbr = (unsigned)(((F_CPU / TWI_FREQUENCY) - 16) / 2);
    CHECK_EQ(Twbr, 12);
    CHECK_EQ(F_CPU / (16 + 2 * Twbr), 400000);
    TEST_END();
}

static void Test_Button(void)
{
    uint16_t Falling = 0, Rising = 0;

    TEST_BEGIN("EI-01", "Init: PD2 input med pull-up, LED-pin output, INT0 paa faldende flanke");
    DDRD = 0xFF; PORTD = 0; DDRB = 0; PORTB = 0;
    ExternalInterrupt0_Init();
    CHECK_EQ(DDRD & (1 << DDD2), 0);
    CHECK_EQ(PORTD & (1 << PORTD2), 1 << PORTD2);
    CHECK_EQ(DDRB & (1 << ButtonLedBit), 1 << ButtonLedBit);
    CHECK(FallingSelected());
    CHECK_EQ(EIMSK & (1 << INT0), 1 << INT0);
    CHECK_EQ(ExternalInterrupt0_GetCounts(&Falling, &Rising), 0);
    TEST_END();

    WaitMs(100);

    TEST_BEGIN("EI-02", "Et rent tryk: DOWN=1, LED toggler, skifter til stigende flanke; slip: UP=1");
    SetPin(0);
    CHECK(ExternalInterrupt0_GetCounts(&Falling, &Rising));
    CHECK_EQ(Falling, 1);
    CHECK_EQ(Rising, 0);
    CHECK_EQ(PORTB & (1 << ButtonLedBit), 1 << ButtonLedBit);
    CHECK(RisingSelected());
    WaitMs(150);
    SetPin(1);
    CHECK(ExternalInterrupt0_GetCounts(&Falling, &Rising));
    CHECK_EQ(Rising, 1);
    CHECK(FallingSelected());
    CHECK_EQ(ExternalInterrupt0_GetCounts(&Falling, &Rising), 0);   // Nothing new
    TEST_END();

    WaitMs(100);

    TEST_BEGIN("EI-03", "Tryk med 5 prel paa hver flanke (inden for 30 ms) -> taelles som 1 tryk");
    Press(150, 5);
    ExternalInterrupt0_GetCounts(&Falling, &Rising);
    CHECK_EQ(Falling, 2);
    CHECK_EQ(Rising, 2);
    CHECK_EQ(PORTB & (1 << ButtonLedBit), 0);   // Toggled twice
    TEST_END();

    TEST_BEGIN("EI-04", "1000 tryk med prel -> DOWN = UP = 1002, LED har toggled 1002 gange");
    for (int i = 0; i < 1000; i++)
    {
        Press(80 + (i % 7) * 20, i % 6);
    }
    ExternalInterrupt0_GetCounts(&Falling, &Rising);
    CHECK_EQ(Falling, 1002);
    CHECK_EQ(Rising, 1002);
    CHECK_EQ(PORTB & (1 << ButtonLedBit), 0);
    TEST_END();

    TEST_BEGIN("EI-05", "Tryk lige over 16-bit wrap af ms-taelleren (65535 -> 0) taelles korrekt");
    uint16_t Now = Timer0_GetMilliseconds();
    WaitMs((uint16_t)(65530 - Now));
    CHECK_EQ(Timer0_GetMilliseconds(), 65530);
    Press(100, 3);   // The press starts at 65530, the release is after the wrap
    ExternalInterrupt0_GetCounts(&Falling, &Rising);
    CHECK_EQ(Falling, 1003);
    CHECK_EQ(Rising, 1003);
    CHECK_EQ(SREG & 0x80, 0x80);   // GetCounts() restores the interrupt flag
    TEST_END();

    TEST_BEGIN("EI-06", "Observation: et meget kort tryk (< 30 ms) - hvad sker der med de naeste tryk?");
    Press(15, 0);    // Released after 15 ms: the rising edge is inside the debounce time
    uint16_t F1, R1;
    ExternalInterrupt0_GetCounts(&F1, &R1);
    printf("       efter kort tryk:    DOWN=%u UP=%u, venter paa %s flanke\n", F1, R1, RisingSelected() ? "STIGENDE" : "faldende");
    Press(150, 0);   // A normal press
    uint16_t F2, R2;
    ExternalInterrupt0_GetCounts(&F2, &R2);
    printf("       efter normalt tryk: DOWN=%u UP=%u, venter paa %s flanke\n", F2, R2, RisingSelected() ? "STIGENDE" : "faldende");
    Press(150, 0);
    uint16_t F3, R3;
    ExternalInterrupt0_GetCounts(&F3, &R3);
    printf("       efter normalt tryk: DOWN=%u UP=%u, venter paa %s flanke\n", F3, R3, RisingSelected() ? "STIGENDE" : "faldende");
    // Documents the behaviour: the normal press right after the short one is not counted as a press
    CHECK_EQ(F2 - F1, 0);
    CHECK_EQ(F3 - F2, 1);
    CHECK_EQ(F3, R3);   // In balance again afterwards
    TEST_END();
}

int main(void)
{
    SREG = 0x80;
    printf("=== Knap (src/external_interrupt.c) og timere (src/timer.c) ===\n\n");
    Test_Timers();
    Test_Button();
    return TEST_SUMMARY("Knap og timer");
}

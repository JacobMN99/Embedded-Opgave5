/**
 * @file sim_timing.c
 * @brief Timing simulation: how full does the ring buffer get, when does buffer overrun
 *        happen, and how long can the main loop be blocked, at the send intervals the
 *        PC program allows (1 - 1000 ms)?
 *
 * buffer_protocol.c and ringbuffer.c run unchanged. Only time is simulated:
 *  - The PC program sends 0, 1, 2, ... every Interval ms on UART1, but never faster than
 *    the line allows (10 bits per byte at 9600 baud = 1.042 ms).
 *  - Uart0_PutChar() blocks like on the target: UART0 holds at most 2 bytes
 *    (UDR0 + shift register), at the target's real baud rate (UBRR = 207 -> 9615 baud).
 *  - The UART1 ISR fires (BufferProtocol_OnReceivedByte) whenever a byte has arrived, also
 *    while the main loop is blocked in Uart0_PutChar() or writing to the display.
 *  - The main loop is modelled like main.c: Service(), then at most one display row. Every
 *    second 4 rows are redrawn (TIME, latest bytes, RX/MAX, OVR/SYNC). One row blocks the
 *    main loop for DisplayRowUs (I2C at 400 kHz: about 137 bytes x 22.5 us = 3.1 ms at least).
 *
 * Table 1: the PC program ignores ";n;" and keeps sending. The echo stream is checked:
 *          it must be exactly the bytes the ISR accepted, in the same order.
 * Table 2: the PC program reacts as in the assignment: ReactionMs after the first ";n;" it
 *          sends '-', then ':', waits for ":Thor:", sends ';' and starts again from 0.
 */
#include "test_stubs.h"
#include "buffer_protocol/buffer_protocol.h"
#include "uart/uart.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PC_BYTE_US     (10.0 * 1e6 / 9600.0)                               // PC program, exact 9600 baud
#define TARGET_BYTE_US (10.0 * 1e6 / (F_CPU / (8.0 * (UBRR_VALUE + 1))))   // Target UART0, 9615 baud
#define LOOP_US        20.0    // The rest of one main loop round (state check, GetCounts, ...)
#define CPU_PER_BYTE   10.0    // CPU time per byte sent besides waiting for UART0
#define MAX_SENT       400000

typedef enum { PC_SENDING, PC_SEND_COLON, PC_WAIT_NAME } PcState_t;

typedef struct
{
    double IntervalMs;
    double DisplayRowUs;
    double Seconds;
    double ReactionMs;   // < 0: the PC program does not react to ";n;"
} Scenario_t;

static const Scenario_t *Sc;
static double Now;              // Simulated time in us
static double End;
static double NextArrival;
static double ArrivalPeriod;
static double TxLineFreeAt;     // When UART0 has shifted out the last byte it holds

static PcState_t Pc;
static uint8_t  NextNumber;
static int      DashDue;
static double   DashAt;
static int      Restarts;
static uint32_t ReportsSeen;
static int      SemicolonsInStrings;
static char     StringTail[6];
static int      NameSeen;
static uint32_t LastEchoLength;

static uint32_t Sent;           // Data bytes the PC program has sent
static uint8_t  AcceptedBytes[MAX_SENT];
static uint32_t AcceptedCount;
static uint32_t Overruns;
static double   FirstOverrunAt;
static uint32_t MaxFill;
static double   LongestService;

static uint16_t OverrunCountNow(void)
{
    BufferStatus_t s;
    BufferProtocol_GetStatus(&s);
    return s.OverrunCount;
}

static void SendDataByte(void)
{
    uint16_t Before = OverrunCountNow();
    BufferProtocol_OnReceivedByte(NextNumber);
    if (OverrunCountNow() == Before)
    {
        AcceptedBytes[AcceptedCount++] = NextNumber;
        if (Sc->ReactionMs < 0)
        {
            uint32_t Fill = AcceptedCount - UartEchoLength;   // Put so far - Get so far
            if (Fill > MaxFill) MaxFill = Fill;
        }
    }
    else
    {
        if (Overruns == 0) FirstOverrunAt = Now;
        Overruns++;
    }
    NextNumber++;
    Sent++;
}

// Moves time forward to t. What the PC program sends on the way fires the UART1 ISR.
static void AdvanceTo(double t)
{
    while (NextArrival <= t && NextArrival <= End && Sent < MAX_SENT)
    {
        Now = NextArrival;
        switch (Pc)
        {
        case PC_SENDING:
            if (DashDue && Now >= DashAt)
            {
                BufferProtocol_OnReceivedByte('-');
                DashDue = 0;
                Restarts++;
                Pc = PC_SEND_COLON;
            }
            else
            {
                SendDataByte();
            }
            break;
        case PC_SEND_COLON:
            NameSeen = 0;
            BufferProtocol_OnReceivedByte(':');
            Pc = PC_WAIT_NAME;
            break;
        case PC_WAIT_NAME:
            if (NameSeen)
            {
                BufferProtocol_OnReceivedByte(';');
                NextNumber = 0;
                Pc = PC_SENDING;
            }
            break;   // Otherwise the line is idle in this slot
        }
        NextArrival += ArrivalPeriod;
    }
    if (t > Now) Now = t;
}

// Called by the UART stub for every byte the target sends on UART0 (= what the PC program receives)
static void OnUart0Byte(uint8_t Byte)
{
    int IsStringByte = (UartEchoLength == LastEchoLength);   // Name or overrun report, not echo
    LastEchoLength = UartEchoLength;

    if (IsStringByte)
    {
        memmove(StringTail, StringTail + 1, sizeof(StringTail) - 1);
        StringTail[sizeof(StringTail) - 1] = (char)Byte;
        if (memcmp(StringTail, ":Thor:", 6) == 0) NameSeen = 1;
        if (Byte == ';' && (++SemicolonsInStrings % 2) == 0)
        {
            ReportsSeen++;   // A complete ";n;"
            if (Sc->ReactionMs >= 0 && Pc == PC_SENDING && !DashDue)
            {
                DashDue = 1;
                DashAt = Now + Sc->ReactionMs * 1000.0;
            }
        }
    }

    // Wait until UDR0 is empty, i.e. at most one byte is left in the shift register
    double UdrFreeAt = TxLineFreeAt - TARGET_BYTE_US;
    AdvanceTo(UdrFreeAt > Now ? UdrFreeAt : Now);
    TxLineFreeAt = (TxLineFreeAt > Now ? TxLineFreeAt : Now) + TARGET_BYTE_US;
    AdvanceTo(Now + CPU_PER_BYTE);
}

static void RunScenario(const Scenario_t *Scenario, int *AllOk)
{
    Sc = Scenario;

    // Fresh start and handshake
    UartOnPutChar = 0;
    BufferProtocol_Init();
    BufferProtocol_OnReceivedByte(':');
    BufferProtocol_Service();
    BufferProtocol_OnReceivedByte(';');
    UartOut_Clear();

    Now = 0;
    End = Sc->Seconds * 1e6;
    TxLineFreeAt = 0;
    Pc = PC_SENDING;
    NextNumber = 0;
    DashDue = 0;
    Restarts = 0;
    ReportsSeen = 0;
    SemicolonsInStrings = 0;
    memset(StringTail, 0, sizeof(StringTail));
    LastEchoLength = 0;
    Sent = AcceptedCount = Overruns = MaxFill = 0;
    FirstOverrunAt = -1;
    LongestService = 0;
    ArrivalPeriod = Sc->IntervalMs * 1000.0;
    if (ArrivalPeriod < PC_BYTE_US) ArrivalPeriod = PC_BYTE_US;
    NextArrival = ArrivalPeriod;
    UartOnPutChar = OnUart0Byte;

    double NextSecond = 1e6;
    int DirtyRows = 8;   // All rows are drawn at startup

    while (Now < End)
    {
        double ServiceStart = Now;
        BufferProtocol_Service();
        if (Now - ServiceStart > LongestService) LongestService = Now - ServiceStart;

        AdvanceTo(Now + LOOP_US);
        if (Now >= NextSecond)
        {
            NextSecond += 1e6;
            DirtyRows += 4;
        }
        if (DirtyRows > 0 && Sc->DisplayRowUs > 0)
        {
            DirtyRows--;
            AdvanceTo(Now + Sc->DisplayRowUs);
        }
    }
    // The PC program has stopped: let the main loop empty the buffer
    for (int i = 0; i < 1000; i++)
    {
        BufferProtocol_Service();
    }
    UartOnPutChar = 0;

    char Interval[16], Display[16], First[16], Longest[16];
    snprintf(Interval, sizeof(Interval), "%g ms", Sc->IntervalMs);
    if (Sc->DisplayRowUs > 0) snprintf(Display, sizeof(Display), "%.1f ms", Sc->DisplayRowUs / 1000.0);
    else snprintf(Display, sizeof(Display), "intet");
    if (FirstOverrunAt >= 0) snprintf(First, sizeof(First), "%.1f s", FirstOverrunAt / 1e6);
    else snprintf(First, sizeof(First), "-");
    if (LongestService >= 1e6) snprintf(Longest, sizeof(Longest), "%.1f s", LongestService / 1e6);
    else snprintf(Longest, sizeof(Longest), "%.1f ms", LongestService / 1000.0);

    if (Sc->ReactionMs < 0)
    {
        int EchoOk = UartEchoLength == AcceptedCount && memcmp(UartEcho, AcceptedBytes, AcceptedCount) == 0;
        *AllOk &= EchoOk;
        printf("| %-7s | %-7s | %6u | %6u | %2u/63 | %-6s | %-8s | %s |\n",
               Interval, Display, Sent, Overruns, MaxFill, First, Longest, EchoOk ? "OK" : "FEJL");
    }
    else
    {
        printf("| %-7s | %-7s | %3g ms | %6u | %6u | %6u | %4d | %-8s |\n",
               Interval, Display, Sc->ReactionMs, Sent, Overruns, ReportsSeen, Restarts, Longest);
    }
}

int main(void)
{
    static const Scenario_t Ignore[] =
    {
        {    1, 0,    60, -1 },   // Display not connected (Ssd1306 functions return at once)
        {    1, 3100, 60, -1 },
        {    1, 5000, 60, -1 },
        {    2, 3100, 60, -1 },
        {    2, 5000, 60, -1 },
        {    3, 5000, 60, -1 },
        {    5, 5000, 60, -1 },
        {   10, 5000, 60, -1 },
        {  121, 5000, 120, -1 },
        { 1000, 5000, 120, -1 },
    };
    static const Scenario_t React[] =
    {
        { 1, 3100, 60,   0 },
        { 1, 3100, 60,  20 },
        { 1, 5000, 60,  20 },
        { 1, 5000, 60, 100 },
        { 2, 5000, 60,  20 },
    };
    int AllOk = 1;

    SREG = 0x80;
    printf("=== Timing-simulering: 9600 baud, ringbuffer 64 (63 pladser) ===\n\n");
    printf("Tabel 1: PC'en ignorerer \";n;\" og sender videre\n\n");
    printf("| Interval | Displaylinje | Sendt | Overruns | Max fyld | 1. overrun | Laengste Service() | Ekko = accepterede |\n");
    printf("|---|---|---|---|---|---|---|---|\n");
    for (size_t i = 0; i < sizeof(Ignore) / sizeof(Ignore[0]); i++)
    {
        RunScenario(&Ignore[i], &AllOk);
    }
    printf("\nTabel 2: PC'en reagerer paa foerste \";n;\" med '-', ':' ... ';' og starter forfra fra 0\n\n");
    printf("| Interval | Displaylinje | Reaktionstid | Sendt | Overruns | Rapporter modtaget | Genstarter | Laengste Service() |\n");
    printf("|---|---|---|---|---|---|---|---|\n");
    for (size_t i = 0; i < sizeof(React) / sizeof(React[0]); i++)
    {
        RunScenario(&React[i], &AllOk);
    }
    printf("\nEkko-kontrol (tabel 1): %s\n", AllOk ? "OK i alle scenarier" : "FEJL");
    return AllOk ? 0 : 1;
}

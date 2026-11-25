/**
 * @file test_buffer_protocol.c
 * @brief Tests of buffer_protocol.c (compiled unchanged from src/) against the protocol in
 *        the assignment, with the test playing the PC program ("the opposite party").
 *
 *   Rx(b)      = the UART1 receive interrupt gets byte b (BufferProtocol_OnReceivedByte)
 *   Service()  = one round of the main loop (BufferProtocol_Service)
 *   UartOut    = everything the target sent on UART0
 */
#include "test_framework.h"
#include "test_stubs.h"
#include "buffer_protocol/buffer_protocol.h"

#include <stdlib.h>
#include <string.h>

#define CAPACITY 63   // RINGBUFFER_SIZE - 1

static void Rx(uint8_t Byte)
{
    BufferProtocol_OnReceivedByte(Byte);
}

static void RxSequence(int First, int Count)
{
    for (int i = 0; i < Count; i++)
    {
        Rx((uint8_t)(First + i));
    }
}

static void Service(void)
{
    BufferProtocol_Service();
}

static BufferStatus_t Status(void)
{
    BufferStatus_t s;
    BufferProtocol_GetStatus(&s);
    return s;
}

// Fresh start + the handshake ':' -> ":Thor:" -> ';'
static void StartTest(void)
{
    BufferProtocol_Init();
    UartOnPutChar = 0;
    Rx(':');
    Service();
    Rx(';');
    Service();
    UartOut_Clear();
}

static int OutputIsSequence(int First, int Count)
{
    if (UartOutLength != (uint32_t)Count)
    {
        return 0;
    }
    for (int i = 0; i < Count; i++)
    {
        if (UartOut[i] != (uint8_t)(First + i))
        {
            return 0;
        }
    }
    return 1;
}

static void PrintOutput(const char *Label)
{
    printf("       %s (%u bytes): \"", Label, UartOutLength);
    for (uint32_t i = 0; i < UartOutLength && i < 60; i++)
    {
        uint8_t c = UartOut[i];
        if (c >= 0x20 && c < 0x7F) putchar(c); else printf("\\x%02X", c);
    }
    printf("%s\"\n", UartOutLength > 60 ? "..." : "");
}

// --------------------------------------------------------------------------------

static void Test_InitialState(void)
{
    TEST_BEGIN("BP-01", "Starttilstand: alt undtagen ':' ignoreres (intet ekko, ingen taelling)");
    BufferProtocol_Init();
    UartOut_Clear();
    uint32_t RxBefore = Status().ReceivedCount;
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_COLON);
    for (int b = 0; b < 256; b++)
    {
        if (b != ':')
        {
            Rx((uint8_t)b);
            Service();
        }
    }
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_COLON);
    CHECK_EQ(UartOutLength, 0);
    CHECK_EQ(Status().ReceivedCount - RxBefore, 0);
    TEST_END();
}

static void Test_ColonSendsName(void)
{
    TEST_BEGIN("BP-02", "':' -> \":Thor:\" sendes paa UART0 praecis en gang, venter paa ';'");
    BufferProtocol_Init();
    UartOut_Clear();
    Rx(':');
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_SEMICOLON);
    CHECK_EQ(UartOutLength, 0);   // The ISR itself sends nothing
    Service();
    CHECK(UartOut_Equals(":Thor:", 6));
    PrintOutput("UART0");
    Service();
    CHECK_EQ(UartOutLength, 6);   // Not sent twice
    TEST_END();

    TEST_BEGIN("BP-03", "Mens der ventes paa ';': tal ignoreres, nyt ':' sender navnet igen");
    UartOut_Clear();
    RxSequence(0, 10);
    Service();
    CHECK_EQ(UartOutLength, 0);
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_SEMICOLON);
    Rx(':');
    Service();
    CHECK(UartOut_Equals(":Thor:", 6));
    TEST_END();

    TEST_BEGIN("BP-04", "';' starter ringbuffer-testen");
    Rx(';');
    Service();
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_RUNNING);
    TEST_END();
}

static void Test_EchoSequence(void)
{
    TEST_BEGIN("BP-05", "Ekko: 0..255 med wrap til 0, 4 runder (1034 bytes), main-loop efter hver byte");
    StartTest();
    for (int i = 0; i < 4 * 256 + 10; i++)
    {
        Rx((uint8_t)i);
        Service();
        CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_RUNNING);
    }
    CHECK(OutputIsSequence(0, 4 * 256 + 10));
    CHECK_EQ(Status().OverrunCount, 0);
    CHECK_EQ(Status().MaxFill, 1);
    TEST_END();

    TEST_BEGIN("BP-06", "Kontroltegn som data: '_'(95) '-'(45) ':'(58) ';'(59) 0x96(150) ekkoes naar de er det naeste tal");
    StartTest();
    for (int b = 40; b < 160; b++)   // 40..159 contains all five
    {
        Rx((uint8_t)b);
        Service();
        CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_RUNNING);
    }
    CHECK(OutputIsSequence(40, 120));
    CHECK_EQ(Status().SyncErrorCount, 0);
    TEST_END();

    TEST_BEGIN("BP-07", "Burst: 63 bytes (fuld buffer) foer main-loopen kommer til -> ingen overrun");
    StartTest();
    uint16_t OvrBefore = Status().OverrunCount;
    RxSequence(0, CAPACITY);
    Service();
    CHECK(OutputIsSequence(0, CAPACITY));
    CHECK_EQ(Status().OverrunCount - OvrBefore, 0);
    CHECK_EQ(Status().MaxFill, CAPACITY);
    TEST_END();
}

static void Test_Overrun(void)
{
    char Expected[1024];
    int Length = 0;

    TEST_BEGIN("BP-08", "Overrun: 100 bytes uden main-loop -> 0..62 ekkoes, 63..99 rapporteres som \";n;\"");
    StartTest();
    uint16_t OvrBefore = Status().OverrunCount;
    RxSequence(0, 100);
    Service();
    for (int v = 63; v < 100; v++)
    {
        Length += sprintf(Expected + Length, ";%d;", v);
    }
    for (int v = 0; v < 63; v++)
    {
        Expected[Length++] = (char)v;
    }
    CHECK(UartOut_Equals(Expected, (uint32_t)Length));
    CHECK_EQ(Status().OverrunCount - OvrBefore, 37);
    PrintOutput("UART0");
    TEST_END();

    TEST_BEGIN("BP-09", "Overrun-rapport for 255 og 0 (wrap) formateres \";255;\" og \";0;\"");
    StartTest();
    RxSequence(192, 63 + 3);   // 192..254 fill the buffer, 255, 0 and 1 are lost
    Service();
    CHECK(UartOutLength >= 15 && memcmp(UartOut, ";255;;0;;1;", 11) == 0);
    PrintOutput("UART0");
    TEST_END();

    TEST_BEGIN("BP-10", "Efter overrun sender PC'en '-' -> starttilstand, uafsendte bytes kasseres");
    StartTest();
    RxSequence(0, 70);
    Service();           // Report ";63;" ... ";69;" and echo 0..62
    RxSequence(70, 5);   // 70..74 are waiting
    Rx('-');             // The PC program has seen the report
    UartOut_Clear();
    Service();
    CHECK_EQ(UartOutLength, 0);   // 70..74 are thrown away
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_COLON);
    // ... and the test can be started again
    Rx(':');
    Service();
    Rx(';');
    RxSequence(0, 10);
    Service();
    CHECK(UartOut_Equals(":Thor:\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09", 16));
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_RUNNING);
    TEST_END();

    TEST_BEGIN("BP-11", "En dash 0x96 (Windows-1252 '-') virker ogsaa som overrun-kvittering");
    StartTest();
    RxSequence(0, 10);
    Rx(0x96);   // Expected was 10
    Service();
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_COLON);
    TEST_END();

    TEST_BEGIN("BP-12", "Kendt begraensning: mistes over 63 tal i traek, rapporteres kun de foerste 63");
    StartTest();
    OvrBefore = Status().OverrunCount;
    RxSequence(0, 200);   // 0..62 stored, 63..199 lost (137 bytes)
    Service();
    // The reports are sent before the echo: the first (all - echo) bytes are ";63;;64;..."
    uint32_t ReportLength = UartOutLength - UartEchoLength;
    Length = 0;
    for (int v = 63; v < 63 + 63; v++)
    {
        Length += sprintf(Expected + Length, ";%d;", v);
    }
    printf("       tabt=%u  rapporteret: \";63;\" .. \";125;\" (%u tegn), ekko=%u bytes\n",
           (unsigned)(Status().OverrunCount - OvrBefore), ReportLength, UartEchoLength);
    CHECK_EQ(Status().OverrunCount - OvrBefore, 137);
    CHECK_EQ(ReportLength, (uint32_t)Length);
    CHECK(memcmp(UartOut, Expected, (size_t)Length) == 0);   // 126..199 are counted (OVR) but not reported
    CHECK_EQ(UartEchoLength, 63);
    TEST_END();
}

static void Test_SyncAndRestart(void)
{
    TEST_BEGIN("BP-13", "'_' (synk-fejl) midt i data -> starttilstand, SYNC+1, ventende bytes kasseres");
    StartTest();
    uint16_t SyncBefore = Status().SyncErrorCount;
    RxSequence(0, 20);
    Rx('_');   // Expected was 20
    Service();
    CHECK_EQ(UartOutLength, 0);
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_COLON);
    CHECK_EQ(Status().SyncErrorCount - SyncBefore, 1);
    TEST_END();

    TEST_BEGIN("BP-14", "':' midt i en koerende test -> navnet sendes, venter paa ';', gamle data kasseres");
    StartTest();
    RxSequence(0, 20);
    Rx(':');
    Service();
    CHECK(UartOut_Equals(":Thor:", 6));
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_SEMICOLON);
    TEST_END();

    TEST_BEGIN("BP-15", "Foerste byte efter ';' er data uanset vaerdi (fx '_' = 95)");
    StartTest();
    Rx('_');
    Rx('_' + 1);
    Service();
    CHECK(UartOut_Equals("_`", 2));
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_RUNNING);
    TEST_END();

    TEST_BEGIN("BP-16", "Hul i raekkefoelgen (10,11,13): 13 er data, og der synkes videre fra 14");
    StartTest();
    Rx(10); Rx(11); Rx(13); Rx(14);
    Service();
    CHECK(UartOut_Equals("\x0A\x0B\x0D\x0E", 4));
    Rx('_');   // Now '_' is not 15 -> sync error
    Service();
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_COLON);
    TEST_END();

    TEST_BEGIN("BP-17", "'_' og ':' kommer foer main-loopen naar rundt -> kun \":Thor:\" sendes, ingen gamle data");
    StartTest();
    RxSequence(0, 30);
    Rx('_');
    Rx(':');
    Service();
    CHECK(UartOut_Equals(":Thor:", 6));
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_SEMICOLON);
    TEST_END();
}

// --------------------------------------------------------------------------------
// The UART1 interrupt fires while the main loop is blocked in Uart0_PutChar()
// --------------------------------------------------------------------------------

static int NextToInject;
static int InjectLeft;
static int InjectResetAfter;

static void InjectDataWhileSending(uint8_t Sent)
{
    (void)Sent;
    if (InjectLeft > 0)
    {
        Rx((uint8_t)NextToInject++);
        InjectLeft--;
    }
}

static void InjectResetWhileSending(uint8_t Sent)
{
    (void)Sent;
    if (--InjectResetAfter == 0)
    {
        Rx('_');
    }
}

static void Test_InterruptDuringService(void)
{
    TEST_BEGIN("BP-18", "ISR'en laegger nye bytes i bufferen mens main-loopen sender ekko -> intet tab, rigtig raekkefoelge");
    StartTest();
    uint16_t OvrBefore = Status().OverrunCount;
    RxSequence(0, 10);
    NextToInject = 10;
    InjectLeft = 5000;
    UartOnPutChar = InjectDataWhileSending;   // One new byte arrives per byte sent, as at equal baud rates
    for (int i = 0; i < 10000 && UartOutLength < 5010; i++)
    {
        Service();
    }
    UartOnPutChar = 0;
    CHECK(OutputIsSequence(0, 5010));
    CHECK_EQ(Status().OverrunCount - OvrBefore, 0);
    CHECK(Status().MaxFill <= CAPACITY);
    TEST_END();

    TEST_BEGIN("BP-19", "'_' modtages midt i ekko-loekken -> loekken stopper med det samme");
    StartTest();
    RxSequence(0, 40);
    InjectResetAfter = 3;
    UartOnPutChar = InjectResetWhileSending;
    Service();
    UartOnPutChar = 0;
    CHECK_EQ(UartOutLength, 3);   // 0, 1, 2 were sent, then '_' arrived
    Service();
    CHECK_EQ(UartOutLength, 3);   // The other 37 bytes were thrown away
    CHECK_EQ(BufferProtocol_GetState(), BUFFER_STATE_WAIT_FOR_COLON);
    TEST_END();
}

static void Test_Statistics(void)
{
    TEST_BEGIN("BP-20", "Statistik til displayet: RX-taeller og de 5 seneste bytes");
    StartTest();
    uint32_t RxBefore = Status().ReceivedCount;
    RxSequence(250, 10);   // 250..255, 0..3
    Service();
    BufferStatus_t s = Status();
    CHECK_EQ(s.ReceivedCount - RxBefore, 10);
    CHECK_EQ(s.Latest[0], 255);
    CHECK_EQ(s.Latest[1], 0);
    CHECK_EQ(s.Latest[2], 1);
    CHECK_EQ(s.Latest[3], 2);
    CHECK_EQ(s.Latest[4], 3);
    CHECK_EQ(s.State, BUFFER_STATE_RUNNING);
    CHECK_EQ(SREG & 0x80, 0x80);   // GetStatus() restores the interrupt flag after cli()
    TEST_END();
}

int main(void)
{
    SREG = 0x80;   // Interrupts enabled, as after sei() in main()
    printf("=== Protokol (src/buffer_protocol.c) - testen spiller PC-programmet ===\n\n");
    Test_InitialState();
    Test_ColonSendsName();
    Test_EchoSequence();
    Test_Overrun();
    Test_SyncAndRestart();
    Test_InterruptDuringService();
    Test_Statistics();
    return TEST_SUMMARY("Protokol");
}

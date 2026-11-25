/**
 * @file buffer_protocol.h
 * @author jma
 * @date 2026-11-23
 * @brief Ring buffer test against the PC program (the "opposite party")
 *
 * Data bytes are received on UART1 (CP2102). Everything is sent back on UART0 (mEDBG).
 *
 *   1. ':' received                 -> ":Thor:" is sent on UART0, wait for ';'
 *   2. ';' received                 -> the ring buffer test starts
 *   3. Bytes 0, 1, ..., 255, 0, ... -> put in the ring buffer by the UART1 receive interrupt
 *   4. Main loop                    -> takes the bytes from the tail up to the head and
 *                                      sends them back on UART0
 *   5. Ring buffer full (overrun)   -> the new byte is thrown away and ";<byte>;" is sent on UART0
 *   6. '_' (sync error) or '-'      -> back to step 1 (the PC program has detected an error
 *      (overrun acknowledged)          or has received our overrun report)
 *
 * While the test is running, the control characters are also valid data bytes
 * (e.g. '_' = 95). A byte is therefore only treated as a control character if it is
 * NOT the next expected number in the sequence.
 */
#ifndef BUFFER_PROTOCOL_H
#define BUFFER_PROTOCOL_H

#include <stdint.h>

#define PROTOCOL_CHAR_START          ':'   // Start: send the user name
#define PROTOCOL_CHAR_GO             ';'   // The user name has been received: start the ring buffer test
#define PROTOCOL_CHAR_SYNC_ERROR     '_'   // The PC program has found an error in the echoed data
#define PROTOCOL_CHAR_OVERRUN_ACK    '-'   // The PC program has received our overrun report
#define PROTOCOL_CHAR_OVERRUN_ACK2   0x96  // En dash in Windows-1252 (the assignment text shows an en dash)

#define BUFFER_PROTOCOL_LATEST_COUNT 5     // Number of latest bytes shown in the display

typedef enum
{
    BUFFER_STATE_WAIT_FOR_COLON,       // Initial state: waiting for ':'
    BUFFER_STATE_WAIT_FOR_SEMICOLON,   // User name sent: waiting for ';'
    BUFFER_STATE_RUNNING               // Data bytes are received into the ring buffer
} BufferState_t;

typedef struct
{
    BufferState_t State;
    uint32_t ReceivedCount;    // Data bytes received since startup
    uint16_t OverrunCount;     // Bytes lost because the ring buffer was full
    uint16_t SyncErrorCount;   // Number of '_' received from the PC program
    uint8_t  MaxFill;          // Highest number of bytes that have been waiting in the ring buffer
    uint8_t  Latest[BUFFER_PROTOCOL_LATEST_COUNT];   // The last bytes put in the ring buffer, oldest first
} BufferStatus_t;

// Empties the buffers and starts in BUFFER_STATE_WAIT_FOR_COLON
void BufferProtocol_Init(void);

// Called from the UART1 receive interrupt with every received byte
void BufferProtocol_OnReceivedByte(uint8_t ReceivedByte);

// Called from the main loop: sends the user name, overrun reports and the echo on UART0
void BufferProtocol_Service(void);

BufferState_t BufferProtocol_GetState(void);
void BufferProtocol_GetStatus(BufferStatus_t *Status);

#endif // BUFFER_PROTOCOL_H

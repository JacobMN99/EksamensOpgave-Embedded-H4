/**
 * @file uart.h
 * @author jma
 * @date 2026-11-30
 * @brief Interrupt driven driver for both UARTs on the ATmega328PB
 *
 *   UART0 (PD0 = RXD0, PD1 = TXD0) -> PC via the mEDBG virtual COM port.
 *                                     Receives the DHT22 #2 on/off commands.
 *   UART1 (PB4 = RXD1, PB3 = TXD1) -> PC via the CP2102 USB-to-serial module.
 *                                     Receives the LED 3 commands.
 * The measurements are sent on BOTH UARTs.
 *
 * Both receive and transmit go through a ring buffer per UART, so the main loop
 * never waits for a byte to be sent (unless the transmit buffer is full).
 * The two UARTs have the same register layout, so one set of functions handles
 * both via a table of register POINTERS (see uart.c).
 */
#ifndef UART_H_
#define UART_H_

#include <stdint.h>
#include "ProjectDefines.h"  // F_CPU

// Baud rate for both UARTs. Double speed mode (U2X) gives 0.2 % error at 8 and 16 MHz.
#define BAUD 9600UL

// UBRR for double speed mode (U2X = 1), rounded to the nearest value
#define UBRR_VALUE ((uint16_t)(((F_CPU + 4UL * BAUD) / (8UL * BAUD)) - 1))

// Size of the ring buffers (must be a power of 2, max. 128)
#define UART_RX_BUFFER_SIZE 32
#define UART_TX_BUFFER_SIZE 128

typedef enum
{
    UART_0 = 0,     // mEDBG
    UART_1,         // CP2102
    UART_COUNT
} UartId_t;

// Sets up the UART with BAUD, 8N1, and enables the receive interrupt
void Uart_Init(UartId_t Id);

// Puts one byte in the transmit buffer. Waits if the buffer is full,
// so it must only be called with interrupts enabled (from the main loop).
void Uart_PutChar(UartId_t Id, char Ch);
void Uart_PutString(UartId_t Id, const char *Text);

// Same as Uart_PutString(), but the text is in flash (made with PSTR("...") or PROGMEM).
// Constant texts are kept in flash, so they do not use any of the 2 KB RAM.
void Uart_PutString_P(UartId_t Id, const char *FlashText);

// Returns 1 and the next received byte in *Ch, or 0 if nothing has been received
uint8_t Uart_GetChar(UartId_t Id, char *Ch);

#endif /* UART_H_ */

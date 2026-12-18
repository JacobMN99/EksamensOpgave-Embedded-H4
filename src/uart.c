/**
 * @file uart.c
 * @author jma
 * @date 2026-11-30
 * @brief Interrupt driven driver for both UARTs on the ATmega328PB
 *
 * USART0 and USART1 have exactly the same registers and bit positions, only at
 * different addresses (0xC0-0xC6 and 0xC8-0xCE). So instead of writing every
 * function twice, each UART is described by a struct with POINTERS to its registers.
 * The bit names from USART0 (U2X0, RXEN0 ...) are used for both - they have the
 * same values as the USART1 names (U2X1, RXEN1 ...).
 */
#include "uart/uart.h"
#include "ringbuffer/ringbuffer.h"

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>

typedef struct
{
    volatile uint8_t *Ucsra;
    volatile uint8_t *Ucsrb;
    volatile uint8_t *Ucsrc;
    volatile uint8_t *Ubrrl;
    volatile uint8_t *Ubrrh;
    volatile uint8_t *Udr;
    RingBuffer_t Rx;
    RingBuffer_t Tx;
} Uart_t;

static uint8_t RxStorage[UART_COUNT][UART_RX_BUFFER_SIZE];
static uint8_t TxStorage[UART_COUNT][UART_TX_BUFFER_SIZE];

static Uart_t Uarts[UART_COUNT] =
{
    { &UCSR0A, &UCSR0B, &UCSR0C, &UBRR0L, &UBRR0H, &UDR0, { 0 }, { 0 } },
    { &UCSR1A, &UCSR1B, &UCSR1C, &UBRR1L, &UBRR1H, &UDR1, { 0 }, { 0 } },
};

void Uart_Init(UartId_t Id)
{
    Uart_t *Uart = &Uarts[Id];

    RingBuffer_Init(&Uart->Rx, RxStorage[Id], UART_RX_BUFFER_SIZE);
    RingBuffer_Init(&Uart->Tx, TxStorage[Id], UART_TX_BUFFER_SIZE);

    *Uart->Ubrrh = (uint8_t)(UBRR_VALUE >> 8);
    *Uart->Ubrrl = (uint8_t)(UBRR_VALUE & 0xFF);
    *Uart->Ucsra = (1 << U2X0);                                  // Double speed mode
    *Uart->Ucsrc = (1 << UCSZ01) | (1 << UCSZ00);                // 8 data bit, no parity, 1 stop bit
    *Uart->Ucsrb = (1 << RXEN0) | (1 << TXEN0) | (1 << RXCIE0);  // Receiver, transmitter, RX interrupt
}

void Uart_PutChar(UartId_t Id, char Ch)
{
    Uart_t *Uart = &Uarts[Id];

    while (!RingBuffer_Put(&Uart->Tx, (uint8_t)Ch))
    {
        // The buffer is full: wait until the UDRE interrupt has sent a byte
    }

    // Enable the "data register empty" interrupt, which sends the buffer byte by byte.
    // UCSRnB is also changed by the UDRE interrupt, so the read-modify-write is protected.
    uint8_t SavedSREG = SREG;
    cli();
    *Uart->Ucsrb |= (1 << UDRIE0);
    SREG = SavedSREG;
}

void Uart_PutString(UartId_t Id, const char *Text)
{
    while (*Text != '\0')
    {
        Uart_PutChar(Id, *Text++);
    }
}

void Uart_PutString_P(UartId_t Id, const char *FlashText)
{
    char Ch;

    while ((Ch = (char)pgm_read_byte(FlashText++)) != '\0')
    {
        Uart_PutChar(Id, Ch);
    }
}

uint8_t Uart_GetChar(UartId_t Id, char *Ch)
{
    uint8_t Value;

    if (!RingBuffer_Get(&Uarts[Id].Rx, &Value))
    {
        return 0;
    }
    *Ch = (char)Value;
    return 1;
}

// =====================================================================
// Interrupts - the same two functions are used for both UARTs
// =====================================================================

static inline void ReceiveInterrupt(Uart_t *Uart)
{
    uint8_t Value = *Uart->Udr;          // Reading UDR clears the interrupt flag
    (void)RingBuffer_Put(&Uart->Rx, Value);   // If the buffer is full the byte is lost
}

static inline void DataRegisterEmptyInterrupt(Uart_t *Uart)
{
    uint8_t Value;

    if (RingBuffer_Get(&Uart->Tx, &Value))
    {
        *Uart->Udr = Value;
    }
    else
    {
        *Uart->Ucsrb &= (uint8_t)~(1 << UDRIE0);  // Nothing more to send
    }
}

ISR(USART0_RX_vect)   { ReceiveInterrupt(&Uarts[UART_0]); }
ISR(USART1_RX_vect)   { ReceiveInterrupt(&Uarts[UART_1]); }
ISR(USART0_UDRE_vect) { DataRegisterEmptyInterrupt(&Uarts[UART_0]); }
ISR(USART1_UDRE_vect) { DataRegisterEmptyInterrupt(&Uarts[UART_1]); }

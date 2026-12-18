/**
 * @file ProjectDefines.h
 * @author jma
 * @date 2026-11-30
 * @brief Project-wide defines: clock frequency, timer period and all pin assignments
 */

#ifndef PROJECTDEFINES_H_
#define PROJECTDEFINES_H_

// The clock is 16 MHz on this board (measured 2026-12-17: with F_CPU = 8 MHz the UART ran at
// 19200 instead of 9600 baud, and the program time ran exactly 2x faster than the PC clock).
// Everything else (timers, baud rate, I2C) is calculated from F_CPU.
#define F_CPU 16000000UL

#include <avr/io.h>
#include <avr/interrupt.h>

// =====================================================================
// Timer interrupt
// =====================================================================

// Period of the Timer 1 interrupt in ms (the assignment suggests 500 ms - 1 s).
// Max. approx. 1048 ms at 16 MHz and prescaler 256.
#define TIMER_INTERRUPT_MS              1000

// The DHT22 measurements are done in every N'th Timer 1 interrupt.
// The DHT22 datasheet says at least 2 s between two measurements on the same sensor,
// so with a 1000 ms interrupt N = 2 gives a measurement every 2 s.
// Set it to 1 to measure in every interrupt (the sensor may then return the old value).
#define DHT_MEASURE_EVERY_N_INTERRUPTS  2

// =====================================================================
// Red / green LED (toggled in every Timer 1 interrupt, always opposite)
// They MUST be on the same port: the ISR toggles both bits in one write,
// so there is never a moment where both are on or both are off.
// =====================================================================
#define RED_LED_PORT    PORTB
#define RED_LED_DDR     DDRB
#define RED_LED_BIT     PORTB0      // D8

#define GREEN_LED_PORT  PORTB
#define GREEN_LED_DDR   DDRB
#define GREEN_LED_BIT   PORTB1      // D9

// =====================================================================
// LED 3 - switched on/off from the PC (UART1). The port and bit can be
// changed at runtime with a command, this is only the start value.
// =====================================================================
#define LED3_DEFAULT_PORT_LETTER  'B'
#define LED3_DEFAULT_BIT          2         // PB2 = D10

// =====================================================================
// DHT22 sensors (single-wire data line, needs a pull-up - most modules have one)
// Written as { DDR, PORT, PIN, bit } for a Dht22_Pin_t
// =====================================================================
#define DHT22_SENSOR1_PIN   { &DDRD, &PORTD, &PIND, PORTD4 }   // D4
#define DHT22_SENSOR2_PIN   { &DDRD, &PORTD, &PIND, PORTD5 }   // D5

// =====================================================================
// Buttons (to GND, internal pull-up). PD2 = INT0, PD3 = INT1 (fixed in hardware).
// =====================================================================
// INT0 (PD2): turns the DHT22 #2 measurement ON
// INT1 (PD3): turns the DHT22 #2 measurement OFF

// =====================================================================
// Pins that LED 3 must NOT be moved to, because they are used by something else.
// One bit per pin in each port.
// =====================================================================
#define RESERVED_PINS_PORTB ((1 << RED_LED_BIT) | (1 << GREEN_LED_BIT) | \
                             (1 << PORTB3) | (1 << PORTB4) |   /* TXD1 / RXD1 (CP2102)     */ \
                             (1 << PORTB6) | (1 << PORTB7))    /* XTAL1 / XTAL2 (the clock) */
#define RESERVED_PINS_PORTC ((1 << PORTC4) | (1 << PORTC5) |   /* SDA0 / SCL0 (display)     */ \
                             (1 << PORTC6))                    /* RESET                     */
#define RESERVED_PINS_PORTD ((1 << PORTD0) | (1 << PORTD1) |   /* RXD0 / TXD0 (mEDBG)       */ \
                             (1 << PORTD2) | (1 << PORTD3) |   /* Buttons INT0 / INT1       */ \
                             (1 << PORTD4) | (1 << PORTD5))    /* DHT22 #1 / #2             */
#define RESERVED_PINS_PORTE 0

#endif /* PROJECTDEFINES_H_ */

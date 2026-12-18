/**
 * @file timer.h
 * @author jma
 * @date 2026-11-30
 * @brief Set-up of the three timers
 *
 *   Timer 0: interrupt every 1 ms -> millisecond counter (button debounce)
 *   Timer 1: CTC interrupt every TIMER_INTERRUPT_MS -> the "main" timer interrupt.
 *            The ISR itself is in measurement.c, because that is where the
 *            DHT22 measurements and the LED toggling happen.
 *   Timer 2: free running, no interrupt, F_CPU / 8 -> used to time the DHT22 pulses
 */
#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include "ProjectDefines.h"  // F_CPU

// Timer 2 ticks per microsecond (1 at 8 MHz, 2 at 16 MHz)
#define TIMER2_TICKS_PER_US ((uint8_t)(F_CPU / 8UL / 1000000UL))

// Sets up Timer 1 in CTC mode with an interrupt every timeout_ms
// (max. approx. 1048 ms at 16 MHz and prescaler 256)
void Timer1_Init_ms(uint16_t timeout_ms);

// Sets up Timer 0 to give an interrupt every millisecond
void Timer0_Init_1ms(void);

// Returns the number of milliseconds since Timer 0 was started (wraps around after 65535 ms).
// Safe to call from both the main loop and from interrupts.
uint16_t Timer0_GetMilliseconds(void);

// Starts Timer 2 free running with prescaler 8. Read TCNT2 to measure short times.
void Timer2_Init_FreeRunning(void);

#endif // TIMER_H

/**
 * @file timer.c
 * @author jma
 * @date 2026-11-30
 * @brief Set-up of the three timers (the Timer 1 ISR is in measurement.c)
 */
#include "timer/timer.h"

#include <avr/io.h>
#include <avr/interrupt.h>

// Milliseconds counted by the Timer 0 interrupt
static volatile uint16_t Milliseconds = 0;

// =====================================================================
// Timer 1 - the main timer interrupt
// =====================================================================

void Timer1_Init_ms(uint16_t timeout_ms)
{
    // 1. Reset the registers to be safe
    TCCR1A = 0;
    TCCR1B = 0;
    TCNT1  = 0;

    // 2. CTC mode (Clear Timer on Compare Match): WGM13:0 = 0100 -> WGM12 in TCCR1B
    TCCR1B |= (1 << WGM12);

    // 3. Calculate OCR1A from the wanted number of milliseconds.
    //    Ticks = (F_CPU / Prescaler / 1000) * timeout_ms
    //    At 16 MHz and prescaler 256: 62,500 ticks per second -> 1000 ms = 62,500 ticks
    uint32_t ticks = ((F_CPU / 256UL) * timeout_ms) / 1000UL;

    if (ticks > 0)
    {
        ticks--;   // The comparison starts from 0
    }
    if (ticks > 65535)
    {
        ticks = 65535;   // 16-bit max
    }
    OCR1A = (uint16_t)ticks;

    // 4. Enable the Compare Match A interrupt
    TIMSK1 |= (1 << OCIE1A);

    // 5. Start the timer with prescaler 256 (CS12 = 1, CS11 = 0, CS10 = 0)
    TCCR1B |= (1 << CS12);
}

// =====================================================================
// Timer 0 - 1 ms tick
// =====================================================================

void Timer0_Init_1ms(void)
{
    TCCR0A = 0;
    TCCR0B = 0;
    TCNT0  = 0;

    // CTC mode: WGM02:0 = 010 -> WGM01 in TCCR0A
    TCCR0A |= (1 << WGM01);

    // F_CPU / 64 / 1000 ticks per ms (16 MHz: 250 -> OCR0A = 249)
    OCR0A = (uint8_t)((F_CPU / 64UL / 1000UL) - 1);

    // Prescaler 64: CS01 = 1, CS00 = 1
    TCCR0B |= (1 << CS01) | (1 << CS00);

    TIMSK0 |= (1 << OCIE0A);
}

uint16_t Timer0_GetMilliseconds(void)
{
    // The counter is 16 bit and is read in two instructions, so interrupts are
    // disabled briefly to make sure the ISR does not change it halfway through.
    uint8_t SavedSREG = SREG;
    cli();
    uint16_t Value = Milliseconds;
    SREG = SavedSREG;
    return Value;
}

ISR(TIMER0_COMPA_vect)
{
    Milliseconds++;
}

// =====================================================================
// Timer 2 - free running time base for the DHT22 (16 MHz / 8 = 2 ticks per us)
// =====================================================================

void Timer2_Init_FreeRunning(void)
{
    TCCR2A = 0;               // Normal mode, counts 0-255 and wraps around
    TCNT2  = 0;
    TIMSK2 = 0;               // No interrupts - TCNT2 is just read
    TCCR2B = (1 << CS21);     // Prescaler 8
}

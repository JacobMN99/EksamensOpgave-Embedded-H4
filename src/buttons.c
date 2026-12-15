/**
 * @file buttons.c
 * @author jma
 * @date 2026-11-30
 * @brief Two external buttons (INT0 / INT1) that turn the DHT22 #2 measurement on and off
 */
#include "buttons/buttons.h"
#include "measurement/measurement.h"
#include "timer/timer.h"

#include <avr/io.h>
#include <avr/interrupt.h>

static volatile uint8_t  PressedFlag = 0;
static volatile uint16_t LastPressTime[2] = { 0, 0 };   // [0] = INT0, [1] = INT1

void Buttons_Init(void)
{
    // PD2 and PD3 as inputs with pull-up
    DDRD  &= (uint8_t)~((1 << DDD2) | (1 << DDD3));
    PORTD |= (1 << PORTD2) | (1 << PORTD3);

    // Falling edge on both: ISCn1 = 1, ISCn0 = 0
    EICRA = (1 << ISC01) | (1 << ISC11);

    EIFR  = (1 << INTF0) | (1 << INTF1);    // Clear old flags (written as 1)
    EIMSK = (1 << INT0) | (1 << INT1);
}

uint8_t Buttons_TakePressedFlag(void)
{
    if (!PressedFlag)
    {
        return 0;
    }
    PressedFlag = 0;
    return 1;
}

// Returns 1 if the press is valid, 0 if it is contact bounce
static uint8_t IsValidPress(uint8_t Index)
{
    uint16_t Now = Timer0_GetMilliseconds();

    // The subtraction is done in uint16_t, so it also works when the counter wraps around
    if ((uint16_t)(Now - LastPressTime[Index]) < BUTTON_DEBOUNCE_MS)
    {
        return 0;
    }
    LastPressTime[Index] = Now;
    return 1;
}

ISR(INT0_vect)   // ON button
{
    if (IsValidPress(0))
    {
        Measurement_SetSensor2Enabled(1);
        PressedFlag = 1;
    }
}

ISR(INT1_vect)   // OFF button
{
    if (IsValidPress(1))
    {
        Measurement_SetSensor2Enabled(0);
        PressedFlag = 1;
    }
}

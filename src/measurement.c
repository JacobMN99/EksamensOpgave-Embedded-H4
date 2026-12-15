/**
 * @file measurement.c
 * @author jma
 * @date 2026-11-30
 * @brief The Timer 1 interrupt: toggles the red/green LEDs and measures on the DHT22 sensors
 */
#include "measurement/measurement.h"
#include "timer/timer.h"
#include "ProjectDefines.h"

#include <avr/io.h>
#include <avr/interrupt.h>

// The sensors, described with pointers to their registers (see ProjectDefines.h)
static const Dht22_Pin_t Sensors[SENSOR_COUNT] =
{
    DHT22_SENSOR1_PIN,
    DHT22_SENSOR2_PIN,
};

// Written by the ISR, read by the main loop
static volatile SensorResult_t Results_Isr[SENSOR_COUNT];
static volatile uint8_t  NewResultsFlag = 0;
static volatile uint8_t  TickFlag = 0;
static volatile uint32_t TickCount = 0;

// Written by the main loop (UART command) and the button interrupts, read by the ISR
static volatile uint8_t  Sensor2Enabled = 1;

void Measurement_Init(void)
{
    // Red LED on and green LED off from the start, so they are always opposite
    RED_LED_DDR    |= (1 << RED_LED_BIT);
    GREEN_LED_DDR  |= (1 << GREEN_LED_BIT);
    RED_LED_PORT   |= (1 << RED_LED_BIT);
    GREEN_LED_PORT &= (uint8_t)~(1 << GREEN_LED_BIT);

    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
    {
        Dht22_Init(&Sensors[i]);
        Results_Isr[i].Measured = 0;
    }

    Timer2_Init_FreeRunning();
    Timer1_Init_ms(TIMER_INTERRUPT_MS);
}

uint8_t Measurement_GetNewResults(SensorResult_t Results[SENSOR_COUNT])
{
    if (!NewResultsFlag)
    {
        return 0;
    }

    // The results are several bytes, so the copy is done with interrupts off.
    // (The Timer 1 ISR cannot be half-way through a write here: while it runs, main does not.)
    uint8_t SavedSREG = SREG;
    cli();
    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
    {
        Results[i].Measured = Results_Isr[i].Measured;
        Results[i].Status   = Results_Isr[i].Status;
        Results[i].Reading.TemperatureTenths = Results_Isr[i].Reading.TemperatureTenths;
        Results[i].Reading.HumidityTenths    = Results_Isr[i].Reading.HumidityTenths;
    }
    NewResultsFlag = 0;
    SREG = SavedSREG;
    return 1;
}

uint8_t Measurement_TakeTickFlag(void)
{
    if (!TickFlag)
    {
        return 0;
    }
    TickFlag = 0;
    return 1;
}

uint32_t Measurement_GetTickCount(void)
{
    uint8_t SavedSREG = SREG;
    cli();
    uint32_t Value = TickCount;
    SREG = SavedSREG;
    return Value;
}

void Measurement_SetSensor2Enabled(uint8_t Enabled)
{
    Sensor2Enabled = Enabled ? 1 : 0;
}

uint8_t Measurement_IsSensor2Enabled(void)
{
    return Sensor2Enabled;
}

// =====================================================================
// The Timer 1 interrupt
// ISR_NOBLOCK = interrupts are enabled again as the first thing in the ISR, so the
// UART receive interrupts do not lose bytes during the approx. 12 ms of DHT22 readings.
// It cannot interrupt itself: the next Timer 1 interrupt is TIMER_INTERRUPT_MS away.
// =====================================================================
ISR(TIMER1_COMPA_vect, ISR_NOBLOCK)
{
    static uint8_t InterruptsSinceMeasurement = 0;

    // 1) Toggle the red and green LED in the same instruction -> always opposite
    RED_LED_PORT ^= (1 << RED_LED_BIT) | (1 << GREEN_LED_BIT);

    TickCount++;
    TickFlag = 1;

    // 2) Measure on the DHT22 sensors (every DHT_MEASURE_EVERY_N_INTERRUPTS'th interrupt)
    if (++InterruptsSinceMeasurement < DHT_MEASURE_EVERY_N_INTERRUPTS)
    {
        return;
    }
    InterruptsSinceMeasurement = 0;

    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
    {
        // All sensors except the first one can be turned off
        if (i > 0 && !Sensor2Enabled)
        {
            Results_Isr[i].Measured = 0;
            continue;
        }

        Dht22_Reading_t Reading;
        Dht22_Status_t Status = Dht22_Read(&Sensors[i], &Reading);

        Results_Isr[i].Measured = 1;
        Results_Isr[i].Status   = Status;
        if (Status == DHT22_OK)
        {
            Results_Isr[i].Reading.TemperatureTenths = Reading.TemperatureTenths;
            Results_Isr[i].Reading.HumidityTenths    = Reading.HumidityTenths;
        }
    }
    NewResultsFlag = 1;
}

/**
 * @file measurement.h
 * @author jma
 * @date 2026-11-30
 * @brief The Timer 1 interrupt: toggles the red/green LEDs and measures on the DHT22 sensors
 *
 * The assignment says the measurements must be done "i forbindelse med et Timer Interrupt"
 * (taken literally), so Dht22_Read() is called INSIDE ISR(TIMER1_COMPA_vect).
 * The ISR is declared ISR_NOBLOCK: it enables interrupts again at once, so the UART,
 * button and 1 ms interrupts can still run during the approx. 12 ms the two readings take.
 * The DHT22 bit timing is measured with Timer 2 and tolerates these short interruptions.
 *
 * The main loop then fetches the results and prints them on the display and both UARTs.
 */
#ifndef MEASUREMENT_H
#define MEASUREMENT_H

#include <stdint.h>
#include "dht22/dht22.h"

#define SENSOR_COUNT 2

typedef struct
{
    uint8_t         Measured;   // 0 if the sensor was turned off and not measured
    Dht22_Status_t  Status;
    Dht22_Reading_t Reading;
} SensorResult_t;

// Sets up the LEDs, the DHT22 pins, Timer 2 (pulse timing) and Timer 1 (the interrupt)
void Measurement_Init(void);

// Copies the newest results to Results[0..SENSOR_COUNT-1].
// Returns 1 if there are new results since the last call, otherwise 0 (and copies nothing).
uint8_t Measurement_GetNewResults(SensorResult_t Results[SENSOR_COUNT]);

// Returns 1 once after every Timer 1 interrupt
uint8_t Measurement_TakeTickFlag(void);

// Number of Timer 1 interrupts since start
uint32_t Measurement_GetTickCount(void);

// Turns the measurement on DHT22 #2 on (1) or off (0). Safe to call from interrupts.
// (Sensor #1 is always measured.)
void Measurement_SetSensor2Enabled(uint8_t Enabled);
uint8_t Measurement_IsSensor2Enabled(void);

#endif // MEASUREMENT_H

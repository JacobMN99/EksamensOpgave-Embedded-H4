/**
 * @file dht22.c
 * @author jma
 * @date 2026-11-30
 * @brief Driver for the DHT22 (AM2302) temperature and humidity sensor
 */
#include "dht22/dht22.h"
#include "timer/timer.h"      // TIMER2_TICKS_PER_US
#include "ProjectDefines.h"

#include <avr/io.h>

// <util/delay.h> is NOT used: the MPLAB debug build uses -O0, and then _delay_us()
// is far too slow ("functions from <util/delay.h> won't work as designed").
// All waiting is timed with Timer 2 instead, which works at any optimization level.

// Microseconds -> Timer 2 ticks
#define US_TO_TICKS(us)      ((uint8_t)((us) * TIMER2_TICKS_PER_US))

// No pulse in the protocol is longer than 80 us, so 100 us means "the sensor is gone"
#define PULSE_TIMEOUT_TICKS  US_TO_TICKS(100)

// A high pulse longer than this is a 1. The datasheet says 0 = 26-28 us and 1 = 70 us, but the
// polling loop measures the pulses too short (it is slow without optimization, -O0).
// Measured on 1200 bits (2026-12-18): 0 = 13-27.5 us, 1 = 48-61.5 us, nothing in between.
// 38 us is in the middle of that gap, with approx. 10 us margin to both sides. It also works
// with optimization, where the pulses are measured closer to 27 us and 70 us.
#define BIT_THRESHOLD_TICKS  US_TO_TICKS(38)

static inline uint8_t ReadLevel(const Dht22_Pin_t *Sensor)
{
    return (*Sensor->Pin & (1 << Sensor->Bit)) ? 1 : 0;
}

// Waits as long as the line has the level Level.
// Returns 1 and the time in ticks in *ElapsedTicks, or 0 on timeout.
static uint8_t WaitWhileLevel(const Dht22_Pin_t *Sensor, uint8_t Level, uint8_t *ElapsedTicks)
{
    uint8_t Start = TCNT2;
    uint8_t Elapsed = 0;

    while (ReadLevel(Sensor) == Level)
    {
        // 8-bit subtraction also works when TCNT2 wraps around from 255 to 0
        Elapsed = (uint8_t)(TCNT2 - Start);
        if (Elapsed > PULSE_TIMEOUT_TICKS)
        {
            return 0;
        }
    }
    *ElapsedTicks = Elapsed;
    return 1;
}

// Waits Microseconds us (max. 255 / TIMER2_TICKS_PER_US) using Timer 2
static void WaitMicroseconds(uint8_t Microseconds)
{
    uint8_t Start = TCNT2;
    uint8_t Ticks = US_TO_TICKS(Microseconds);

    while ((uint8_t)(TCNT2 - Start) < Ticks)
    {
    }
}

void Dht22_Init(const Dht22_Pin_t *Sensor)
{
    *Sensor->Ddr  &= (uint8_t)~(1 << Sensor->Bit);   // Input
    *Sensor->Port |= (uint8_t) (1 << Sensor->Bit);   // Pull-up -> idle high
}

Dht22_Status_t Dht22_Read(const Dht22_Pin_t *Sensor, Dht22_Reading_t *Reading)
{
    uint8_t Data[5] = { 0, 0, 0, 0, 0 };
    uint8_t Ticks;

    // 1) Start signal: pull the line low for at least 1 ms (here 1.2 ms)
    *Sensor->Port &= (uint8_t)~(1 << Sensor->Bit);
    *Sensor->Ddr  |= (uint8_t) (1 << Sensor->Bit);
    for (uint8_t i = 0; i < 12; i++)
    {
        WaitMicroseconds(100);
    }

    // 2) Release the line (input with pull-up). The sensor answers after 20-40 us.
    *Sensor->Ddr  &= (uint8_t)~(1 << Sensor->Bit);
    *Sensor->Port |= (uint8_t) (1 << Sensor->Bit);

    // 3) Response: wait for the line to go low, then low 80 us and high 80 us
    if (!WaitWhileLevel(Sensor, 1, &Ticks))
    {
        return DHT22_ERROR_NO_RESPONSE;
    }
    if (!WaitWhileLevel(Sensor, 0, &Ticks) || !WaitWhileLevel(Sensor, 1, &Ticks))
    {
        return DHT22_ERROR_TIMEOUT;
    }

    // 4) 40 data bits, most significant bit first
    for (uint8_t BitNumber = 0; BitNumber < 40; BitNumber++)
    {
        uint8_t HighTicks;

        if (!WaitWhileLevel(Sensor, 0, &Ticks) ||       // 50 us low before every bit
            !WaitWhileLevel(Sensor, 1, &HighTicks))     // The length of the high pulse is the bit
        {
            return DHT22_ERROR_TIMEOUT;
        }

        uint8_t Index = BitNumber / 8;
        Data[Index] = (uint8_t)(Data[Index] << 1);
        if (HighTicks > BIT_THRESHOLD_TICKS)
        {
            Data[Index] |= 1;
        }
    }

    // 5) Checksum = the lowest 8 bits of the sum of the first 4 bytes
    if ((uint8_t)(Data[0] + Data[1] + Data[2] + Data[3]) != Data[4])
    {
        return DHT22_ERROR_CHECKSUM;
    }

    // 6) Humidity and temperature are sent in tenths. Bit 7 of the temperature is the sign.
    Reading->HumidityTenths = (uint16_t)((Data[0] << 8) | Data[1]);

    int16_t Temperature = (int16_t)(((Data[2] & 0x7F) << 8) | Data[3]);
    if (Data[2] & 0x80)
    {
        Temperature = (int16_t)-Temperature;
    }
    Reading->TemperatureTenths = Temperature;

    return DHT22_OK;
}

const char *Dht22_StatusText(Dht22_Status_t Status)
{
    switch (Status)
    {
    case DHT22_OK:                return "ok";
    case DHT22_ERROR_NO_RESPONSE: return "intet svar";
    case DHT22_ERROR_TIMEOUT:     return "timeout";
    case DHT22_ERROR_CHECKSUM:    return "checksum";
    default:                      return "?";
    }
}

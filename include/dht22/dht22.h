/**
 * @file dht22.h
 * @author jma
 * @date 2026-11-30
 * @brief Driver for the DHT22 (AM2302) temperature and humidity sensor
 *
 * The sensor is described by POINTERS to its DDR, PORT and PIN registers plus the
 * bit number, so the same code can read any number of sensors on any pins.
 *
 * Protocol (single wire, idle high via pull-up):
 *   Host:   pulls the line low >= 1 ms, then releases it
 *   Sensor: low 80 us, high 80 us (response)
 *   Then 40 bits, each: low 50 us, followed by high 26-28 us (= 0) or 70 us (= 1)
 *   Bytes: humidity high, humidity low, temperature high, temperature low, checksum
 *
 * Timing is measured with Timer 2 (Timer2_Init_FreeRunning() must have been called),
 * so short interrupts in the middle of a reading do not destroy the result.
 */
#ifndef DHT22_H
#define DHT22_H

#include <stdint.h>

typedef struct
{
    volatile uint8_t *Ddr;
    volatile uint8_t *Port;
    volatile uint8_t *Pin;
    uint8_t Bit;
} Dht22_Pin_t;

typedef enum
{
    DHT22_OK = 0,
    DHT22_ERROR_NO_RESPONSE,   // The sensor did not answer the start signal (not connected?)
    DHT22_ERROR_TIMEOUT,       // The sensor stopped in the middle of the data
    DHT22_ERROR_CHECKSUM       // The data was received, but the checksum was wrong
} Dht22_Status_t;

typedef struct
{
    int16_t  TemperatureTenths;   // 238 = 23.8 degrees C, -52 = -5.2 degrees C
    uint16_t HumidityTenths;      // 445 = 44.5 %
} Dht22_Reading_t;

// Sets the data pin as input with pull-up (the idle state of the bus)
void Dht22_Init(const Dht22_Pin_t *Sensor);

// Reads one measurement. Takes approx. 6 ms. Returns DHT22_OK when *Reading is valid.
Dht22_Status_t Dht22_Read(const Dht22_Pin_t *Sensor, Dht22_Reading_t *Reading);

// Short text for a status, fx "timeout"
const char *Dht22_StatusText(Dht22_Status_t Status);

#endif // DHT22_H

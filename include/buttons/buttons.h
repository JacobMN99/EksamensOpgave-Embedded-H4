/**
 * @file buttons.h
 * @author jma
 * @date 2026-11-30
 * @brief Two external buttons that turn the DHT22 #2 measurement on and off
 *
 *   PD2 (INT0): ON  button -> DHT22 #2 is measured
 *   PD3 (INT1): OFF button -> DHT22 #2 is not measured, the display shows "off"
 *
 * The buttons connect the pin to GND (internal pull-up), so a press is a falling edge.
 * Pressing ON or OFF more than once has the same effect as pressing once, so a
 * bounce that gets through the debounce does no harm.
 */
#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>

// Edges closer together than this (in ms) are treated as contact bounce and ignored
#define BUTTON_DEBOUNCE_MS 50

// Sets up PD2/PD3 as inputs with pull-up and enables INT0/INT1 on the falling edge.
// Requires Timer0_Init_1ms() for the debounce time.
void Buttons_Init(void);

// Returns 1 once after every valid press on one of the buttons
uint8_t Buttons_TakePressedFlag(void);

#endif // BUTTONS_H

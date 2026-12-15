/**
 * @file led_control.h
 * @author jma
 * @date 2026-11-30
 * @brief LED 3: switched on/off from the PC - on ANY port and bit position
 *
 * The LED is described by POINTERS to its PORT and DDR register and a bit number.
 * Moving the LED to another pin is just a matter of changing the pointers, so the
 * code that switches it on and off is the same for every port.
 *
 * Commands (one line, ended with CR and/or LF, upper or lower case):
 *   B2=1   select PB2 as LED 3 and turn it on
 *   D7=0   select PD7 as LED 3 and turn it off
 *   C3=T   select PC3 as LED 3 and toggle it
 *   1      turn the current LED 3 on
 *   0      turn the current LED 3 off
 *   T      toggle the current LED 3
 * Ports B, C, D and E can be used. Pins that are used by something else (UART,
 * I2C, buttons, DHT22, red/green LED, clock, reset) are refused, see ProjectDefines.h.
 * When a new pin is selected, the old pin is turned off and set back to an input.
 */
#ifndef LED_CONTROL_H
#define LED_CONTROL_H

#include <stdint.h>

typedef enum
{
    LED_COMMAND_OK = 0,
    LED_COMMAND_SYNTAX_ERROR,    // Not one of the commands above
    LED_COMMAND_UNKNOWN_PIN,     // The port does not exist or the bit is not on that port
    LED_COMMAND_PIN_RESERVED     // The pin is used by something else in the project
} LedCommandResult_t;

// Selects the start pin (fx 'B', 2) and turns it off
void LedControl_Init(char PortLetter, uint8_t Bit);

// Carries out one command line (without CR/LF)
LedCommandResult_t LedControl_HandleCommand(const char *Command);

// The current pin and state
char    LedControl_GetPortLetter(void);
uint8_t LedControl_GetBit(void);
uint8_t LedControl_IsOn(void);

// Text for a result, fx "pin er optaget"
const char *LedControl_ResultText(LedCommandResult_t Result);

#endif // LED_CONTROL_H

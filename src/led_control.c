/**
 * @file led_control.c
 * @author jma
 * @date 2026-11-30
 * @brief LED 3: switched on/off from the PC - on ANY port and bit position (via pointers)
 */
#include "led_control/led_control.h"
#include "ProjectDefines.h"

#include <stddef.h>
#include <avr/io.h>

// One row per port: the letter, pointers to its registers, which bits exist and which are taken
typedef struct
{
    char Letter;
    volatile uint8_t *Port;
    volatile uint8_t *Ddr;
    uint8_t ExistingPins;
    uint8_t ReservedPins;
} PortInfo_t;

static const PortInfo_t Ports[] =
{
    { 'B', &PORTB, &DDRB, 0xFF, RESERVED_PINS_PORTB },
    { 'C', &PORTC, &DDRC, 0x7F, RESERVED_PINS_PORTC },   // PC0-PC6
    { 'D', &PORTD, &DDRD, 0xFF, RESERVED_PINS_PORTD },
    { 'E', &PORTE, &DDRE, 0x0F, RESERVED_PINS_PORTE },   // PE0-PE3 (only on the 328PB)
};

#define PORT_COUNT (sizeof(Ports) / sizeof(Ports[0]))

// LED 3 - everything the on/off code needs is in these pointers and the bit mask
typedef struct
{
    const PortInfo_t *PortInfo;
    uint8_t Mask;      // 1 << bit
    uint8_t Bit;
} Led_t;

static Led_t Led3 = { NULL, 0, 0 };

static char ToUpper(char Ch)
{
    return (Ch >= 'a' && Ch <= 'z') ? (char)(Ch - 'a' + 'A') : Ch;
}

static const PortInfo_t *FindPort(char Letter)
{
    Letter = ToUpper(Letter);
    for (uint8_t i = 0; i < PORT_COUNT; i++)
    {
        if (Ports[i].Letter == Letter)
        {
            return &Ports[i];
        }
    }
    return NULL;
}

// ---------- On / off via the pointers - the same code for every port ----------

static void LedOn(void)     { *Led3.PortInfo->Port |= Led3.Mask; }
static void LedOff(void)    { *Led3.PortInfo->Port &= (uint8_t)~Led3.Mask; }
static void LedToggle(void) { *Led3.PortInfo->Port ^= Led3.Mask; }

// Selects a new pin: the old pin is turned off and released (input),
// and the new pin becomes an output that is off.
static LedCommandResult_t SelectPin(char Letter, uint8_t Bit)
{
    const PortInfo_t *PortInfo = FindPort(Letter);

    if (PortInfo == NULL || Bit > 7 || !(PortInfo->ExistingPins & (1 << Bit)))
    {
        return LED_COMMAND_UNKNOWN_PIN;
    }
    if (PortInfo->ReservedPins & (1 << Bit))
    {
        return LED_COMMAND_PIN_RESERVED;
    }

    if (Led3.PortInfo != NULL && (Led3.PortInfo != PortInfo || Led3.Bit != Bit))
    {
        LedOff();
        *Led3.PortInfo->Ddr &= (uint8_t)~Led3.Mask;
    }

    Led3.PortInfo = PortInfo;
    Led3.Bit = Bit;
    Led3.Mask = (uint8_t)(1 << Bit);
    *PortInfo->Ddr |= Led3.Mask;
    return LED_COMMAND_OK;
}

// '1' = on, '0' = off, 'T' = toggle
static LedCommandResult_t SetState(char State)
{
    switch (ToUpper(State))
    {
    case '1': LedOn();     return LED_COMMAND_OK;
    case '0': LedOff();    return LED_COMMAND_OK;
    case 'T': LedToggle(); return LED_COMMAND_OK;
    default:               return LED_COMMAND_SYNTAX_ERROR;
    }
}

void LedControl_Init(char PortLetter, uint8_t Bit)
{
    if (SelectPin(PortLetter, Bit) == LED_COMMAND_OK)
    {
        LedOff();
    }
}

LedCommandResult_t LedControl_HandleCommand(const char *Command)
{
    // "1", "0" or "T": the current pin
    if (Command[0] != '\0' && Command[1] == '\0')
    {
        return (Led3.PortInfo != NULL) ? SetState(Command[0]) : LED_COMMAND_UNKNOWN_PIN;
    }

    // "<port><bit>=<state>", fx "B2=1"
    if (Command[0] != '\0' && Command[1] >= '0' && Command[1] <= '9' &&
        Command[2] == '=' && Command[3] != '\0' && Command[4] == '\0')
    {
        char State = ToUpper(Command[3]);
        if (State != '0' && State != '1' && State != 'T')
        {
            return LED_COMMAND_SYNTAX_ERROR;
        }

        LedCommandResult_t Result = SelectPin(Command[0], (uint8_t)(Command[1] - '0'));
        if (Result != LED_COMMAND_OK)
        {
            return Result;
        }
        return SetState(State);
    }

    return LED_COMMAND_SYNTAX_ERROR;
}

char LedControl_GetPortLetter(void)
{
    return (Led3.PortInfo != NULL) ? Led3.PortInfo->Letter : '?';
}

uint8_t LedControl_GetBit(void)
{
    return Led3.Bit;
}

uint8_t LedControl_IsOn(void)
{
    return (Led3.PortInfo != NULL && (*Led3.PortInfo->Port & Led3.Mask)) ? 1 : 0;
}

const char *LedControl_ResultText(LedCommandResult_t Result)
{
    switch (Result)
    {
    case LED_COMMAND_OK:           return "ok";
    case LED_COMMAND_SYNTAX_ERROR: return "ukendt kommando";
    case LED_COMMAND_UNKNOWN_PIN:  return "pin findes ikke";
    case LED_COMMAND_PIN_RESERVED: return "pin er optaget";
    default:                       return "?";
    }
}

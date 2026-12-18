/**
 * @file main.c
 * @author jma
 * @date 2026-11-30
 * @brief Main function - Eksamensopgave: 2 x DHT22, Timer interrupt, SSD1306 and 2 UARTs
 *
 *  - Timer 1 interrupt every TIMER_INTERRUPT_MS: toggles the red/green LED (always opposite)
 *    and measures temperature and humidity on the DHT22 sensors INSIDE the ISR (measurement.c).
 *  - The main loop prints the measurements on the display and on BOTH UARTs.
 *  - DHT22 #2 can be turned on/off with '1'/'0' on UART0 (mEDBG) or with two buttons
 *    (PD2 = on, PD3 = off). When it is off, line 2 in the display shows "off".
 *  - LED 3 can be moved to any free port/bit and turned on/off from the PC on UART1 (CP2102).
 *
 *  The program has 8 display rows of 21 characters (the degree sign is an extra glyph in the font):
 *    0  1 T: 23,8°C F:44,5%    DHT22 #1
 *    1  2 T: 23,6°C F:45,0%    DHT22 #2, or "2 off"
 *    2  Gns T:23,7°C F:44,8%   average of the sensors measured
 *    3  Min:21,0° Max:24,2°    lowest/highest temperature since start
 *    4  Tid 00:12:34 #123      time since start and number of measurements
 *    5  Fejl D1:0 D2:0         failed readings per sensor
 *    6  LED3 PB2: TAENDT       the pin and state of LED 3
 *    7  > B2=1 ok              the last command / button event
 *
 *  On the 128x32 display (4 lines) rows 0-1 are always shown in the two top lines, as the
 *  assignment requires. Lines 3-4 change every DISPLAY_PAGE_SECONDS between three "pages":
 *  rows 2-3, rows 4-5 and rows 6-7. A command or button event shows rows 6-7 at once.
 *  On a 128x64 display (SSD1306_HEIGHT = 64) all 8 rows are shown at the same time.
 */
#include "measurement/measurement.h"
#include "timer/timer.h"
#include "uart/uart.h"
#include "buttons/buttons.h"
#include "led_control/led_control.h"
#include "display/ssd1306.h"
#include "ProjectDefines.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>

#define DISPLAY_COLUMNS   21   // 128 pixels / 6 pixels per character
#define COMMAND_MAX_LEN   8    // Longest LED command is "B2=1" - a bit of room for mistakes

// Display rows. One bit per row in DirtyRows means "must be redrawn".
enum
{
    ROW_SENSOR1 = 0,
    ROW_SENSOR2,
    ROW_AVERAGE,
    ROW_MINMAX,
    ROW_TIME,
    ROW_ERRORS,
    ROW_LED3,
    ROW_EVENT,
    ROW_COUNT
};

#define ROW_BIT(Row) ((uint8_t)(1 << (Row)))

// Rows 0-1 (the DHT22 sensors) are always shown. The other rows share the remaining lines
// and are shown one "page" at a time if the display does not have room for all of them.
#define FIXED_ROWS            2
#define ROTATING_LINES        (SSD1306_PAGES - FIXED_ROWS)                            // 2 on 128x32, 6 on 128x64
#define DISPLAY_PAGE_COUNT    ((ROW_COUNT - FIXED_ROWS + ROTATING_LINES - 1) / ROTATING_LINES)  // 3 or 1
#define DISPLAY_PAGE_SECONDS  3     // How long each page is shown

static uint8_t        DirtyRows = 0xFF;   // All rows are drawn at startup
static uint8_t        DisplayPage = 0;
static uint32_t       DisplayPageSince = 0;   // Seconds since start when DisplayPage was shown
static SensorResult_t Results[SENSOR_COUNT];
static uint16_t       ErrorCount[SENSOR_COUNT];
static uint16_t       MeasurementCount = 0;
static uint8_t        HaveMinMax = 0;
static int16_t        MinTemperature = 0;
static int16_t        MaxTemperature = 0;
static char           LastEvent[DISPLAY_COLUMNS + 1] = "Klar";

// =====================================================================
// Helpers
// =====================================================================

#define FORMAT_MAX_LEN    64   // Longest format string used with FormatFlash()

// Copies a text from flash to RAM (at most Size - 1 characters + '\0').
// XC8's library has no strncpy_P(), so it is read byte by byte with pgm_read_byte().
static void CopyFromFlash(char *Destination, const char *FlashText, uint8_t Size)
{
    uint8_t i = 0;
    char Ch;

    while (i < Size - 1 && (Ch = (char)pgm_read_byte(FlashText + i)) != '\0')
    {
        Destination[i++] = Ch;
    }
    Destination[i] = '\0';
}

// snprintf() with the format string in flash (PSTR("...")).
// XC8 has no snprintf_P(), so the format is copied to a short buffer on the stack while it is used.
// That way the many format strings stay in flash and do not use the 2 KB RAM all the time.
static void FormatFlash(char *Buffer, uint8_t Size, const char *FlashFormat, ...)
{
    char Format[FORMAT_MAX_LEN];
    va_list Args;

    CopyFromFlash(Format, FlashFormat, sizeof(Format));

    va_start(Args, FlashFormat);
    vsnprintf(Buffer, Size, Format, Args);
    va_end(Args);
}

static void PrintBoth(const char *Text)
{
    Uart_PutString(UART_0, Text);
    Uart_PutString(UART_1, Text);
}

// Same as PrintBoth(), but for a constant text in flash (PSTR("..."))
static void PrintBoth_P(const char *FlashText)
{
    Uart_PutString_P(UART_0, FlashText);
    Uart_PutString_P(UART_1, FlashText);
}

// Writes a value in tenths with a decimal comma: 238 -> "23,8", -5 -> "-0,5"
static void FormatTenths(char *Buffer, uint8_t Size, int16_t Tenths)
{
    const char *Sign = "";
    int32_t Value = Tenths;   // 32 bit, so -32768 can also be made positive

    if (Value < 0)
    {
        Sign = "-";
        Value = -Value;
    }
    FormatFlash(Buffer, Size, PSTR("%s%ld,%ld"), Sign, (long)(Value / 10), (long)(Value % 10));
}

static uint32_t SecondsSinceStart(void)
{
    return (Measurement_GetTickCount() * (uint32_t)TIMER_INTERRUPT_MS) / 1000UL;
}

static void FormatTime(char *Buffer, uint8_t Size)
{
    uint32_t Seconds = SecondsSinceStart();
    FormatFlash(Buffer, Size, PSTR("%02lu:%02lu:%02lu"),
             (unsigned long)(Seconds / 3600UL), (unsigned long)((Seconds / 60UL) % 60UL),
             (unsigned long)(Seconds % 60UL));
}

// ---------- Display pages (only used when the display has fewer lines than rows) ----------

static uint8_t PageOfRow(uint8_t Row)
{
    return (uint8_t)((Row - FIXED_ROWS) / ROTATING_LINES);
}

// The display line a row is written in
static uint8_t LineOfRow(uint8_t Row)
{
    if (Row < FIXED_ROWS)
    {
        return Row;
    }
    return (uint8_t)(FIXED_ROWS + (Row - FIXED_ROWS) % ROTATING_LINES);
}

// One bit per row that is on the display right now
static uint8_t VisibleRows(void)
{
    uint8_t Mask = 0;

    for (uint8_t Row = 0; Row < ROW_COUNT; Row++)
    {
        if (Row < FIXED_ROWS || PageOfRow(Row) == DisplayPage)
        {
            Mask |= ROW_BIT(Row);
        }
    }
    return Mask;
}

// Shows a page in the rotating lines and redraws its rows
static void ShowDisplayPage(uint8_t Page)
{
    DisplayPage = Page;
    DisplayPageSince = SecondsSinceStart();
    DirtyRows |= (uint8_t)(VisibleRows() & ~(ROW_BIT(ROW_SENSOR1) | ROW_BIT(ROW_SENSOR2)));
}

static void SetEvent(const char *Text)
{
    FormatFlash(LastEvent, sizeof(LastEvent), PSTR("%s"), Text);
    DirtyRows |= ROW_BIT(ROW_EVENT);
    ShowDisplayPage(PageOfRow(ROW_EVENT));   // Show the event at once
}

// Same as SetEvent(), but for a constant text in flash (PSTR("..."))
static void SetEvent_P(const char *FlashText)
{
    CopyFromFlash(LastEvent, FlashText, sizeof(LastEvent));
    DirtyRows |= ROW_BIT(ROW_EVENT);
    ShowDisplayPage(PageOfRow(ROW_EVENT));
}

// A sensor counts in the average and min/max if it was measured, the reading is ok,
// and (for sensor 2) it is still turned on
static uint8_t IsValid(uint8_t Index)
{
    if (Index > 0 && !Measurement_IsSensor2Enabled())
    {
        return 0;
    }
    return Results[Index].Measured && Results[Index].Status == DHT22_OK;
}

static void PrintHelp(void)
{
    char Line[64];

    PrintBoth_P(PSTR("\r\n=== EksamensOpgave: 2 x DHT22 ===\r\n"
              "UART0 (mEDBG):  1 = DHT2 til, 0 = DHT2 fra, ? = hjaelp + genstart display\r\n"
              "UART1 (CP2102): LED3 <port><bit>=<0|1|T>, fx B2=1, D7=T\r\n"
              "                eller 1 / 0 / T for den valgte LED3\r\n"
              "Knapper: PD2 = DHT2 til, PD3 = DHT2 fra\r\n"));

    if (Ssd1306_IsPresent())
    {
        FormatFlash(Line, sizeof(Line), PSTR("Display: OK (128x%u, %u linjer)\r\n\r\n"), SSD1306_HEIGHT, SSD1306_PAGES);
    }
    else
    {
        FormatFlash(Line, sizeof(Line), PSTR("Display: svarer ikke (tjek SDA=PC4, SCL=PC5, VCC, GND)\r\n\r\n"));
    }
    PrintBoth(Line);
}

// Starts the display again (fx after a loose wire has been fixed), redraws everything and prints the help
static void RestartDisplayAndPrintHelp(void)
{
    Ssd1306_Init();
    DirtyRows = 0xFF;
    PrintHelp();
}

// =====================================================================
// Display
// =====================================================================

// Writes a text on a display row. The text is padded with spaces to the full width,
// so all characters from an older and longer text are overwritten.
static void WriteRow(uint8_t Row, const char *Text)
{
    char Line[DISPLAY_COLUMNS + 1];
    uint8_t Length = (uint8_t)strlen(Text);

    if (Length > DISPLAY_COLUMNS)
    {
        Length = DISPLAY_COLUMNS;
    }
    memcpy(Line, Text, Length);
    memset(&Line[Length], ' ', DISPLAY_COLUMNS - Length);
    Line[DISPLAY_COLUMNS] = '\0';

    Ssd1306_WriteString(0, Row, Line);
}

// "1 T: 23,8°C F:44,5%" (the format from the assignment), "2 off", or an error
static void FormatSensorRow(char *Text, uint8_t Size, uint8_t Index)
{
    char Temperature[8];
    char Humidity[8];

    if (Index > 0 && !Measurement_IsSensor2Enabled())
    {
        FormatFlash(Text, Size, PSTR("%u off"), Index + 1);
    }
    else if (!Results[Index].Measured)
    {
        FormatFlash(Text, Size, PSTR("%u venter..."), Index + 1);
    }
    else if (Results[Index].Status != DHT22_OK)
    {
        FormatFlash(Text, Size, PSTR("%u fejl: %s"), Index + 1, Dht22_StatusText(Results[Index].Status));
    }
    else
    {
        FormatTenths(Temperature, sizeof(Temperature), Results[Index].Reading.TemperatureTenths);
        FormatTenths(Humidity, sizeof(Humidity), (int16_t)Results[Index].Reading.HumidityTenths);
        FormatFlash(Text, Size, PSTR("%u T: %s%cC F:%s%%"), Index + 1, Temperature, SSD1306_DEGREE_CHAR, Humidity);
    }
}

static void FormatAverageRow(char *Text, uint8_t Size)
{
    int32_t TemperatureSum = 0;
    int32_t HumiditySum = 0;
    uint8_t Count = 0;
    char Temperature[8];
    char Humidity[8];

    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
    {
        if (IsValid(i))
        {
            TemperatureSum += Results[i].Reading.TemperatureTenths;
            HumiditySum    += Results[i].Reading.HumidityTenths;
            Count++;
        }
    }

    if (Count == 0)
    {
        FormatFlash(Text, Size, PSTR("Gns: -"));
        return;
    }
    FormatTenths(Temperature, sizeof(Temperature), (int16_t)(TemperatureSum / Count));
    FormatTenths(Humidity, sizeof(Humidity), (int16_t)(HumiditySum / Count));
    FormatFlash(Text, Size, PSTR("Gns T:%s%cC F:%s%%"), Temperature, SSD1306_DEGREE_CHAR, Humidity);
}

// Redraws ONE row that has changed. Writing a row takes a few ms, so only one row
// is written per round in the main loop. In between, the UART commands are handled.
static void UpdateNextDisplayRow(void)
{
    char Text[DISPLAY_COLUMNS + 8];   // A little extra - WriteRow() cuts it to 21
    char Min[8];
    char Max[8];
    uint8_t Row = 0;

    // Rows that are not on the display right now keep their dirty bit until their page is shown
    uint8_t Pending = DirtyRows & VisibleRows();
    if (Pending == 0)
    {
        return;
    }
    while (!(Pending & ROW_BIT(Row)))
    {
        Row++;
    }
    DirtyRows &= (uint8_t)~ROW_BIT(Row);

    switch (Row)
    {
    case ROW_SENSOR1:
    case ROW_SENSOR2:
        FormatSensorRow(Text, sizeof(Text), Row - ROW_SENSOR1);
        break;
    case ROW_AVERAGE:
        FormatAverageRow(Text, sizeof(Text));
        break;
    case ROW_MINMAX:
        if (!HaveMinMax)
        {
            FormatFlash(Text, sizeof(Text), PSTR("Min: -  Max: -"));
        }
        else
        {
            FormatTenths(Min, sizeof(Min), MinTemperature);
            FormatTenths(Max, sizeof(Max), MaxTemperature);
            FormatFlash(Text, sizeof(Text), PSTR("Min:%s%c Max:%s%c"), Min, SSD1306_DEGREE_CHAR, Max, SSD1306_DEGREE_CHAR);
        }
        break;
    case ROW_TIME:
    {
        char Time[12];
        FormatTime(Time, sizeof(Time));
        FormatFlash(Text, sizeof(Text), PSTR("Tid %s #%u"), Time, MeasurementCount);
        break;
    }
    case ROW_ERRORS:
        FormatFlash(Text, sizeof(Text), PSTR("Fejl D1:%u D2:%u"), ErrorCount[0], ErrorCount[1]);
        break;
    case ROW_LED3:
        FormatFlash(Text, sizeof(Text), PSTR("LED3 P%c%u: %s"), LedControl_GetPortLetter(), LedControl_GetBit(),
                 LedControl_IsOn() ? "TAENDT" : "SLUKKET");
        break;
    default:
        FormatFlash(Text, sizeof(Text), PSTR("> %s"), LastEvent);
        break;
    }

    WriteRow(LineOfRow(Row), Text);
}

// =====================================================================
// New measurements from the Timer 1 interrupt
// =====================================================================

static void HandleNewResults(void)
{
    char Time[12];
    char Line[48];
    char Temperature[8];
    char Humidity[8];

    MeasurementCount++;
    FormatTime(Time, sizeof(Time));

    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
    {
        if (i > 0 && !Measurement_IsSensor2Enabled())
        {
            FormatFlash(Line, sizeof(Line), PSTR("[%s] DHT%u off\r\n"), Time, i + 1);
        }
        else if (!Results[i].Measured)
        {
            // Turned on after this measurement started - it is measured next time
            FormatFlash(Line, sizeof(Line), PSTR("[%s] DHT%u venter\r\n"), Time, i + 1);
        }
        else if (Results[i].Status != DHT22_OK)
        {
            ErrorCount[i]++;
            FormatFlash(Line, sizeof(Line), PSTR("[%s] DHT%u fejl: %s\r\n"), Time, i + 1, Dht22_StatusText(Results[i].Status));
        }
        else
        {
            int16_t T = Results[i].Reading.TemperatureTenths;
            if (!HaveMinMax || T < MinTemperature) { MinTemperature = T; }
            if (!HaveMinMax || T > MaxTemperature) { MaxTemperature = T; }
            HaveMinMax = 1;

            FormatTenths(Temperature, sizeof(Temperature), T);
            FormatTenths(Humidity, sizeof(Humidity), (int16_t)Results[i].Reading.HumidityTenths);
            FormatFlash(Line, sizeof(Line), PSTR("[%s] DHT%u T: %s C  F: %s %%\r\n"), Time, i + 1, Temperature, Humidity);
        }
        PrintBoth(Line);
    }

    DirtyRows |= ROW_BIT(ROW_SENSOR1) | ROW_BIT(ROW_SENSOR2) | ROW_BIT(ROW_AVERAGE) |
                 ROW_BIT(ROW_MINMAX) | ROW_BIT(ROW_TIME) | ROW_BIT(ROW_ERRORS);
}

// =====================================================================
// UART0 (mEDBG): DHT22 #2 on/off - one character per command
// =====================================================================

static void HandleUart0(void)
{
    char Ch;

    while (Uart_GetChar(UART_0, &Ch))
    {
        switch (Ch)
        {
        case '1':
            Measurement_SetSensor2Enabled(1);
            SetEvent_P(PSTR("UART0: DHT2 til"));
            break;
        case '0':
            Measurement_SetSensor2Enabled(0);
            SetEvent_P(PSTR("UART0: DHT2 fra"));
            break;
        case '?':
            RestartDisplayAndPrintHelp();
            break;
        case '\r':
        case '\n':
        case ' ':
            break;   // Line endings from the terminal program are ignored
        default:
            Uart_PutString_P(UART_0, PSTR("Ukendt kommando - brug 1, 0 eller ?\r\n"));
            break;
        }
    }
}

// =====================================================================
// UART1 (CP2102): LED 3 commands - one line per command
// =====================================================================

static void HandleLedCommand(const char *Command)
{
    char Line[48];

    if (Command[0] == '?' && Command[1] == '\0')
    {
        RestartDisplayAndPrintHelp();
        return;
    }

    LedCommandResult_t Result = LedControl_HandleCommand(Command);

    FormatFlash(Line, sizeof(Line), PSTR("LED3 %s: %s -> P%c%u %s\r\n"), Command, LedControl_ResultText(Result),
             LedControl_GetPortLetter(), LedControl_GetBit(), LedControl_IsOn() ? "TAENDT" : "SLUKKET");
    Uart_PutString(UART_1, Line);

    FormatFlash(Line, sizeof(Line), PSTR("%s %s"), Command, LedControl_ResultText(Result));
    SetEvent(Line);
    DirtyRows |= ROW_BIT(ROW_LED3);
}

static void HandleUart1(void)
{
    static char    Command[COMMAND_MAX_LEN + 1];
    static uint8_t Length = 0;
    static uint8_t TooLong = 0;
    char Ch;

    while (Uart_GetChar(UART_1, &Ch))
    {
        if (Ch == '\r' || Ch == '\n')
        {
            if (TooLong)
            {
                Uart_PutString_P(UART_1, PSTR("LED3: kommandoen er for lang\r\n"));
            }
            else if (Length > 0)
            {
                Command[Length] = '\0';
                HandleLedCommand(Command);
            }
            Length = 0;
            TooLong = 0;
        }
        else if (Length < COMMAND_MAX_LEN)
        {
            Command[Length++] = Ch;
        }
        else
        {
            TooLong = 1;
        }
    }
}

// =====================================================================
// main
// =====================================================================

int main(void)
{
    uint8_t ShownSensor2Enabled;

    Timer0_Init_1ms();          // 1 ms tick for the button debounce
    Uart_Init(UART_0);          // mEDBG
    Uart_Init(UART_1);          // CP2102
    LedControl_Init(LED3_DEFAULT_PORT_LETTER, LED3_DEFAULT_BIT);
    Buttons_Init();             // PD2 = on, PD3 = off (DHT22 #2)
    Measurement_Init();         // Red/green LED, DHT22 pins, Timer 2 and the Timer 1 interrupt

    ShownSensor2Enabled = Measurement_IsSensor2Enabled();

    sei();

    // If the display does not answer, the rest of the program runs without it
    Ssd1306_Init();

    PrintHelp();

    while (1)
    {
        // 1) Commands from the PC
        HandleUart0();
        HandleUart1();

        // 2) A button has been pressed
        if (Buttons_TakePressedFlag())
        {
            SetEvent_P(Measurement_IsSensor2Enabled() ? PSTR("Knap: DHT2 til") : PSTR("Knap: DHT2 fra"));
        }

        // 3) DHT22 #2 turned on/off (from UART0 or a button) - show it at once
        uint8_t Sensor2Enabled = Measurement_IsSensor2Enabled();
        if (Sensor2Enabled != ShownSensor2Enabled)
        {
            ShownSensor2Enabled = Sensor2Enabled;
            if (Sensor2Enabled)
            {
                Results[1].Measured = 0;   // The old values are not shown - "venter" until the next measurement
            }
            PrintBoth_P(Sensor2Enabled ? PSTR("DHT2 maaling: TIL\r\n") : PSTR("DHT2 maaling: FRA\r\n"));
            DirtyRows |= ROW_BIT(ROW_SENSOR2) | ROW_BIT(ROW_AVERAGE);
        }

        // 4) New measurements from the Timer 1 interrupt
        if (Measurement_GetNewResults(Results))
        {
            HandleNewResults();
        }

        // 5) Every timer interrupt: update the time, and change page on a small display
        if (Measurement_TakeTickFlag())
        {
            DirtyRows |= ROW_BIT(ROW_TIME);
            if (DISPLAY_PAGE_COUNT > 1 && SecondsSinceStart() - DisplayPageSince >= DISPLAY_PAGE_SECONDS)
            {
                ShowDisplayPage((uint8_t)((DisplayPage + 1) % DISPLAY_PAGE_COUNT));
            }
        }

        // 6) Redraw one row in the display
        UpdateNextDisplayRow();
    }
}

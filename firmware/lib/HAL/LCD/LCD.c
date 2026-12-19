/******************************************************************************
 * File   : LCD.c
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bonus 16x2 HD44780-compatible LCD on a 4-bit bus, through MCAL
 *          GPIO only (REQ LCD-01, LCD-04; docs/architecture.md 4.2, 6.8,
 *          decisions 40-44).
 *
 * Write-only (decision 41): RW is on GND, the busy flag is never read.
 *   LCD_voidTask runs every 10 ms and sends at most one nibble or byte per
 *   call; 10 ms is longer than any HD44780U command time (<= 1.52 ms for
 *   clear), so the next write always finds the controller idle.
 *
 * Start-up (decision 43; HD44780U data sheet, "Initializing by
 *   Instruction", 4-bit interface): POWER_WAIT for LCD_POWER_ON_WAIT_TASKS
 *   calls, then one step per call: nibbles 0x3, 0x3, 0x3, 0x2, bytes 0x28
 *   (4-bit, 2 lines, 5x8), 0x08 (display off), 0x01 (clear), 0x06 (cursor
 *   moves right), 0x0C (display on, cursor off). The three 0x3 nibbles
 *   bring the controller to 8-bit mode from any state, so a display that
 *   stayed powered through a board reset (even between the two halves of
 *   a byte) is recovered.
 *
 * Writer (decision 42): a wanted buffer (filled by LCD_u8WriteText) and a
 *   shown buffer (what the LCD displays). Each call finds the first cell
 *   where they differ and sends either a set-address command, when the
 *   LCD cursor is not on that cell, or the character (the LCD then moves
 *   its cursor right by itself). After the last column the cursor is
 *   counted as unknown, so the next change sends an address first.
 *
 * Bus timing (HD44780U AC characteristics, VCC 4.5-5.5 V), with a wide
 *   margin for 3.3 V signals on jumper wires (LCD_cfg.h): RS and D4..D7
 *   settle >= 2 us before E rises (LCD_SETUP_LOOPS; tAS >= 140 ns); E high
 *   >= 5 us (LCD_E_PULSE_LOOPS; PWEH >= 450 ns); the data stay after E
 *   falls (tH >= 10 ns) until the next nibble. These two loops are the
 *   only busy-waits (about 14 us per byte).
 *
 * Self-repair (decision 47): every LCD_RESYNC_PERIOD_TASKS calls (5 s)
 *   the writer repeats the 4-bit handshake (0x3, 0x3, 0x3, 0x2, then 0x28,
 *   0x0C, 0x06, 0x02 return home; no clear, so the text stays) and marks
 *   every shown cell unknown, so the whole screen is sent again (about
 *   0.4 s). A character spoiled by a bad contact, or a lost half-byte that
 *   would garble everything after it, lasts at most 5 s.
 *
 * ASSUMPTION: 3.3 V logic levels into the 5 V LCD (decision 44, see
 *   LCD_cfg.h); verified by T-LCD-01.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "SYS_cfg.h"
#include "GPIO.h"
#include "LCD_cfg.h"
#include "LCD.h"

#if (LCD_ROWS != 2U)
#error "LCD: the driver addresses two rows (row 1 at 0x40); LCD_ROWS must be 2"
#endif

#if (LCD_COLS < 1U) || (LCD_COLS > 40U)
#error "LCD: LCD_COLS must be 1..40 (HD44780 DDRAM row length)"
#endif

#if (LCD_POWER_ON_WAIT_TASKS < 5U)
#error "LCD: LCD_POWER_ON_WAIT_TASKS must be >= 5 (>= 40 ms after power-up)"
#endif

#if (LCD_RESYNC_PERIOD_TASKS < 50U) || (LCD_RESYNC_PERIOD_TASKS > 65535U)
#error "LCD: LCD_RESYNC_PERIOD_TASKS must be 50..65535"
#endif

/* States of the writer (docs/architecture.md 6.8). */
#define LCD_STATE_POWER_WAIT    0U
#define LCD_STATE_INIT          1U
#define LCD_STATE_READY         2U
#define LCD_STATE_RESYNC        3U

/* Shown-buffer value that no wanted cell can have (LCD_u8WriteText stops
   at '\0'): every cell then differs and is redrawn. */
#define LCD_CELL_UNKNOWN        '\0'

/* HD44780U instructions used outside the start-up table. */
#define LCD_CMD_SET_ADDRESS     0x80U
#define LCD_ROW1_ADDRESS        0x40U

/* RS levels. */
#define LCD_RS_COMMAND          GPIO_LOW
#define LCD_RS_DATA             GPIO_HIGH

/* Start-up steps: the first LCD_INIT_NIBBLE_STEPS are single nibbles
   (low 4 bits sent on D4..D7), the rest whole bytes. */
#define LCD_INIT_STEP_COUNT     9U
#define LCD_INIT_NIBBLE_STEPS   4U

static const u8 Global_au8InitStep[LCD_INIT_STEP_COUNT] =
{
    0x03U, 0x03U, 0x03U, 0x02U,         /* 8-bit three times, then 4-bit */
    0x28U,                              /* 4-bit bus, 2 lines, 5x8 dots  */
    0x08U,                              /* display off                   */
    0x01U,                              /* clear, cursor to 0x00         */
    0x06U,                              /* cursor moves right, no shift  */
    0x0CU                               /* display on, cursor off        */
};

/* Self-repair steps (every LCD_RESYNC_PERIOD_TASKS): the same handshake
   without display off and clear, so the text stays on screen; return
   home (0x02) undoes any display shift a garbled byte may have caused
   and puts the cursor at 0x00. Nibbles first, as in the start-up. */
#define LCD_RESYNC_STEP_COUNT   8U

static const u8 Global_au8ResyncStep[LCD_RESYNC_STEP_COUNT] =
{
    0x03U, 0x03U, 0x03U, 0x02U,         /* 8-bit three times, then 4-bit */
    0x28U,                              /* 4-bit bus, 2 lines, 5x8 dots  */
    0x0CU,                              /* display on, cursor off        */
    0x06U,                              /* cursor moves right, no shift  */
    0x02U                               /* return home, cursor to 0x00   */
};

/* Data pins D4..D7, bit 0..3 of a nibble. */
#define LCD_DATA_PIN_COUNT      4U

static const u8 Global_au8DataPort[LCD_DATA_PIN_COUNT] =
{
    LCD_D4_PORT, LCD_D5_PORT, LCD_D6_PORT, LCD_D7_PORT
};

static const u8 Global_au8DataPin[LCD_DATA_PIN_COUNT] =
{
    LCD_D4_PIN, LCD_D5_PIN, LCD_D6_PIN, LCD_D7_PIN
};

static char Global_aacWanted[LCD_ROWS][LCD_COLS];
static char Global_aacShown[LCD_ROWS][LCD_COLS];

static u8 Global_u8State;
static u8 Global_u8Step;            /* wait calls, then start-up step index */
static u8 Global_u8CursorRow;
static u8 Global_u8CursorCol;
static u8 Global_u8CursorKnown;     /* 0: the next character needs an address */
static u16 Global_u16ReadyCalls;    /* calls since the last (re)synchronisation */

/* One nibble on D4..D7 with the given RS, latched by an E pulse. */
static void LCD_voidWriteNibble(u8 Copy_u8Rs, u8 Copy_u8Nibble)
{
    u8 Local_u8Bit;
    volatile u32 Local_u32Loop;

    GPIO_voidSetPinValue(LCD_RS_PORT, LCD_RS_PIN, Copy_u8Rs);
    for (Local_u8Bit = 0U; Local_u8Bit < LCD_DATA_PIN_COUNT; Local_u8Bit++)
    {
        GPIO_voidSetPinValue(Global_au8DataPort[Local_u8Bit], Global_au8DataPin[Local_u8Bit],
                             (GET_BIT(Copy_u8Nibble, Local_u8Bit) != 0U) ? GPIO_HIGH : GPIO_LOW);
    }

    /* RS and data settle before E rises (LCD_cfg.h). */
    for (Local_u32Loop = 0UL; Local_u32Loop < LCD_SETUP_LOOPS; Local_u32Loop++)
    {
    }

    /* E high (LCD_cfg.h); with the setup above, the only busy-waits of the
       driver. */
    GPIO_voidSetPinValue(LCD_E_PORT, LCD_E_PIN, GPIO_HIGH);
    for (Local_u32Loop = 0UL; Local_u32Loop < LCD_E_PULSE_LOOPS; Local_u32Loop++)
    {
    }
    GPIO_voidSetPinValue(LCD_E_PORT, LCD_E_PIN, GPIO_LOW);
}

/* One byte: high nibble first. */
static void LCD_voidWriteByte(u8 Copy_u8Rs, u8 Copy_u8Byte)
{
    LCD_voidWriteNibble(Copy_u8Rs, (u8)(Copy_u8Byte >> 4));
    LCD_voidWriteNibble(Copy_u8Rs, (u8)(Copy_u8Byte & 0x0FU));
}

static void LCD_voidFill(char Copy_aacBuffer[LCD_ROWS][LCD_COLS], char Copy_cValue)
{
    u8 Local_u8Row;
    u8 Local_u8Col;

    for (Local_u8Row = 0U; Local_u8Row < LCD_ROWS; Local_u8Row++)
    {
        for (Local_u8Col = 0U; Local_u8Col < LCD_COLS; Local_u8Col++)
        {
            Copy_aacBuffer[Local_u8Row][Local_u8Col] = Copy_cValue;
        }
    }
}

/* READY state: one address command or one character, or nothing. */
static void LCD_voidUpdateOneCell(void)
{
    u8 Local_u8Row = 0U;
    u8 Local_u8Col = 0U;
    u8 Local_u8Found = 0U;

    /* First differing cell, row 0 then row 1, column 0..15. */
    while ((Local_u8Found == 0U) && (Local_u8Row < LCD_ROWS))
    {
        if (Global_aacWanted[Local_u8Row][Local_u8Col] != Global_aacShown[Local_u8Row][Local_u8Col])
        {
            Local_u8Found = 1U;
        }
        else
        {
            Local_u8Col++;
            if (Local_u8Col >= LCD_COLS)
            {
                Local_u8Col = 0U;
                Local_u8Row++;
            }
        }
    }

    if (Local_u8Found != 0U)
    {
        if ((Global_u8CursorKnown == 0U) || (Global_u8CursorRow != Local_u8Row) ||
            (Global_u8CursorCol != Local_u8Col))
        {
            /* Cursor elsewhere: set the DDRAM address of the cell. */
            LCD_voidWriteByte(LCD_RS_COMMAND,
                              (u8)(LCD_CMD_SET_ADDRESS |
                                   ((Local_u8Row == 0U) ? 0U : LCD_ROW1_ADDRESS) | Local_u8Col));
            Global_u8CursorRow = Local_u8Row;
            Global_u8CursorCol = Local_u8Col;
            Global_u8CursorKnown = 1U;
        }
        else
        {
            /* Cursor on the cell: the character; the LCD moves right. */
            LCD_voidWriteByte(LCD_RS_DATA, (u8)Global_aacWanted[Local_u8Row][Local_u8Col]);
            Global_aacShown[Local_u8Row][Local_u8Col] = Global_aacWanted[Local_u8Row][Local_u8Col];
            Global_u8CursorCol++;
            if (Global_u8CursorCol >= LCD_COLS)
            {
                /* Past the row end the DDRAM address is not the next row. */
                Global_u8CursorKnown = 0U;
            }
        }
    }
}

/* REQ LCD-01 */
void LCD_voidInit(void)
{
    u8 Local_u8Bit;

    GPIO_voidInitPort(LCD_RS_PORT);
    GPIO_voidInitPort(LCD_E_PORT);
    for (Local_u8Bit = 0U; Local_u8Bit < LCD_DATA_PIN_COUNT; Local_u8Bit++)
    {
        GPIO_voidInitPort(Global_au8DataPort[Local_u8Bit]);
    }

    /* All six pins start low: E low, so the LCD latches nothing. */
    GPIO_voidInitOutputPin(LCD_E_PORT, LCD_E_PIN, GPIO_LOW);
    GPIO_voidInitOutputPin(LCD_RS_PORT, LCD_RS_PIN, GPIO_LOW);
    for (Local_u8Bit = 0U; Local_u8Bit < LCD_DATA_PIN_COUNT; Local_u8Bit++)
    {
        GPIO_voidInitOutputPin(Global_au8DataPort[Local_u8Bit], Global_au8DataPin[Local_u8Bit], GPIO_LOW);
    }

    LCD_voidFill(Global_aacWanted, ' ');
    LCD_voidFill(Global_aacShown, ' ');
    Global_u8CursorRow = 0U;
    Global_u8CursorCol = 0U;
    Global_u8CursorKnown = 0U;
    Global_u8Step = 0U;
    Global_u16ReadyCalls = 0U;
    Global_u8State = LCD_STATE_POWER_WAIT;
}

/* REQ LCD-04: at most one nibble or byte per call, never waits. */
void LCD_voidTask(void)
{
    switch (Global_u8State)
    {
        case LCD_STATE_POWER_WAIT:
            Global_u8Step++;
            if (Global_u8Step >= LCD_POWER_ON_WAIT_TASKS)
            {
                Global_u8Step = 0U;
                Global_u8State = LCD_STATE_INIT;
            }
            break;

        case LCD_STATE_INIT:
            if (Global_u8Step < LCD_INIT_NIBBLE_STEPS)
            {
                LCD_voidWriteNibble(LCD_RS_COMMAND, Global_au8InitStep[Global_u8Step]);
            }
            else
            {
                LCD_voidWriteByte(LCD_RS_COMMAND, Global_au8InitStep[Global_u8Step]);
            }
            Global_u8Step++;
            if (Global_u8Step >= LCD_INIT_STEP_COUNT)
            {
                /* Clear (0x01) blanked the display and put the cursor at
                   0x00; 0x06 and 0x0C do not move it. */
                LCD_voidFill(Global_aacShown, ' ');
                Global_u8CursorRow = 0U;
                Global_u8CursorCol = 0U;
                Global_u8CursorKnown = 1U;
                Global_u16ReadyCalls = 0U;
                Global_u8State = LCD_STATE_READY;
            }
            break;

        case LCD_STATE_READY:
            Global_u16ReadyCalls++;
            if (Global_u16ReadyCalls >= LCD_RESYNC_PERIOD_TASKS)
            {
                /* Self-repair (LCD_cfg.h): the handshake starts next call. */
                Global_u16ReadyCalls = 0U;
                Global_u8Step = 0U;
                Global_u8State = LCD_STATE_RESYNC;
            }
            else
            {
                LCD_voidUpdateOneCell();
            }
            break;

        case LCD_STATE_RESYNC:
            if (Global_u8Step < LCD_INIT_NIBBLE_STEPS)
            {
                LCD_voidWriteNibble(LCD_RS_COMMAND, Global_au8ResyncStep[Global_u8Step]);
            }
            else
            {
                LCD_voidWriteByte(LCD_RS_COMMAND, Global_au8ResyncStep[Global_u8Step]);
            }
            Global_u8Step++;
            if (Global_u8Step >= LCD_RESYNC_STEP_COUNT)
            {
                /* Return home put the cursor at 0x00; what the LCD shows is
                   not trusted any more, so every cell is sent again. */
                LCD_voidFill(Global_aacShown, LCD_CELL_UNKNOWN);
                Global_u8CursorRow = 0U;
                Global_u8CursorCol = 0U;
                Global_u8CursorKnown = 1U;
                Global_u8State = LCD_STATE_READY;
            }
            break;

        default:
            /* Unknown state: restart the start-up sequence. */
            Global_u8Step = 0U;
            Global_u8State = LCD_STATE_POWER_WAIT;
            break;
    }
}

u8 LCD_u8WriteText(u8 Copy_u8Row, u8 Copy_u8Col, const char *Copy_pcText)
{
    u8 Local_u8Status = LCD_INVALID;
    u8 Local_u8Col = Copy_u8Col;
    u8 Local_u8Index = 0U;

    if ((Copy_u8Row < LCD_ROWS) && (Copy_u8Col < LCD_COLS) && (Copy_pcText != NULL_PTR))
    {
        /* Clipped at the row end; no wrap to the other row. */
        while ((Copy_pcText[Local_u8Index] != '\0') && (Local_u8Col < LCD_COLS))
        {
            Global_aacWanted[Copy_u8Row][Local_u8Col] = Copy_pcText[Local_u8Index];
            Local_u8Index++;
            Local_u8Col++;
        }
        Local_u8Status = LCD_OK;
    }
    return Local_u8Status;
}

void LCD_voidClear(void)
{
    LCD_voidFill(Global_aacWanted, ' ');
}

u8 LCD_u8IsReady(void)
{
    u8 Local_u8Ready = 0U;

    if (Global_u8State == LCD_STATE_READY)
    {
        Local_u8Ready = 1U;
    }
    return Local_u8Ready;
}

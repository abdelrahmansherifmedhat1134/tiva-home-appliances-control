/******************************************************************************
 * File   : DISPLAY.c
 * Layer  : APP
 * Author : Omar Khaled
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : The two rows of the bonus LCD (REQ LCD-02, LCD-03;
 *          docs/architecture.md 4.4, decision 45).
 *            row 1: "Temp: 27.5" + degree sign + "C", every
 *                   DISPLAY_TEMP_PERIOD_S (3) s, the average of the
 *                   period's per-second TEMP values
 *            row 2: "Lim:30C" from column 0, "HIGH" or "  OK" in
 *                   columns 12-15
 *          Each row is built whole, padded with spaces to 16 characters,
 *          and handed to LCD_u8WriteText; the LCD driver sends only the
 *          cells that changed, one byte per 10 ms (REQ LCD-04).
 *          Nothing here sends on the Bluetooth link: the protocol is
 *          unchanged.
 *****************************************************************************/

#include "std_types.h"
#include "LCD.h"
#include "FMT.h"
#include "CLIMATE.h"
#include "DISPLAY_cfg.h"
#include "DISPLAY.h"

#if (DISPLAY_TEMP_PERIOD_S < 1U) || (DISPLAY_TEMP_PERIOD_S > 10U)
#error "DISPLAY: DISPLAY_TEMP_PERIOD_S must be 1..10"
#endif

/* Sum of the per-second temperatures of the current period. */
static s32 Global_s32TempSum = 0L;
static u8  Global_u8Seconds  = 0U;

/* Append text at *Copy_pu8Pos, stopping at the row end. */
static void DISPLAY_voidAppend(char *Copy_pcRow, u8 *Copy_pu8Pos, const char *Copy_pcText)
{
    u8 Local_u8Index = 0U;

    while ((Copy_pcText[Local_u8Index] != '\0') && (*Copy_pu8Pos < DISPLAY_COLS))
    {
        Copy_pcRow[*Copy_pu8Pos] = Copy_pcText[Local_u8Index];
        (*Copy_pu8Pos)++;
        Local_u8Index++;
    }
}

/* Pad with spaces up to the row end and terminate. */
static void DISPLAY_voidPad(char *Copy_pcRow, u8 Copy_u8Pos)
{
    while (Copy_u8Pos < DISPLAY_COLS)
    {
        Copy_pcRow[Copy_u8Pos] = ' ';
        Copy_u8Pos++;
    }
    Copy_pcRow[DISPLAY_COLS] = '\0';
}

/* Row 1 from a temperature text ("27.5" or "--.-"). REQ LCD-02 */
static void DISPLAY_voidWriteTempRow(const char *Copy_pcTemp)
{
    char Local_acRow[DISPLAY_COLS + 1U];
    char Local_acDeg[2];
    u8   Local_u8Pos = 0U;

    Local_acDeg[0] = DISPLAY_DEGREE_CHAR;
    Local_acDeg[1] = '\0';
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos, "Temp: ");
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos, Copy_pcTemp);
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos, Local_acDeg);
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos, "C");
    DISPLAY_voidPad(Local_acRow, Local_u8Pos);
    (void)LCD_u8WriteText(0U, 0U, Local_acRow);
}

/* Row 2: limit and alarm. REQ LCD-03 */
static void DISPLAY_voidWriteLimitRow(void)
{
    char Local_acRow[DISPLAY_COLS + 1U];
    char Local_acNum[FMT_S16_BUF_SIZE];
    u8   Local_u8Pos = 0U;

    (void)FMT_u8S16ToText(CLIMATE_s16GetLimit(), Local_acNum);
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos, "Lim:");
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos, Local_acNum);
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos, "C");
    DISPLAY_voidPad(Local_acRow, Local_u8Pos);

    /* "Lim:-32768C" is 11 characters, so column 12 is always free. */
    Local_u8Pos = DISPLAY_ALARM_COL;
    DISPLAY_voidAppend(Local_acRow, &Local_u8Pos,
                       (CLIMATE_u8GetAlarm() == CLIMATE_ALARM_ON) ? "HIGH" : "  OK");
    (void)LCD_u8WriteText(1U, 0U, Local_acRow);
}

void DISPLAY_voidInit(void)
{
    Global_s32TempSum = 0L;
    Global_u8Seconds  = 0U;
    DISPLAY_voidWriteTempRow("--.-");
    DISPLAY_voidWriteLimitRow();
}

void DISPLAY_voidSecondTask(void)
{
    char Local_acTemp[FMT_TEMP_BUF_SIZE];
    s16  Local_s16Avg;

    /* REQ LCD-02: the TEMP: values of the period (CLIMATE's 1 s moving
       average, the same value PROTO sends each second), averaged again
       over DISPLAY_TEMP_PERIOD_S seconds; truncated toward zero like
       every temperature in this project (decision 9). */
    Global_s32TempSum += (s32)CLIMATE_s16GetTempX10();
    Global_u8Seconds++;
    if (Global_u8Seconds >= DISPLAY_TEMP_PERIOD_S)
    {
        Local_s16Avg = (s16)(Global_s32TempSum / (s32)DISPLAY_TEMP_PERIOD_S);
        (void)FMT_u8TempX10ToText(Local_s16Avg, Local_acTemp);
        DISPLAY_voidWriteTempRow(Local_acTemp);
        Global_s32TempSum = 0L;
        Global_u8Seconds  = 0U;
    }
    DISPLAY_voidWriteLimitRow();
}

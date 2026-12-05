/******************************************************************************
 * File   : diag_lm35.c
 * Layer  : Diagnostic program (isolates ADC0 SS3 / PE3 / LM35)
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Step-by-step standalone diagnostic for the LM35 temperature reading
 *          on PE3 (AIN0, ADC0 SS3). Uses only MCAL drivers (CLK, NVIC,
 *          SYSTICK, UART0, ADC) and LM35_cfg.h constants, with non-blocking
 *          SysTick pacing.
 *
 *          Walks the user through three steps over UART0 (115200 8N1):
 *            Step 1/3: Control 1 — PE3 (J3.9) jumpered to GND (J2.1)
 *            Step 2/3: Control 2 — PE3 (J3.9) jumpered to 3.3 V (J1.1)
 *            Step 3/3: LM35DZ live reading + multimeter checklist
 *          Each step waits for Enter, captures 16 raw samples at 60 ms
 *          intervals, prints each sample + WIN16 summary (avg, min, max,
 *          spread, mV, temp in tenths of degC, err), and stops cleanly.
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port (POWER SELECT = DEBUG),
 *          jumper wires, LM35DZ, external 5 V supply, multimeter, room
 *          thermometer.
 * Wiring : Step 1: PE3 (J3.9) -> GND (J2.1).
 *          Step 2: PE3 (J3.9) -> 3.3 V (J1.1).
 *          Step 3: external 5 V supply - -> LaunchPad GND (J2.1);
 *                  LM35 (flat face toward you: +Vs, OUT, GND):
 *                  +Vs -> 5 V +, OUT -> PE3 (J3.9), GND -> common GND.
 * Expect : Step 1: ~0 counts, 0 mV, 0.0 C.
 *          Step 2: ~4095 counts, 3299 mV.
 *          Step 3: ~10*T mV (~T*10/0.806 counts) matching multimeter & room T.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "ADC_cfg.h"
#include "LM35_cfg.h"
#include "CLK.h"
#include "NVIC.h"
#include "SYSTICK.h"
#include "UART.h"
#include "ADC.h"

/*---------------------------------------------------------------------------
 * Diagnostic configuration
 *-------------------------------------------------------------------------*/
#define DL_SAMPLE_PERIOD_MS     60UL        /* 16 samples = 960 ms (~1 Hz)   */
#define DL_WINDOW_SAMPLES       16U
#define DL_STEP3_WINDOWS        3U          /* 1 detail + 2 summaries        */
#define DL_LINE_MAX             110U        /* fits in 128-byte UART0 TX ring*/
#define DL_COUNT(a)             ((u8)(sizeof(a) / sizeof((a)[0])))

/* States. */
#define ST_BANNER               0U
#define ST_CONFIG               1U
#define ST_STEP1_PROMPT         2U
#define ST_STEP1_WAIT           3U
#define ST_STEP1_RUN            4U
#define ST_STEP2_PROMPT         5U
#define ST_STEP2_WAIT           6U
#define ST_STEP2_RUN            7U
#define ST_STEP3_PROMPT         8U
#define ST_STEP3_WAIT           9U
#define ST_STEP3_RUN            10U
#define ST_DONE_PROMPT          11U
#define ST_DONE_WAIT            12U
#define ST_CONT_START           13U
#define ST_CONT_RUN             14U
#define ST_PRINT_LINES          15U
#define ST_WAIT_FLUSH           16U

/*---------------------------------------------------------------------------
 * Prompt texts (each line <= 95 bytes, well below 128-byte TX ring)
 *-------------------------------------------------------------------------*/
static const char * const Global_apcBanner[] =
{
    "\r\n",
    "=== diag_lm35: step-by-step ADC0 / PE3 / LM35 diagnostic ===\r\n"
};

static const char * const Global_apcStep1[] =
{
    "\r\n",
    "--- Step 1/3: Control test 1 (PE3 -> GND) ---\r\n",
    "1. Disconnect the LM35 from PE3 (J3.9).\r\n",
    "2. Jumper PE3 (J3.9) to LaunchPad GND (J2.1).\r\n",
    "Expect: avg ~ 0 counts, 0 mV, 0.0 C, err=0.\r\n",
    "... press Enter when ready (or s + Enter to skip)\r\n"
};

static const char * const Global_apcStep2[] =
{
    "\r\n",
    "--- Step 2/3: Control test 2 (PE3 -> 3.3 V) ---\r\n",
    "1. Move the jumper from GND to LaunchPad 3.3 V (J1.1). NEVER VBUS/5V!\r\n",
    "Expect: avg ~ 4095 counts, 3299 mV, err=0.\r\n",
    "... press Enter when ready (or s + Enter to skip)\r\n"
};

static const char * const Global_apcStep3[] =
{
    "\r\n",
    "--- Step 3/3: LM35DZ live test ---\r\n",
    "1. Remove the Test 2 jumper from PE3 (J3.9).\r\n",
    "2. Tie external 5 V supply (-) to LaunchPad GND (J2.1).\r\n",
    "3. LM35 (flat face toward you: +Vs, OUT, GND):\r\n",
    "   Left (+Vs)->5V(+), Middle (OUT)->PE3 (J3.9), Right (GND)->common GND.\r\n",
    "4. Multimeter (black probe on J2.1 GND):\r\n",
    "   M1: J1.1 (3.3V) | M2: LM35 +Vs | M3: LM35 GND | M4: PE3 DC | M5: PE3 AC\r\n",
    "... press Enter when ready (or s + Enter to skip)\r\n"
};

static const char * const Global_apcDone[] =
{
    "[DONE] Enter=another burst | d=16 samples | c=continuous(1Hz) | r=restart\r\n"
};

static const char * const Global_apcSkipLine[] =
{
    "[SKIP] step skipped.\r\n"
};

static const char * const Global_apcContHeader[] =
{
    "[CONT 1Hz] Press p, Space, or Enter to pause.\r\n"
};

static const char * const Global_apcPausedLine[] =
{
    "[PAUSED]\r\n"
};

/*---------------------------------------------------------------------------
 * State (main loop only; no interrupt writes these)
 *-------------------------------------------------------------------------*/
static char Global_acBuild[DL_LINE_MAX + 1U];
static u8   Global_u8BuildLen = 0U;

static char Global_acConfigLine[DL_LINE_MAX + 1U];
static char Global_acSampleLine[DL_LINE_MAX + 1U];
static char Global_acWinLine[DL_LINE_MAX + 1U];

static u8   Global_u8State         = ST_BANNER;
static u8   Global_u8ConfigPending = 0U;
static u8   Global_u8SamplePending = 0U;
static u8   Global_u8WinPending    = 0U;

static const char * const *Global_ppcLines = Global_apcBanner;
static u8   Global_u8LineCount     = 0U;
static u8   Global_u8LineIndex     = 0U;
static u8   Global_u8AfterLines    = ST_CONFIG;
static u8   Global_u8AfterFlush    = ST_DONE_PROMPT;

static u8   Global_u8PrintSamples  = 1U;
static u8   Global_u8WindowsLeft   = 1U;
static char Global_cInputCmd       = '\0';
static u8   Global_u8PrevCr        = 0U;

static u32  Global_u32LastSampleMs = 0UL;
static u8   Global_u8WinCount      = 0U;
static u32  Global_u32WinSum       = 0UL;
static u16  Global_u16WinMin       = 0xFFFFU;
static u16  Global_u16WinMax       = 0U;
static u16  Global_u16WinErrors    = 0U;

/*---------------------------------------------------------------------------
 * Formatting helpers (integer-only, bounded)
 *-------------------------------------------------------------------------*/
static void DL_voidClear(void)
{
    Global_u8BuildLen = 0U;
    Global_acBuild[0] = '\0';
}

static void DL_voidChar(char Copy_cChar)
{
    if (Global_u8BuildLen < DL_LINE_MAX)
    {
        Global_acBuild[Global_u8BuildLen] = Copy_cChar;
        Global_u8BuildLen++;
        Global_acBuild[Global_u8BuildLen] = '\0';
    }
}

static void DL_voidText(const char *Copy_pcText)
{
    while ((*Copy_pcText != '\0') && (Global_u8BuildLen < DL_LINE_MAX))
    {
        Global_acBuild[Global_u8BuildLen] = *Copy_pcText;
        Global_u8BuildLen++;
        Copy_pcText++;
    }
    Global_acBuild[Global_u8BuildLen] = '\0';
}

static void DL_voidDec(u32 Copy_u32Value)
{
    char Local_acDigits[10];
    u8   Local_u8Count = 0U;

    do
    {
        Local_acDigits[Local_u8Count] = (char)('0' + (char)(Copy_u32Value % 10UL));
        Local_u8Count++;
        Copy_u32Value /= 10UL;
    } while (Copy_u32Value != 0UL);

    while (Local_u8Count > 0U)
    {
        Local_u8Count--;
        DL_voidChar(Local_acDigits[Local_u8Count]);
    }
}

static void DL_voidDecPad(u32 Copy_u32Value, u8 Copy_u8Width)
{
    char Local_acDigits[10];
    u8   Local_u8Count = 0U;

    do
    {
        Local_acDigits[Local_u8Count] = (char)('0' + (char)(Copy_u32Value % 10UL));
        Local_u8Count++;
        Copy_u32Value /= 10UL;
    } while (Local_u8Count < Copy_u8Width);

    while (Local_u8Count > 0U)
    {
        Local_u8Count--;
        DL_voidChar(Local_acDigits[Local_u8Count]);
    }
}

static void DL_voidTempX10(u32 Copy_u32TempX10)
{
    DL_voidDec(Copy_u32TempX10 / 10UL);
    DL_voidChar('.');
    DL_voidChar((char)('0' + (char)(Copy_u32TempX10 % 10UL)));
}

static void DL_voidCopyOut(char *Copy_pcDest)
{
    u8 Local_u8Index;

    for (Local_u8Index = 0U; Local_u8Index <= Global_u8BuildLen; Local_u8Index++)
    {
        Copy_pcDest[Local_u8Index] = Global_acBuild[Local_u8Index];
    }
}

static void DL_voidBuildConfigLine(void)
{
    u32 Local_u32AvgFactor = (1UL << ADC_HW_AVERAGE_LOG2);

    DL_voidClear();
    DL_voidText("Config: VREF_MV=");
    DL_voidDec(LM35_VREF_MV);
    DL_voidText(" COUNTS=");
    DL_voidDec(LM35_ADC_COUNTS);
    DL_voidText(" SAC_AVG=");
    DL_voidDec((u32)ADC_HW_AVERAGE_LOG2);
    DL_voidText(" (");
    DL_voidDec(Local_u32AvgFactor);
    DL_voidText("x) period=");
    DL_voidDec(DL_SAMPLE_PERIOD_MS);
    DL_voidText("ms win=");
    DL_voidDec((u32)DL_WINDOW_SAMPLES);
    DL_voidText("\r\n");
    DL_voidCopyOut(Global_acConfigLine);
}

/*---------------------------------------------------------------------------
 * Prompt / input / capture helpers
 *-------------------------------------------------------------------------*/
static void DL_voidDrainRx(void)
{
    u8 Local_u8Byte;

    while (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK)
    {
    }
    Global_cInputCmd = '\0';
    Global_u8PrevCr  = 0U;
}

static void DL_voidSendLines(const char * const *Copy_ppcLines, u8 Copy_u8Count, u8 Copy_u8Next)
{
    Global_ppcLines     = Copy_ppcLines;
    Global_u8LineCount  = Copy_u8Count;
    Global_u8LineIndex  = 0U;
    Global_u8AfterLines = Copy_u8Next;
    Global_u8State      = ST_PRINT_LINES;
}

/* Non-blocking line reader: returns 1 when Enter completes a line (first
   non-space char stored in Global_cInputCmd, or '\0' for empty Enter). */
static u8 DL_u8ReadLineReady(void)
{
    u8 Local_u8Byte;
    u8 Local_u8Ready = 0U;

    while ((Local_u8Ready == 0U) && (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK))
    {
        if (Local_u8Byte == (u8)'\r')
        {
            Global_u8PrevCr = 1U;
            Local_u8Ready   = 1U;
        }
        else if (Local_u8Byte == (u8)'\n')
        {
            if (Global_u8PrevCr == 0U)
            {
                Local_u8Ready = 1U;
            }
            Global_u8PrevCr = 0U;
        }
        else
        {
            Global_u8PrevCr = 0U;
            if ((Global_cInputCmd == '\0') && (Local_u8Byte != (u8)' '))
            {
                Global_cInputCmd = (char)Local_u8Byte;
            }
        }
    }
    return Local_u8Ready;
}

static void DL_voidStartCapture(u8 Copy_u8State, u8 Copy_u8PrintSamples, u8 Copy_u8Windows, u32 Copy_u32Now)
{
    u16 Local_u16Discard;

    Global_u8WinCount      = 0U;
    Global_u32WinSum       = 0UL;
    Global_u16WinMin       = 0xFFFFU;
    Global_u16WinMax       = 0U;
    Global_u16WinErrors    = 0U;
    Global_u8SamplePending = 0U;
    Global_u8WinPending    = 0U;
    Global_u8PrintSamples  = Copy_u8PrintSamples;
    Global_u8WindowsLeft   = Copy_u8Windows;
    Global_u32LastSampleMs = Copy_u32Now;
    Global_u8State         = Copy_u8State;

    /* Discard any stale conversion so sample [01] reflects current wiring. */
    (void)ADC_u8GetResult(&Local_u16Discard);
    ADC_voidStartConversion();
}

/* Returns 1 when a window just completed, 0 otherwise. */
static u8 DL_u8StepSampling(u32 Copy_u32Now)
{
    u8  Local_u8WinDone = 0U;
    u8  Local_u8AdcStatus;
    u16 Local_u16Counts;
    u32 Local_u32Mv;
    u32 Local_u32AvgCnt;
    u32 Local_u32AvgMv;
    u16 Local_u16Spread;

    if ((Copy_u32Now - Global_u32LastSampleMs) >= DL_SAMPLE_PERIOD_MS)
    {
        Global_u32LastSampleMs = Copy_u32Now;
        Local_u8AdcStatus = ADC_u8GetResult(&Local_u16Counts);
        if (Local_u8AdcStatus == ADC_OK)
        {
            Local_u32Mv = ((u32)Local_u16Counts * LM35_VREF_MV) / LM35_ADC_COUNTS;
            Global_u32WinSum += (u32)Local_u16Counts;
            if (Local_u16Counts < Global_u16WinMin)
            {
                Global_u16WinMin = Local_u16Counts;
            }
            if (Local_u16Counts > Global_u16WinMax)
            {
                Global_u16WinMax = Local_u16Counts;
            }
            Global_u8WinCount++;

            if (Global_u8PrintSamples != 0U)
            {
                DL_voidClear();
                DL_voidText("[");
                DL_voidDecPad((u32)Global_u8WinCount, 2U);
                DL_voidText("] cnt=");
                DL_voidDecPad((u32)Local_u16Counts, 4U);
                DL_voidText("  mv=");
                DL_voidDec(Local_u32Mv);
                DL_voidText("  temp=");
                DL_voidTempX10(Local_u32Mv);
                DL_voidText(" C\r\n");
                DL_voidCopyOut(Global_acSampleLine);
                Global_u8SamplePending = 1U;
            }

            if (Global_u8WinCount >= DL_WINDOW_SAMPLES)
            {
                Local_u32AvgCnt = Global_u32WinSum / (u32)DL_WINDOW_SAMPLES;
                Local_u32AvgMv  = (Local_u32AvgCnt * LM35_VREF_MV) / LM35_ADC_COUNTS;
                Local_u16Spread = (u16)(Global_u16WinMax - Global_u16WinMin);

                DL_voidClear();
                DL_voidText("--- WIN");
                DL_voidDec((u32)DL_WINDOW_SAMPLES);
                DL_voidText(": avg=");
                DL_voidDecPad(Local_u32AvgCnt, 4U);
                DL_voidText(" min=");
                DL_voidDecPad((u32)Global_u16WinMin, 4U);
                DL_voidText(" max=");
                DL_voidDecPad((u32)Global_u16WinMax, 4U);
                DL_voidText(" spr=");
                DL_voidDec((u32)Local_u16Spread);
                DL_voidText(" | mv=");
                DL_voidDec(Local_u32AvgMv);
                DL_voidText(" | temp=");
                DL_voidTempX10(Local_u32AvgMv);
                DL_voidText(" C | err=");
                DL_voidDec((u32)Global_u16WinErrors);
                DL_voidText("\r\n");
                DL_voidCopyOut(Global_acWinLine);
                Global_u8WinPending = 1U;

                Global_u8WinCount   = 0U;
                Global_u32WinSum    = 0UL;
                Global_u16WinMin    = 0xFFFFU;
                Global_u16WinMax    = 0U;
                Global_u16WinErrors = 0U;
                Local_u8WinDone     = 1U;
            }
        }
        else
        {
            Global_u16WinErrors++;
        }
        ADC_voidStartConversion();
    }
    return Local_u8WinDone;
}

static void DL_voidFlushPendingData(void)
{
    if (Global_u8ConfigPending != 0U)
    {
        if (UART_u8SendString(UART_CH0, Global_acConfigLine) == UART_OK)
        {
            Global_u8ConfigPending = 0U;
        }
    }
    if ((Global_u8ConfigPending == 0U) && (Global_u8SamplePending != 0U))
    {
        if (UART_u8SendString(UART_CH0, Global_acSampleLine) == UART_OK)
        {
            Global_u8SamplePending = 0U;
        }
    }
    if ((Global_u8ConfigPending == 0U) && (Global_u8SamplePending == 0U) && (Global_u8WinPending != 0U))
    {
        if (UART_u8SendString(UART_CH0, Global_acWinLine) == UART_OK)
        {
            Global_u8WinPending = 0U;
        }
    }
}

static u8 DL_u8IsSkipCmd(void)
{
    return (u8)((Global_cInputCmd == 's') || (Global_cInputCmd == 'S'));
}

int main(void)
{
    u32 Local_u32Now;
    u8  Local_u8Byte;

    NVIC_voidDisableGlobal();

    CLK_voidInit();
    UART_voidInit(UART_CH0);
    ADC_voidInit();
    SYSTICK_voidInit();

    DL_voidBuildConfigLine();

    NVIC_voidEnableGlobal();

    for (;;)
    {
        Local_u32Now = SYSTICK_u32GetTick();
        DL_voidFlushPendingData();

        switch (Global_u8State)
        {
            case ST_BANNER:
                DL_voidSendLines(Global_apcBanner, DL_COUNT(Global_apcBanner), ST_CONFIG);
                break;

            case ST_CONFIG:
                Global_u8ConfigPending = 1U;
                Global_u8AfterFlush    = ST_STEP1_PROMPT;
                Global_u8State         = ST_WAIT_FLUSH;
                break;

            case ST_STEP1_PROMPT:
                DL_voidDrainRx();
                DL_voidSendLines(Global_apcStep1, DL_COUNT(Global_apcStep1), ST_STEP1_WAIT);
                break;

            case ST_STEP1_WAIT:
                if (DL_u8ReadLineReady() != 0U)
                {
                    if (DL_u8IsSkipCmd() != 0U)
                    {
                        DL_voidSendLines(Global_apcSkipLine, DL_COUNT(Global_apcSkipLine), ST_STEP2_PROMPT);
                    }
                    else
                    {
                        DL_voidStartCapture(ST_STEP1_RUN, 1U, 1U, Local_u32Now);
                    }
                }
                break;

            case ST_STEP1_RUN:
                if (DL_u8StepSampling(Local_u32Now) != 0U)
                {
                    Global_u8AfterFlush = ST_STEP2_PROMPT;
                    Global_u8State      = ST_WAIT_FLUSH;
                }
                break;

            case ST_STEP2_PROMPT:
                DL_voidDrainRx();
                DL_voidSendLines(Global_apcStep2, DL_COUNT(Global_apcStep2), ST_STEP2_WAIT);
                break;

            case ST_STEP2_WAIT:
                if (DL_u8ReadLineReady() != 0U)
                {
                    if (DL_u8IsSkipCmd() != 0U)
                    {
                        DL_voidSendLines(Global_apcSkipLine, DL_COUNT(Global_apcSkipLine), ST_STEP3_PROMPT);
                    }
                    else
                    {
                        DL_voidStartCapture(ST_STEP2_RUN, 1U, 1U, Local_u32Now);
                    }
                }
                break;

            case ST_STEP2_RUN:
                if (DL_u8StepSampling(Local_u32Now) != 0U)
                {
                    Global_u8AfterFlush = ST_STEP3_PROMPT;
                    Global_u8State      = ST_WAIT_FLUSH;
                }
                break;

            case ST_STEP3_PROMPT:
                DL_voidDrainRx();
                DL_voidSendLines(Global_apcStep3, DL_COUNT(Global_apcStep3), ST_STEP3_WAIT);
                break;

            case ST_STEP3_WAIT:
                if (DL_u8ReadLineReady() != 0U)
                {
                    if (DL_u8IsSkipCmd() != 0U)
                    {
                        DL_voidSendLines(Global_apcSkipLine, DL_COUNT(Global_apcSkipLine), ST_DONE_PROMPT);
                    }
                    else
                    {
                        DL_voidStartCapture(ST_STEP3_RUN, 1U, DL_STEP3_WINDOWS, Local_u32Now);
                    }
                }
                break;

            case ST_STEP3_RUN:
                if (DL_u8StepSampling(Local_u32Now) != 0U)
                {
                    Global_u8PrintSamples = 0U;
                    if (Global_u8WindowsLeft > 0U)
                    {
                        Global_u8WindowsLeft--;
                    }
                    if (Global_u8WindowsLeft == 0U)
                    {
                        Global_u8AfterFlush = ST_DONE_PROMPT;
                        Global_u8State      = ST_WAIT_FLUSH;
                    }
                }
                break;

            case ST_DONE_PROMPT:
                DL_voidDrainRx();
                DL_voidSendLines(Global_apcDone, DL_COUNT(Global_apcDone), ST_DONE_WAIT);
                break;

            case ST_DONE_WAIT:
                if (DL_u8ReadLineReady() != 0U)
                {
                    if ((Global_cInputCmd == 'r') || (Global_cInputCmd == 'R'))
                    {
                        Global_u8State = ST_STEP1_PROMPT;
                    }
                    else if ((Global_cInputCmd == 'd') || (Global_cInputCmd == 'D'))
                    {
                        DL_voidStartCapture(ST_STEP3_RUN, 1U, 1U, Local_u32Now);
                    }
                    else if ((Global_cInputCmd == 'c') || (Global_cInputCmd == 'C'))
                    {
                        DL_voidDrainRx();
                        DL_voidSendLines(Global_apcContHeader, DL_COUNT(Global_apcContHeader), ST_CONT_START);
                    }
                    else
                    {
                        DL_voidStartCapture(ST_STEP3_RUN, 1U, DL_STEP3_WINDOWS, Local_u32Now);
                    }
                }
                break;

            case ST_CONT_START:
                DL_voidStartCapture(ST_CONT_RUN, 0U, 0U, Local_u32Now);
                break;

            case ST_CONT_RUN:
                (void)DL_u8StepSampling(Local_u32Now);
                while (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK)
                {
                    if ((Local_u8Byte == (u8)'p') || (Local_u8Byte == (u8)'P') ||
                        (Local_u8Byte == (u8)' ') || (Local_u8Byte == (u8)'\r') ||
                        (Local_u8Byte == (u8)'\n'))
                    {
                        DL_voidSendLines(Global_apcPausedLine, DL_COUNT(Global_apcPausedLine), ST_DONE_PROMPT);
                        break;
                    }
                }
                break;

            case ST_PRINT_LINES:
                if (Global_u8LineIndex < Global_u8LineCount)
                {
                    if (UART_u8SendString(UART_CH0, Global_ppcLines[Global_u8LineIndex]) == UART_OK)
                    {
                        Global_u8LineIndex++;
                    }
                }
                else
                {
                    Global_u8State = Global_u8AfterLines;
                }
                break;

            case ST_WAIT_FLUSH:
                if ((Global_u8ConfigPending == 0U) &&
                    (Global_u8SamplePending == 0U) &&
                    (Global_u8WinPending == 0U))
                {
                    Global_u8State = Global_u8AfterFlush;
                }
                break;

            default:
                Global_u8State = ST_DONE_PROMPT;
                break;
        }
    }
}

/******************************************************************************
 * File   : test_lcd.c
 * Layer  : Test program (HAL layer, bonus LCD, docs/test_plan.md 4.1)
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bench test of the bonus LCD driver (HAL LCD), steps T-LCD-01 ...
 *          T-LCD-08:
 *            automatic : T-LCD-03 arguments (run in main right after
 *                        LCD_voidInit, before any text, while the LCD is
 *                        still starting), T-LCD-02 ready within 20 calls
 *            then row 1 shows "LCD test", row 2 a "t=<s>" seconds counter
 *            manual    : T-LCD-01 text visible, T-LCD-04 counter,
 *                        T-LCD-05 degree sign, T-LCD-06 clipping
 *            T-LCD-07 (5 resets) and T-LCD-08 (build) are printed as
 *            [INFO] and not counted.
 *          LCD_voidTask is called every 10 ms from the super-loop, by the
 *          SysTick tick; the test is a state machine and nothing in it
 *          waits on hardware. HAL is used for the parts under test; UART0
 *          (PC terminal) and SYSTICK come from MCAL for reporting and
 *          timing. RELAY_voidInit runs first after the clock, as in every
 *          program (REQ SYS-02), in case the relay module is wired.
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port (POWER SELECT = DEBUG),
 *          external 5 V supply (>= 1 A), 16x2 HD44780-compatible LCD
 *          module, 10 kohm potentiometer (contrast), breadboard, jumper
 *          wires. No relay load and NO MAINS.
 *
 * Wiring : (docs/pin_map.md sections 1.1 and 5; header positions [UG])
 *          5 V supply -  -> LaunchPad GND J2.1 (common ground); never to
 *                           the LaunchPad 5 V pin J3.1.
 *          LCD VSS (1) -> GND; VDD (2) -> 5 V supply +;
 *          V0 (3) -> potentiometer wiper (ends to 5 V and GND);
 *          RS (4) -> PA5 J1.8; RW (5) -> GND; E (6) -> PA6 J1.9;
 *          D0..D3 (7..10) not connected;
 *          D4..D7 (11..14) -> PC4..PC7 J4.4..J4.7;
 *          backlight A (15) -> 5 V (through the module's resistor, else
 *          220R), K (16) -> GND.
 * Terminal: LaunchPad virtual COM port (COM9 here), 115200 8N1 (PuTTY).
 *
 * Expect : One line per check, "[PASS] LCD: <what>" or "[FAIL] LCD:
 *          <what>". A manual step prints "[TODO] <instruction> -> expect
 *          <result>" and asks a question: y or n + Enter, or s + Enter to
 *          skip ("[SKIP]"). No time limit at a question.
 *          Last line: "SUMMARY: <p> passed, <f> failed, <s> skipped".
 *          LED: blue blinking while running, solid green when every check
 *          passed and nothing was skipped, fast-blinking red when at least
 *          one check failed, slow-blinking green when nothing failed but
 *          steps were skipped.
 *
 * Output pacing: every line is built whole in one buffer and queued with
 * UART_u8SendString, which queues all of it or nothing. A state that
 * prints does not move on until its line is queued; on UART_BUSY it tries
 * again in the next loop pass. A check is counted only when its line was
 * queued. Lines are at most TL_LINE_MAX + 2 bytes, below the 128-byte TX
 * ring. Only the echo of typed characters is sent without a retry.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "CLK.h"
#include "NVIC.h"
#include "SYSTICK.h"
#include "UART.h"
#include "RELAY.h"
#include "LED.h"
#include "LCD.h"

/*---------------------------------------------------------------------------
 * Test configuration
 *-------------------------------------------------------------------------*/
#define TL_LCD_PERIOD_MS        10UL        /* LCD_voidTask period            */
#define TL_COUNTER_PERIOD_MS    1000UL      /* t=<s> counter on row 2         */
#define TL_READY_MAX_CALLS      20U         /* T-LCD-02 limit (200 ms)        */
#define TL_BLINK_RUN_MS         250UL
#define TL_BLINK_FAIL_MS        100UL
#define TL_BLINK_SKIP_MS        500UL

#define TL_LCD_COLS             16U         /* one LCD row of text            */
#define TL_LINE_MAX             100U
#define TL_INPUT_MAX            4U

#define TL_COUNT(a)             ((u8)(sizeof(a) / sizeof((a)[0])))

/* Answers. */
#define TL_ANS_YES              0U
#define TL_ANS_NO               1U
#define TL_ANS_SKIP             2U
#define TL_ANS_INVALID          3U

/*---------------------------------------------------------------------------
 * States
 *-------------------------------------------------------------------------*/
#define ST_BANNER               0U
#define ST_03_CHECK             1U
#define ST_02_WAIT              2U
#define ST_02_CHECK             3U
#define ST_SHOW_TEXT            4U
#define ST_01_TODO              5U
#define ST_01_RESULT            6U
#define ST_04_TODO              7U
#define ST_04_RESULT            8U
#define ST_05_TODO              9U
#define ST_05_RESULT            10U
#define ST_06_TODO              11U
#define ST_06_RESULT            12U
#define ST_INFO                 13U
#define ST_SUMMARY              14U
#define ST_LINES                15U
#define ST_PROMPT               16U
#define ST_INPUT                17U
#define ST_RETRY                18U
#define ST_EOL                  19U
#define ST_DONE                 20U

/*---------------------------------------------------------------------------
 * Texts (flash)
 *-------------------------------------------------------------------------*/
static const char * const Global_apcBanner[] =
{
    "",
    "=== test_lcd: bonus LCD bench test, T-LCD-01 .. T-LCD-08 ===",
    "LCD: RS PA5 (J1.8), E PA6 (J1.9), D4-D7 PC4-PC7 (J4.4-J4.7), RW to GND, 5 V.",
    "No relay load, NO MAINS. At a question: y or n + Enter; s + Enter skips."
};

static const char * const Global_apcTodo01[] =
{
    "[TODO] T-LCD-01: turn the contrast potentiometer until the text is sharp",
    "       -> expect row 1 \"LCD test\", row 2 \"t=\" and a number counting up",
    "[?] Is the text clear on both rows?"
};

static const char * const Global_apcTodo04[] =
{
    "[TODO] T-LCD-04: watch row 2 for 10 s",
    "       -> expect \"t=\" goes up by one each second; no flicker, no stray characters",
    "[?] Did the counter step once per second, cleanly?"
};

static const char * const Global_apcTodo05[] =
{
    "[TODO] T-LCD-05: row 1 now shows \"Temp: 27.5\", a degree sign, then \"C\"",
    "       -> expect a small raised circle between 27.5 and C (LCD code 0xDF)",
    "[?] Is the degree sign visible after 27.5?"
};

static const char * const Global_apcTodo06[] =
{
    "[TODO] T-LCD-06: row 1 = \"LCD test\" + 20 letters A..T written from column 10",
    "       -> expect \"LCD test  ABCDEF\": only A..F in columns 10-15;",
    "          row 2 still shows only \"t=<s>\" (no wrap of G..T)",
    "[?] Is row 1 \"LCD test  ABCDEF\" and row 2 free of letters?"
};

static const char * const Global_apcInfo[] =
{
    "[INFO] T-LCD-07: press RESET 5 times with the LCD powered all the time ->",
    "       each time \"LCD test\" is back within 0.5 s, no garbage or black boxes",
    "       (not counted here; record the result in docs/test_plan.md 4.1)",
    "[INFO] T-LCD-08: build test_lcd and app with iarbuild -> 0 errors, 0 warnings",
    "       (PC step, not counted here)"
};

static const char *Global_pcPrompt = "       ... type y or n (s = skip), then Enter";

/* LCD row texts. "\xDF" "C": the string is split so that C is not read as
   a hex digit of the escape. 0xDF = degree sign in the HD44780 ROM. */
static const char *Global_pcRowTitle = "LCD test";
static const char *Global_pcRowTemp  = "Temp: 27.5" "\xDF" "C";
static const char *Global_pcLong     = "ABCDEFGHIJKLMNOPQRST";

/*---------------------------------------------------------------------------
 * Test state
 *-------------------------------------------------------------------------*/
static u8  Global_u8State      = ST_BANNER;
static u32 Global_u32Now       = 0UL;
static u16 Global_u16Passed    = 0U;
static u16 Global_u16Failed    = 0U;
static u16 Global_u16Skipped   = 0U;

static char Global_acLine[TL_LINE_MAX + 3U];
static u8   Global_u8LineLen   = 0U;
static u8   Global_u8CheckPass = 0U;

/* Line lists and the question. */
static const char * const *Global_ppcList = Global_apcBanner;
static u8  Global_u8ListCount  = 0U;
static u8  Global_u8ListIndex  = 0U;
static u8  Global_u8AskNext    = ST_DONE;   /* state after the lines/answer   */
static u8  Global_u8Ask        = 0U;        /* 1 = prompt after the lines     */
static u8  Global_u8Answer     = TL_ANS_INVALID;
static char Global_acInput[TL_INPUT_MAX + 1U];
static u8  Global_u8InputLen   = 0U;
static u8  Global_u8PrevCr     = 0U;        /* last line end was a CR         */

/* LCD task timing and the automatic checks. */
static u32 Global_u32LcdLastMs = 0UL;
static u16 Global_u16LcdCalls  = 0U;        /* LCD_voidTask calls so far      */
static u8  Global_u8ReadyAtInit = 1U;       /* LCD_u8IsReady after init       */
static u8  Global_u8ArgsBad    = 0U;        /* bit n = argument case n failed */
static u16 Global_u16ReadyCalls = 0U;

/* Seconds counter on row 2 (started with the text). */
static u8  Global_u8CounterOn  = 0U;
static u32 Global_u32CounterMs = 0UL;
static u32 Global_u32Seconds   = 0UL;

/*---------------------------------------------------------------------------
 * Prototypes
 *-------------------------------------------------------------------------*/
static void TL_voidRunStep(void);
static void TL_voidArgsCheck(void);
static void TL_voidLcdTask(void);
static void TL_voidCounterTask(void);
static void TL_voidWriteRow(u8 Copy_u8Row, const char *Copy_pcText);
static void TL_voidLines(const char * const *Copy_ppcLines, u8 Copy_u8Count, u8 Copy_u8Ask, u8 Copy_u8Next);
static u8   TL_u8Evaluate(void);
static u8   TL_u8Result(const char *Copy_pcText);
static void TL_voidLineClear(void);
static void TL_voidLineChar(char Copy_cChar);
static void TL_voidLineText(const char *Copy_pcText);
static void TL_voidLineDec(u32 Copy_u32Value);
static u8   TL_u8LineSend(void);
static u8   TL_u8Print(const char *Copy_pcText);
static void TL_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText);
static u8   TL_u8CheckSend(void);
static void TL_voidLedOnly(u8 Copy_u8Color);
static void TL_voidLedTask(void);

int main(void)
{
    /* No interrupt until every driver is initialised (PRIMASK = 0 after
       reset, [DS] 2.3.4 PRIMASK). */
    NVIC_voidDisableGlobal();

    CLK_voidInit();                         /* first: MOSC 16 MHz          */
    RELAY_voidInit();                       /* REQ SYS-02: next, both OFF  */
    LED_voidInit();
    LCD_voidInit();                         /* pins low, nothing sent      */
    UART_voidInit(UART_CH0);

    /* T-LCD-02 (first half) and T-LCD-03: before any text and before the
       first LCD_voidTask call, i.e. while the LCD is still starting. */
    Global_u8ReadyAtInit = LCD_u8IsReady();
    TL_voidArgsCheck();

    SYSTICK_voidInit();
    NVIC_voidEnableGlobal();
    Global_u32LcdLastMs = SYSTICK_u32GetTick();

    for (;;)
    {
        Global_u32Now = SYSTICK_u32GetTick();
        TL_voidLcdTask();
        TL_voidCounterTask();
        TL_voidRunStep();
        TL_voidLedTask();
    }
}

/*---------------------------------------------------------------------------
 * The test steps
 *-------------------------------------------------------------------------*/
static void TL_voidRunStep(void)
{
    u8   Local_u8Byte;
    char Local_acEcho[2];

    switch (Global_u8State)
    {
        case ST_BANNER:
            TL_voidLines(Global_apcBanner, TL_COUNT(Global_apcBanner), 0U, ST_03_CHECK);
            break;

        case ST_03_CHECK:
            /* T-LCD-03: results of TL_voidArgsCheck (run in main). */
            TL_voidCheckStart((u8)(Global_u8ArgsBad == 0U), "LCD: arguments (T-LCD-03)");
            if (GET_BIT(Global_u8ArgsBad, 0U) != 0U)
            {
                TL_voidLineText(" row 2 accepted");
            }
            if (GET_BIT(Global_u8ArgsBad, 1U) != 0U)
            {
                TL_voidLineText(" col 16 accepted");
            }
            if (GET_BIT(Global_u8ArgsBad, 2U) != 0U)
            {
                TL_voidLineText(" NULL accepted");
            }
            if (GET_BIT(Global_u8ArgsBad, 3U) != 0U)
            {
                TL_voidLineText(" row 1 col 15 refused");
            }
            if (GET_BIT(Global_u8ArgsBad, 4U) != 0U)
            {
                TL_voidLineText(" LCD was already ready");
            }
            if (TL_u8CheckSend() != 0U)
            {
                Global_u8State = ST_02_WAIT;
            }
            break;

        case ST_02_WAIT:
            /* T-LCD-02: ready within TL_READY_MAX_CALLS task calls. */
            if (LCD_u8IsReady() != 0U)
            {
                Global_u16ReadyCalls = Global_u16LcdCalls;
                Global_u8State = ST_02_CHECK;
            }
            else if (Global_u16LcdCalls > TL_READY_MAX_CALLS)
            {
                Global_u16ReadyCalls = Global_u16LcdCalls;
                Global_u8State = ST_02_CHECK;
            }
            else
            {
            }
            break;

        case ST_02_CHECK:
            TL_voidCheckStart((u8)((Global_u8ReadyAtInit == 0U) &&
                                   (Global_u16ReadyCalls <= TL_READY_MAX_CALLS)),
                              "LCD: ready (T-LCD-02): 0 after init, 1 after ");
            TL_voidLineDec((u32)Global_u16ReadyCalls);
            TL_voidLineText(" task calls (limit 20)");
            if (Global_u8ReadyAtInit != 0U)
            {
                TL_voidLineText(", but already 1 after init");
            }
            if (TL_u8CheckSend() != 0U)
            {
                Global_u8State = ST_SHOW_TEXT;
            }
            break;

        case ST_SHOW_TEXT:
            /* Row 1 title, row 2 the counter from 0. */
            TL_voidWriteRow(0U, Global_pcRowTitle);
            Global_u32Seconds   = 0UL;
            Global_u32CounterMs = Global_u32Now;
            Global_u8CounterOn  = 1U;
            TL_voidCounterTask();
            Global_u8State = ST_01_TODO;
            break;

        case ST_01_TODO:
            TL_voidLines(Global_apcTodo01, TL_COUNT(Global_apcTodo01), 1U, ST_01_RESULT);
            break;

        case ST_01_RESULT:
            if (TL_u8Result("LCD: text visible at 3.3 V logic (T-LCD-01)") != 0U)
            {
                Global_u8State = ST_04_TODO;
            }
            break;

        case ST_04_TODO:
            TL_voidLines(Global_apcTodo04, TL_COUNT(Global_apcTodo04), 1U, ST_04_RESULT);
            break;

        case ST_04_RESULT:
            if (TL_u8Result("LCD: counter once per second, no stray characters (T-LCD-04)") != 0U)
            {
                Global_u8State = ST_05_TODO;
            }
            break;

        case ST_05_TODO:
            TL_voidWriteRow(0U, Global_pcRowTemp);
            TL_voidLines(Global_apcTodo05, TL_COUNT(Global_apcTodo05), 1U, ST_05_RESULT);
            break;

        case ST_05_RESULT:
            if (TL_u8Result("LCD: degree sign 0xDF (T-LCD-05)") != 0U)
            {
                Global_u8State = ST_06_TODO;
            }
            break;

        case ST_06_TODO:
            TL_voidWriteRow(0U, Global_pcRowTitle);
            (void)LCD_u8WriteText(0U, 10U, Global_pcLong);
            TL_voidLines(Global_apcTodo06, TL_COUNT(Global_apcTodo06), 1U, ST_06_RESULT);
            break;

        case ST_06_RESULT:
            if (TL_u8Result("LCD: text clipped at column 15, no wrap (T-LCD-06)") != 0U)
            {
                TL_voidWriteRow(0U, Global_pcRowTitle);
                Global_u8State = ST_INFO;
            }
            break;

        case ST_INFO:
            TL_voidLines(Global_apcInfo, TL_COUNT(Global_apcInfo), 0U, ST_SUMMARY);
            break;

        case ST_SUMMARY:
            TL_voidLineClear();
            TL_voidLineText("SUMMARY: ");
            TL_voidLineDec((u32)Global_u16Passed);
            TL_voidLineText(" passed, ");
            TL_voidLineDec((u32)Global_u16Failed);
            TL_voidLineText(" failed, ");
            TL_voidLineDec((u32)Global_u16Skipped);
            TL_voidLineText(" skipped");
            if (TL_u8LineSend() != 0U)
            {
                Global_u8State = ST_DONE;
            }
            break;

        case ST_LINES:
            /* Print the list, one line per pass. */
            if (Global_u8ListIndex >= Global_u8ListCount)
            {
                Global_u8State = (Global_u8Ask != 0U) ? ST_PROMPT : Global_u8AskNext;
            }
            else if (TL_u8Print(Global_ppcList[Global_u8ListIndex]) != 0U)
            {
                Global_u8ListIndex++;
            }
            else
            {
            }
            break;

        case ST_PROMPT:
            if (TL_u8Print(Global_pcPrompt) != 0U)
            {
                /* Forget keys typed before the prompt. */
                while (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK)
                {
                }
                Global_u8InputLen = 0U;
                Global_u8State = ST_INPUT;
            }
            break;

        case ST_INPUT:
            /* No time limit: wait for a line typed in the terminal. */
            while ((Global_u8State == ST_INPUT) && (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK))
            {
                Local_acEcho[1] = '\0';
                if ((Local_u8Byte == (u8)'\n') && (Global_u8PrevCr != 0U))
                {
                    /* LF of a CR LF pair: the CR already ended the line. */
                    Global_u8PrevCr = 0U;
                }
                else if ((Local_u8Byte == (u8)'\r') || (Local_u8Byte == (u8)'\n'))
                {
                    Global_u8PrevCr = (u8)(Local_u8Byte == (u8)'\r');
                    Global_acInput[Global_u8InputLen] = '\0';
                    Global_u8Answer = TL_u8Evaluate();
                    Global_u8State = (Global_u8Answer == TL_ANS_INVALID) ? ST_RETRY : ST_EOL;
                }
                else if (((Local_u8Byte == 0x08U) || (Local_u8Byte == 0x7FU)) && (Global_u8InputLen > 0U))
                {
                    Global_u8PrevCr = 0U;
                    Global_u8InputLen--;
                    (void)UART_u8SendString(UART_CH0, "\b \b");     /* cosmetic */
                }
                else if ((Local_u8Byte >= 0x20U) && (Local_u8Byte <= 0x7EU) && (Global_u8InputLen < TL_INPUT_MAX))
                {
                    Global_u8PrevCr = 0U;
                    Global_acInput[Global_u8InputLen] = (char)Local_u8Byte;
                    Global_u8InputLen++;
                    Local_acEcho[0] = (char)Local_u8Byte;
                    (void)UART_u8SendString(UART_CH0, Local_acEcho);  /* cosmetic */
                }
                else
                {
                }
            }
            break;

        case ST_RETRY:
            if (TL_u8Print("") != 0U)
            {
                Global_u8InputLen = 0U;
                Global_u8State = ST_PROMPT;
            }
            break;

        case ST_EOL:
            /* End the echoed line, then report the answer. */
            if (TL_u8Print("") != 0U)
            {
                Global_u8State = Global_u8AskNext;
            }
            break;

        case ST_DONE:
            break;

        default:
            Global_u8State = ST_DONE;
            break;
    }
}

/*---------------------------------------------------------------------------
 * Automatic checks and background tasks
 *-------------------------------------------------------------------------*/
/* T-LCD-03: invalid row, column and pointer are refused; the last cell is
   accepted. Bit n of Global_u8ArgsBad = case n failed. The accepted test
   character is removed again with LCD_voidClear before the LCD runs. */
static void TL_voidArgsCheck(void)
{
    if (LCD_u8WriteText(2U, 0U, "x") != LCD_INVALID)
    {
        SET_BIT(Global_u8ArgsBad, 0U);
    }
    if (LCD_u8WriteText(0U, 16U, "x") != LCD_INVALID)
    {
        SET_BIT(Global_u8ArgsBad, 1U);
    }
    if (LCD_u8WriteText(0U, 0U, NULL_PTR) != LCD_INVALID)
    {
        SET_BIT(Global_u8ArgsBad, 2U);
    }
    if (LCD_u8WriteText(1U, 15U, "x") != LCD_OK)
    {
        SET_BIT(Global_u8ArgsBad, 3U);
    }
    if (LCD_u8IsReady() != 0U)
    {
        SET_BIT(Global_u8ArgsBad, 4U);      /* not "while still starting" */
    }
    LCD_voidClear();
}

/* LCD_voidTask every TL_LCD_PERIOD_MS, on the tick grid. */
static void TL_voidLcdTask(void)
{
    if ((Global_u32Now - Global_u32LcdLastMs) >= TL_LCD_PERIOD_MS)
    {
        Global_u32LcdLastMs += TL_LCD_PERIOD_MS;
        LCD_voidTask();
        if (Global_u16LcdCalls < 0xFFFFU)
        {
            Global_u16LcdCalls++;
        }
    }
}

/* Row 2: "t=<seconds>", rewritten once per second. */
static void TL_voidCounterTask(void)
{
    char Local_acRow[TL_LCD_COLS + 1U];
    char Local_acDigits[10];
    u8   Local_u8Len = 0U;
    u8   Local_u8Count = 0U;
    u32  Local_u32Value;

    if (Global_u8CounterOn != 0U)
    {
        if ((Global_u32Now - Global_u32CounterMs) >= TL_COUNTER_PERIOD_MS)
        {
            Global_u32CounterMs += TL_COUNTER_PERIOD_MS;
            Global_u32Seconds++;
        }

        Local_acRow[0] = 't';
        Local_acRow[1] = '=';
        Local_u8Len = 2U;
        Local_u32Value = Global_u32Seconds;
        do
        {
            Local_acDigits[Local_u8Count] = (char)('0' + (char)(Local_u32Value % 10UL));
            Local_u8Count++;
            Local_u32Value /= 10UL;
        } while (Local_u32Value != 0UL);
        while ((Local_u8Count > 0U) && (Local_u8Len < TL_LCD_COLS))
        {
            Local_u8Count--;
            Local_acRow[Local_u8Len] = Local_acDigits[Local_u8Count];
            Local_u8Len++;
        }
        Local_acRow[Local_u8Len] = '\0';
        /* Same text as already wanted: the driver sends nothing. */
        TL_voidWriteRow(1U, Local_acRow);
    }
}

/* Whole row: the text, padded with spaces to 16 characters. */
static void TL_voidWriteRow(u8 Copy_u8Row, const char *Copy_pcText)
{
    char Local_acRow[TL_LCD_COLS + 1U];
    u8   Local_u8Index = 0U;

    while ((Copy_pcText[Local_u8Index] != '\0') && (Local_u8Index < TL_LCD_COLS))
    {
        Local_acRow[Local_u8Index] = Copy_pcText[Local_u8Index];
        Local_u8Index++;
    }
    while (Local_u8Index < TL_LCD_COLS)
    {
        Local_acRow[Local_u8Index] = ' ';
        Local_u8Index++;
    }
    Local_acRow[TL_LCD_COLS] = '\0';
    (void)LCD_u8WriteText(Copy_u8Row, 0U, Local_acRow);
}

/*---------------------------------------------------------------------------
 * Questions
 *-------------------------------------------------------------------------*/
/* Print the lines; if Copy_u8Ask, then ask y / n / s. Then go to
   Copy_u8Next with the answer in Global_u8Answer. */
static void TL_voidLines(const char * const *Copy_ppcLines, u8 Copy_u8Count, u8 Copy_u8Ask, u8 Copy_u8Next)
{
    Global_ppcList     = Copy_ppcLines;
    Global_u8ListCount = Copy_u8Count;
    Global_u8ListIndex = 0U;
    Global_u8Ask       = Copy_u8Ask;
    Global_u8AskNext   = Copy_u8Next;
    Global_u8State     = ST_LINES;
}

static u8 TL_u8Evaluate(void)
{
    u8   Local_u8Answer = TL_ANS_INVALID;
    char Local_cFirst   = Global_acInput[0];

    if (Global_u8InputLen == 1U)
    {
        if ((Local_cFirst == 'y') || (Local_cFirst == 'Y'))
        {
            Local_u8Answer = TL_ANS_YES;
        }
        else if ((Local_cFirst == 'n') || (Local_cFirst == 'N'))
        {
            Local_u8Answer = TL_ANS_NO;
        }
        else if ((Local_cFirst == 's') || (Local_cFirst == 'S'))
        {
            Local_u8Answer = TL_ANS_SKIP;
        }
        else
        {
        }
    }
    return Local_u8Answer;
}

/* Report the answer as [PASS] / [FAIL] / [SKIP]; 1 once the line is
   queued and counted. */
static u8 TL_u8Result(const char *Copy_pcText)
{
    u8 Local_u8Sent;

    if (Global_u8Answer == TL_ANS_SKIP)
    {
        TL_voidLineClear();
        TL_voidLineText("[SKIP] ");
        TL_voidLineText(Copy_pcText);
        Local_u8Sent = TL_u8LineSend();
        if (Local_u8Sent != 0U)
        {
            Global_u16Skipped++;
        }
    }
    else
    {
        TL_voidCheckStart((u8)(Global_u8Answer == TL_ANS_YES), Copy_pcText);
        Local_u8Sent = TL_u8CheckSend();
    }
    return Local_u8Sent;
}

/*---------------------------------------------------------------------------
 * Output helpers
 *-------------------------------------------------------------------------*/
static void TL_voidLineClear(void)
{
    Global_u8LineLen = 0U;
    Global_acLine[0] = '\0';
}

static void TL_voidLineText(const char *Copy_pcText)
{
    while ((*Copy_pcText != '\0') && (Global_u8LineLen < TL_LINE_MAX))
    {
        Global_acLine[Global_u8LineLen] = *Copy_pcText;
        Global_u8LineLen++;
        Copy_pcText++;
    }
    Global_acLine[Global_u8LineLen] = '\0';
}

static void TL_voidLineChar(char Copy_cChar)
{
    if (Global_u8LineLen < TL_LINE_MAX)
    {
        Global_acLine[Global_u8LineLen] = Copy_cChar;
        Global_u8LineLen++;
        Global_acLine[Global_u8LineLen] = '\0';
    }
}

/* Unsigned decimal, no leading zeros (no printf in this project). */
static void TL_voidLineDec(u32 Copy_u32Value)
{
    char Local_acDigits[10];                    /* u32 max = 10 digits */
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
        TL_voidLineChar(Local_acDigits[Local_u8Count]);
    }
}

/* Add CR LF and queue the line; 1 if queued, 0 if the TX ring is busy. */
static u8 TL_u8LineSend(void)
{
    Global_acLine[Global_u8LineLen]      = '\r';
    Global_acLine[Global_u8LineLen + 1U] = '\n';
    Global_acLine[Global_u8LineLen + 2U] = '\0';
    return (u8)(UART_u8SendString(UART_CH0, Global_acLine) == UART_OK);
}

static u8 TL_u8Print(const char *Copy_pcText)
{
    TL_voidLineClear();
    TL_voidLineText(Copy_pcText);
    return TL_u8LineSend();
}

static void TL_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText)
{
    Global_u8CheckPass = Copy_u8Pass;
    TL_voidLineClear();
    TL_voidLineText((Copy_u8Pass != 0U) ? "[PASS] " : "[FAIL] ");
    TL_voidLineText(Copy_pcText);
}

/* Queue the check line; count it only once it is queued. */
static u8 TL_u8CheckSend(void)
{
    u8 Local_u8Sent = TL_u8LineSend();

    if (Local_u8Sent != 0U)
    {
        if (Global_u8CheckPass != 0U)
        {
            Global_u16Passed++;
        }
        else
        {
            Global_u16Failed++;
        }
    }
    return Local_u8Sent;
}

/*---------------------------------------------------------------------------
 * LED
 *-------------------------------------------------------------------------*/
/* Light one colour (LED_COLOR_COUNT = all off). */
static void TL_voidLedOnly(u8 Copy_u8Color)
{
    LED_voidSet(LED_RED,   (Copy_u8Color == LED_RED)   ? LED_ON : LED_OFF);
    LED_voidSet(LED_GREEN, (Copy_u8Color == LED_GREEN) ? LED_ON : LED_OFF);
    LED_voidSet(LED_BLUE,  (Copy_u8Color == LED_BLUE)  ? LED_ON : LED_OFF);
}

/* Blue blink while running; at the end solid green (all passed, nothing
   skipped), fast red (a failure) or slow green (skipped steps). */
static void TL_voidLedTask(void)
{
    u32 Local_u32Phase;

    if (Global_u8State != ST_DONE)
    {
        Local_u32Phase = (Global_u32Now / TL_BLINK_RUN_MS) % 2UL;
        TL_voidLedOnly((Local_u32Phase == 0UL) ? LED_BLUE : LED_COLOR_COUNT);
    }
    else if (Global_u16Failed != 0U)
    {
        Local_u32Phase = (Global_u32Now / TL_BLINK_FAIL_MS) % 2UL;
        TL_voidLedOnly((Local_u32Phase == 0UL) ? LED_RED : LED_COLOR_COUNT);
    }
    else if (Global_u16Skipped != 0U)
    {
        Local_u32Phase = (Global_u32Now / TL_BLINK_SKIP_MS) % 2UL;
        TL_voidLedOnly((Local_u32Phase == 0UL) ? LED_GREEN : LED_COLOR_COUNT);
    }
    else
    {
        TL_voidLedOnly(LED_GREEN);
    }
}

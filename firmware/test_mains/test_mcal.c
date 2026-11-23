/******************************************************************************
 * File   : test_mcal.c
 * Layer  : Test program (MCAL layer, docs/test_plan.md section 2)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bench test of every MCAL module (CLK, GPIO, UART, ADC, SYSTICK,
 *          NVIC) and RINGBUF (through UART), steps T-MCAL-01 ... T-MCAL-11
 *          in that order. Uses only MCAL and Common; no HAL, no SERVICE.
 *          The test is a state machine run from the super-loop and timed by
 *          the SysTick tick; nothing in it waits on hardware.
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port (POWER SELECT = DEBUG),
 *          three female-female jumper wires. No relay, HC-05, LM35 or mains.
 * Wiring : (pin names as printed on the board)
 *          T-MCAL-04:  jumper PA2 -> PA4; removed in T-MCAL-05.
 *          T-MCAL-05:  touch PA4 to GND with a wire.
 *          T-MCAL-07:  jumper PB1 -> PB0, U1Tx -> U1Rx; leave it
 *                      in until the end (T-MCAL-10 needs it).
 *          T-MCAL-08:  jumper PE3 -> GND, then move it
 *                      to the 3.3V pin (never VBUS); leave it there for T-MCAL-09.
 *          The program says when to place or move each wire ([TODO] lines).
 * Terminal: LaunchPad virtual COM port (COM9 here), 115200 8N1.
 *
 * Expect : One line per check, "[PASS] <module>: <what>" or
 *          "[FAIL] <module>: <what>"; "[TODO] <instruction> -> expect
 *          <result>" before each manual step. The test then waits, with
 *          no time limit, until Enter is pressed in the terminal; from then
 *          the step has 60 s (timeout = [FAIL]). Wire first and press Enter,
 *          or press Enter first and then wire: both work;
 *          last line "SUMMARY: <p> passed, <f> failed".
 *          LED: blue blinking while running (the T-MCAL-03 colour steps
 *          override it), solid green when every check passed, fast-blinking
 *          red when at least one failed.
 *          T-MCAL-02 also prints tick=0 ... tick=10, one per second: time
 *          tick=0 -> tick=10 with a phone stopwatch, expect 10 s +/- 0.1 s
 *          (a visual check, not counted).
 *
 * Output pacing (so the test's own output can never fill the UART0 TX ring
 * and look like a driver failure): every line is built whole in a local
 * buffer and queued with UART_u8SendString, which queues all of it or
 * nothing. A state that prints does not move on until its line is queued:
 * on UART_BUSY it simply tries again in the next loop pass, while the TX
 * interrupt drains the ring. A check is counted only when its line was
 * accepted, so no result is lost or counted twice. Lines are shorter than
 * the 128-byte TX ring.
 *
 * Note on T-MCAL-10: interrupts are globally disabled for about 20 ms; the
 * SysTick exception is masked too, so the hold time is a loop count
 * calibrated just before (loops per ms), and the tick lags by about 20 ms
 * afterwards (one pending SysTick is taken on enable).
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "SYS_cfg.h"
#include "CLK.h"
#include "GPIO.h"
#include "NVIC.h"
#include "SYSTICK.h"
#include "UART.h"
#include "ADC.h"

/*---------------------------------------------------------------------------
 * Test configuration (on-board LED and the test jumper pins)
 *-------------------------------------------------------------------------*/
#define TM_LED_PORT             GPIO_PORTF
#define TM_LED_RED              GPIO_PIN1
#define TM_LED_BLUE             GPIO_PIN2
#define TM_LED_GREEN            GPIO_PIN3

#define TM_JMP_PORT             GPIO_PORTA
#define TM_JMP_OUT_PIN          GPIO_PIN2       /* PA2 (lamp relay pin)         */
#define TM_JMP_IN_PIN           GPIO_PIN4       /* PA4 (door pin)               */

#define TM_TIMEOUT_MS           60000UL         /* manual step, after Enter    */
#define TM_STABLE_MS            50UL            /* jumper contact settled      */
#define TM_BLINK_RUN_MS         250UL           /* blue blink while running    */
#define TM_BLINK_FAIL_MS        100UL           /* red fast blink on failure   */
#define TM_COLOUR_MS            500UL           /* T-MCAL-03 colour time       */

/* T-MCAL-02: 5 lines of 80 '-' + CR LF = 410 bytes at 115200 8N1
   (86.8 us per byte). Between the first queue and the empty TX ring,
   410 - (9..17) bytes leave the UART (9..16 still in the FIFO, TX trigger
   at 1/2, + 1 in the shifter): 34.1 .. 34.8 ms, +/- 1 tick. */
#define TM_ST_LINES             5U
#define TM_ST_MIN_MS            32UL
#define TM_ST_MAX_MS            37UL

#define TM_LOOP_BYTES           100U            /* T-MCAL-07 pattern length    */
#define TM_LOOP_TIMEOUT_MS      1000UL          /* 100 bytes take 104 ms       */
#define TM_PROBE_PERIOD_MS      200UL

#define TM_ADC_PERIOD_MS        100UL
#define TM_ADC_LOW_MAX          10U
#define TM_ADC_HIGH_MIN         4085U
#define TM_ADC_RUN_MIN          4000U           /* T-MCAL-09: at 3.3 V         */
#define TM_ADC_RUN_COUNT        1000U
#define TM_ADC_STUCK_MS         5UL             /* one conversion is ~16 us    */
#define TM_ADC_STABLE_COUNT     3U

#define TM_NVIC_CAL_MS          20UL
#define TM_NVIC_HOLD_MS         20UL
#define TM_NVIC_WAIT_MS         100UL

#define TM_LINE_MAX             100U
#define TM_ECHO_MAX             8U

#define TM_UART0_TX_SIZE        128U            /* UART0_TX_RING_SIZE          */

/*---------------------------------------------------------------------------
 * States
 *-------------------------------------------------------------------------*/
#define ST_BANNER               0U
#define ST_01_CLK               1U
#define ST_02_HEAD              2U
#define ST_02_IDLE              3U
#define ST_02_SEND              4U
#define ST_02_CHECK             5U
#define ST_02_TODO              6U
#define ST_02_TICKS             7U
#define ST_03_HEAD              8U
#define ST_03_COLOUR            9U
#define ST_03_CHECK             10U
#define ST_04_TODO              11U
#define ST_04_WAIT              12U
#define ST_04_LOW               13U
#define ST_04_HIGH              14U
#define ST_04_INPUT             15U
#define ST_04_OUTPUT            16U
#define ST_04_SETTLE            17U
#define ST_04_REPORT            18U
#define ST_05_TODO              19U
#define ST_05_WAIT              20U
#define ST_05_OPEN              21U
#define ST_05_GND_TODO          22U
#define ST_05_GND_WAIT          23U
#define ST_05_GND               24U
#define ST_06_TODO              25U
#define ST_06_RUN               26U
#define ST_06_CHECK             27U
#define ST_07_TODO              28U
#define ST_07_PROBE             29U
#define ST_07_QUIET             30U
#define ST_07_RUN               31U
#define ST_07_CHECK1            32U
#define ST_07_CHECK2            33U
#define ST_08_TODO              34U
#define ST_08_LOW               35U
#define ST_08_LOW_CHECK         36U
#define ST_08_HIGH_TODO         37U
#define ST_08_HIGH              38U
#define ST_08_HIGH_CHECK        39U
#define ST_09_HEAD              40U
#define ST_09_RUN               41U
#define ST_09_CHECK             42U
#define ST_10_HEAD              43U
#define ST_10_CAL               44U
#define ST_10_HOLD              45U
#define ST_10_ON                46U
#define ST_10_CHECK1            47U
#define ST_10_CHECK2            48U
#define ST_11                   49U
#define ST_SUMMARY              50U
#define ST_GATE_PROMPT          51U
#define ST_GATE_WAIT            52U
#define ST_DONE                 53U

/*---------------------------------------------------------------------------
 * Test state (main loop only; no interrupt touches these)
 *-------------------------------------------------------------------------*/
static u8  Global_u8State      = ST_BANNER;
static u32 Global_u32Now       = 0UL;
static u32 Global_u32StateMs   = 0UL;      /* tick when the state was entered */
static u16 Global_u16Passed    = 0U;
static u16 Global_u16Failed    = 0U;

static char Global_acLine[TM_LINE_MAX + 3U];
static u8   Global_u8LineLen   = 0U;
static u8   Global_u8CheckPass = 0U;

/* Step data. */
static u32 Global_u32T0        = 0UL;
static u32 Global_u32T1        = 0UL;
static u32 Global_u32Count     = 0UL;
static u32 Global_u32Aux       = 0UL;
static u16 Global_u16Min       = 0U;
static u16 Global_u16Max       = 0U;
static u16 Global_u16Value     = 0U;
static u8  Global_u8Flag       = 0U;
static u8  Global_u8Ok         = 0U;
static u8  Global_u8LedOwned   = 0U;      /* 1 = T-MCAL-03 drives the LED */
static u8  Global_u8Uart1Ok    = 0U;      /* loopback jumper present      */
static u8  Global_u8GateNext   = ST_DONE; /* state after the Enter gate   */
static u32 Global_u32LoopsPerMs = 0UL;

static char Global_acPattern[TM_LOOP_BYTES + 1U];
static char Global_acEcho[TM_ECHO_MAX];
static u8   Global_u8EchoLen   = 0U;

/*---------------------------------------------------------------------------
 * Local functions
 *-------------------------------------------------------------------------*/
static void TM_voidGoto(u8 Copy_u8State);
static void TM_voidGate(u8 Copy_u8Next);
static u32  TM_u32Elapsed(void);
static void TM_voidLineClear(void);
static void TM_voidLineChar(char Copy_cChar);
static void TM_voidLineText(const char *Copy_pcText);
static void TM_voidLineDec(u32 Copy_u32Value);
static u8   TM_u8LineSend(void);
static u8   TM_u8Print(const char *Copy_pcText);
static void TM_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText);
static u8   TM_u8CheckSend(void);
static void TM_voidLedOnly(u8 Copy_u8Pin);
static void TM_voidLedTask(void);
static void TM_voidDrainUart1(void);
static void TM_voidRunStep(void);

int main(void)
{
    u8 Local_u8Index;

    /* No interrupt until every driver is initialised (PRIMASK = 0 after
       reset, [DS] 2.3.4 PRIMASK). */
    NVIC_voidDisableGlobal();

    CLK_voidInit();                                 /* first: MOSC 16 MHz */

    /* On-board LED, all off: level written before the direction. */
    GPIO_voidInitPort(TM_LED_PORT);
    GPIO_voidSetPinValue(TM_LED_PORT, TM_LED_RED,   GPIO_LOW);
    GPIO_voidSetPinValue(TM_LED_PORT, TM_LED_BLUE,  GPIO_LOW);
    GPIO_voidSetPinValue(TM_LED_PORT, TM_LED_GREEN, GPIO_LOW);
    GPIO_voidSetPinDirection(TM_LED_PORT, TM_LED_RED,   GPIO_OUTPUT);
    GPIO_voidSetPinDirection(TM_LED_PORT, TM_LED_BLUE,  GPIO_OUTPUT);
    GPIO_voidSetPinDirection(TM_LED_PORT, TM_LED_GREEN, GPIO_OUTPUT);

    /* Jumper pins: PA4 input with pull-up; PA2 stays an input (reset state)
       until T-MCAL-04. */
    GPIO_voidInitPort(TM_JMP_PORT);
    GPIO_voidSetPinDirection(TM_JMP_PORT, TM_JMP_IN_PIN, GPIO_INPUT);
    GPIO_voidSetPinPullUp(TM_JMP_PORT, TM_JMP_IN_PIN, GPIO_ENABLE);

    UART_voidInit(UART_CH0);
    UART_voidInit(UART_CH1);
    ADC_voidInit();

    /* T-MCAL-07 pattern: 100 printable characters (0x21..0x7E). */
    for (Local_u8Index = 0U; Local_u8Index < TM_LOOP_BYTES; Local_u8Index++)
    {
        Global_acPattern[Local_u8Index] = (char)(0x21U + (u8)(((u16)Local_u8Index * 37U) % 94U));
    }
    Global_acPattern[TM_LOOP_BYTES] = '\0';

    SYSTICK_voidInit();
    NVIC_voidEnableGlobal();

    for (;;)
    {
        Global_u32Now = SYSTICK_u32GetTick();
        TM_voidRunStep();
        TM_voidLedTask();
    }
}

/*---------------------------------------------------------------------------
 * The test steps
 *-------------------------------------------------------------------------*/
static void TM_voidRunStep(void)
{
    u8  Local_u8Byte;
    u8  Local_u8Status;
    u8  Local_u8Pin;
    u16 Local_u16Adc;
    u32 Local_u32Before;
    char Local_acEcho[2];

    switch (Global_u8State)
    {
        /*------------------------------------------------- T-MCAL-01 CLK */
        case ST_BANNER:
            if (TM_u8Print("\r\n=== test_mcal: MCAL bench test, T-MCAL-01 .. T-MCAL-11 ===") != 0U)
            {
                TM_voidGoto(ST_01_CLK);
            }
            break;

        case ST_01_CLK:
            Global_u8Ok = (u8)(CLK_u8GetSysClkSource() == CLK_SOURCE_MOSC);
            TM_voidCheckStart(Global_u8Ok, (Global_u8Ok != 0U)
                              ? "CLK: MOSC selected (OSCSRC = MOSC, BYPASS = 1)"
                              : "CLK: MOSC not selected (still on PIOSC: crystal did not start)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_02_HEAD);
            }
            break;

        /*--------------------------------------------- T-MCAL-02 SYSTICK */
        case ST_02_HEAD:
            if (TM_u8Print("T-MCAL-02: SysTick vs UART0 timing (410 bytes at 115200 baud):") != 0U)
            {
                TM_voidGoto(ST_02_IDLE);
            }
            break;

        case ST_02_IDLE:
            /* Start only with an empty ring and a drained FIFO (16 bytes
               take 1.4 ms; wait 3 ms after the ring is empty). */
            if (UART_u8GetTxFree(UART_CH0) != TM_UART0_TX_SIZE)
            {
                Global_u32StateMs = Global_u32Now;
            }
            else if (TM_u32Elapsed() >= 3UL)
            {
                Global_u32Count = 0UL;
                TM_voidGoto(ST_02_SEND);
            }
            else
            {
            }
            break;

        case ST_02_SEND:
            if (Global_u32Count < TM_ST_LINES)
            {
                TM_voidLineClear();
                for (Local_u8Byte = 0U; Local_u8Byte < 80U; Local_u8Byte++)
                {
                    TM_voidLineChar('-');
                }
                if (TM_u8LineSend() != 0U)
                {
                    if (Global_u32Count == 0UL)
                    {
                        Global_u32T0 = SYSTICK_u32GetTick();
                    }
                    Global_u32Count++;
                }
            }
            else if (UART_u8GetTxFree(UART_CH0) == TM_UART0_TX_SIZE)
            {
                Global_u32T1 = Global_u32Now - Global_u32T0;
                TM_voidGoto(ST_02_CHECK);
            }
            else
            {
            }
            break;

        case ST_02_CHECK:
            Global_u8Ok = (u8)((Global_u32T1 >= TM_ST_MIN_MS) && (Global_u32T1 <= TM_ST_MAX_MS));
            TM_voidCheckStart(Global_u8Ok, "SYSTICK: 1000 ticks per second (UART-timed ");
            TM_voidLineDec(Global_u32T1);
            TM_voidLineText(" ms, expect 32..37)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_02_TODO);
            }
            break;

        case ST_02_TODO:
            if (TM_u8Print("[TODO] stopwatch from tick=0 to tick=10 -> expect 10 s +/- 0.1 s (not counted)") != 0U)
            {
                Global_u32Count = 0UL;
                Global_u32T0    = Global_u32Now;
                TM_voidGoto(ST_02_TICKS);
            }
            break;

        case ST_02_TICKS:
            if ((Global_u32Now - Global_u32T0) >= (Global_u32Count * 1000UL))
            {
                TM_voidLineClear();
                TM_voidLineText("tick=");
                TM_voidLineDec(Global_u32Count);
                if (TM_u8LineSend() != 0U)
                {
                    Global_u32Count++;
                    if (Global_u32Count > 10UL)
                    {
                        TM_voidGoto(ST_03_HEAD);
                    }
                }
            }
            break;

        /*------------------------------------------ T-MCAL-03 GPIO output */
        case ST_03_HEAD:
            if (TM_u8Print("T-MCAL-03: LED red, blue, green, 0.5 s each") != 0U)
            {
                Global_u8LedOwned = 1U;
                Global_u8Ok       = 1U;
                Global_u32Count   = 0UL;
                TM_voidGoto(ST_03_COLOUR);
                Global_u32StateMs = Global_u32Now - TM_COLOUR_MS;   /* first colour now */
            }
            break;

        case ST_03_COLOUR:
            if (TM_u32Elapsed() >= TM_COLOUR_MS)
            {
                Global_u32StateMs = Global_u32Now;
                if (Global_u32Count < 3UL)
                {
                    Local_u8Pin = (Global_u32Count == 0UL) ? TM_LED_RED
                                : (Global_u32Count == 1UL) ? TM_LED_BLUE : TM_LED_GREEN;
                    TM_voidLedOnly(Local_u8Pin);
                    /* [DS] GPIODATA: an output reads back its written level. */
                    if (GPIO_u8GetPinValue(TM_LED_PORT, Local_u8Pin) != GPIO_HIGH)
                    {
                        Global_u8Ok = 0U;
                    }
                    Global_u32Count++;
                }
                else
                {
                    TM_voidLedOnly(0xFFU);                  /* all off */
                    Global_u8LedOwned = 0U;
                    TM_voidGoto(ST_03_CHECK);
                }
            }
            break;

        case ST_03_CHECK:
            TM_voidCheckStart(Global_u8Ok, "GPIO: output PF1/PF2/PF3 (red, blue, green lit, read back)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_04_TODO);
            }
            break;

        /*-------------------------------------------- T-MCAL-04 PA2 -> PA4 */
        case ST_04_TODO:
            if (TM_u8Print("[TODO] jumper PA2 -> PA4 -> expect [PASS] GPIO: PA2 -> PA4 low/high") != 0U)
            {
                /* PA2 low (written while still an input), then output.
                   PA4 has its pull-up: it reads 0 only through the jumper. */
                GPIO_voidSetPinValue(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_LOW);
                GPIO_voidSetPinDirection(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_OUTPUT);
                Global_u32T0 = Global_u32Now;
                TM_voidGate(ST_04_WAIT);
            }
            break;

        case ST_04_WAIT:
            if (GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN) != GPIO_LOW)
            {
                Global_u32StateMs = Global_u32Now;          /* not (yet) stable */
            }
            if (TM_u32Elapsed() >= TM_STABLE_MS)
            {
                TM_voidGoto(ST_04_LOW);
            }
            else if ((Global_u32Now - Global_u32T0) >= TM_TIMEOUT_MS)
            {
                TM_voidCheckStart(0U, "GPIO: jumper PA2 -> PA4 not detected in 60 s");
                if (TM_u8CheckSend() != 0U)
                {
                    TM_voidGoto(ST_05_TODO);
                }
            }
            else
            {
            }
            break;

        case ST_04_LOW:
            Global_u8Ok = (u8)(GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN) == GPIO_LOW);
            TM_voidCheckStart(Global_u8Ok, "GPIO: PA2 -> PA4 low");
            if (TM_u8CheckSend() != 0U)
            {
                /* PA4 pull-up off: the high level must come from PA2. */
                GPIO_voidSetPinPullUp(TM_JMP_PORT, TM_JMP_IN_PIN, GPIO_DISABLE);
                GPIO_voidSetPinValue(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_HIGH);
                TM_voidGoto(ST_04_HIGH);
            }
            break;

        case ST_04_HIGH:
            Global_u8Ok = (u8)(GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN) == GPIO_HIGH);
            TM_voidCheckStart(Global_u8Ok, "GPIO: PA2 -> PA4 high");
            if (TM_u8CheckSend() != 0U)
            {
                /* SYS-02 check, part 1: PA2 back to input, PA4 pull-up on
                   (the wire is pulled high), then write PA2 low while it is
                   still an input. */
                GPIO_voidSetPinPullUp(TM_JMP_PORT, TM_JMP_IN_PIN, GPIO_ENABLE);
                GPIO_voidSetPinDirection(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_INPUT);
                GPIO_voidSetPinValue(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_LOW);
                TM_voidGoto(ST_04_INPUT);
            }
            break;

        case ST_04_INPUT:
            if (TM_u32Elapsed() >= 2UL)                     /* pull-up settled */
            {
                Global_u8Ok = (u8)(GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN) == GPIO_HIGH);
                TM_voidCheckStart(Global_u8Ok, "GPIO: low written while PA2 is an input is not driven");
                if (TM_u8CheckSend() != 0U)
                {
                    TM_voidGoto(ST_04_OUTPUT);
                }
            }
            break;

        case ST_04_OUTPUT:
            /* SYS-02 check, part 2: the direction change alone must drive
               the value written before. PA4 is read at once (a few cycles
               after the DIR write, for information: the input path may not
               show the new level yet) and again 2 ms later (the verdict). */
            GPIO_voidSetPinDirection(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_OUTPUT);
            Global_u8Flag = GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN);
            TM_voidGoto(ST_04_SETTLE);
            break;

        case ST_04_SETTLE:
            if (TM_u32Elapsed() >= 2UL)
            {
                Global_u8Ok = (u8)(GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN) == GPIO_LOW);
                TM_voidGoto(ST_04_REPORT);
            }
            break;

        case ST_04_REPORT:
            TM_voidCheckStart(Global_u8Ok, "GPIO: value written before output is driven (SYS-02; PA4 at once ");
            TM_voidLineText((Global_u8Flag == GPIO_LOW) ? "low" : "high");
            TM_voidLineText((Global_u8Ok != 0U) ? ", after 2 ms low)" : ", after 2 ms high)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_05_TODO);
            }
            break;

        /*----------------------------------------------- T-MCAL-05 pull-up */
        case ST_05_TODO:
            if (TM_u8Print("[TODO] remove the PA2 -> PA4 jumper -> expect [PASS] GPIO: PA4 open reads 1") != 0U)
            {
                GPIO_voidSetPinPullUp(TM_JMP_PORT, TM_JMP_IN_PIN, GPIO_ENABLE);
                GPIO_voidSetPinValue(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_LOW);
                GPIO_voidSetPinDirection(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_OUTPUT);
                Global_u32T0 = Global_u32Now;
                TM_voidGate(ST_05_WAIT);
            }
            break;

        case ST_05_WAIT:
            if (GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN) != GPIO_HIGH)
            {
                Global_u32StateMs = Global_u32Now;
            }
            if (TM_u32Elapsed() >= TM_STABLE_MS)
            {
                TM_voidGoto(ST_05_OPEN);
            }
            else if ((Global_u32Now - Global_u32T0) >= TM_TIMEOUT_MS)
            {
                TM_voidCheckStart(0U, "GPIO: pull-up, PA4 still low after 60 s (jumper not removed?)");
                if (TM_u8CheckSend() != 0U)
                {
                    GPIO_voidSetPinDirection(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_INPUT);
                    TM_voidGoto(ST_05_GND_TODO);
                }
            }
            else
            {
            }
            break;

        case ST_05_OPEN:
            TM_voidCheckStart(1U, "GPIO: pull-up, PA4 open reads 1");
            if (TM_u8CheckSend() != 0U)
            {
                /* PA2 back to input so it cannot drive anything. */
                GPIO_voidSetPinDirection(TM_JMP_PORT, TM_JMP_OUT_PIN, GPIO_INPUT);
                TM_voidGoto(ST_05_GND_TODO);
            }
            break;

        case ST_05_GND_TODO:
            if (TM_u8Print("[TODO] touch PA4 to GND -> expect [PASS] GPIO: pull-up, PA4 to GND reads 0") != 0U)
            {
                Global_u32T0 = Global_u32Now;
                TM_voidGate(ST_05_GND_WAIT);
            }
            break;

        case ST_05_GND_WAIT:
            if (GPIO_u8GetPinValue(TM_JMP_PORT, TM_JMP_IN_PIN) != GPIO_LOW)
            {
                Global_u32StateMs = Global_u32Now;
            }
            if (TM_u32Elapsed() >= TM_STABLE_MS)
            {
                TM_voidGoto(ST_05_GND);
            }
            else if ((Global_u32Now - Global_u32T0) >= TM_TIMEOUT_MS)
            {
                TM_voidCheckStart(0U, "GPIO: pull-up, PA4 never read 0 in 60 s");
                if (TM_u8CheckSend() != 0U)
                {
                    TM_voidGoto(ST_06_TODO);
                }
            }
            else
            {
            }
            break;

        case ST_05_GND:
            TM_voidCheckStart(1U, "GPIO: pull-up, PA4 to GND reads 0");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_06_TODO);
            }
            break;

        /*-------------------------------------------- T-MCAL-06 UART0 echo */
        case ST_06_TODO:
            if (TM_u8Print("[TODO] type ok and Enter here -> expect the echo and [PASS] UART0: echo") != 0U)
            {
                Global_u8EchoLen = 0U;
                Global_u8Ok      = 0U;
                TM_voidGate(ST_06_RUN);
            }
            break;

        case ST_06_RUN:
            while ((Global_u8Ok == 0U) && (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK))
            {
                if ((Local_u8Byte == (u8)'\r') || (Local_u8Byte == (u8)'\n'))
                {
                    (void)UART_u8SendString(UART_CH0, "\r\n");
                    if ((Global_u8EchoLen == 2U) && (Global_acEcho[0] == 'o') && (Global_acEcho[1] == 'k'))
                    {
                        Global_u8Ok = 1U;
                    }
                    Global_u8EchoLen = 0U;
                }
                else
                {
                    Local_acEcho[0] = (char)Local_u8Byte;   /* 1-character echo */
                    Local_acEcho[1] = '\0';
                    (void)UART_u8SendString(UART_CH0, Local_acEcho);
                    if (Global_u8EchoLen < TM_ECHO_MAX)
                    {
                        Global_acEcho[Global_u8EchoLen] = (char)Local_u8Byte;
                        Global_u8EchoLen++;
                    }
                }
            }
            if ((Global_u8Ok != 0U) || (TM_u32Elapsed() >= TM_TIMEOUT_MS))
            {
                TM_voidGoto(ST_06_CHECK);
            }
            break;

        case ST_06_CHECK:
            TM_voidCheckStart(Global_u8Ok, (Global_u8Ok != 0U)
                              ? "UART0: echo (ok received)"
                              : "UART0: echo, no ok line in 60 s");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_07_TODO);
            }
            break;

        /*------------------------------------------ T-MCAL-07 UART1 loop */
        case ST_07_TODO:
            if (TM_u8Print("[TODO] jumper PB1 -> PB0, keep it to the end -> expect [PASS] UART1: loopback") != 0U)
            {
                TM_voidDrainUart1();
                Global_u32T0 = Global_u32Now;
                Global_u32T1 = Global_u32Now - TM_PROBE_PERIOD_MS;
                TM_voidGate(ST_07_PROBE);
            }
            break;

        case ST_07_PROBE:
            /* A probe byte every 200 ms; the jumper is in when it returns. */
            if (UART_u8ReceiveByte(UART_CH1, &Local_u8Byte) == UART_OK)
            {
                if (Local_u8Byte == (u8)'U')
                {
                    Global_u8Uart1Ok = 1U;
                    TM_voidGoto(ST_07_QUIET);
                }
            }
            else if ((Global_u32Now - Global_u32T0) >= TM_TIMEOUT_MS)
            {
                TM_voidCheckStart(0U, "UART1: loopback jumper not detected in 60 s");
                if (TM_u8CheckSend() != 0U)
                {
                    TM_voidGoto(ST_08_TODO);
                }
            }
            else if ((Global_u32Now - Global_u32T1) >= TM_PROBE_PERIOD_MS)
            {
                Global_u32T1 = Global_u32Now;
                (void)UART_u8SendString(UART_CH1, "U");
            }
            else
            {
            }
            break;

        case ST_07_QUIET:
            /* Let the last probes come back, then start clean. */
            TM_voidDrainUart1();
            if (TM_u32Elapsed() >= 20UL)
            {
                Local_u32Before = SYSTICK_u32GetTick();
                Local_u8Status  = UART_u8SendString(UART_CH1, Global_acPattern);
                Global_u32Aux   = SYSTICK_u32GetTick() - Local_u32Before;   /* call time */
                Global_u8Flag   = Local_u8Status;
                Global_u32T0    = Global_u32Now;
                Global_u32Count = 0UL;          /* bytes received          */
                Global_u16Value = 0U;           /* mismatches              */
                Global_u16Min   = 0U;           /* loop passes (saturated) */
                TM_voidGoto(ST_07_RUN);
            }
            break;

        case ST_07_RUN:
            if (Global_u16Min < 0xFFFFU)
            {
                Global_u16Min++;
            }
            while (UART_u8ReceiveByte(UART_CH1, &Local_u8Byte) == UART_OK)
            {
                if ((Global_u32Count < TM_LOOP_BYTES) && (Local_u8Byte != (u8)Global_acPattern[Global_u32Count]))
                {
                    Global_u16Value++;
                }
                Global_u32Count++;
            }
            if (Global_u32Count >= TM_LOOP_BYTES)
            {
                Global_u32T1 = Global_u32Now - Global_u32T0;
                TM_voidGoto(ST_07_CHECK1);
            }
            else if ((Global_u32Now - Global_u32T0) >= TM_LOOP_TIMEOUT_MS)
            {
                Global_u32T1 = Global_u32Now - Global_u32T0;
                TM_voidGoto(ST_07_CHECK1);
            }
            else
            {
            }
            break;

        case ST_07_CHECK1:
            Global_u8Ok = (u8)((Global_u8Flag == UART_OK) && (Global_u32Count == TM_LOOP_BYTES) && (Global_u16Value == 0U));
            TM_voidCheckStart(Global_u8Ok, "UART1: loopback 100 bytes (got ");
            TM_voidLineDec(Global_u32Count);
            TM_voidLineText(", ");
            TM_voidLineDec(Global_u16Value);
            TM_voidLineText(" wrong, ");
            TM_voidLineDec(Global_u32T1);
            TM_voidLineText(" ms)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_07_CHECK2);
            }
            break;

        case ST_07_CHECK2:
            Global_u8Ok = (u8)((Global_u32Aux <= 1UL) && (Global_u16Min >= 100U));
            TM_voidCheckStart(Global_u8Ok, "UART1: send did not wait (call ");
            TM_voidLineDec(Global_u32Aux);
            TM_voidLineText(" ms, loop ran ");
            TM_voidLineDec(Global_u16Min);
            TM_voidLineText(" times during the transfer)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_08_TODO);
            }
            break;

        /*------------------------------------------------ T-MCAL-08 ADC */
        case ST_08_TODO:
            if (TM_u8Print("[TODO] jumper PE3 -> GND -> expect [PASS] ADC: 0 V") != 0U)
            {
                Global_u32T0    = Global_u32Now;
                Global_u32Count = 0UL;          /* stable readings */
                Global_u8Flag   = 0U;           /* any result yet  */
                ADC_voidStartConversion();
                TM_voidGate(ST_08_LOW);
            }
            break;

        case ST_08_LOW:
        case ST_08_HIGH:
            if (TM_u32Elapsed() >= TM_ADC_PERIOD_MS)
            {
                Global_u32StateMs = Global_u32Now;
                if (ADC_u8GetResult(&Local_u16Adc) == ADC_OK)
                {
                    Global_u8Flag   = 1U;
                    Global_u16Value = Local_u16Adc;
                    Global_u8Ok = (Global_u8State == ST_08_LOW)
                                ? (u8)(Local_u16Adc <= TM_ADC_LOW_MAX)
                                : (u8)(Local_u16Adc >= TM_ADC_HIGH_MIN);
                    Global_u32Count = (Global_u8Ok != 0U) ? (Global_u32Count + 1UL) : 0UL;
                }
                ADC_voidStartConversion();
            }
            if (Global_u32Count >= TM_ADC_STABLE_COUNT)
            {
                Global_u8Ok = 1U;
                TM_voidGoto((Global_u8State == ST_08_LOW) ? ST_08_LOW_CHECK : ST_08_HIGH_CHECK);
            }
            else if ((Global_u32Now - Global_u32T0) >= TM_TIMEOUT_MS)
            {
                Global_u8Ok = 0U;
                TM_voidGoto((Global_u8State == ST_08_LOW) ? ST_08_LOW_CHECK : ST_08_HIGH_CHECK);
            }
            else
            {
            }
            break;

        case ST_08_LOW_CHECK:
        case ST_08_HIGH_CHECK:
            if (Global_u8Flag == 0U)
            {
                TM_voidCheckStart(0U, "ADC: no conversion result in 60 s (ADC not sampling, errata ADC#08?)");
            }
            else
            {
                TM_voidCheckStart(Global_u8Ok, (Global_u8State == ST_08_LOW_CHECK)
                                  ? "ADC: 0 V (" : "ADC: 3.3 V (");
                TM_voidLineDec(Global_u16Value);
                TM_voidLineText((Global_u8State == ST_08_LOW_CHECK)
                                ? " counts, expect <= 10)" : " counts, expect >= 4085)");
            }
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto((Global_u8State == ST_08_LOW_CHECK) ? ST_08_HIGH_TODO : ST_09_HEAD);
            }
            break;

        case ST_08_HIGH_TODO:
            if (TM_u8Print("[TODO] move PE3 jumper from GND to 3.3V (not VBUS) -> expect [PASS] ADC: 3.3 V") != 0U)
            {
                Global_u32T0    = Global_u32Now;
                Global_u32Count = 0UL;
                Global_u8Flag   = 0U;
                ADC_voidStartConversion();
                TM_voidGate(ST_08_HIGH);
            }
            break;

        /*------------------------------------- T-MCAL-09 1000 conversions */
        case ST_09_HEAD:
            if (TM_u8Print("T-MCAL-09: 1000 conversions in a row, PE3 on 3.3 V") != 0U)
            {
                (void)ADC_u8GetResult(&Local_u16Adc);       /* collect any old one */
                Global_u32Count = 0UL;
                Global_u16Value = 0U;                       /* bad results  */
                Global_u16Min   = 0xFFFFU;
                Global_u16Max   = 0U;
                Global_u8Flag   = 0U;                       /* stuck        */
                ADC_voidStartConversion();
                Global_u32T0    = Global_u32Now;
                TM_voidGoto(ST_09_RUN);
            }
            break;

        case ST_09_RUN:
            Local_u8Status = ADC_u8GetResult(&Local_u16Adc);
            if (Local_u8Status == ADC_OK)
            {
                if (Local_u16Adc < TM_ADC_RUN_MIN)
                {
                    Global_u16Value++;
                }
                Global_u16Min = (Local_u16Adc < Global_u16Min) ? Local_u16Adc : Global_u16Min;
                Global_u16Max = (Local_u16Adc > Global_u16Max) ? Local_u16Adc : Global_u16Max;
                Global_u32Count++;
                if (Global_u32Count >= TM_ADC_RUN_COUNT)
                {
                    TM_voidGoto(ST_09_CHECK);
                }
                else
                {
                    ADC_voidStartConversion();
                    Global_u32T0 = Global_u32Now;
                }
            }
            else if ((Global_u32Now - Global_u32T0) > TM_ADC_STUCK_MS)
            {
                Global_u8Flag = 1U;                         /* conversion stuck */
                TM_voidGoto(ST_09_CHECK);
            }
            else
            {
            }
            break;

        case ST_09_CHECK:
            Global_u8Ok = (u8)((Global_u8Flag == 0U) && (Global_u16Value == 0U));
            TM_voidCheckStart(Global_u8Ok, (Global_u8Flag != 0U) ? "ADC: conversion stuck after " : "ADC: ");
            TM_voidLineDec(Global_u32Count);
            TM_voidLineText(" conversions (min ");
            TM_voidLineDec(Global_u16Min);
            TM_voidLineText(", max ");
            TM_voidLineDec(Global_u16Max);
            TM_voidLineText(", ");
            TM_voidLineDec(Global_u16Value);
            TM_voidLineText(" below 4000)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_10_HEAD);
            }
            break;

        /*------------------------------------------------ T-MCAL-10 NVIC */
        case ST_10_HEAD:
            if (TM_u8Print("T-MCAL-10: NVIC, interrupts off ~20 ms, UART1 loopback held") != 0U)
            {
                Global_u32Count = 0UL;
                TM_voidGoto(ST_10_CAL);
            }
            break;

        case ST_10_CAL:
            /* Count loop passes for 20 ms (interrupts on) = time base for
               the hold while the tick is stopped. Wait for the ring to be
               empty, so no UART0 output is pending during the hold. */
            if (UART_u8GetTxFree(UART_CH0) != TM_UART0_TX_SIZE)
            {
                Global_u32StateMs = Global_u32Now;
                Global_u32Count   = 0UL;
            }
            else if (TM_u32Elapsed() < TM_NVIC_CAL_MS)
            {
                Global_u32Count++;
            }
            else
            {
                Global_u32LoopsPerMs = (Global_u32Count / TM_NVIC_CAL_MS) + 1UL;
                TM_voidDrainUart1();
                Global_u8Flag   = 0U;           /* byte seen while off */
                Global_u32Count = 0UL;          /* bytes after enable  */
                Global_u32T0    = SYSTICK_u32GetTick();
                NVIC_voidDisableGlobal();
                (void)UART_u8SendString(UART_CH1, "NVIC");
                Global_u32Aux   = Global_u32LoopsPerMs * TM_NVIC_HOLD_MS;
                TM_voidGoto(ST_10_HOLD);
            }
            break;

        case ST_10_HOLD:
            /* Interrupts are off: the tick does not move here. */
            if (UART_u8ReceiveByte(UART_CH1, &Local_u8Byte) == UART_OK)
            {
                Global_u8Flag = 1U;
            }
            if (Global_u32Aux > 0UL)
            {
                Global_u32Aux--;
            }
            else
            {
                Global_u32T1 = SYSTICK_u32GetTick() - Global_u32T0;    /* expect 0 */
                NVIC_voidEnableGlobal();
                Global_u32T0 = SYSTICK_u32GetTick();
                TM_voidGoto(ST_10_ON);
            }
            break;

        case ST_10_ON:
            while (UART_u8ReceiveByte(UART_CH1, &Local_u8Byte) == UART_OK)
            {
                Global_u32Count++;
            }
            if ((Global_u32Count >= 4UL) || ((Global_u32Now - Global_u32T0) >= TM_NVIC_WAIT_MS))
            {
                Global_u32Aux = Global_u32Now - Global_u32T0;
                TM_voidGoto(ST_10_CHECK1);
            }
            break;

        case ST_10_CHECK1:
            TM_voidCheckStart((u8)(Global_u32T1 == 0UL), "NVIC: global disable masks SysTick (tick moved ");
            TM_voidLineDec(Global_u32T1);
            TM_voidLineText(" ms in the hold)");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_10_CHECK2);
            }
            break;

        case ST_10_CHECK2:
            Global_u8Ok = (u8)((Global_u8Uart1Ok != 0U) && (Global_u8Flag == 0U) && (Global_u32Count == 4UL));
            TM_voidCheckStart(Global_u8Ok, "NVIC: UART1 IRQ held while off, ");
            TM_voidLineDec(Global_u32Count);
            TM_voidLineText(" of 4 bytes ");
            TM_voidLineDec(Global_u32Aux);
            TM_voidLineText((Global_u8Flag == 0U) ? " ms after enable" : " ms after enable, 1 seen while off");
            if (TM_u8CheckSend() != 0U)
            {
                TM_voidGoto(ST_11);
            }
            break;

        /*----------------------------------------- T-MCAL-11 and summary */
        case ST_11:
            if (TM_u8Print("T-MCAL-11: build test_mcal and app -> 0 errors, 0 warnings (PC step)") != 0U)
            {
                TM_voidGoto(ST_SUMMARY);
            }
            break;

        case ST_SUMMARY:
            TM_voidLineClear();
            TM_voidLineText("SUMMARY: ");
            TM_voidLineDec(Global_u16Passed);
            TM_voidLineText(" passed, ");
            TM_voidLineDec(Global_u16Failed);
            TM_voidLineText(" failed");
            if (TM_u8LineSend() != 0U)
            {
                TM_voidGoto(ST_DONE);
            }
            break;

        /*------------------------------------------ manual-step gate */
        case ST_GATE_PROMPT:
            if (TM_u8Print("       ... press Enter here when ready (then 60 s for this step)") != 0U)
            {
                /* Forget keys typed before the prompt. */
                while (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK)
                {
                }
                TM_voidGoto(ST_GATE_WAIT);
            }
            break;

        case ST_GATE_WAIT:
            /* No time limit: wait for Enter (CR or LF). */
            while ((Global_u8State == ST_GATE_WAIT) && (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK))
            {
                if ((Local_u8Byte == (u8)'\r') || (Local_u8Byte == (u8)'\n'))
                {
                    /* The step's timeout starts now. */
                    Global_u32T0 = Global_u32Now;
                    TM_voidGoto(Global_u8GateNext);
                }
            }
            break;

        case ST_DONE:
            break;

        default:
            TM_voidGoto(ST_DONE);
            break;
    }
}

/*---------------------------------------------------------------------------
 * Helpers
 *-------------------------------------------------------------------------*/
static void TM_voidGoto(u8 Copy_u8State)
{
    Global_u8State    = Copy_u8State;
    Global_u32StateMs = Global_u32Now;
}

/* Print "press Enter", wait for it, then go to Copy_u8Next. */
static void TM_voidGate(u8 Copy_u8Next)
{
    Global_u8GateNext = Copy_u8Next;
    TM_voidGoto(ST_GATE_PROMPT);
}

static u32 TM_u32Elapsed(void)
{
    return Global_u32Now - Global_u32StateMs;
}

static void TM_voidLineClear(void)
{
    Global_u8LineLen = 0U;
    Global_acLine[0] = '\0';
}

static void TM_voidLineText(const char *Copy_pcText)
{
    while ((*Copy_pcText != '\0') && (Global_u8LineLen < TM_LINE_MAX))
    {
        Global_acLine[Global_u8LineLen] = *Copy_pcText;
        Global_u8LineLen++;
        Copy_pcText++;
    }
    Global_acLine[Global_u8LineLen] = '\0';
}

static void TM_voidLineChar(char Copy_cChar)
{
    if (Global_u8LineLen < TM_LINE_MAX)
    {
        Global_acLine[Global_u8LineLen] = Copy_cChar;
        Global_u8LineLen++;
        Global_acLine[Global_u8LineLen] = '\0';
    }
}

/* Unsigned decimal, no leading zeros (no printf in this project). */
static void TM_voidLineDec(u32 Copy_u32Value)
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
        TM_voidLineChar(Local_acDigits[Local_u8Count]);
    }
}

/* Add CR LF and queue the line; 1 if queued, 0 if the TX ring is busy. */
static u8 TM_u8LineSend(void)
{
    Global_acLine[Global_u8LineLen]      = '\r';
    Global_acLine[Global_u8LineLen + 1U] = '\n';
    Global_acLine[Global_u8LineLen + 2U] = '\0';
    return (u8)(UART_u8SendString(UART_CH0, Global_acLine) == UART_OK);
}

static u8 TM_u8Print(const char *Copy_pcText)
{
    TM_voidLineClear();
    TM_voidLineText(Copy_pcText);
    return TM_u8LineSend();
}

static void TM_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText)
{
    Global_u8CheckPass = Copy_u8Pass;
    TM_voidLineClear();
    TM_voidLineText((Copy_u8Pass != 0U) ? "[PASS] " : "[FAIL] ");
    TM_voidLineText(Copy_pcText);
}

/* Queue the check line; count it only once it is queued. */
static u8 TM_u8CheckSend(void)
{
    u8 Local_u8Sent = TM_u8LineSend();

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

/* Light one colour (0xFF = all off). */
static void TM_voidLedOnly(u8 Copy_u8Pin)
{
    GPIO_voidSetPinValue(TM_LED_PORT, TM_LED_RED,   (Copy_u8Pin == TM_LED_RED)   ? GPIO_HIGH : GPIO_LOW);
    GPIO_voidSetPinValue(TM_LED_PORT, TM_LED_BLUE,  (Copy_u8Pin == TM_LED_BLUE)  ? GPIO_HIGH : GPIO_LOW);
    GPIO_voidSetPinValue(TM_LED_PORT, TM_LED_GREEN, (Copy_u8Pin == TM_LED_GREEN) ? GPIO_HIGH : GPIO_LOW);
}

/* Blue blink while running, then solid green or fast red. */
static void TM_voidLedTask(void)
{
    u32 Local_u32Phase;

    if (Global_u8LedOwned == 0U)
    {
        if (Global_u8State != ST_DONE)
        {
            Local_u32Phase = (Global_u32Now / TM_BLINK_RUN_MS) % 2UL;
            TM_voidLedOnly((Local_u32Phase == 0UL) ? TM_LED_BLUE : 0xFFU);
        }
        else if (Global_u16Failed == 0U)
        {
            TM_voidLedOnly(TM_LED_GREEN);
        }
        else
        {
            Local_u32Phase = (Global_u32Now / TM_BLINK_FAIL_MS) % 2UL;
            TM_voidLedOnly((Local_u32Phase == 0UL) ? TM_LED_RED : 0xFFU);
        }
    }
}

static void TM_voidDrainUart1(void)
{
    u8 Local_u8Byte;

    while (UART_u8ReceiveByte(UART_CH1, &Local_u8Byte) == UART_OK)
    {
    }
}

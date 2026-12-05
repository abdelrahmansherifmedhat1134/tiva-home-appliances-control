/******************************************************************************
 * File   : test_hal.c
 * Layer  : Test program (HAL layer, docs/test_plan.md section 4)
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bench test of every HAL module (LED, RELAY, DOORSW, LM35, BT),
 *          steps T-HAL-01 ... T-HAL-11, ordered by bring-up stage so that
 *          it can be run as the parts arrive:
 *            Stage 1 (board only) : T-HAL-07 LED
 *            Stage 2 (+5 V supply, HC-05, door switch, LM35):
 *                                   T-HAL-10 HC-05 TXD level (BEFORE PB0
 *                                   is wired), T-HAL-08/09 BT, T-HAL-03/04
 *                                   door, T-HAL-05/06 LM35
 *            Stage 3 (+relay module, low-voltage load):
 *                                   T-HAL-01 safe start, T-HAL-02 relays
 *            T-HAL-11 (build, PC step) is printed, not counted.
 *          A start menu runs all stages (Enter) or one stage (1, 2 or 3);
 *          the summary counts only the steps run. One stage at a time is
 *          the normal use: T-HAL-01 asks for board resets, which restart
 *          the program, so Stage 3 is run on its own (menu 3). The layer
 *          is done when every stage had a run with 0 failed and 0 skipped.
 *          HAL is used for the parts under test; UART0
 *          (PC terminal) and SYSTICK come from MCAL for reporting and
 *          timing. The test is a state machine run from the super-loop and
 *          timed by the SysTick tick; nothing in it waits on hardware.
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port (POWER SELECT = DEBUG).
 *          Stage 2: external 5 V supply (>= 1 A), breadboard, jumper wires,
 *          HC-05, magnetic door switch + magnet, LM35, multimeter, room
 *          thermometer, a phone with a Bluetooth serial terminal app.
 *          Stage 3: 2-channel 5 V relay module, 2 x (LED + 330R) as loads.
 *          NO MAINS: the relay contacts switch only the LED + 330R loads
 *          from the 5 V supply (docs/hardware_safety.md sections 1 and 3).
 *
 * Wiring : (docs/pin_map.md section 5; header positions from [UG] SPMU296)
 *          5 V supply -  -> LaunchPad GND J2.1 (common ground); never to
 *                           the LaunchPad 5 V pin J3.1.
 *          Stage 2:
 *            HC-05 VCC/GND -> 5 V supply + / -.
 *            HC-05 TXD -> PB0 J1.3, ONLY after T-HAL-10 passed (<= 3.6 V).
 *            HC-05 RXD -> PB1 J1.4.
 *            Door switch: one wire -> PA4 J2.8, other wire -> GND J2.1.
 *            LM35 (flat face toward you: +Vs, OUT, GND): +Vs -> 5 V supply
 *            +, OUT -> PE3 J3.9, GND -> common GND.
 *          Stage 3:
 *            Relay module DC+/DC- -> 5 V supply + / -; IN1 (lamp) -> PA2
 *            J2.10; IN2 (plug) -> PA3 J2.9.
 *            Each relay: COM -> 5 V supply +, NO -> LED anode, LED cathode
 *            -> 330R -> GND.
 * Terminal: LaunchPad virtual COM port (COM9 here), 115200 8N1 (PuTTY).
 *
 * Expect : One line per check, "[PASS] <module>: <what>" or
 *          "[FAIL] <module>: <what>". A manual step prints "[TODO]
 *          <instruction> -> expect <result>" and waits, with no time
 *          limit, for Enter; from then the step has 60 s (timeout =
 *          [FAIL]). Typing s + Enter at any prompt skips the step and
 *          prints "[SKIP]". Questions are answered with y or n + Enter;
 *          T-HAL-10 and T-HAL-05 also accept a measured value.
 *          Last line: "SUMMARY: <p> passed, <f> failed, <s> steps skipped".
 *          The layer is done only with 0 failed and 0 skipped.
 *          LED: blue blinking while running (T-HAL-07 overrides it), solid
 *          green when every check passed and nothing was skipped,
 *          fast-blinking red when at least one check failed, slow-blinking
 *          green when nothing failed but steps were skipped.
 *
 * Output pacing (so the test's own output can never fill the UART0 TX ring
 * and look like a driver failure): every line is built whole in one buffer
 * and queued with UART_u8SendString, which queues all of it or nothing. A
 * state that prints does not move on until its line is queued; on
 * UART_BUSY it tries again in the next loop pass while the TX interrupt
 * drains the ring. A check is counted only when its line was queued. Lines
 * are at most TH_LINE_MAX + 2 bytes, below the 128-byte TX ring. Only the
 * echo of typed characters is sent without a retry (cosmetic).
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "CLK.h"
#include "NVIC.h"
#include "SYSTICK.h"
#include "UART.h"
#include "RELAY.h"
#include "LED.h"
#include "DOORSW.h"
#include "LM35.h"
#include "BT.h"

/*---------------------------------------------------------------------------
 * Test configuration
 *-------------------------------------------------------------------------*/
#define TH_TIMEOUT_MS           60000UL     /* manual step, after Enter       */
#define TH_DOOR_PERIOD_MS       10UL        /* DOORSW_voidUpdate period       */
#define TH_TEMP_PERIOD_MS       100UL       /* LM35 sample period             */
#define TH_TEMP_WINDOW          10U         /* samples averaged (1 s)         */
#define TH_PRINT_PERIOD_MS      1000UL      /* temperature print period       */
#define TH_TEMP_PRINTS          5U          /* T-HAL-05 prints before asking  */
#define TH_COLOUR_MS            1000UL      /* T-HAL-07 time per colour       */
#define TH_BLINK_RUN_MS         250UL
#define TH_BLINK_FAIL_MS        100UL
#define TH_BLINK_SKIP_MS        500UL
#define TH_BOUNCE_WINDOW_MS     5000UL      /* T-HAL-04 tapping window        */
#define TH_BOUNCE_MIN_GAP_MS    30UL        /* DOORSW_STABLE_COUNT x 10 ms    */
#define TH_TXD_MAX_MV           3600UL      /* PB0 limit VDD + 0.3 V ([DS] 10.1) */
#define TH_TEMP_TOL_X10         20          /* T-HAL-05: +/- 2.0 degC         */
#define TH_WARM_RISE_X10        20          /* T-HAL-06: rise >= 2.0 degC     */
#define TH_COOL_FALL_X10        10          /* T-HAL-06: fall >= 1.0 degC     */
#define TH_RELAY_ON_MS          2000UL      /* T-HAL-02 ON time               */
#define TH_RELAY_GAP_MS         1000UL      /* T-HAL-02 pause between relays  */

#define TH_LINE_MAX             110U
#define TH_INPUT_MAX            8U
#define TH_BT_LINE_MAX          16U

#define TH_COUNT(a)             ((u8)(sizeof(a) / sizeof((a)[0])))

/* Prompt kinds. */
#define TH_KIND_GATE            0U          /* Enter = go, s = skip           */
#define TH_KIND_YESNO           1U          /* y / n / s                      */
#define TH_KIND_NUMBER          2U          /* value / y / n / s              */
#define TH_KIND_MENU            3U          /* Enter, 1, 2 or 3               */
#define TH_KIND_NONE            4U          /* print the lines only           */

/* Answers. */
#define TH_ANS_GO               0U
#define TH_ANS_YES              1U
#define TH_ANS_NO               2U
#define TH_ANS_SKIP             3U
#define TH_ANS_NUMBER           4U
#define TH_ANS_IGNORE           5U          /* empty line where text needed  */
#define TH_ANS_INVALID          6U

/* Steps, in run order. */
#define STEP_07                 0U
#define STEP_10                 1U
#define STEP_08                 2U
#define STEP_09                 3U
#define STEP_03                 4U
#define STEP_04                 5U
#define STEP_05                 6U
#define STEP_06                 7U
#define STEP_01                 8U
#define STEP_02                 9U
#define TH_STEP_COUNT           10U
#define TH_STAGE2_FIRST         STEP_10
#define TH_STAGE3_FIRST         STEP_01
#define TH_STAGE3_END           TH_STEP_COUNT

/*---------------------------------------------------------------------------
 * States
 *-------------------------------------------------------------------------*/
#define ST_BANNER               0U
#define ST_MENU_DONE            1U
#define ST_07_TODO              2U
#define ST_07_RUN               3U
#define ST_07_CHECK             4U
#define ST_10_TODO              5U
#define ST_10_CHECK             6U
#define ST_08_TODO              7U
#define ST_08_SEND              8U
#define ST_08_CHECK             9U
#define ST_09_TODO              10U
#define ST_09_START             11U
#define ST_09_WAIT              12U
#define ST_09_PRINT             13U
#define ST_09_ECHO              14U
#define ST_09_CHECK1            15U
#define ST_09_CHECK2            16U
#define ST_03_TODO              17U
#define ST_03_START             18U
#define ST_03_RUN               19U
#define ST_03_CHECK1            20U
#define ST_03_CHECK2            21U
#define ST_04_TODO              22U
#define ST_04_START             23U
#define ST_04_RUN               24U
#define ST_04_CHECK             25U
#define ST_05_INIT              26U
#define ST_05_TODO              27U
#define ST_05_RUN               28U
#define ST_05_CHECK             29U
#define ST_06_TODO              30U
#define ST_06_START             31U
#define ST_06_RISE              32U
#define ST_06_RISE_CHECK        33U
#define ST_06_FALL_START        34U
#define ST_06_FALL              35U
#define ST_06_FALL_CHECK        36U
#define ST_01_TODO              37U
#define ST_01_CHECK             38U
#define ST_02_TODO              39U
#define ST_02_RUN               40U
#define ST_02_CHECK_LAMP        41U
#define ST_02_CHECK_PLUG        42U
#define ST_11                   43U
#define ST_SUMMARY              44U
#define ST_NOT_DONE             45U
#define ST_TODO_LINES           46U
#define ST_ASK_PROMPT           47U
#define ST_ASK_INPUT            48U
#define ST_ASK_RETRY            49U
#define ST_ASK_EOL              50U
#define ST_SKIP                 51U
#define ST_NEXT_STEP            52U
#define ST_DONE                 53U

/*---------------------------------------------------------------------------
 * Texts (flash)
 *-------------------------------------------------------------------------*/
static const char * const Global_apcStepName[TH_STEP_COUNT] =
{
    "T-HAL-07 LED colours",
    "T-HAL-10 HC-05 TXD level",
    "T-HAL-08 BT send",
    "T-HAL-09 BT receive",
    "T-HAL-03 door switch",
    "T-HAL-04 door bounce",
    "T-HAL-05 LM35 room temperature",
    "T-HAL-06 LM35 warm-up",
    "T-HAL-01 relay safe start",
    "T-HAL-02 relay switching"
};

static const char * const Global_apcPrompt[4] =
{
    "       ... press Enter when ready (then 60 s), or s + Enter to skip this step",
    "       ... type y or n (s = skip), then Enter",
    "       ... type the value (or y / n / s), then Enter",
    "       ... Enter = all stages; or type 1, 2 or 3 (that stage only), then Enter"
};

static const char * const Global_apcBanner[] =
{
    "",
    "=== test_hal: HAL bench test, T-HAL-01 .. T-HAL-11 ===",
    "NO MAINS. Relay contacts switch only an LED + 330R load from the 5 V supply.",
    "Stage 1: T-HAL-07 | Stage 2: T-HAL-10, 08, 09, 03, 04, 05, 06 | Stage 3: T-HAL-01, 02",
    "At any prompt, s + Enter skips the step. Done = 0 failed and 0 skipped.",
    "Stage 3 (T-HAL-01) asks for board resets, which restart this test: run it alone (3)."
};

static const char * const Global_apcTodo07[] =
{
    "--- Stage 1: board only ---",
    "[TODO] T-HAL-07: watch the RGB LED: red, green, blue, 1 s each -> expect each colour visible"
};
static const char * const Global_apcAsk07[] =
{
    "[?] Did you see red, then green, then blue?"
};

static const char * const Global_apcTodo10[] =
{
    "--- Stage 2: + 5 V supply (GND to J2.1), HC-05, door switch, LM35 ---",
    "[TODO] T-HAL-10: HC-05 VCC/GND on the 5 V supply, TXD NOT wired to PB0 yet.",
    "       Measure HC-05 TXD to GND (idle) with the multimeter -> expect <= 3.6 V.",
    "       Type the value in volts (e.g. 3.28), or y if <= 3.6 V, n if above."
};
static const char * const Global_apcWarn10[] =
{
    "       !!! Do NOT wire HC-05 TXD to PB0: fit the 1k (series) / 2k (to GND)",
    "       !!! divider (docs/pin_map.md section 4), re-measure, run Stage 2 again."
};

static const char * const Global_apcTodo08[] =
{
    "[TODO] T-HAL-08: wire HC-05 TXD -> PB0 (J1.3), RXD -> PB1 (J1.4). Pair the phone",
    "       with the HC-05 (PIN usually 1234), connect the Bluetooth terminal app.",
    "       -> expect the phone shows \"BT test ready\" after Enter"
};
static const char * const Global_apcAsk08[] =
{
    "[?] Does the Bluetooth terminal show \"BT test ready\"?"
};

static const char * const Global_apcTodo09[] =
{
    "[TODO] T-HAL-09: send hello (with newline) from the Bluetooth terminal",
    "       -> expect \"BT rx: hello\" here and \"echo:hello\" on the phone"
};
static const char * const Global_apcAsk09[] =
{
    "[?] Does the Bluetooth terminal show \"echo:hello\"?"
};

static const char * const Global_apcTodo03[] =
{
    "[TODO] T-HAL-03: door switch: one wire -> PA4 (J2.8), other -> GND (J2.1).",
    "       Move the magnet away, then near, then away again",
    "       -> expect OPEN, CLOSED, OPEN printed, one line per change"
};
static const char * const Global_apcAsk03[] =
{
    "[?] Did magnet NEAR print CLOSED and magnet AWAY print OPEN?"
};

static const char * const Global_apcTodo04[] =
{
    "[TODO] T-HAL-04: magnet away. After Enter, tap the PA4 wire on and off GND",
    "       fast for about 2 s, then leave it. The window is 5 s.",
    "       -> expect no two changes closer than 30 ms; the count is printed"
};

static const char * const Global_apcTodo05[] =
{
    "[TODO] T-HAL-05: LM35 (flat face toward you: +Vs, OUT, GND): +Vs -> 5 V,",
    "       OUT -> PE3 (J3.9), GND common. If it gets hot, unplug at once.",
    "       The average is printed each second, then type the room thermometer value",
    "       -> expect the LM35 within +/- 2.0 C of the thermometer"
};
static const char * const Global_apcAsk05[] =
{
    "[?] Room thermometer reading in C (e.g. 24.5)?"
};

static const char * const Global_apcTodo06[] =
{
    "[TODO] T-HAL-06: after Enter, hold the LM35 body between two fingers (not the",
    "       pins) until the test says let go",
    "       -> expect a rise >= 2.0 C, then a fall >= 1.0 C after release"
};
static const char * const Global_apcFall06[] =
{
    "[TODO] let go of the LM35 now -> expect a fall >= 1.0 C within 60 s"
};

static const char * const Global_apcTodo01[] =
{
    "--- Stage 3: + relay module, NO MAINS ---",
    "       Relay DC+/DC- -> 5 V supply; IN1 (lamp) -> PA2 (J2.10); IN2 (plug) -> PA3 (J2.9).",
    "       Each relay: COM -> 5 V, NO -> LED + 330R -> GND (the only load).",
    "[TODO] T-HAL-01: press RESET 5 times, then unplug/replug the USB cable 3 times;",
    "       watch the relay LEDs and loads, listen for clicks. The test restarts",
    "       each time: answer 3 at the start menu to come back here.",
    "       -> expect no click, no relay LED, no load LED at any time (SYS-02)",
    "[?] No click and no LED during all resets and power-ups?"
};

static const char * const Global_apcTodo02[] =
{
    "[TODO] T-HAL-02: watch and listen: lamp relay ON 2 s, then plug relay ON 2 s",
    "       -> expect a click, relay LED and load LED only while ON; clean release"
};
static const char * const Global_apcAsk02Lamp[] =
{
    "       (ON while OFF was printed = active-high module: RELAY_ACTIVE_LEVEL;",
    "        no clean release: docs/hardware_safety.md section 4)",
    "[?] Lamp relay (PA2): on for 2 s, then off cleanly?"
};
static const char * const Global_apcAsk02Plug[] =
{
    "[?] Plug relay (PA3): on for 2 s, then off cleanly?"
};

/*---------------------------------------------------------------------------
 * Test state (main loop only; no interrupt touches these)
 *-------------------------------------------------------------------------*/
static u8  Global_u8State      = ST_BANNER;
static u32 Global_u32Now       = 0UL;
static u32 Global_u32StateMs   = 0UL;      /* tick when the state was entered */
static u16 Global_u16Passed    = 0U;
static u16 Global_u16Failed    = 0U;
static u16 Global_u16Skipped   = 0U;

static char Global_acLine[TH_LINE_MAX + 3U];
static u8   Global_u8LineLen   = 0U;
static u8   Global_u8CheckPass = 0U;

/* Steps. */
static u8  Global_u8Step       = 0xFFU;    /* index; ++ gives STEP_07       */
static u8  Global_u8StartStep  = STEP_07;  /* first step of the run         */
static u8  Global_u8EndStep    = TH_STEP_COUNT; /* one past the last step   */
static const char *Global_pcStages = "1-3";
static u8  Global_u8BtAllowed  = 0U;       /* T-HAL-10 passed               */
static const char *Global_pcSkipWhy = "";

/* Line list and prompt. */
static const char * const *Global_ppcList = Global_apcBanner;
static u8  Global_u8ListCount  = 0U;
static u8  Global_u8ListIndex  = 0U;
static u8  Global_u8AskKind    = TH_KIND_NONE;
static u8  Global_u8AskNext    = ST_DONE;
static u8  Global_u8Answer     = TH_ANS_GO;
static u32 Global_u32Number    = 0UL;      /* milli-units, or the menu digit */
static char Global_acInput[TH_INPUT_MAX + 1U];
static u8  Global_u8InputLen   = 0U;
static u8  Global_u8PrevCr     = 0U;       /* last line end was a CR        */

/* Step data. */
static u32 Global_u32T0        = 0UL;      /* step time base (Enter)        */
static u32 Global_u32Aux       = 0UL;
static u8  Global_u8Count      = 0U;
static u8  Global_u8Ok         = 0U;
static u8  Global_u8LedOwned   = 0U;       /* 1 = T-HAL-07 drives the LED   */
static s16 Global_s16Base      = 0;
static s16 Global_s16Peak      = 0;
static char Global_acBtLine[TH_BT_LINE_MAX + 1U];
static u8  Global_u8BtLen      = 0U;

/* Door task (every 10 ms). */
static u32 Global_u32DoorLastMs   = 0UL;
static u8  Global_u8DoorState     = DOORSW_UNKNOWN;
static u8  Global_u8DoorEvent     = 0U;    /* 1 = a change not yet printed  */
static u8  Global_u8DoorHaveChange = 0U;
static u32 Global_u32DoorChangeMs = 0UL;
static u32 Global_u32DoorMinGap   = 0xFFFFFFFFUL;
static u16 Global_u16DoorChanges  = 0U;

/* LM35 task (every 100 ms), test-local average of TH_TEMP_WINDOW samples. */
static u32 Global_u32TempLastMs   = 0UL;
static s16 Global_as16TempWin[TH_TEMP_WINDOW];
static s32 Global_s32TempSum      = 0L;
static u8  Global_u8TempIndex     = 0U;
static u16 Global_u16TempMissed   = 0U;
static u8  Global_u8InitLm35Status = LM35_TIMEOUT;
static s16 Global_s16InitTemp     = 0;

/*---------------------------------------------------------------------------
 * Local functions
 *-------------------------------------------------------------------------*/
static void TH_voidGoto(u8 Copy_u8State);
static u32  TH_u32Elapsed(void);
static void TH_voidTodo(const char * const *Copy_ppcLines, u8 Copy_u8Count, u8 Copy_u8Kind, u8 Copy_u8Next);
static void TH_voidNextStep(void);
static u8   TH_u8Evaluate(void);
static u8   TH_u8ParseMilli(u32 *Copy_pu32Value);
static void TH_voidLineClear(void);
static void TH_voidLineChar(char Copy_cChar);
static void TH_voidLineText(const char *Copy_pcText);
static void TH_voidLineDec(u32 Copy_u32Value);
static void TH_voidLineTempX10(s16 Copy_s16Value);
static void TH_voidLineVolt(u32 Copy_u32Mv);
static u8   TH_u8LineSend(void);
static u8   TH_u8Print(const char *Copy_pcText);
static void TH_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText);
static u8   TH_u8CheckSend(void);
static const char *TH_pcDoorName(u8 Copy_u8State);
static s16  TH_s16TempAvg(void);
static void TH_voidDoorTask(void);
static void TH_voidTempTask(void);
static void TH_voidLedOnly(u8 Copy_u8Color);
static void TH_voidLedTask(void);
static void TH_voidDrainBt(void);
static void TH_voidRunStep(void);

int main(void)
{
    u8 Local_u8Index;

    /* No interrupt until every driver is initialised (PRIMASK = 0 after
       reset, [DS] 2.3.4 PRIMASK). */
    NVIC_voidDisableGlobal();

    CLK_voidInit();                         /* first: MOSC 16 MHz          */
    RELAY_voidInit();                       /* REQ SYS-02: next, both OFF  */
    LED_voidInit();
    DOORSW_voidInit();
    LM35_voidInit();
    BT_voidInit();
    UART_voidInit(UART_CH0);

    /* LM35_u8ReadBlocking (init only, bounded) seeds the average; its
       status is reported in T-HAL-05. Then the first sample is started. */
    Global_u8InitLm35Status = LM35_u8ReadBlocking(&Global_s16InitTemp);
    for (Local_u8Index = 0U; Local_u8Index < TH_TEMP_WINDOW; Local_u8Index++)
    {
        Global_as16TempWin[Local_u8Index] = Global_s16InitTemp;
    }
    Global_s32TempSum = (s32)Global_s16InitTemp * (s32)TH_TEMP_WINDOW;
    LM35_voidStartSample();

    SYSTICK_voidInit();
    NVIC_voidEnableGlobal();

    for (;;)
    {
        Global_u32Now = SYSTICK_u32GetTick();
        TH_voidDoorTask();
        TH_voidTempTask();
        TH_voidRunStep();
        TH_voidLedTask();
    }
}

/*---------------------------------------------------------------------------
 * The test steps
 *-------------------------------------------------------------------------*/
static void TH_voidRunStep(void)
{
    u8  Local_u8Byte;
    u8  Local_u8Status;
    s16 Local_s16Temp;
    s32 Local_s32Diff;
    char Local_acEcho[TH_BT_LINE_MAX + 6U];
    u8  Local_u8Index;

    switch (Global_u8State)
    {
        /*------------------------------------------------ start and menu */
        case ST_BANNER:
            TH_voidTodo(Global_apcBanner, TH_COUNT(Global_apcBanner), TH_KIND_MENU, ST_MENU_DONE);
            break;

        case ST_MENU_DONE:
            if (Global_u32Number == 1UL)
            {
                Global_u8StartStep = STEP_07;
                Global_u8EndStep   = TH_STAGE2_FIRST;
                Global_pcStages    = "1";
            }
            else if (Global_u32Number == 2UL)
            {
                Global_u8StartStep = TH_STAGE2_FIRST;
                Global_u8EndStep   = TH_STAGE3_FIRST;
                Global_pcStages    = "2";
            }
            else if (Global_u32Number == 3UL)
            {
                Global_u8StartStep = TH_STAGE3_FIRST;
                Global_u8EndStep   = TH_STAGE3_END;
                Global_pcStages    = "3";
            }
            else
            {
                Global_u8StartStep = STEP_07;           /* all stages */
                Global_u8EndStep   = TH_STAGE3_END;
                Global_pcStages    = "1-3";
            }
            Global_u8Step = (u8)(Global_u8StartStep - 1U);   /* ++ gives the first */
            TH_voidNextStep();
            break;

        /*------------------------------------------------- T-HAL-07 LED */
        case ST_07_TODO:
            TH_voidTodo(Global_apcTodo07, TH_COUNT(Global_apcTodo07), TH_KIND_GATE, ST_07_RUN);
            Global_u8Count = 0U;
            break;

        case ST_07_RUN:
            /* Red, green, blue, 1 s each (test_plan order), then off. */
            Global_u8LedOwned = 1U;
            if ((Global_u32Now - Global_u32T0) >= ((u32)Global_u8Count * TH_COLOUR_MS))
            {
                if (Global_u8Count < 3U)
                {
                    TH_voidLedOnly((Global_u8Count == 0U) ? LED_RED
                                 : (Global_u8Count == 1U) ? LED_GREEN : LED_BLUE);
                    Global_u8Count++;
                }
                else
                {
                    TH_voidLedOnly(LED_COLOR_COUNT);        /* all off */
                    Global_u8LedOwned = 0U;
                    TH_voidTodo(Global_apcAsk07, TH_COUNT(Global_apcAsk07), TH_KIND_YESNO, ST_07_CHECK);
                }
            }
            break;

        case ST_07_CHECK:
            TH_voidCheckStart((u8)(Global_u8Answer == TH_ANS_YES),
                              "LED: red, green and blue each visible (T-HAL-07)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*------------------------------------- T-HAL-10 HC-05 TXD level */
        case ST_10_TODO:
            TH_voidTodo(Global_apcTodo10, TH_COUNT(Global_apcTodo10), TH_KIND_NUMBER, ST_10_CHECK);
            break;

        case ST_10_CHECK:
            if (Global_u8Answer == TH_ANS_NUMBER)
            {
                Global_u8Ok = (u8)(Global_u32Number <= TH_TXD_MAX_MV);
                TH_voidCheckStart(Global_u8Ok, "HC-05: TXD idle level ");
                TH_voidLineVolt(Global_u32Number);
                TH_voidLineText(" V (limit 3.60 V, T-HAL-10)");
            }
            else
            {
                Global_u8Ok = (u8)(Global_u8Answer == TH_ANS_YES);
                TH_voidCheckStart(Global_u8Ok, (Global_u8Ok != 0U)
                                  ? "HC-05: TXD idle level <= 3.6 V (answered y, T-HAL-10)"
                                  : "HC-05: TXD idle level above 3.6 V (answered n, T-HAL-10)");
            }
            if (TH_u8CheckSend() != 0U)
            {
                Global_u8BtAllowed = Global_u8Ok;
                if (Global_u8Ok != 0U)
                {
                    TH_voidNextStep();
                }
                else
                {
                    TH_voidTodo(Global_apcWarn10, TH_COUNT(Global_apcWarn10), TH_KIND_NONE, ST_NEXT_STEP);
                }
            }
            break;

        /*-------------------------------------------- T-HAL-08 BT send */
        case ST_08_TODO:
            TH_voidTodo(Global_apcTodo08, TH_COUNT(Global_apcTodo08), TH_KIND_GATE, ST_08_SEND);
            break;

        case ST_08_SEND:
            Local_u8Status = BT_u8SendLine("BT test ready");
            if (Local_u8Status == BT_OK)
            {
                Global_u8Ok = 1U;
                TH_voidTodo(Global_apcAsk08, TH_COUNT(Global_apcAsk08), TH_KIND_YESNO, ST_08_CHECK);
            }
            else if ((Local_u8Status != BT_BUSY) || ((Global_u32Now - Global_u32T0) >= TH_TIMEOUT_MS))
            {
                Global_u8Ok     = 0U;
                Global_u8Answer = TH_ANS_NO;
                TH_voidGoto(ST_08_CHECK);
            }
            else
            {
                /* TX ring busy: try again in the next pass. */
            }
            break;

        case ST_08_CHECK:
            TH_voidCheckStart((u8)((Global_u8Ok != 0U) && (Global_u8Answer == TH_ANS_YES)),
                              (Global_u8Ok != 0U) ? "BT: \"BT test ready\" sent and shown on the phone (T-HAL-08)"
                                                  : "BT: BT_u8SendLine never accepted the line (T-HAL-08)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*----------------------------------------- T-HAL-09 BT receive */
        case ST_09_TODO:
            TH_voidTodo(Global_apcTodo09, TH_COUNT(Global_apcTodo09), TH_KIND_GATE, ST_09_START);
            break;

        case ST_09_START:
            TH_voidDrainBt();
            Global_u8BtLen    = 0U;
            Global_acBtLine[0] = '\0';
            TH_voidGoto(ST_09_WAIT);
            break;

        case ST_09_WAIT:
            while ((Global_u8State == ST_09_WAIT) && (BT_u8ReadByte(&Local_u8Byte) == BT_OK))
            {
                /* '\n' ends the line (REQ COM-02); a bare '\r' is accepted
                   too, for terminal apps set to CR only. */
                if ((Local_u8Byte == (u8)'\n') || (Local_u8Byte == (u8)'\r'))
                {
                    if (Global_u8BtLen > 0U)
                    {
                        TH_voidGoto(ST_09_PRINT);
                    }
                }
                else if (Global_u8BtLen < TH_BT_LINE_MAX)
                {
                    Global_acBtLine[Global_u8BtLen] = (char)Local_u8Byte;
                    Global_u8BtLen++;
                    Global_acBtLine[Global_u8BtLen] = '\0';
                }
                else
                {
                    /* Longer than the buffer: the rest is dropped. */
                }
            }
            if ((Global_u8State == ST_09_WAIT) && ((Global_u32Now - Global_u32T0) >= TH_TIMEOUT_MS))
            {
                Global_u8Ok = 0U;
                TH_voidGoto(ST_09_CHECK1);
            }
            break;

        case ST_09_PRINT:
            TH_voidLineClear();
            TH_voidLineText("BT rx: ");
            TH_voidLineText(Global_acBtLine);
            if (TH_u8LineSend() != 0U)
            {
                TH_voidGoto(ST_09_ECHO);
            }
            break;

        case ST_09_ECHO:
            Local_acEcho[0] = 'e';
            Local_acEcho[1] = 'c';
            Local_acEcho[2] = 'h';
            Local_acEcho[3] = 'o';
            Local_acEcho[4] = ':';
            for (Local_u8Index = 0U; Local_u8Index <= Global_u8BtLen; Local_u8Index++)
            {
                Local_acEcho[5U + Local_u8Index] = Global_acBtLine[Local_u8Index];   /* with '\0' */
            }
            Local_u8Status = BT_u8SendLine(Local_acEcho);
            if ((Local_u8Status != BT_BUSY) || ((Global_u32Now - Global_u32T0) >= TH_TIMEOUT_MS))
            {
                Global_u8Ok = 1U;                   /* a line was received */
                TH_voidGoto(ST_09_CHECK1);
            }
            break;

        case ST_09_CHECK1:
            if (Global_u8Ok == 0U)
            {
                TH_voidCheckStart(0U, "BT: no line received in 60 s (T-HAL-09)");
            }
            else
            {
                Local_u8Status = (u8)((Global_u8BtLen == 5U) && (Global_acBtLine[0] == 'h') &&
                                      (Global_acBtLine[1] == 'e') && (Global_acBtLine[2] == 'l') &&
                                      (Global_acBtLine[3] == 'l') && (Global_acBtLine[4] == 'o'));
                TH_voidCheckStart(Local_u8Status, "BT: received \"");
                TH_voidLineText(Global_acBtLine);
                TH_voidLineText("\" (expect \"hello\", T-HAL-09)");
            }
            if (TH_u8CheckSend() != 0U)
            {
                if (Global_u8Ok != 0U)
                {
                    TH_voidTodo(Global_apcAsk09, TH_COUNT(Global_apcAsk09), TH_KIND_YESNO, ST_09_CHECK2);
                }
                else
                {
                    TH_voidNextStep();
                }
            }
            break;

        case ST_09_CHECK2:
            TH_voidCheckStart((u8)(Global_u8Answer == TH_ANS_YES), "BT: phone shows \"echo:");
            TH_voidLineText(Global_acBtLine);
            TH_voidLineText("\" (T-HAL-09)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*--------------------------------------------- T-HAL-03 door */
        case ST_03_TODO:
            TH_voidTodo(Global_apcTodo03, TH_COUNT(Global_apcTodo03), TH_KIND_GATE, ST_03_START);
            break;

        case ST_03_START:
            TH_voidLineClear();
            TH_voidLineText("door now: ");
            TH_voidLineText(TH_pcDoorName(Global_u8DoorState));
            if (TH_u8LineSend() != 0U)
            {
                /* Progress: 0 = wait OPEN, 1 = wait CLOSED, 2 = wait OPEN. */
                Global_u8Count      = (Global_u8DoorState == DOORSW_OPEN) ? 1U : 0U;
                Global_u8DoorEvent  = 0U;
                TH_voidGoto(ST_03_RUN);
            }
            break;

        case ST_03_RUN:
            if (Global_u8DoorEvent != 0U)
            {
                TH_voidLineClear();
                TH_voidLineText("door: ");
                TH_voidLineText(TH_pcDoorName(Global_u8DoorState));
                if (TH_u8LineSend() != 0U)
                {
                    Global_u8DoorEvent = 0U;
                    if ((Global_u8DoorState == DOORSW_CLOSED) && (Global_u8Count == 1U))
                    {
                        Global_u8Count = 2U;
                    }
                    else if ((Global_u8DoorState == DOORSW_OPEN) && (Global_u8Count != 1U))
                    {
                        Global_u8Count++;           /* 0 -> 1, 2 -> 3 (done) */
                    }
                    else
                    {
                    }
                }
            }
            if (Global_u8Count >= 3U)
            {
                Global_u8Ok = 1U;
                TH_voidGoto(ST_03_CHECK1);
            }
            else if ((Global_u32Now - Global_u32T0) >= TH_TIMEOUT_MS)
            {
                Global_u8Ok = 0U;
                TH_voidGoto(ST_03_CHECK1);
            }
            else
            {
            }
            break;

        case ST_03_CHECK1:
            TH_voidCheckStart(Global_u8Ok, (Global_u8Ok != 0U)
                              ? "DOORSW: OPEN -> CLOSED -> OPEN reported (T-HAL-03)"
                              : "DOORSW: OPEN -> CLOSED -> OPEN not seen in 60 s (T-HAL-03)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidTodo(Global_apcAsk03, TH_COUNT(Global_apcAsk03), TH_KIND_YESNO, ST_03_CHECK2);
            }
            break;

        case ST_03_CHECK2:
            TH_voidCheckStart((u8)(Global_u8Answer == TH_ANS_YES), (Global_u8Answer == TH_ANS_YES)
                              ? "DOORSW: polarity, magnet near = CLOSED (T-HAL-03)"
                              : "DOORSW: polarity reversed -> change DOORSW_CLOSED_LEVEL (T-HAL-03)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*-------------------------------------------- T-HAL-04 bounce */
        case ST_04_TODO:
            TH_voidTodo(Global_apcTodo04, TH_COUNT(Global_apcTodo04), TH_KIND_GATE, ST_04_START);
            break;

        case ST_04_START:
            if (TH_u8Print("       tap now ...") != 0U)
            {
                Global_u8DoorHaveChange = 0U;
                Global_u16DoorChanges   = 0U;
                Global_u32DoorMinGap    = 0xFFFFFFFFUL;
                TH_voidGoto(ST_04_RUN);
            }
            break;

        case ST_04_RUN:
            if (TH_u32Elapsed() >= TH_BOUNCE_WINDOW_MS)
            {
                TH_voidGoto(ST_04_CHECK);
            }
            break;

        case ST_04_CHECK:
            /* Debounced changes can never be closer than 3 samples x 10 ms;
               a shorter gap means the debounce is missing. */
            Global_u8Ok = (u8)((Global_u16DoorChanges > 0U) &&
                               ((Global_u16DoorChanges < 2U) || (Global_u32DoorMinGap >= TH_BOUNCE_MIN_GAP_MS)));
            TH_voidCheckStart(Global_u8Ok, "DOORSW: ");
            TH_voidLineDec(Global_u16DoorChanges);
            TH_voidLineText(" changes in 5 s, shortest gap ");
            if (Global_u16DoorChanges >= 2U)
            {
                TH_voidLineDec(Global_u32DoorMinGap);
                TH_voidLineText(" ms");
            }
            else
            {
                TH_voidLineText("-");
            }
            TH_voidLineText(" (expect >= 30 ms), final ");
            TH_voidLineText(TH_pcDoorName(Global_u8DoorState));
            TH_voidLineText(" (T-HAL-04)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*----------------------------------------- T-HAL-05 LM35 room */
        case ST_05_INIT:
            TH_voidCheckStart((u8)(Global_u8InitLm35Status == LM35_OK),
                              (Global_u8InitLm35Status == LM35_OK)
                              ? "LM35: bounded blocking read at init returned OK, "
                              : "LM35: bounded blocking read at init timed out, ");
            TH_voidLineTempX10(Global_s16InitTemp);
            TH_voidLineText(" C (T-HAL-05)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidGoto(ST_05_TODO);
            }
            break;

        case ST_05_TODO:
            TH_voidTodo(Global_apcTodo05, TH_COUNT(Global_apcTodo05), TH_KIND_GATE, ST_05_RUN);
            Global_u8Count       = 0U;
            Global_u16TempMissed = 0U;
            break;

        case ST_05_RUN:
            if ((Global_u32Now - Global_u32T0) >= ((u32)(Global_u8Count + 1U) * TH_PRINT_PERIOD_MS))
            {
                if (Global_u8Count < TH_TEMP_PRINTS)
                {
                    TH_voidLineClear();
                    TH_voidLineText("temp=");
                    TH_voidLineTempX10(TH_s16TempAvg());
                    TH_voidLineText(" C");
                    if (TH_u8LineSend() != 0U)
                    {
                        Global_u8Count++;
                    }
                }
                else
                {
                    Global_s16Base = TH_s16TempAvg();
                    TH_voidTodo(Global_apcAsk05, TH_COUNT(Global_apcAsk05), TH_KIND_NUMBER, ST_05_CHECK);
                }
            }
            break;

        case ST_05_CHECK:
            if (Global_u8Answer == TH_ANS_NUMBER)
            {
                /* milli-degrees -> tenths. */
                Local_s32Diff = (s32)Global_s16Base - (s32)(Global_u32Number / 100UL);
                if (Local_s32Diff < 0L)
                {
                    Local_s32Diff = -Local_s32Diff;
                }
                Global_u8Ok = (u8)((Local_s32Diff <= (s32)TH_TEMP_TOL_X10) && (Global_u16TempMissed == 0U));
                TH_voidCheckStart(Global_u8Ok, "LM35: ");
                TH_voidLineTempX10(Global_s16Base);
                TH_voidLineText(" C, thermometer ");
                TH_voidLineTempX10((s16)(Global_u32Number / 100UL));
                TH_voidLineText(" C, difference ");
                TH_voidLineTempX10((s16)Local_s32Diff);
                TH_voidLineText(" C (expect <= 2.0)");
            }
            else
            {
                Global_u8Ok = (u8)((Global_u8Answer == TH_ANS_YES) && (Global_u16TempMissed == 0U));
                TH_voidCheckStart(Global_u8Ok, "LM35: ");
                TH_voidLineTempX10(Global_s16Base);
                TH_voidLineText((Global_u8Answer == TH_ANS_YES) ? " C, within 2 C (answered y)"
                                                                 : " C, not within 2 C (answered n)");
            }
            if (Global_u16TempMissed != 0U)
            {
                TH_voidLineText(", samples missed ");
                TH_voidLineDec(Global_u16TempMissed);
            }
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*------------------------------------------ T-HAL-06 LM35 warm */
        case ST_06_TODO:
            TH_voidTodo(Global_apcTodo06, TH_COUNT(Global_apcTodo06), TH_KIND_GATE, ST_06_START);
            break;

        case ST_06_START:
            Global_s16Base = TH_s16TempAvg();
            Global_s16Peak = Global_s16Base;
            Global_u32Aux  = Global_u32Now;
            TH_voidGoto(ST_06_RISE);
            break;

        case ST_06_RISE:
        case ST_06_FALL:
            Local_s16Temp = TH_s16TempAvg();
            if (Local_s16Temp > Global_s16Peak)
            {
                Global_s16Peak = Local_s16Temp;
            }
            if ((Global_u32Now - Global_u32Aux) >= TH_PRINT_PERIOD_MS)
            {
                TH_voidLineClear();
                TH_voidLineText("temp=");
                TH_voidLineTempX10(Local_s16Temp);
                TH_voidLineText(" C");
                if (TH_u8LineSend() != 0U)
                {
                    Global_u32Aux += TH_PRINT_PERIOD_MS;
                }
            }
            if (Global_u8State == ST_06_RISE)
            {
                if ((s32)Global_s16Peak >= ((s32)Global_s16Base + (s32)TH_WARM_RISE_X10))
                {
                    Global_u8Ok = 1U;
                    TH_voidGoto(ST_06_RISE_CHECK);
                }
                else if ((Global_u32Now - Global_u32T0) >= TH_TIMEOUT_MS)
                {
                    Global_u8Ok = 0U;
                    TH_voidGoto(ST_06_RISE_CHECK);
                }
                else
                {
                }
            }
            else
            {
                if ((s32)Local_s16Temp <= ((s32)Global_s16Peak - (s32)TH_COOL_FALL_X10))
                {
                    Global_u8Ok = 1U;
                    TH_voidGoto(ST_06_FALL_CHECK);
                }
                else if ((Global_u32Now - Global_u32T0) >= TH_TIMEOUT_MS)
                {
                    Global_u8Ok = 0U;
                    TH_voidGoto(ST_06_FALL_CHECK);
                }
                else
                {
                }
            }
            break;

        case ST_06_RISE_CHECK:
            TH_voidCheckStart(Global_u8Ok, "LM35: warmed from ");
            TH_voidLineTempX10(Global_s16Base);
            TH_voidLineText(" to ");
            TH_voidLineTempX10(Global_s16Peak);
            TH_voidLineText(" C (expect a rise >= 2.0 C in 60 s, T-HAL-06)");
            if (TH_u8CheckSend() != 0U)
            {
                if (Global_u8Ok != 0U)
                {
                    TH_voidTodo(Global_apcFall06, TH_COUNT(Global_apcFall06), TH_KIND_NONE, ST_06_FALL_START);
                }
                else
                {
                    TH_voidNextStep();
                }
            }
            break;

        case ST_06_FALL_START:
            Global_u32T0  = Global_u32Now;
            Global_u32Aux = Global_u32Now;
            TH_voidGoto(ST_06_FALL);
            break;

        case ST_06_FALL_CHECK:
            TH_voidCheckStart(Global_u8Ok, "LM35: cooled from ");
            TH_voidLineTempX10(Global_s16Peak);
            TH_voidLineText(" to ");
            TH_voidLineTempX10(TH_s16TempAvg());
            TH_voidLineText(" C (expect a fall >= 1.0 C in 60 s, T-HAL-06)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*-------------------------------------- T-HAL-01 safe start */
        case ST_01_TODO:
            TH_voidTodo(Global_apcTodo01, TH_COUNT(Global_apcTodo01), TH_KIND_YESNO, ST_01_CHECK);
            break;

        case ST_01_CHECK:
            TH_voidCheckStart((u8)(Global_u8Answer == TH_ANS_YES), (Global_u8Answer == TH_ANS_YES)
                              ? "RELAY: no click or LED through 5 resets and 3 power-ups (SYS-02, T-HAL-01)"
                              : "RELAY: a relay clicked or lit at reset/power-up (SYS-02, T-HAL-01)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*-------------------------------------- T-HAL-02 relay switching */
        case ST_02_TODO:
            TH_voidTodo(Global_apcTodo02, TH_COUNT(Global_apcTodo02), TH_KIND_GATE, ST_02_RUN);
            Global_u8Count = 0U;
            break;

        case ST_02_RUN:
            /* t = 0: lamp ON, 2 s: lamp OFF, 3 s: plug ON, 5 s: plug OFF.
               The line is queued first, then the relay is switched. */
            Global_u32Aux = (Global_u8Count == 0U) ? 0UL
                          : (Global_u8Count == 1U) ? TH_RELAY_ON_MS
                          : (Global_u8Count == 2U) ? (TH_RELAY_ON_MS + TH_RELAY_GAP_MS)
                          : ((2UL * TH_RELAY_ON_MS) + TH_RELAY_GAP_MS);
            if (Global_u8Count >= 4U)
            {
                TH_voidTodo(Global_apcAsk02Lamp, TH_COUNT(Global_apcAsk02Lamp), TH_KIND_YESNO, ST_02_CHECK_LAMP);
            }
            else if ((Global_u32Now - Global_u32T0) >= Global_u32Aux)
            {
                if (TH_u8Print((Global_u8Count == 0U) ? "       lamp relay ON  (PA2)"
                             : (Global_u8Count == 1U) ? "       lamp relay OFF (PA2)"
                             : (Global_u8Count == 2U) ? "       plug relay ON  (PA3)"
                             :                          "       plug relay OFF (PA3)") != 0U)
                {
                    RELAY_voidSet((Global_u8Count < 2U) ? RELAY_LAMP : RELAY_PLUG,
                                  ((Global_u8Count % 2U) == 0U) ? RELAY_ON : RELAY_OFF);
                    Global_u8Count++;
                }
            }
            else
            {
            }
            break;

        case ST_02_CHECK_LAMP:
            TH_voidCheckStart((u8)(Global_u8Answer == TH_ANS_YES),
                              "RELAY: lamp relay (PA2) on 2 s, clean release (LMP-01, T-HAL-02)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidTodo(Global_apcAsk02Plug, TH_COUNT(Global_apcAsk02Plug), TH_KIND_YESNO, ST_02_CHECK_PLUG);
            }
            break;

        case ST_02_CHECK_PLUG:
            TH_voidCheckStart((u8)(Global_u8Answer == TH_ANS_YES),
                              "RELAY: plug relay (PA3) on 2 s, clean release (PLG-01, T-HAL-02)");
            if (TH_u8CheckSend() != 0U)
            {
                TH_voidNextStep();
            }
            break;

        /*----------------------------------------- T-HAL-11 and summary */
        case ST_11:
            if (TH_u8Print("T-HAL-11: build test_hal and app -> 0 errors, 0 warnings (PC step, not counted)") != 0U)
            {
                TH_voidGoto(ST_SUMMARY);
            }
            break;

        case ST_SUMMARY:
            TH_voidLineClear();
            TH_voidLineText("SUMMARY: ");
            TH_voidLineDec(Global_u16Passed);
            TH_voidLineText(" passed, ");
            TH_voidLineDec(Global_u16Failed);
            TH_voidLineText(" failed, ");
            TH_voidLineDec(Global_u16Skipped);
            TH_voidLineText(" steps skipped (stage ");
            TH_voidLineText(Global_pcStages);
            TH_voidLineText(")");
            if (TH_u8LineSend() != 0U)
            {
                TH_voidGoto(((Global_u16Failed != 0U) || (Global_u16Skipped != 0U)) ? ST_NOT_DONE : ST_DONE);
            }
            break;

        case ST_NOT_DONE:
            if (TH_u8Print("HAL layer not done yet: fix the failures and run the skipped steps.") != 0U)
            {
                TH_voidGoto(ST_DONE);
            }
            break;

        /*--------------------------------------- line list and prompts */
        case ST_TODO_LINES:
            if (Global_u8ListIndex < Global_u8ListCount)
            {
                if (TH_u8Print(Global_ppcList[Global_u8ListIndex]) != 0U)
                {
                    Global_u8ListIndex++;
                }
            }
            else if (Global_u8AskKind == TH_KIND_NONE)
            {
                TH_voidGoto(Global_u8AskNext);
            }
            else
            {
                TH_voidGoto(ST_ASK_PROMPT);
            }
            break;

        case ST_ASK_PROMPT:
            if (TH_u8Print(Global_apcPrompt[Global_u8AskKind]) != 0U)
            {
                /* Forget keys typed before the prompt. */
                while (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK)
                {
                }
                Global_u8InputLen = 0U;
                TH_voidGoto(ST_ASK_INPUT);
            }
            break;

        case ST_ASK_INPUT:
            /* No time limit: wait for a line typed in the terminal. */
            while ((Global_u8State == ST_ASK_INPUT) && (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK))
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
                    Global_u8Answer = TH_u8Evaluate();
                    if (Global_u8Answer == TH_ANS_INVALID)
                    {
                        TH_voidGoto(ST_ASK_RETRY);
                    }
                    else if (Global_u8Answer != TH_ANS_IGNORE)
                    {
                        TH_voidGoto(ST_ASK_EOL);
                    }
                    else
                    {
                    }
                }
                else if (((Local_u8Byte == 0x08U) || (Local_u8Byte == 0x7FU)) && (Global_u8InputLen > 0U))
                {
                    Global_u8PrevCr = 0U;
                    Global_u8InputLen--;
                    (void)UART_u8SendString(UART_CH0, "\b \b");     /* cosmetic */
                }
                else if ((Local_u8Byte >= 0x20U) && (Local_u8Byte <= 0x7EU) && (Global_u8InputLen < TH_INPUT_MAX))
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

        case ST_ASK_RETRY:
            if (TH_u8Print("") != 0U)
            {
                Global_u8InputLen = 0U;
                TH_voidGoto(ST_ASK_PROMPT);
            }
            break;

        case ST_ASK_EOL:
            /* End the echoed line, then act on the answer. */
            if (TH_u8Print("") != 0U)
            {
                if (Global_u8Answer == TH_ANS_SKIP)
                {
                    Global_pcSkipWhy = "(skipped at the prompt)";
                    TH_voidGoto(ST_SKIP);
                }
                else
                {
                    if (Global_u8AskKind == TH_KIND_GATE)
                    {
                        Global_u32T0 = Global_u32Now;   /* the 60 s start now */
                    }
                    TH_voidGoto(Global_u8AskNext);
                }
            }
            break;

        case ST_SKIP:
            Global_u8LedOwned = 0U;
            RELAY_voidSet(RELAY_LAMP, RELAY_OFF);
            RELAY_voidSet(RELAY_PLUG, RELAY_OFF);
            TH_voidLineClear();
            TH_voidLineText("[SKIP] ");
            TH_voidLineText(Global_apcStepName[Global_u8Step]);
            TH_voidLineText(" ");
            TH_voidLineText(Global_pcSkipWhy);
            if (TH_u8LineSend() != 0U)
            {
                Global_u16Skipped++;
                TH_voidNextStep();
            }
            break;

        case ST_NEXT_STEP:
            TH_voidNextStep();
            break;

        case ST_DONE:
            break;

        default:
            TH_voidGoto(ST_DONE);
            break;
    }
}

/*---------------------------------------------------------------------------
 * Step sequencing and prompts
 *-------------------------------------------------------------------------*/
static void TH_voidGoto(u8 Copy_u8State)
{
    Global_u8State    = Copy_u8State;
    Global_u32StateMs = Global_u32Now;
}

static u32 TH_u32Elapsed(void)
{
    return Global_u32Now - Global_u32StateMs;
}

/* Print the lines, then ask (Copy_u8Kind) and go to Copy_u8Next with the
   answer in Global_u8Answer. TH_KIND_NONE: no question. */
static void TH_voidTodo(const char * const *Copy_ppcLines, u8 Copy_u8Count, u8 Copy_u8Kind, u8 Copy_u8Next)
{
    Global_ppcList     = Copy_ppcLines;
    Global_u8ListCount = Copy_u8Count;
    Global_u8ListIndex = 0U;
    Global_u8AskKind   = Copy_u8Kind;
    Global_u8AskNext   = Copy_u8Next;
    TH_voidGoto(ST_TODO_LINES);
}

/* Go to the next step; steps before the chosen stage, and the HC-05 data
   steps when T-HAL-10 did not pass, are reported as skipped. */
static void TH_voidNextStep(void)
{
    static const u8 Local_au8First[TH_STEP_COUNT] =
    {
        ST_07_TODO, ST_10_TODO, ST_08_TODO, ST_09_TODO, ST_03_TODO,
        ST_04_TODO, ST_05_INIT, ST_06_TODO, ST_01_TODO, ST_02_TODO
    };

    Global_u8Step++;
    if (Global_u8Step >= Global_u8EndStep)
    {
        TH_voidGoto(ST_11);
    }
    else if (((Global_u8Step == STEP_08) || (Global_u8Step == STEP_09)) && (Global_u8BtAllowed == 0U))
    {
        Global_pcSkipWhy = "(T-HAL-10 not passed: PB0 must not be wired)";
        TH_voidGoto(ST_SKIP);
    }
    else
    {
        TH_voidGoto(Local_au8First[Global_u8Step]);
    }
}

/* Meaning of the typed line for the current prompt kind. */
static u8 TH_u8Evaluate(void)
{
    u8   Local_u8Answer = TH_ANS_INVALID;
    char Local_cFirst   = Global_acInput[0];

    if (Global_u8InputLen == 0U)
    {
        if (Global_u8AskKind == TH_KIND_GATE)
        {
            Local_u8Answer = TH_ANS_GO;
        }
        else if (Global_u8AskKind == TH_KIND_MENU)
        {
            Global_u32Number = 0UL;                 /* all stages */
            Local_u8Answer   = TH_ANS_GO;
        }
        else
        {
            Local_u8Answer = TH_ANS_IGNORE;     /* e.g. the LF after a CR */
        }
    }
    else if ((Global_u8AskKind == TH_KIND_MENU))
    {
        if ((Global_u8InputLen == 1U) && (Local_cFirst >= '1') && (Local_cFirst <= '3'))
        {
            Global_u32Number = (u32)(Local_cFirst - '0');
            Local_u8Answer   = TH_ANS_GO;
        }
    }
    else if ((Global_u8InputLen == 1U) && ((Local_cFirst == 's') || (Local_cFirst == 'S')))
    {
        Local_u8Answer = TH_ANS_SKIP;
    }
    else if (Global_u8AskKind == TH_KIND_GATE)
    {
        Local_u8Answer = TH_ANS_GO;
    }
    else if ((Global_u8InputLen == 1U) && ((Local_cFirst == 'y') || (Local_cFirst == 'Y')))
    {
        Local_u8Answer = TH_ANS_YES;
    }
    else if ((Global_u8InputLen == 1U) && ((Local_cFirst == 'n') || (Local_cFirst == 'N')))
    {
        Local_u8Answer = TH_ANS_NO;
    }
    else if ((Global_u8AskKind == TH_KIND_NUMBER) && (TH_u8ParseMilli(&Global_u32Number) != 0U))
    {
        Local_u8Answer = TH_ANS_NUMBER;
    }
    else
    {
    }
    return Local_u8Answer;
}

/* "3.28" -> 3280 (thousandths). Up to 5 integer digits and 3 decimals
   (more decimals are ignored). 1 = valid. */
static u8 TH_u8ParseMilli(u32 *Copy_pu32Value)
{
    u8  Local_u8Index;
    u8  Local_u8Ok        = 1U;
    u8  Local_u8Dot       = 0U;
    u8  Local_u8IntDigits = 0U;
    u8  Local_u8Decimals  = 0U;
    u32 Local_u32Int      = 0UL;
    u32 Local_u32Frac     = 0UL;
    char Local_cChar;

    for (Local_u8Index = 0U; Local_u8Index < Global_u8InputLen; Local_u8Index++)
    {
        Local_cChar = Global_acInput[Local_u8Index];
        if ((Local_cChar >= '0') && (Local_cChar <= '9'))
        {
            if (Local_u8Dot == 0U)
            {
                if (Local_u8IntDigits < 5U)
                {
                    Local_u32Int = (Local_u32Int * 10UL) + (u32)(Local_cChar - '0');
                    Local_u8IntDigits++;
                }
                else
                {
                    Local_u8Ok = 0U;
                }
            }
            else if (Local_u8Decimals < 3U)
            {
                Local_u32Frac = (Local_u32Frac * 10UL) + (u32)(Local_cChar - '0');
                Local_u8Decimals++;
            }
            else
            {
            }
        }
        else if ((Local_cChar == '.') && (Local_u8Dot == 0U))
        {
            Local_u8Dot = 1U;
        }
        else
        {
            Local_u8Ok = 0U;
        }
    }
    if ((Local_u8IntDigits == 0U) && (Local_u8Decimals == 0U))
    {
        Local_u8Ok = 0U;
    }
    while (Local_u8Decimals < 3U)
    {
        Local_u32Frac *= 10UL;
        Local_u8Decimals++;
    }
    if (Local_u8Ok != 0U)
    {
        *Copy_pu32Value = (Local_u32Int * 1000UL) + Local_u32Frac;
    }
    return Local_u8Ok;
}

/*---------------------------------------------------------------------------
 * Background tasks (tick-timed, every loop pass)
 *-------------------------------------------------------------------------*/
/* Every 10 ms: one debounce step; record changes for T-HAL-03/04. */
static void TH_voidDoorTask(void)
{
    u8 Local_u8State;

    if ((Global_u32Now - Global_u32DoorLastMs) >= TH_DOOR_PERIOD_MS)
    {
        Global_u32DoorLastMs += TH_DOOR_PERIOD_MS;
        DOORSW_voidUpdate();
        Local_u8State = DOORSW_u8GetState();
        if (Local_u8State != Global_u8DoorState)
        {
            if (Global_u8DoorHaveChange != 0U)
            {
                if ((Global_u32Now - Global_u32DoorChangeMs) < Global_u32DoorMinGap)
                {
                    Global_u32DoorMinGap = Global_u32Now - Global_u32DoorChangeMs;
                }
            }
            Global_u8DoorHaveChange = 1U;
            Global_u32DoorChangeMs  = Global_u32Now;
            Global_u16DoorChanges++;
            Global_u8DoorState = Local_u8State;
            Global_u8DoorEvent = 1U;
        }
    }
}

/* Every 100 ms: collect the last LM35 sample, start the next one. */
static void TH_voidTempTask(void)
{
    s16 Local_s16Temp = 0;

    if ((Global_u32Now - Global_u32TempLastMs) >= TH_TEMP_PERIOD_MS)
    {
        Global_u32TempLastMs += TH_TEMP_PERIOD_MS;
        if (LM35_u8GetTempX10(&Local_s16Temp) == LM35_OK)
        {
            Global_s32TempSum -= (s32)Global_as16TempWin[Global_u8TempIndex];
            Global_as16TempWin[Global_u8TempIndex] = Local_s16Temp;
            Global_s32TempSum += (s32)Local_s16Temp;
            Global_u8TempIndex++;
            if (Global_u8TempIndex >= TH_TEMP_WINDOW)
            {
                Global_u8TempIndex = 0U;
            }
        }
        else
        {
            Global_u16TempMissed++;
        }
        LM35_voidStartSample();
    }
}

static s16 TH_s16TempAvg(void)
{
    return (s16)(Global_s32TempSum / (s32)TH_TEMP_WINDOW);
}

/*---------------------------------------------------------------------------
 * Output helpers
 *-------------------------------------------------------------------------*/
static void TH_voidLineClear(void)
{
    Global_u8LineLen = 0U;
    Global_acLine[0] = '\0';
}

static void TH_voidLineText(const char *Copy_pcText)
{
    while ((*Copy_pcText != '\0') && (Global_u8LineLen < TH_LINE_MAX))
    {
        Global_acLine[Global_u8LineLen] = *Copy_pcText;
        Global_u8LineLen++;
        Copy_pcText++;
    }
    Global_acLine[Global_u8LineLen] = '\0';
}

static void TH_voidLineChar(char Copy_cChar)
{
    if (Global_u8LineLen < TH_LINE_MAX)
    {
        Global_acLine[Global_u8LineLen] = Copy_cChar;
        Global_u8LineLen++;
        Global_acLine[Global_u8LineLen] = '\0';
    }
}

/* Unsigned decimal, no leading zeros (no printf in this project). */
static void TH_voidLineDec(u32 Copy_u32Value)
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
        TH_voidLineChar(Local_acDigits[Local_u8Count]);
    }
}

/* Tenths of a degree: 275 -> "27.5", -3 -> "-0.3". */
static void TH_voidLineTempX10(s16 Copy_s16Value)
{
    u32 Local_u32Abs;

    if (Copy_s16Value < 0)
    {
        TH_voidLineChar('-');
        Local_u32Abs = (u32)(-(s32)Copy_s16Value);
    }
    else
    {
        Local_u32Abs = (u32)Copy_s16Value;
    }
    TH_voidLineDec(Local_u32Abs / 10UL);
    TH_voidLineChar('.');
    TH_voidLineChar((char)('0' + (char)(Local_u32Abs % 10UL)));
}

/* Millivolts as volts with 2 decimals: 3280 -> "3.28". */
static void TH_voidLineVolt(u32 Copy_u32Mv)
{
    u32 Local_u32Hundredths = (Copy_u32Mv % 1000UL) / 10UL;

    TH_voidLineDec(Copy_u32Mv / 1000UL);
    TH_voidLineChar('.');
    TH_voidLineChar((char)('0' + (char)(Local_u32Hundredths / 10UL)));
    TH_voidLineChar((char)('0' + (char)(Local_u32Hundredths % 10UL)));
}

/* Add CR LF and queue the line; 1 if queued, 0 if the TX ring is busy. */
static u8 TH_u8LineSend(void)
{
    Global_acLine[Global_u8LineLen]      = '\r';
    Global_acLine[Global_u8LineLen + 1U] = '\n';
    Global_acLine[Global_u8LineLen + 2U] = '\0';
    return (u8)(UART_u8SendString(UART_CH0, Global_acLine) == UART_OK);
}

static u8 TH_u8Print(const char *Copy_pcText)
{
    TH_voidLineClear();
    TH_voidLineText(Copy_pcText);
    return TH_u8LineSend();
}

static void TH_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText)
{
    Global_u8CheckPass = Copy_u8Pass;
    TH_voidLineClear();
    TH_voidLineText((Copy_u8Pass != 0U) ? "[PASS] " : "[FAIL] ");
    TH_voidLineText(Copy_pcText);
}

/* Queue the check line; count it only once it is queued. */
static u8 TH_u8CheckSend(void)
{
    u8 Local_u8Sent = TH_u8LineSend();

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

static const char *TH_pcDoorName(u8 Copy_u8State)
{
    return (Copy_u8State == DOORSW_OPEN)   ? "OPEN"
         : (Copy_u8State == DOORSW_CLOSED) ? "CLOSED" : "UNKNOWN";
}

/*---------------------------------------------------------------------------
 * LED and Bluetooth helpers
 *-------------------------------------------------------------------------*/
/* Light one colour (LED_COLOR_COUNT = all off). */
static void TH_voidLedOnly(u8 Copy_u8Color)
{
    LED_voidSet(LED_RED,   (Copy_u8Color == LED_RED)   ? LED_ON : LED_OFF);
    LED_voidSet(LED_GREEN, (Copy_u8Color == LED_GREEN) ? LED_ON : LED_OFF);
    LED_voidSet(LED_BLUE,  (Copy_u8Color == LED_BLUE)  ? LED_ON : LED_OFF);
}

/* Blue blink while running; at the end solid green (all passed, nothing
   skipped), fast red (a failure) or slow green (skipped steps). */
static void TH_voidLedTask(void)
{
    u32 Local_u32Phase;

    if (Global_u8LedOwned == 0U)
    {
        if (Global_u8State != ST_DONE)
        {
            Local_u32Phase = (Global_u32Now / TH_BLINK_RUN_MS) % 2UL;
            TH_voidLedOnly((Local_u32Phase == 0UL) ? LED_BLUE : LED_COLOR_COUNT);
        }
        else if (Global_u16Failed != 0U)
        {
            Local_u32Phase = (Global_u32Now / TH_BLINK_FAIL_MS) % 2UL;
            TH_voidLedOnly((Local_u32Phase == 0UL) ? LED_RED : LED_COLOR_COUNT);
        }
        else if (Global_u16Skipped != 0U)
        {
            Local_u32Phase = (Global_u32Now / TH_BLINK_SKIP_MS) % 2UL;
            TH_voidLedOnly((Local_u32Phase == 0UL) ? LED_GREEN : LED_COLOR_COUNT);
        }
        else
        {
            TH_voidLedOnly(LED_GREEN);
        }
    }
}

static void TH_voidDrainBt(void)
{
    u8 Local_u8Byte;

    while (BT_u8ReadByte(&Local_u8Byte) == BT_OK)
    {
    }
}

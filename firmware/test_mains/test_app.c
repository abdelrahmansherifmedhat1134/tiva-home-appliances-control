/******************************************************************************
 * File   : test_app.c
 * Layer  : Test program (APP layer, docs/test_plan.md section 5)
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bench test of the APP layer (APPLIANCE, DOOR, CLIMATE, PROTO),
 *          steps T-APP-01 .. T-APP-12.
 *
 * Parts  : Stage 3: LaunchPad + USB cable in DEBUG port (POWER SELECT = DEBUG),
 *          external 5 V supply (>= 1 A) with common GND, HC-05, LM35 with its
 *          output filter (docs/pin_map.md section 5), 2-channel 5 V relay
 *          module with LED + 330R loads on the contacts, jumper wire on PA4
 *          as the door (to GND = CLOSED, open = OPEN; magnetic switch not
 *          fitted yet). NO MAINS. Phone with a Bluetooth serial terminal app
 *          (newline = LF; CR+LF for T-APP-10).
 *
 * Wiring : (docs/pin_map.md section 5; header positions from [UG] SPMU296)
 *          5 V supply - -> LaunchPad GND J2.1 (common GND, never to J3.1 5 V).
 *          HC-05: VCC/GND -> 5 V +/-; TXD -> PB0 J1.3; RXD -> PB1 J1.4.
 *          LM35: +Vs -> 5 V +; OUT -> 280R -> PE3 J3.9 with 2.65 uF to GND
 *                and 100 nF across +Vs/GND.
 *          Relays: DC+/DC- -> 5 V +/-; IN1 -> PA2 J2.10; IN2 -> PA3 J2.9;
 *                  each COM -> 5 V +, NO -> LED + 330R -> GND.
 *          Door jumper: PA4 J2.8 <-> GND J2.1 (closed) or open (OPEN).
 *
 * Terminal: LaunchPad virtual COM port (COM9), 115200 8N1 (PuTTY) for steps
 *           and automatic results; phone Bluetooth terminal (9600 8N1) for
 *           commands and replies (test_app does not mirror Bluetooth on
 *           UART0, docs/architecture.md decision 39).
 *
 * Expect : Automatic checks (T-APP-11) print "[PASS] ..." / "[FAIL] ...".
 *          Note: T-APP-11(d) briefly flashes the lamp relay LED during init
 *          check before any manual step begins. Manual steps print "[TODO]
 *          <instruction> -> expect <result>", wait (no time limit) for Enter
 *          on PuTTY, then ask "Did you see it? (y/n, s = skip)" (60 s timeout
 *          after Enter = [FAIL]). Summary: "SUMMARY: <p> passed, <f> failed,
 *          <s> skipped". LED at the end: green solid if 0 failed and 0
 *          skipped, red toggling every 100 ms if any failed, green toggling
 *          every 500 ms if only skips. The blue LED keeps blinking every
 *          second throughout: that is PROTO's heartbeat, not the test.
 *
 * Output pacing (so the test's own output can never fill the UART0 TX ring
 * and look like a driver failure): every line is built whole in one buffer
 * and queued with UART_u8SendString, which queues all of it or nothing. A
 * state that prints does not move on until its line is queued; on UART_BUSY
 * it tries again in the next loop pass while the TX interrupt drains the
 * ring. A check is counted only when its line was queued.
 *****************************************************************************/

#include "std_types.h"
#include "CLK.h"
#include "NVIC.h"
#include "SYSTICK.h"
#include "UART.h"
#include "RELAY.h"
#include "LED.h"
#include "DOORSW.h"
#include "LM35.h"
#include "BT.h"
#include "SCHED_cfg.h"
#include "SCHED.h"
#include "FMT.h"
#include "APPLIANCE.h"
#include "DOOR.h"
#include "CLIMATE_cfg.h"
#include "CLIMATE.h"
#include "PROTO.h"

/*---------------------------------------------------------------------------
 * Test configuration
 *-------------------------------------------------------------------------*/
#define TA_TIMEOUT_MS           60000UL     /* manual step timeout after Enter */
#define TA_BLINK_FAIL_MS        100UL
#define TA_BLINK_SKIP_MS        500UL

#define TA_LINE_MAX             110U
#define TA_INPUT_MAX            8U
#define TA_AUTO_COUNT           5U
#define TA_MANUAL_COUNT         10U

#define TA_COUNT(a)             ((u8)(sizeof(a) / sizeof((a)[0])))

/* Prompt kinds. */
#define TA_KIND_NONE            0U
#define TA_KIND_GATE            1U          /* Enter = go, s = skip            */
#define TA_KIND_YESNO           2U          /* y / n / s                       */

/* Answers. */
#define TA_ANS_GO               0U
#define TA_ANS_YES              1U
#define TA_ANS_NO               2U
#define TA_ANS_SKIP             3U
#define TA_ANS_IGNORE           4U
#define TA_ANS_INVALID          5U

/*---------------------------------------------------------------------------
 * States
 *-------------------------------------------------------------------------*/
#define ST_BANNER               0U
#define ST_AUTO                 1U
#define ST_STEP_ROOM            2U
#define ST_STEP_TODO            3U
#define ST_STEP_ASK             4U
#define ST_STEP_CHECK           5U
#define ST_T12                  6U
#define ST_SUMMARY              7U
#define ST_NOT_DONE             8U
#define ST_TODO_LINES           9U
#define ST_ASK_PROMPT           10U
#define ST_ASK_INPUT            11U
#define ST_ASK_RETRY            12U
#define ST_ASK_EOL              13U
#define ST_ASK_TIMEOUT_EOL      14U
#define ST_SKIP                 15U
#define ST_DONE                 16U

typedef struct
{
    const char * const *ppcTodo;
    u8                  u8TodoCount;
    u8                  u8ShowRoom;
    const char         *pcCheck;
} TA_Step_t;

/*---------------------------------------------------------------------------
 * Texts (flash)
 *-------------------------------------------------------------------------*/
static const char * const Global_apcPrompt[3] =
{
    "",
    "       ... press Enter when ready (then 60 s), or s + Enter to skip",
    "[?] Did you see it? (y/n, s = skip), then Enter"
};

static const char * const Global_apcBanner[] =
{
    "",
    "=== test_app: APP bench test, T-APP-01 .. T-APP-12 ===",
    "NO MAINS. Relay contacts switch only LED + 330R loads from 5 V.",
    "Phone Bluetooth terminal (9600, LF; CR+LF for T-APP-10) shows replies.",
    "Blue LED blinks every 1 s (PROTO heartbeat). At any prompt, s skips."
};

static const char * const Global_apcAutoLabel[TA_AUTO_COUNT] =
{
    "CLIMATE: IsAboveLimit threshold at 30 C (29.9/30.0/30.1/30.0) (T-APP-11a)",
    "CLIMATE: IsAboveLimit s32 extremes, no s16 overflow (T-APP-11b)",
    "CLIMATE: alarm event emitted only on state change (T-APP-11c)",
    "APPLIANCE: init OFF, SetLamp ON/OFF isolated from plug (T-APP-11d)",
    "DOOR: init UNKNOWN with no pending change event (T-APP-11e)"
};

static const char * const Global_apcTodo01[] =
{
    "[TODO] T-APP-01: check reset (or press RESET now with relays + phone)",
    "       -> expect no relay click at reset, first TEMP: ~1 s after reset,",
    "       and no DOOR: line at start"
};

static const char * const Global_apcTodo02[] =
{
    "[TODO] T-APP-02: on phone send LAMP:1, LAMP:0, PLUG:1, PLUG:0",
    "       -> expect ACK: for each, relay LED and load follow"
};

static const char * const Global_apcTodo03[] =
{
    "[TODO] T-APP-03: set lamp ON (LAMP:1), plug OFF (PLUG:0), PA4 to GND;",
    "       send STATUS? -> expect LAMP:1, PLUG:0, DOOR:CLOSED, TEMP:xx.x, ALARM:0"
};

static const char * const Global_apcTodo04[] =
{
    "[TODO] T-APP-04: watch phone terminal for 30 s",
    "       -> expect 30 +/- 1 TEMP: lines (1 per s), one decimal"
};

static const char * const Global_apcTodo05[] =
{
    "[TODO] T-APP-05: remove/touch PA4 door jumper to GND 5 times (open/close)",
    "       -> expect 10 DOOR: lines alternating OPEN/CLOSED, none missing"
};

static const char * const Global_apcTodo06[] =
{
    "[TODO] T-APP-06: send LIMIT:<room - 2> (whole integer below room temp)",
    "       -> expect ACK:LIMIT:<n> then ALARM:1 immediately"
};

static const char * const Global_apcTodo07[] =
{
    "[TODO] T-APP-07: send LIMIT:<room + 5> (whole integer above room temp)",
    "       -> expect ACK:LIMIT:<n> then ALARM:0 immediately"
};

static const char * const Global_apcTodo08[] =
{
    "[TODO] T-APP-08: send LIMIT:<room + 1>, warm LM35, then let cool",
    "       -> expect ALARM:1 right after first TEMP: above, ALARM:0 on cool"
};

static const char * const Global_apcTodo09[] =
{
    "[TODO] T-APP-09: send lamp:1, LAMP:2, LIMIT:abc, 40-char line, then LAMP:1",
    "       -> expect no reply to the 4 invalid lines, ACK:LAMP:1 to the last"
};

static const char * const Global_apcTodo10[] =
{
    "[TODO] T-APP-10: set phone terminal newline to CR+LF and send LAMP:1",
    "       -> expect ACK:LAMP:1"
};

static const TA_Step_t Global_astSteps[TA_MANUAL_COUNT] =
{
    {
        Global_apcTodo01, TA_COUNT(Global_apcTodo01), 0U,
        "APP: safe start, first TEMP: ~1 s, no DOOR: at start (T-APP-01)"
    },
    {
        Global_apcTodo02, TA_COUNT(Global_apcTodo02), 0U,
        "PROTO/APPLIANCE: LAMP:1/0 and PLUG:1/0 ACK and relays (T-APP-02)"
    },
    {
        Global_apcTodo03, TA_COUNT(Global_apcTodo03), 0U,
        "PROTO: STATUS? reply order and values (T-APP-03)"
    },
    {
        Global_apcTodo04, TA_COUNT(Global_apcTodo04), 0U,
        "PROTO/CLIMATE: 30 +/- 1 TEMP: lines in 30 s (T-APP-04)"
    },
    {
        Global_apcTodo05, TA_COUNT(Global_apcTodo05), 0U,
        "PROTO/DOOR: 10 alternating DOOR: lines on 5 cycles (T-APP-05)"
    },
    {
        Global_apcTodo06, TA_COUNT(Global_apcTodo06), 1U,
        "PROTO/CLIMATE: LIMIT:<room-2> -> ACK then ALARM:1 (T-APP-06)"
    },
    {
        Global_apcTodo07, TA_COUNT(Global_apcTodo07), 1U,
        "PROTO/CLIMATE: LIMIT:<room+5> -> ACK then ALARM:0 (T-APP-07)"
    },
    {
        Global_apcTodo08, TA_COUNT(Global_apcTodo08), 1U,
        "PROTO/CLIMATE: warm LM35 -> ALARM:1, cool -> ALARM:0 (T-APP-08)"
    },
    {
        Global_apcTodo09, TA_COUNT(Global_apcTodo09), 0U,
        "PROTO/CMD: invalid and 40-char lines ignored, then LAMP:1 (T-APP-09)"
    },
    {
        Global_apcTodo10, TA_COUNT(Global_apcTodo10), 0U,
        "PROTO/CMD: LAMP:1 with CR+LF ending -> ACK:LAMP:1 (T-APP-10)"
    }
};

/*---------------------------------------------------------------------------
 * Test state (main loop only; no interrupt touches these)
 *-------------------------------------------------------------------------*/
static u8   Global_u8State     = ST_BANNER;
static u32  Global_u32Now      = 0UL;
static u32  Global_u32T0       = 0UL;
static u16  Global_u16Passed   = 0U;
static u16  Global_u16Failed   = 0U;
static u16  Global_u16Skipped  = 0U;

static u8   Global_au8AutoPass[TA_AUTO_COUNT];
static u8   Global_u8AutoIndex = 0U;
static u8   Global_u8Step      = 0U;

static char Global_acLine[TA_LINE_MAX + 3U];
static u8   Global_u8LineLen   = 0U;
static u8   Global_u8CheckPass = 0U;

static const char * const *Global_ppcList = Global_apcBanner;
static u8   Global_u8ListCount = 0U;
static u8   Global_u8ListIndex = 0U;
static u8   Global_u8AskKind   = TA_KIND_NONE;
static u8   Global_u8AskNext   = ST_DONE;
static u8   Global_u8Answer    = TA_ANS_GO;
static u8   Global_u8TimedOut  = 0U;
static char Global_acInput[TA_INPUT_MAX + 1U];
static u8   Global_u8InputLen  = 0U;
static u8   Global_u8PrevCr    = 0U;

/*---------------------------------------------------------------------------
 * Local functions
 *-------------------------------------------------------------------------*/
static void TA_voidAutoChecks(void);
static void TA_voidRun(u32 Copy_u32Now);
static void TA_voidGoto(u8 Copy_u8State);
static void TA_voidTodo(const char * const *Copy_ppcLines, u8 Copy_u8Count, u8 Copy_u8Kind, u8 Copy_u8Next);
static void TA_voidNextStep(void);
static u8   TA_u8Evaluate(void);
static void TA_voidLineClear(void);
static void TA_voidLineChar(char Copy_cChar);
static void TA_voidLineText(const char *Copy_pcText);
static void TA_voidLineDec(u32 Copy_u32Value);
static u8   TA_u8LineSend(void);
static u8   TA_u8Print(const char *Copy_pcText);
static void TA_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText);
static u8   TA_u8CheckSend(void);
static void TA_voidLedTask(u32 Copy_u32Now);

int main(void)
{
    u32 Local_u32Now;

    /* No interrupt until every driver is initialised (PRIMASK = 0 after
       reset, [DS] 2.3.4 PRIMASK). */
    NVIC_voidDisableGlobal();
    CLK_voidInit();
    RELAY_voidInit();                 /* REQ SYS-02: right after the clock */
    LED_voidInit();
    DOORSW_voidInit();
    LM35_voidInit();
    BT_voidInit();
    UART_voidInit(UART_CH0);          /* test output only */
    APPLIANCE_voidInit();
    DOOR_voidInit();
    CLIMATE_voidInit();               /* bounded blocking LM35 seed */
    PROTO_voidInit();
    TA_voidAutoChecks();              /* PART G automatic checks, before APP tasks run */
    SYSTICK_voidInit();
    SCHED_voidInit(SYSTICK_u32GetTick());
    NVIC_voidEnableGlobal();

    for (;;)
    {
        Local_u32Now = SYSTICK_u32GetTick();
        if (SCHED_u8IsDue(SCHED_TASK_10MS, Local_u32Now) == SCHED_DUE)
        {
            DOOR_voidTask();
            PROTO_voidTask();
        }
        if (SCHED_u8IsDue(SCHED_TASK_100MS, Local_u32Now) == SCHED_DUE)
        {
            CLIMATE_voidSampleTask();
        }
        if (SCHED_u8IsDue(SCHED_TASK_1S, Local_u32Now) == SCHED_DUE)
        {
            CLIMATE_voidSecondTask();
            PROTO_voidSecondTask();
        }
        TA_voidRun(Local_u32Now);     /* manual-step state machine (UART0 only) */
    }
}

/*---------------------------------------------------------------------------
 * Automatic checks (T-APP-11, run before interrupts are enabled)
 *-------------------------------------------------------------------------*/
static void TA_voidAutoChecks(void)
{
    u8 Local_u8Ev = 0U;
    u8 Local_u8Door = DOOR_STATE_OPEN;
    u8 Local_u8Ok;

    /* T-APP-11 a) threshold around 30 C. */
    Local_u8Ok = (u8)((CLIMATE_u8IsAboveLimit(299, 30) == 0U) &&
                      (CLIMATE_u8IsAboveLimit(300, 30) == 0U) &&
                      (CLIMATE_u8IsAboveLimit(301, 30) == 1U) &&
                      (CLIMATE_u8IsAboveLimit(300, 30) == 0U));
    Global_au8AutoPass[0] = Local_u8Ok;

    /* T-APP-11 b) s32 extremes without s16 overflow (-32768 > -32770 is 1). */
    Local_u8Ok = (u8)((CLIMATE_u8IsAboveLimit(32767, 32767) == 0U) &&
                      (CLIMATE_u8IsAboveLimit(-32768, -3277) == 1U) &&
                      (CLIMATE_u8IsAboveLimit(-32768, -3276) == 0U) &&
                      (CLIMATE_u8IsAboveLimit(0, -1) == 1U));
    Global_au8AutoPass[1] = Local_u8Ok;

    /* T-APP-11 c) alarm events emitted only on state change. */
    Local_u8Ok = 1U;
    CLIMATE_voidSetLimit(-100);
    if ((CLIMATE_u8GetAlarmEvent(&Local_u8Ev) != 1U) || (Local_u8Ev != CLIMATE_ALARM_ON))
    {
        Local_u8Ok = 0U;
    }
    CLIMATE_voidSetLimit(-100);
    if (CLIMATE_u8GetAlarmEvent(&Local_u8Ev) != 0U)
    {
        Local_u8Ok = 0U;
    }
    CLIMATE_voidSetLimit(1000);
    if ((CLIMATE_u8GetAlarmEvent(&Local_u8Ev) != 1U) || (Local_u8Ev != CLIMATE_ALARM_OFF))
    {
        Local_u8Ok = 0U;
    }
    CLIMATE_voidSetLimit(1000);
    if (CLIMATE_u8GetAlarmEvent(&Local_u8Ev) != 0U)
    {
        Local_u8Ok = 0U;
    }
    CLIMATE_voidSetLimit(CLIMATE_DEFAULT_LIMIT_C);
    (void)CLIMATE_u8GetAlarmEvent(&Local_u8Ev);
    Global_au8AutoPass[2] = Local_u8Ok;

    /* T-APP-11 d) APPLIANCE init OFF and SetLamp ON/OFF. */
    Local_u8Ok = 1U;
    if ((APPLIANCE_u8GetLamp() != APPLIANCE_OFF) || (APPLIANCE_u8GetPlug() != APPLIANCE_OFF))
    {
        Local_u8Ok = 0U;
    }
    APPLIANCE_voidSetLamp(APPLIANCE_ON);
    if ((APPLIANCE_u8GetLamp() != APPLIANCE_ON) || (APPLIANCE_u8GetPlug() != APPLIANCE_OFF))
    {
        Local_u8Ok = 0U;
    }
    APPLIANCE_voidSetLamp(APPLIANCE_OFF);
    if ((APPLIANCE_u8GetLamp() != APPLIANCE_OFF) || (APPLIANCE_u8GetPlug() != APPLIANCE_OFF))
    {
        Local_u8Ok = 0U;
    }
    Global_au8AutoPass[3] = Local_u8Ok;

    /* T-APP-11 e) DOOR init UNKNOWN and no pending event. */
    Local_u8Ok = (u8)((DOOR_u8GetState() == DOOR_STATE_UNKNOWN) &&
                      (DOOR_u8GetEvent(&Local_u8Door) == 0U));
    Global_au8AutoPass[4] = Local_u8Ok;
}

/*---------------------------------------------------------------------------
 * Manual-step state machine (UART0 only, non-blocking)
 *-------------------------------------------------------------------------*/
static void TA_voidRun(u32 Copy_u32Now)
{
    u8   Local_u8Byte;
    char Local_acEcho[2];
    char Local_acTemp[FMT_TEMP_BUF_SIZE];

    Global_u32Now = Copy_u32Now;

    switch (Global_u8State)
    {
        case ST_BANNER:
            TA_voidTodo(Global_apcBanner, TA_COUNT(Global_apcBanner), TA_KIND_NONE, ST_AUTO);
            break;

        case ST_AUTO:
            if (Global_u8AutoIndex < TA_AUTO_COUNT)
            {
                TA_voidCheckStart(Global_au8AutoPass[Global_u8AutoIndex],
                                  Global_apcAutoLabel[Global_u8AutoIndex]);
                if (TA_u8CheckSend() != 0U)
                {
                    Global_u8AutoIndex++;
                }
            }
            else
            {
                Global_u8Step = 0U;
                TA_voidGoto(ST_STEP_ROOM);
            }
            break;

        case ST_STEP_ROOM:
            Global_u8TimedOut = 0U;
            if (Global_astSteps[Global_u8Step].u8ShowRoom != 0U)
            {
                (void)FMT_u8TempX10ToText(CLIMATE_s16GetTempX10(), Local_acTemp);
                TA_voidLineClear();
                TA_voidLineText("room now: ");
                TA_voidLineText(Local_acTemp);
                TA_voidLineText(" C");
                if (TA_u8LineSend() != 0U)
                {
                    TA_voidGoto(ST_STEP_TODO);
                }
            }
            else
            {
                TA_voidGoto(ST_STEP_TODO);
            }
            break;

        case ST_STEP_TODO:
            TA_voidTodo(Global_astSteps[Global_u8Step].ppcTodo,
                        Global_astSteps[Global_u8Step].u8TodoCount,
                        TA_KIND_GATE,
                        ST_STEP_ASK);
            break;

        case ST_STEP_ASK:
            TA_voidTodo(&Global_apcPrompt[TA_KIND_YESNO], 0U, TA_KIND_YESNO, ST_STEP_CHECK);
            break;

        case ST_STEP_CHECK:
            if (Global_u8TimedOut != 0U)
            {
                TA_voidCheckStart(0U, Global_astSteps[Global_u8Step].pcCheck);
                TA_voidLineText(" (timeout 60 s)");
            }
            else
            {
                TA_voidCheckStart((u8)(Global_u8Answer == TA_ANS_YES),
                                  Global_astSteps[Global_u8Step].pcCheck);
            }
            if (TA_u8CheckSend() != 0U)
            {
                TA_voidNextStep();
            }
            break;

        case ST_T12:
            if (TA_u8Print("T-APP-12: build test_app and app -> 0 errors, 0 warnings (PC step, not counted)") != 0U)
            {
                TA_voidGoto(ST_SUMMARY);
            }
            break;

        case ST_SUMMARY:
            TA_voidLineClear();
            TA_voidLineText("SUMMARY: ");
            TA_voidLineDec(Global_u16Passed);
            TA_voidLineText(" passed, ");
            TA_voidLineDec(Global_u16Failed);
            TA_voidLineText(" failed, ");
            TA_voidLineDec(Global_u16Skipped);
            TA_voidLineText(" skipped");
            if (TA_u8LineSend() != 0U)
            {
                TA_voidGoto(((Global_u16Failed != 0U) || (Global_u16Skipped != 0U)) ? ST_NOT_DONE : ST_DONE);
            }
            break;

        case ST_NOT_DONE:
            if (TA_u8Print("APP layer not done yet: fix the failures and run the skipped steps.") != 0U)
            {
                TA_voidGoto(ST_DONE);
            }
            break;

        case ST_TODO_LINES:
            if (Global_u8ListIndex < Global_u8ListCount)
            {
                if (TA_u8Print(Global_ppcList[Global_u8ListIndex]) != 0U)
                {
                    Global_u8ListIndex++;
                }
            }
            else if (Global_u8AskKind == TA_KIND_NONE)
            {
                TA_voidGoto(Global_u8AskNext);
            }
            else
            {
                TA_voidGoto(ST_ASK_PROMPT);
            }
            break;

        case ST_ASK_PROMPT:
            if (TA_u8Print(Global_apcPrompt[Global_u8AskKind]) != 0U)
            {
                while (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK)
                {
                }
                Global_u8InputLen = 0U;
                TA_voidGoto(ST_ASK_INPUT);
            }
            break;

        case ST_ASK_INPUT:
            while ((Global_u8State == ST_ASK_INPUT) && (UART_u8ReceiveByte(UART_CH0, &Local_u8Byte) == UART_OK))
            {
                Local_acEcho[1] = '\0';
                if ((Local_u8Byte == (u8)'\n') && (Global_u8PrevCr != 0U))
                {
                    Global_u8PrevCr = 0U;
                }
                else if ((Local_u8Byte == (u8)'\r') || (Local_u8Byte == (u8)'\n'))
                {
                    Global_u8PrevCr = (u8)(Local_u8Byte == (u8)'\r');
                    Global_acInput[Global_u8InputLen] = '\0';
                    Global_u8Answer = TA_u8Evaluate();
                    if (Global_u8Answer == TA_ANS_INVALID)
                    {
                        TA_voidGoto(ST_ASK_RETRY);
                    }
                    else if (Global_u8Answer != TA_ANS_IGNORE)
                    {
                        TA_voidGoto(ST_ASK_EOL);
                    }
                    else
                    {
                    }
                }
                else if (((Local_u8Byte == 0x08U) || (Local_u8Byte == 0x7FU)) && (Global_u8InputLen > 0U))
                {
                    Global_u8PrevCr = 0U;
                    Global_u8InputLen--;
                    (void)UART_u8SendString(UART_CH0, "\b \b");
                }
                else if ((Local_u8Byte >= 0x20U) && (Local_u8Byte <= 0x7EU) && (Global_u8InputLen < TA_INPUT_MAX))
                {
                    Global_u8PrevCr = 0U;
                    Global_acInput[Global_u8InputLen] = (char)Local_u8Byte;
                    Global_u8InputLen++;
                    Local_acEcho[0] = (char)Local_u8Byte;
                    (void)UART_u8SendString(UART_CH0, Local_acEcho);
                }
                else
                {
                }
            }
            if ((Global_u8State == ST_ASK_INPUT) && (Global_u8AskKind == TA_KIND_YESNO) &&
                ((Global_u32Now - Global_u32T0) >= TA_TIMEOUT_MS))
            {
                Global_u8TimedOut = 1U;
                TA_voidGoto(ST_ASK_TIMEOUT_EOL);
            }
            break;

        case ST_ASK_RETRY:
            if (TA_u8Print("") != 0U)
            {
                Global_u8InputLen = 0U;
                TA_voidGoto(ST_ASK_PROMPT);
            }
            break;

        case ST_ASK_EOL:
            if (TA_u8Print("") != 0U)
            {
                if (Global_u8Answer == TA_ANS_SKIP)
                {
                    TA_voidGoto(ST_SKIP);
                }
                else
                {
                    if (Global_u8AskKind == TA_KIND_GATE)
                    {
                        Global_u32T0 = Global_u32Now;
                    }
                    TA_voidGoto(Global_u8AskNext);
                }
            }
            break;

        case ST_ASK_TIMEOUT_EOL:
            if (TA_u8Print("") != 0U)
            {
                TA_voidGoto(Global_u8AskNext);
            }
            break;

        case ST_SKIP:
            TA_voidLineClear();
            TA_voidLineText("[SKIP] ");
            TA_voidLineText(Global_astSteps[Global_u8Step].pcCheck);
            TA_voidLineText(" (skipped at the prompt)");
            if (TA_u8LineSend() != 0U)
            {
                Global_u16Skipped++;
                TA_voidNextStep();
            }
            break;

        case ST_DONE:
            break;

        default:
            TA_voidGoto(ST_DONE);
            break;
    }

    TA_voidLedTask(Copy_u32Now);
}

/*---------------------------------------------------------------------------
 * Step sequencing and prompt evaluation
 *-------------------------------------------------------------------------*/
static void TA_voidGoto(u8 Copy_u8State)
{
    Global_u8State = Copy_u8State;
}

static void TA_voidTodo(const char * const *Copy_ppcLines, u8 Copy_u8Count, u8 Copy_u8Kind, u8 Copy_u8Next)
{
    Global_ppcList     = Copy_ppcLines;
    Global_u8ListCount = Copy_u8Count;
    Global_u8ListIndex = 0U;
    Global_u8AskKind   = Copy_u8Kind;
    Global_u8AskNext   = Copy_u8Next;
    TA_voidGoto(ST_TODO_LINES);
}

static void TA_voidNextStep(void)
{
    Global_u8Step++;
    if (Global_u8Step >= TA_MANUAL_COUNT)
    {
        TA_voidGoto(ST_T12);
    }
    else
    {
        TA_voidGoto(ST_STEP_ROOM);
    }
}

static u8 TA_u8Evaluate(void)
{
    u8   Local_u8Answer = TA_ANS_INVALID;
    char Local_cFirst   = Global_acInput[0];

    if (Global_u8InputLen == 0U)
    {
        if (Global_u8AskKind == TA_KIND_GATE)
        {
            Local_u8Answer = TA_ANS_GO;
        }
        else
        {
            Local_u8Answer = TA_ANS_IGNORE;
        }
    }
    else if ((Global_u8InputLen == 1U) && ((Local_cFirst == 's') || (Local_cFirst == 'S')))
    {
        Local_u8Answer = TA_ANS_SKIP;
    }
    else if (Global_u8AskKind == TA_KIND_GATE)
    {
        Local_u8Answer = TA_ANS_GO;
    }
    else if ((Global_u8InputLen == 1U) && ((Local_cFirst == 'y') || (Local_cFirst == 'Y')))
    {
        Local_u8Answer = TA_ANS_YES;
    }
    else if ((Global_u8InputLen == 1U) && ((Local_cFirst == 'n') || (Local_cFirst == 'N')))
    {
        Local_u8Answer = TA_ANS_NO;
    }
    else
    {
    }

    return Local_u8Answer;
}

/*---------------------------------------------------------------------------
 * Output pacing helpers (UART0 only)
 *-------------------------------------------------------------------------*/
static void TA_voidLineClear(void)
{
    Global_u8LineLen = 0U;
    Global_acLine[0] = '\0';
}

static void TA_voidLineChar(char Copy_cChar)
{
    if (Global_u8LineLen < TA_LINE_MAX)
    {
        Global_acLine[Global_u8LineLen] = Copy_cChar;
        Global_u8LineLen++;
        Global_acLine[Global_u8LineLen] = '\0';
    }
}

static void TA_voidLineText(const char *Copy_pcText)
{
    while ((*Copy_pcText != '\0') && (Global_u8LineLen < TA_LINE_MAX))
    {
        Global_acLine[Global_u8LineLen] = *Copy_pcText;
        Global_u8LineLen++;
        Copy_pcText++;
    }
    Global_acLine[Global_u8LineLen] = '\0';
}

static void TA_voidLineDec(u32 Copy_u32Value)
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
        TA_voidLineChar(Local_acDigits[Local_u8Count]);
    }
}

static u8 TA_u8LineSend(void)
{
    Global_acLine[Global_u8LineLen]      = '\r';
    Global_acLine[Global_u8LineLen + 1U] = '\n';
    Global_acLine[Global_u8LineLen + 2U] = '\0';
    return (u8)(UART_u8SendString(UART_CH0, Global_acLine) == UART_OK);
}

static u8 TA_u8Print(const char *Copy_pcText)
{
    TA_voidLineClear();
    TA_voidLineText(Copy_pcText);
    return TA_u8LineSend();
}

static void TA_voidCheckStart(u8 Copy_u8Pass, const char *Copy_pcText)
{
    Global_u8CheckPass = Copy_u8Pass;
    TA_voidLineClear();
    TA_voidLineText((Copy_u8Pass != 0U) ? "[PASS] " : "[FAIL] ");
    TA_voidLineText(Copy_pcText);
}

static u8 TA_u8CheckSend(void)
{
    u8 Local_u8Sent = TA_u8LineSend();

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
 * Status LED (leaves LED_BLUE untouched for PROTO's 1 s heartbeat)
 *-------------------------------------------------------------------------*/
static void TA_voidLedTask(u32 Copy_u32Now)
{
    u32 Local_u32Phase;

    if (Global_u8State != ST_DONE)
    {
        LED_voidSet(LED_RED,   LED_OFF);
        LED_voidSet(LED_GREEN, LED_OFF);
    }
    else if (Global_u16Failed != 0U)
    {
        Local_u32Phase = (Copy_u32Now / TA_BLINK_FAIL_MS) % 2UL;
        LED_voidSet(LED_GREEN, LED_OFF);
        LED_voidSet(LED_RED,   (Local_u32Phase == 0UL) ? LED_ON : LED_OFF);
    }
    else if (Global_u16Skipped != 0U)
    {
        Local_u32Phase = (Copy_u32Now / TA_BLINK_SKIP_MS) % 2UL;
        LED_voidSet(LED_RED,   LED_OFF);
        LED_voidSet(LED_GREEN, (Local_u32Phase == 0UL) ? LED_ON : LED_OFF);
    }
    else
    {
        LED_voidSet(LED_RED,   LED_OFF);
        LED_voidSet(LED_GREEN, LED_ON);
    }
}

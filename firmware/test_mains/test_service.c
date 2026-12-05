/******************************************************************************
 * File   : test_service.c
 * Layer  : Test program (SERVICE layer, docs/test_plan.md section 3)
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Automatic bench test of RINGBUF and every SERVICE module
 *          (SCHED, CMD, MAVG, FMT), steps T-SRV-01 ... T-SRV-09.
 *          Runs all 64 checks from the super-loop (one check per pass,
 *          timed only for the LED heartbeat).
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port only (no external parts).
 * Wiring : None.
 * Terminal: LaunchPad virtual COM port (COM9), 115200 8N1 (PuTTY).
 * Expect : Banner "test_service - SERVICE layer test (T-SRV-01..09)", blank
 *          line, one "[PASS] <MODULE>: <what>" line per check (64 total),
 *          "[INFO] T-SRV-09: ..." (not counted), and final line
 *          "SUMMARY: 64 passed, 0 failed".
 *          LED: blue toggles every 250 ms while running; at the end solid
 *          green if 0 failed, otherwise red toggling every 100 ms.
 *
 * Output pacing (so the test's own output can never fill the UART0 TX ring
 * and look like a driver failure): every line is built whole in one buffer
 * and queued with UART_u8SendString, which queues all of it or nothing. A
 * check is run once and its line is stored; on UART_BUSY the same line is
 * tried again in the next loop pass while the TX interrupt drains the ring,
 * without re-running the check or counting it twice. A check is counted
 * (pass or fail) only when its line was queued. Lines stay under 100 chars,
 * below the 128-byte UART0 TX ring.
 *****************************************************************************/

#include "std_types.h"
#include "CLK.h"
#include "NVIC.h"
#include "SYSTICK.h"
#include "UART.h"
#include "LED.h"
#include "RINGBUF.h"
#include "SCHED_cfg.h"
#include "SCHED.h"
#include "CMD.h"
#include "MAVG.h"
#include "FMT.h"

/*---------------------------------------------------------------------------
 * Configuration and check indices
 *-------------------------------------------------------------------------*/
#define TS_LINE_MAX             100U
#define TS_RING_CAP             8U
#define TS_RING_WRAP_COUNT      300U
#define TS_SCHED_TICKS          3000UL
#define TS_SCHED_WRAP_START     0xFFFFFC18UL
#define TS_CMD_31_TAIL          25U
#define TS_CMD_32_LEN           32U
#define TS_CMD_40_LEN           40U
#define TS_BLINK_RUN_MS         250UL
#define TS_BLINK_FAIL_MS        100UL

#define TS_ST_BANNER            0U
#define TS_ST_BLANK             1U
#define TS_ST_CHECKS            2U
#define TS_ST_INFO              3U
#define TS_ST_SUMMARY           4U
#define TS_ST_DONE              5U

#define TS_CHECK_RING_PUSH8     0U
#define TS_CHECK_RING_FULL      1U
#define TS_CHECK_RING_CNTFREE   2U
#define TS_CHECK_RING_POP8      3U
#define TS_CHECK_RING_WRAP      4U
#define TS_CHECK_SCHED_10MS     5U
#define TS_CHECK_SCHED_100MS    6U
#define TS_CHECK_SCHED_1S       7U
#define TS_CHECK_SCHED_W10MS    8U
#define TS_CHECK_SCHED_W100MS   9U
#define TS_CHECK_SCHED_W1S      10U
#define TS_CHECK_SCHED_INV      11U
#define TS_CHECK_CMD_VALID_0    12U
#define TS_CHECK_CMD_VALID_N    11U
#define TS_CHECK_CMD_CRLF       23U
#define TS_CHECK_CMD_LF_EMPTY   24U
#define TS_CHECK_CMD_CRLF_EMPTY 25U
#define TS_CHECK_CMD_CR_ONLY    26U
#define TS_CHECK_CMD_31         27U
#define TS_CHECK_CMD_INV_0      28U
#define TS_CHECK_CMD_INV_N      13U
#define TS_CHECK_CMD_OVF40      41U
#define TS_CHECK_CMD_OVF32      42U
#define TS_CHECK_MAVG_EMPTY     43U
#define TS_CHECK_MAVG_FULL      44U
#define TS_CHECK_MAVG_SLIDE     45U
#define TS_CHECK_MAVG_TRUNC_POS 46U
#define TS_CHECK_MAVG_TRUNC_NEG 47U
#define TS_CHECK_MAVG_NEG       48U
#define TS_CHECK_FMT_TEMP_0     49U
#define TS_CHECK_FMT_TEMP_N     10U
#define TS_CHECK_FMT_S16_0      59U
#define TS_CHECK_FMT_S16_N      5U
#define TS_TOTAL_CHECKS         64U

typedef struct
{
    const char *pcLine;
    u8          u8Type;
    s16         s16Value;
} TS_CmdCase_t;

typedef struct
{
    s16         s16Value;
    const char *pcExpected;
    u8          u8Len;
} TS_FmtCase_t;

/*---------------------------------------------------------------------------
 * Test vectors (flash)
 *-------------------------------------------------------------------------*/
static const TS_CmdCase_t Global_astCmdValid[TS_CHECK_CMD_VALID_N] =
{
    { "LAMP:1",       CMD_LAMP,   1              },
    { "LAMP:0",       CMD_LAMP,   0              },
    { "PLUG:1",       CMD_PLUG,   1              },
    { "PLUG:0",       CMD_PLUG,   0              },
    { "LIMIT:30",     CMD_LIMIT,  30             },
    { "LIMIT:-5",     CMD_LIMIT,  -5             },
    { "LIMIT:0",      CMD_LIMIT,  0              },
    { "LIMIT:32767",  CMD_LIMIT,  32767          },
    { "LIMIT:-32768", CMD_LIMIT,  (-32767 - 1)   },
    { "LIMIT:007",    CMD_LIMIT,  7              },
    { "STATUS?",      CMD_STATUS, 0              }
};

static const char * const Global_apcCmdInvalid[TS_CHECK_CMD_INV_N] =
{
    "lamp:1",
    "LAMP:2",
    "LAMP: 1",
    "LAMP:10",
    "LIMIT:",
    "LIMIT:abc",
    "LIMIT:+5",
    "LIMIT:32768",
    "LIMIT:-32769",
    "LIMIT:1.5",
    "LIMIT:123456",
    "STATUS",
    "HELLO"
};

static const TS_FmtCase_t Global_astFmtTemp[TS_CHECK_FMT_TEMP_N] =
{
    { 275,            "27.5",    4U },
    { 90,             "9.0",     3U },
    { 0,              "0.0",     3U },
    { -4,             "-0.4",    4U },
    { -123,           "-12.3",   5U },
    { 1500,           "150.0",   5U },
    { 5,              "0.5",     3U },
    { -10,            "-1.0",    4U },
    { 32767,          "3276.7",  6U },
    { (-32767 - 1),   "-3276.8", 7U }
};

static const TS_FmtCase_t Global_astFmtS16[TS_CHECK_FMT_S16_N] =
{
    { (-32767 - 1),   "-32768",  6U },
    { 32767,          "32767",   5U },
    { 0,              "0",       1U },
    { -5,             "-5",      2U },
    { 100,            "100",     3U }
};

/*---------------------------------------------------------------------------
 * State (main loop only)
 *-------------------------------------------------------------------------*/
static u8   Global_u8State       = TS_ST_BANNER;
static u8   Global_u8CheckIndex  = 0U;
static u8   Global_u8LinePending = 0U;
static u8   Global_u8CheckPass   = 0U;
static u16  Global_u16Passed     = 0U;
static u16  Global_u16Failed     = 0U;

static char Global_acLine[TS_LINE_MAX + 3U];
static u8   Global_u8LineLen     = 0U;

/* Shared RINGBUF instance for sequential T-SRV-01 checks. */
static RINGBUF_t   Global_stRing;
static volatile u8 Global_au8RingStore[TS_RING_CAP];

/*---------------------------------------------------------------------------
 * Local output and comparison helpers (FMT is under test, not used here)
 *-------------------------------------------------------------------------*/
static void TS_voidLineClear(void)
{
    Global_u8LineLen = 0U;
    Global_acLine[0] = '\0';
}

static void TS_voidLineChar(char Copy_cChar)
{
    if (Global_u8LineLen < TS_LINE_MAX)
    {
        Global_acLine[Global_u8LineLen] = Copy_cChar;
        Global_u8LineLen++;
        Global_acLine[Global_u8LineLen] = '\0';
    }
}

static void TS_voidLineText(const char *Copy_pcText)
{
    while ((*Copy_pcText != '\0') && (Global_u8LineLen < TS_LINE_MAX))
    {
        Global_acLine[Global_u8LineLen] = *Copy_pcText;
        Global_u8LineLen++;
        Copy_pcText++;
    }
    Global_acLine[Global_u8LineLen] = '\0';
}

static void TS_voidLineU32(u32 Copy_u32Value)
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
        TS_voidLineChar(Local_acDigits[Local_u8Count]);
    }
}

static void TS_voidLineS32(s32 Copy_s32Value)
{
    u32 Local_u32Abs;

    if (Copy_s32Value < 0L)
    {
        TS_voidLineChar('-');
        Local_u32Abs = (u32)(-Copy_s32Value);
    }
    else
    {
        Local_u32Abs = (u32)Copy_s32Value;
    }
    TS_voidLineU32(Local_u32Abs);
}

static u8 TS_u8LineSend(void)
{
    Global_acLine[Global_u8LineLen]      = '\r';
    Global_acLine[Global_u8LineLen + 1U] = '\n';
    Global_acLine[Global_u8LineLen + 2U] = '\0';
    return (u8)(UART_u8SendString(UART_CH0, Global_acLine) == UART_OK);
}

static u8 TS_u8PrintLine(const char *Copy_pcText)
{
    if (Global_u8LinePending == 0U)
    {
        TS_voidLineClear();
        TS_voidLineText(Copy_pcText);
        Global_u8LinePending = 1U;
    }
    if (TS_u8LineSend() != 0U)
    {
        Global_u8LinePending = 0U;
        return 1U;
    }
    return 0U;
}

static void TS_voidReportPass(const char *Copy_pcModule, const char *Copy_pcWhat)
{
    Global_u8CheckPass = 1U;
    TS_voidLineClear();
    TS_voidLineText("[PASS] ");
    TS_voidLineText(Copy_pcModule);
    TS_voidLineText(": ");
    TS_voidLineText(Copy_pcWhat);
}

static void TS_voidReportFailS32(const char *Copy_pcModule, const char *Copy_pcWhat,
                                s32 Copy_s32Got, s32 Copy_s32Expected)
{
    Global_u8CheckPass = 0U;
    TS_voidLineClear();
    TS_voidLineText("[FAIL] ");
    TS_voidLineText(Copy_pcModule);
    TS_voidLineText(": ");
    TS_voidLineText(Copy_pcWhat);
    TS_voidLineText(" (got ");
    TS_voidLineS32(Copy_s32Got);
    TS_voidLineText(", expected ");
    TS_voidLineS32(Copy_s32Expected);
    TS_voidLineText(")");
}

static void TS_voidReportFailStr(const char *Copy_pcModule, const char *Copy_pcWhat,
                                const char *Copy_pcGot, const char *Copy_pcExpected)
{
    Global_u8CheckPass = 0U;
    TS_voidLineClear();
    TS_voidLineText("[FAIL] ");
    TS_voidLineText(Copy_pcModule);
    TS_voidLineText(": ");
    TS_voidLineText(Copy_pcWhat);
    TS_voidLineText(" (got ");
    TS_voidLineText(Copy_pcGot);
    TS_voidLineText(", expected ");
    TS_voidLineText(Copy_pcExpected);
    TS_voidLineText(")");
}

static u8 TS_u8StrEqual(const char *Copy_pcA, const char *Copy_pcB)
{
    u8 Local_u8Idx = 0U;

    while ((Copy_pcA[Local_u8Idx] != '\0') && (Copy_pcB[Local_u8Idx] != '\0'))
    {
        if (Copy_pcA[Local_u8Idx] != Copy_pcB[Local_u8Idx])
        {
            return 0U;
        }
        Local_u8Idx++;
    }
    return (u8)(Copy_pcA[Local_u8Idx] == Copy_pcB[Local_u8Idx]);
}

/*---------------------------------------------------------------------------
 * T-SRV-01 .. T-SRV-08 check implementations
 *-------------------------------------------------------------------------*/
static void TS_voidCheckRingbuf(u8 Copy_u8Index)
{
    u8  Local_u8Idx;
    u8  Local_u8Byte;
    u8  Local_u8Status;
    u8  Local_u8Cnt;
    u8  Local_u8Free;
    u16 Local_u16Iter;

    if (Copy_u8Index == TS_CHECK_RING_PUSH8)
    {
        RINGBUF_voidInit(&Global_stRing, Global_au8RingStore, TS_RING_CAP);
        for (Local_u8Idx = 0U; Local_u8Idx < TS_RING_CAP; Local_u8Idx++)
        {
            Local_u8Status = RINGBUF_u8Push(&Global_stRing, (u8)(0x10U + Local_u8Idx));
            if (Local_u8Status != RINGBUF_OK)
            {
                TS_voidReportFailS32("RINGBUF", "8 pushes", (s32)Local_u8Status, (s32)RINGBUF_OK);
                return;
            }
        }
        TS_voidReportPass("RINGBUF", "8 pushes OK");
    }
    else if (Copy_u8Index == TS_CHECK_RING_FULL)
    {
        Local_u8Status = RINGBUF_u8Push(&Global_stRing, 0x99U);
        if (Local_u8Status == RINGBUF_FULL)
        {
            TS_voidReportPass("RINGBUF", "9th push returns RINGBUF_FULL");
        }
        else
        {
            TS_voidReportFailS32("RINGBUF", "9th push", (s32)Local_u8Status, (s32)RINGBUF_FULL);
        }
    }
    else if (Copy_u8Index == TS_CHECK_RING_CNTFREE)
    {
        Local_u8Cnt  = RINGBUF_u8GetCount(&Global_stRing);
        Local_u8Free = RINGBUF_u8GetFree(&Global_stRing);
        if ((Local_u8Cnt == TS_RING_CAP) && (Local_u8Free == 0U))
        {
            TS_voidReportPass("RINGBUF", "full ring count 8 and free 0");
        }
        else
        {
            TS_voidReportFailS32("RINGBUF", "count/free", (s32)Local_u8Cnt, (s32)TS_RING_CAP);
        }
    }
    else if (Copy_u8Index == TS_CHECK_RING_POP8)
    {
        for (Local_u8Idx = 0U; Local_u8Idx < TS_RING_CAP; Local_u8Idx++)
        {
            Local_u8Status = RINGBUF_u8Pop(&Global_stRing, &Local_u8Byte);
            if ((Local_u8Status != RINGBUF_OK) || (Local_u8Byte != (u8)(0x10U + Local_u8Idx)))
            {
                TS_voidReportFailS32("RINGBUF", "8 pops order", (s32)Local_u8Byte,
                                     (s32)(0x10U + Local_u8Idx));
                return;
            }
        }
        Local_u8Status = RINGBUF_u8Pop(&Global_stRing, &Local_u8Byte);
        if (Local_u8Status == RINGBUF_EMPTY)
        {
            TS_voidReportPass("RINGBUF", "8 pops in order then RINGBUF_EMPTY");
        }
        else
        {
            TS_voidReportFailS32("RINGBUF", "9th pop", (s32)Local_u8Status, (s32)RINGBUF_EMPTY);
        }
    }
    else
    {
        RINGBUF_voidInit(&Global_stRing, Global_au8RingStore, TS_RING_CAP);
        for (Local_u16Iter = 0U; Local_u16Iter < TS_RING_WRAP_COUNT; Local_u16Iter++)
        {
            Local_u8Status = RINGBUF_u8Push(&Global_stRing, (u8)(Local_u16Iter & 0xFFU));
            if (Local_u8Status != RINGBUF_OK)
            {
                TS_voidReportFailS32("RINGBUF", "wrap push", (s32)Local_u8Status, (s32)RINGBUF_OK);
                return;
            }
            Local_u8Status = RINGBUF_u8Pop(&Global_stRing, &Local_u8Byte);
            if ((Local_u8Status != RINGBUF_OK) || (Local_u8Byte != (u8)(Local_u16Iter & 0xFFU)))
            {
                TS_voidReportFailS32("RINGBUF", "wrap pop", (s32)Local_u8Byte,
                                     (s32)(Local_u16Iter & 0xFFU));
                return;
            }
        }
        TS_voidReportPass("RINGBUF", "wrap-around 300 bytes pushed/popped");
    }
}

static u32 TS_u32CountSchedDue(u32 Copy_u32Start, u8 Copy_u8Task)
{
    u32 Local_u32Offset;
    u32 Local_u32Due = 0UL;

    SCHED_voidInit(Copy_u32Start);
    for (Local_u32Offset = 1UL; Local_u32Offset <= TS_SCHED_TICKS; Local_u32Offset++)
    {
        if (SCHED_u8IsDue(Copy_u8Task, Copy_u32Start + Local_u32Offset) == SCHED_DUE)
        {
            Local_u32Due++;
        }
    }
    return Local_u32Due;
}

static void TS_voidCheckSched(u8 Copy_u8Index)
{
    u32 Local_u32Due;
    u8  Local_u8Due;

    if (Copy_u8Index == TS_CHECK_SCHED_10MS)
    {
        Local_u32Due = TS_u32CountSchedDue(0UL, SCHED_TASK_10MS);
        if (Local_u32Due == 300UL)
        {
            TS_voidReportPass("SCHED", "0..3000 ms task 10 ms -> 300 due");
        }
        else
        {
            TS_voidReportFailS32("SCHED", "10 ms count", (s32)Local_u32Due, 300L);
        }
    }
    else if (Copy_u8Index == TS_CHECK_SCHED_100MS)
    {
        Local_u32Due = TS_u32CountSchedDue(0UL, SCHED_TASK_100MS);
        if (Local_u32Due == 30UL)
        {
            TS_voidReportPass("SCHED", "0..3000 ms task 100 ms -> 30 due");
        }
        else
        {
            TS_voidReportFailS32("SCHED", "100 ms count", (s32)Local_u32Due, 30L);
        }
    }
    else if (Copy_u8Index == TS_CHECK_SCHED_1S)
    {
        Local_u32Due = TS_u32CountSchedDue(0UL, SCHED_TASK_1S);
        if (Local_u32Due == 3UL)
        {
            TS_voidReportPass("SCHED", "0..3000 ms task 1 s -> 3 due");
        }
        else
        {
            TS_voidReportFailS32("SCHED", "1 s count", (s32)Local_u32Due, 3L);
        }
    }
    else if (Copy_u8Index == TS_CHECK_SCHED_W10MS)
    {
        Local_u32Due = TS_u32CountSchedDue(TS_SCHED_WRAP_START, SCHED_TASK_10MS);
        if (Local_u32Due == 300UL)
        {
            TS_voidReportPass("SCHED", "u32 wrap task 10 ms -> 300 due");
        }
        else
        {
            TS_voidReportFailS32("SCHED", "wrap 10 ms", (s32)Local_u32Due, 300L);
        }
    }
    else if (Copy_u8Index == TS_CHECK_SCHED_W100MS)
    {
        Local_u32Due = TS_u32CountSchedDue(TS_SCHED_WRAP_START, SCHED_TASK_100MS);
        if (Local_u32Due == 30UL)
        {
            TS_voidReportPass("SCHED", "u32 wrap task 100 ms -> 30 due");
        }
        else
        {
            TS_voidReportFailS32("SCHED", "wrap 100 ms", (s32)Local_u32Due, 30L);
        }
    }
    else if (Copy_u8Index == TS_CHECK_SCHED_W1S)
    {
        Local_u32Due = TS_u32CountSchedDue(TS_SCHED_WRAP_START, SCHED_TASK_1S);
        if (Local_u32Due == 3UL)
        {
            TS_voidReportPass("SCHED", "u32 wrap task 1 s -> 3 due");
        }
        else
        {
            TS_voidReportFailS32("SCHED", "wrap 1 s", (s32)Local_u32Due, 3L);
        }
    }
    else
    {
        SCHED_voidInit(0UL);
        Local_u8Due = SCHED_u8IsDue(SCHED_TASK_COUNT, 5000UL);
        if (Local_u8Due == SCHED_NOT_DUE)
        {
            TS_voidReportPass("SCHED", "invalid task 3 -> SCHED_NOT_DUE");
        }
        else
        {
            TS_voidReportFailS32("SCHED", "invalid task", (s32)Local_u8Due, (s32)SCHED_NOT_DUE);
        }
    }
}

/* Feed Copy_pcStr (no '\n') into CMD; return 1U if no byte produced READY. */
static u8 TS_u8FeedBytesExpectNoReady(const char *Copy_pcStr)
{
    u8 Local_u8Idx = 0U;

    while (Copy_pcStr[Local_u8Idx] != '\0')
    {
        if (CMD_u8PutChar((u8)Copy_pcStr[Local_u8Idx]) != CMD_NO_LINE)
        {
            return 0U;
        }
        Local_u8Idx++;
    }
    return 1U;
}

static const char *TS_pcCmdTypeName(u8 Copy_u8Type)
{
    switch (Copy_u8Type)
    {
        case CMD_LAMP:   return "LAMP";
        case CMD_PLUG:   return "PLUG";
        case CMD_LIMIT:  return "LIMIT";
        case CMD_STATUS: return "STATUS";
        default:         return "INVALID";
    }
}

static void TS_voidCheckCmdValid(u8 Copy_u8CaseIdx)
{
    const TS_CmdCase_t *Local_pstCase = &Global_astCmdValid[Copy_u8CaseIdx];
    CMD_t               Local_stCmd;
    u8                  Local_u8Ready;

    CMD_voidInit();
    if (TS_u8FeedBytesExpectNoReady(Local_pstCase->pcLine) == 0U)
    {
        TS_voidReportFailS32("CMD", Local_pstCase->pcLine, 1L, 0L);
        return;
    }

    Local_u8Ready = CMD_u8PutChar((u8)'\n');
    if (Local_u8Ready != CMD_LINE_READY)
    {
        TS_voidReportFailS32("CMD", Local_pstCase->pcLine, (s32)Local_u8Ready, (s32)CMD_LINE_READY);
        return;
    }

    CMD_voidParse(&Local_stCmd);
    if ((Local_stCmd.u8Type == Local_pstCase->u8Type) &&
        (Local_stCmd.s16Value == Local_pstCase->s16Value) &&
        (TS_u8StrEqual(Local_stCmd.acText, Local_pstCase->pcLine) != 0U))
    {
        Global_u8CheckPass = 1U;
        TS_voidLineClear();
        TS_voidLineText("[PASS] CMD: \"");
        TS_voidLineText(Local_pstCase->pcLine);
        TS_voidLineText("\" -> ");
        TS_voidLineText(TS_pcCmdTypeName(Local_stCmd.u8Type));
        TS_voidLineText(" ");
        TS_voidLineS32((s32)Local_stCmd.s16Value);
    }
    else if (Local_stCmd.u8Type != Local_pstCase->u8Type)
    {
        TS_voidReportFailS32("CMD", Local_pstCase->pcLine, (s32)Local_stCmd.u8Type,
                             (s32)Local_pstCase->u8Type);
    }
    else if (Local_stCmd.s16Value != Local_pstCase->s16Value)
    {
        TS_voidReportFailS32("CMD", Local_pstCase->pcLine, (s32)Local_stCmd.s16Value,
                             (s32)Local_pstCase->s16Value);
    }
    else
    {
        TS_voidReportFailStr("CMD", "acText", Local_stCmd.acText, Local_pstCase->pcLine);
    }
}

static void TS_voidCheckCmdEndings(u8 Copy_u8Index)
{
    CMD_t Local_stCmd;
    u8    Local_u8Idx;
    u8    Local_u8Ready;
    char  Local_acMaxLine[CMD_LINE_SIZE];

    CMD_voidInit();
    if (Copy_u8Index == TS_CHECK_CMD_CRLF)
    {
        if (TS_u8FeedBytesExpectNoReady("LAMP:1\r") == 0U)
        {
            TS_voidReportFailS32("CMD", "LAMP:1\\r\\n early", 1L, 0L);
            return;
        }
        Local_u8Ready = CMD_u8PutChar((u8)'\n');
        CMD_voidParse(&Local_stCmd);
        if ((Local_u8Ready == CMD_LINE_READY) && (Local_stCmd.u8Type == CMD_LAMP) &&
            (Local_stCmd.s16Value == 1) && (TS_u8StrEqual(Local_stCmd.acText, "LAMP:1") != 0U))
        {
            TS_voidReportPass("CMD", "\"LAMP:1\\r\\n\" -> LAMP 1, acText \"LAMP:1\"");
        }
        else
        {
            TS_voidReportFailS32("CMD", "LAMP:1\\r\\n", (s32)Local_stCmd.u8Type, (s32)CMD_LAMP);
        }
    }
    else if (Copy_u8Index == TS_CHECK_CMD_LF_EMPTY)
    {
        Local_u8Ready = CMD_u8PutChar((u8)'\n');
        if (Local_u8Ready == CMD_NO_LINE)
        {
            TS_voidReportPass("CMD", "\"\\n\" alone -> CMD_NO_LINE");
        }
        else
        {
            TS_voidReportFailS32("CMD", "\\n alone", (s32)Local_u8Ready, (s32)CMD_NO_LINE);
        }
    }
    else if (Copy_u8Index == TS_CHECK_CMD_CRLF_EMPTY)
    {
        if ((CMD_u8PutChar((u8)'\r') == CMD_NO_LINE) &&
            (CMD_u8PutChar((u8)'\n') == CMD_NO_LINE))
        {
            TS_voidReportPass("CMD", "\"\\r\\n\" alone -> CMD_NO_LINE");
        }
        else
        {
            TS_voidReportFailS32("CMD", "\\r\\n alone", 1L, 0L);
        }
    }
    else if (Copy_u8Index == TS_CHECK_CMD_CR_ONLY)
    {
        Local_u8Ready = CMD_u8PutChar((u8)'\r');
        CMD_voidParse(&Local_stCmd);
        if ((Local_u8Ready == CMD_NO_LINE) && (Local_stCmd.u8Type == CMD_INVALID))
        {
            TS_voidReportPass("CMD", "\"\\r\" alone -> no line");
        }
        else
        {
            TS_voidReportFailS32("CMD", "\\r alone", (s32)Local_u8Ready, (s32)CMD_NO_LINE);
        }
    }
    else
    {
        /* 31-character line: "LIMIT:" + 25 x '1'. */
        Local_acMaxLine[0] = 'L';
        Local_acMaxLine[1] = 'I';
        Local_acMaxLine[2] = 'M';
        Local_acMaxLine[3] = 'I';
        Local_acMaxLine[4] = 'T';
        Local_acMaxLine[5] = ':';
        for (Local_u8Idx = 0U; Local_u8Idx < TS_CMD_31_TAIL; Local_u8Idx++)
        {
            Local_acMaxLine[6U + Local_u8Idx] = '1';
        }
        Local_acMaxLine[6U + TS_CMD_31_TAIL] = '\0';

        if (TS_u8FeedBytesExpectNoReady(Local_acMaxLine) == 0U)
        {
            TS_voidReportFailS32("CMD", "31-char early", 1L, 0L);
            return;
        }
        Local_u8Ready = CMD_u8PutChar((u8)'\n');
        CMD_voidParse(&Local_stCmd);
        if ((Local_u8Ready == CMD_LINE_READY) && (Local_stCmd.u8Type == CMD_INVALID) &&
            (TS_u8StrEqual(Local_stCmd.acText, Local_acMaxLine) != 0U))
        {
            TS_voidReportPass("CMD", "31-char line -> CMD_LINE_READY, INVALID");
        }
        else
        {
            TS_voidReportFailS32("CMD", "31-char line", (s32)Local_u8Ready, (s32)CMD_LINE_READY);
        }
    }
}

static void TS_voidCheckCmdInvalid(u8 Copy_u8CaseIdx)
{
    const char *Local_pcLine = Global_apcCmdInvalid[Copy_u8CaseIdx];
    CMD_t       Local_stCmd;
    u8          Local_u8Ready;

    CMD_voidInit();
    if (TS_u8FeedBytesExpectNoReady(Local_pcLine) == 0U)
    {
        TS_voidReportFailS32("CMD", Local_pcLine, 1L, 0L);
        return;
    }
    Local_u8Ready = CMD_u8PutChar((u8)'\n');
    if (Local_u8Ready != CMD_LINE_READY)
    {
        TS_voidReportFailS32("CMD", Local_pcLine, (s32)Local_u8Ready, (s32)CMD_LINE_READY);
        return;
    }

    CMD_voidParse(&Local_stCmd);
    if ((Local_stCmd.u8Type == CMD_INVALID) && (Local_stCmd.s16Value == 0))
    {
        Global_u8CheckPass = 1U;
        TS_voidLineClear();
        TS_voidLineText("[PASS] CMD: \"");
        TS_voidLineText(Local_pcLine);
        TS_voidLineText("\" -> CMD_INVALID");
    }
    else
    {
        TS_voidReportFailS32("CMD", Local_pcLine, (s32)Local_stCmd.u8Type, (s32)CMD_INVALID);
    }
}

static void TS_voidCheckCmdOverflow(u8 Copy_u8Index)
{
    u8    Local_u8Idx;
    u8    Local_u8Len = (Copy_u8Index == TS_CHECK_CMD_OVF40) ? TS_CMD_40_LEN : TS_CMD_32_LEN;
    char  Local_cFill = (Copy_u8Index == TS_CHECK_CMD_OVF40) ? 'A' : 'B';
    u8    Local_u8Ready;
    CMD_t Local_stCmd;

    CMD_voidInit();
    for (Local_u8Idx = 0U; Local_u8Idx < Local_u8Len; Local_u8Idx++)
    {
        if (CMD_u8PutChar((u8)Local_cFill) != CMD_NO_LINE)
        {
            TS_voidReportFailS32("CMD", "overflow byte", 1L, 0L);
            return;
        }
    }
    if (CMD_u8PutChar((u8)'\n') != CMD_NO_LINE)
    {
        TS_voidReportFailS32("CMD", "overflow \\n", 1L, 0L);
        return;
    }

    if (Copy_u8Index == TS_CHECK_CMD_OVF40)
    {
        if (TS_u8FeedBytesExpectNoReady("LAMP:1") == 0U)
        {
            TS_voidReportFailS32("CMD", "resync early", 1L, 0L);
            return;
        }
        Local_u8Ready = CMD_u8PutChar((u8)'\n');
        CMD_voidParse(&Local_stCmd);
        if ((Local_u8Ready == CMD_LINE_READY) && (Local_stCmd.u8Type == CMD_LAMP) &&
            (Local_stCmd.s16Value == 1))
        {
            TS_voidReportPass("CMD", "40-char overflow dropped, \"LAMP:1\" resyncs");
        }
        else
        {
            TS_voidReportFailS32("CMD", "40-char resync", (s32)Local_stCmd.u8Type, (s32)CMD_LAMP);
        }
    }
    else
    {
        TS_voidReportPass("CMD", "32-char line dropped (CMD_NO_LINE)");
    }
}

static void TS_voidCheckMavg(u8 Copy_u8Index)
{
    MAVG_t Local_stAvg;
    s16    Local_s16Got;
    u8     Local_u8Cnt;
    u8     Local_u8Idx;

    MAVG_voidInit(&Local_stAvg);

    if (Copy_u8Index == TS_CHECK_MAVG_EMPTY)
    {
        Local_s16Got = MAVG_s16Get(&Local_stAvg);
        Local_u8Cnt  = MAVG_u8GetCount(&Local_stAvg);
        if ((Local_s16Got == 0) && (Local_u8Cnt == 0U))
        {
            TS_voidReportPass("MAVG", "empty -> mean 0, count 0");
        }
        else
        {
            TS_voidReportFailS32("MAVG", "empty", (s32)Local_s16Got, 0L);
        }
    }
    else if ((Copy_u8Index == TS_CHECK_MAVG_FULL) || (Copy_u8Index == TS_CHECK_MAVG_SLIDE))
    {
        for (Local_u8Idx = 1U; Local_u8Idx <= 10U; Local_u8Idx++)
        {
            MAVG_voidAdd(&Local_stAvg, (s16)((u16)Local_u8Idx * 10U));
        }
        if (Copy_u8Index == TS_CHECK_MAVG_FULL)
        {
            Local_s16Got = MAVG_s16Get(&Local_stAvg);
            if ((Local_s16Got == 55) && (MAVG_u8GetCount(&Local_stAvg) == 10U))
            {
                TS_voidReportPass("MAVG", "10..100 -> mean 55");
            }
            else
            {
                TS_voidReportFailS32("MAVG", "10..100", (s32)Local_s16Got, 55L);
            }
        }
        else
        {
            MAVG_voidAdd(&Local_stAvg, 110);
            Local_s16Got = MAVG_s16Get(&Local_stAvg);
            if (Local_s16Got == 65)
            {
                TS_voidReportPass("MAVG", "add 110 (evict 10) -> mean 65");
            }
            else
            {
                TS_voidReportFailS32("MAVG", "slide 110", (s32)Local_s16Got, 65L);
            }
        }
    }
    else if (Copy_u8Index == TS_CHECK_MAVG_TRUNC_POS)
    {
        MAVG_voidAdd(&Local_stAvg, 1);
        MAVG_voidAdd(&Local_stAvg, 2);
        MAVG_voidAdd(&Local_stAvg, 2);
        Local_s16Got = MAVG_s16Get(&Local_stAvg);
        if (Local_s16Got == 1)
        {
            TS_voidReportPass("MAVG", "1,2,2 -> 1 (5/3 truncated toward 0)");
        }
        else
        {
            TS_voidReportFailS32("MAVG", "1,2,2", (s32)Local_s16Got, 1L);
        }
    }
    else if (Copy_u8Index == TS_CHECK_MAVG_TRUNC_NEG)
    {
        MAVG_voidAdd(&Local_stAvg, -1);
        MAVG_voidAdd(&Local_stAvg, -2);
        Local_s16Got = MAVG_s16Get(&Local_stAvg);
        if (Local_s16Got == -1)
        {
            TS_voidReportPass("MAVG", "-1,-2 -> -1 (-3/2 truncated toward 0)");
        }
        else
        {
            TS_voidReportFailS32("MAVG", "-1,-2", (s32)Local_s16Got, -1L);
        }
    }
    else
    {
        MAVG_voidAdd(&Local_stAvg, -5);
        MAVG_voidAdd(&Local_stAvg, -5);
        MAVG_voidAdd(&Local_stAvg, -5);
        Local_s16Got = MAVG_s16Get(&Local_stAvg);
        if (Local_s16Got == -5)
        {
            TS_voidReportPass("MAVG", "-5,-5,-5 -> -5");
        }
        else
        {
            TS_voidReportFailS32("MAVG", "-5,-5,-5", (s32)Local_s16Got, -5L);
        }
    }
}

static void TS_voidCheckFmt(u8 Copy_u8IsTemp, u8 Copy_u8CaseIdx)
{
    const TS_FmtCase_t *Local_pstCase;
    char                Local_acBuf[FMT_TEMP_BUF_SIZE];
    u8                  Local_u8Len;

    if (Copy_u8IsTemp != 0U)
    {
        Local_pstCase = &Global_astFmtTemp[Copy_u8CaseIdx];
        Local_u8Len   = FMT_u8TempX10ToText(Local_pstCase->s16Value, Local_acBuf);
    }
    else
    {
        Local_pstCase = &Global_astFmtS16[Copy_u8CaseIdx];
        Local_u8Len   = FMT_u8S16ToText(Local_pstCase->s16Value, Local_acBuf);
    }

    if ((TS_u8StrEqual(Local_acBuf, Local_pstCase->pcExpected) != 0U) &&
        (Local_u8Len == Local_pstCase->u8Len))
    {
        Global_u8CheckPass = 1U;
        TS_voidLineClear();
        TS_voidLineText("[PASS] FMT: ");
        TS_voidLineText((Copy_u8IsTemp != 0U) ? "temp " : "s16 ");
        TS_voidLineS32((s32)Local_pstCase->s16Value);
        TS_voidLineText(" -> \"");
        TS_voidLineText(Local_acBuf);
        TS_voidLineText("\" (len ");
        TS_voidLineU32((u32)Local_u8Len);
        TS_voidLineText(")");
    }
    else if (Local_u8Len != Local_pstCase->u8Len)
    {
        TS_voidReportFailS32("FMT", "length", (s32)Local_u8Len, (s32)Local_pstCase->u8Len);
    }
    else
    {
        TS_voidReportFailStr("FMT", (Copy_u8IsTemp != 0U) ? "temp" : "s16",
                             Local_acBuf, Local_pstCase->pcExpected);
    }
}

static void TS_voidRunCheck(u8 Copy_u8Index)
{
    if (Copy_u8Index <= TS_CHECK_RING_WRAP)
    {
        TS_voidCheckRingbuf(Copy_u8Index);
    }
    else if (Copy_u8Index <= TS_CHECK_SCHED_INV)
    {
        TS_voidCheckSched(Copy_u8Index);
    }
    else if (Copy_u8Index < (TS_CHECK_CMD_VALID_0 + TS_CHECK_CMD_VALID_N))
    {
        TS_voidCheckCmdValid((u8)(Copy_u8Index - TS_CHECK_CMD_VALID_0));
    }
    else if (Copy_u8Index <= TS_CHECK_CMD_31)
    {
        TS_voidCheckCmdEndings(Copy_u8Index);
    }
    else if (Copy_u8Index < (TS_CHECK_CMD_INV_0 + TS_CHECK_CMD_INV_N))
    {
        TS_voidCheckCmdInvalid((u8)(Copy_u8Index - TS_CHECK_CMD_INV_0));
    }
    else if (Copy_u8Index <= TS_CHECK_CMD_OVF32)
    {
        TS_voidCheckCmdOverflow(Copy_u8Index);
    }
    else if (Copy_u8Index <= TS_CHECK_MAVG_NEG)
    {
        TS_voidCheckMavg(Copy_u8Index);
    }
    else if (Copy_u8Index < (TS_CHECK_FMT_TEMP_0 + TS_CHECK_FMT_TEMP_N))
    {
        TS_voidCheckFmt(1U, (u8)(Copy_u8Index - TS_CHECK_FMT_TEMP_0));
    }
    else
    {
        TS_voidCheckFmt(0U, (u8)(Copy_u8Index - TS_CHECK_FMT_S16_0));
    }
}

/*---------------------------------------------------------------------------
 * State machine and LED task
 *-------------------------------------------------------------------------*/
static void TS_voidLedOnly(u8 Copy_u8Color)
{
    LED_voidSet(LED_RED,   (Copy_u8Color == LED_RED)   ? LED_ON : LED_OFF);
    LED_voidSet(LED_GREEN, (Copy_u8Color == LED_GREEN) ? LED_ON : LED_OFF);
    LED_voidSet(LED_BLUE,  (Copy_u8Color == LED_BLUE)  ? LED_ON : LED_OFF);
}

static void TS_voidLedTask(u32 Copy_u32Now)
{
    u32 Local_u32Phase;

    if (Global_u8State != TS_ST_DONE)
    {
        Local_u32Phase = (Copy_u32Now / TS_BLINK_RUN_MS) % 2UL;
        TS_voidLedOnly((Local_u32Phase == 0UL) ? LED_BLUE : LED_COLOR_COUNT);
    }
    else if (Global_u16Failed != 0U)
    {
        Local_u32Phase = (Copy_u32Now / TS_BLINK_FAIL_MS) % 2UL;
        TS_voidLedOnly((Local_u32Phase == 0UL) ? LED_RED : LED_COLOR_COUNT);
    }
    else
    {
        TS_voidLedOnly(LED_GREEN);
    }
}

static void TS_voidStep(u32 Copy_u32Now)
{
    switch (Global_u8State)
    {
        case TS_ST_BANNER:
            if (TS_u8PrintLine("test_service - SERVICE layer test (T-SRV-01..09)") != 0U)
            {
                Global_u8State = TS_ST_BLANK;
            }
            break;

        case TS_ST_BLANK:
            if (TS_u8PrintLine("") != 0U)
            {
                Global_u8State = TS_ST_CHECKS;
            }
            break;

        case TS_ST_CHECKS:
            if (Global_u8CheckIndex >= TS_TOTAL_CHECKS)
            {
                Global_u8State = TS_ST_INFO;
            }
            else
            {
                if (Global_u8LinePending == 0U)
                {
                    TS_voidRunCheck(Global_u8CheckIndex);
                    Global_u8LinePending = 1U;
                }
                if (TS_u8LineSend() != 0U)
                {
                    Global_u8LinePending = 0U;
                    if (Global_u8CheckPass != 0U)
                    {
                        Global_u16Passed++;
                    }
                    else
                    {
                        Global_u16Failed++;
                    }
                    Global_u8CheckIndex++;
                }
            }
            break;

        case TS_ST_INFO:
            if (TS_u8PrintLine("[INFO] T-SRV-09: build test_service and app with 0 errors, 0 warnings (PC step)") != 0U)
            {
                Global_u8State = TS_ST_SUMMARY;
            }
            break;

        case TS_ST_SUMMARY:
            if (Global_u8LinePending == 0U)
            {
                TS_voidLineClear();
                TS_voidLineText("SUMMARY: ");
                TS_voidLineU32((u32)Global_u16Passed);
                TS_voidLineText(" passed, ");
                TS_voidLineU32((u32)Global_u16Failed);
                TS_voidLineText(" failed");
                Global_u8LinePending = 1U;
            }
            if (TS_u8LineSend() != 0U)
            {
                Global_u8LinePending = 0U;
                Global_u8State = TS_ST_DONE;
            }
            break;

        case TS_ST_DONE:
            break;

        default:
            Global_u8State = TS_ST_DONE;
            break;
    }

    TS_voidLedTask(Copy_u32Now);
}

int main(void)
{
    NVIC_voidDisableGlobal();

    CLK_voidInit();
    LED_voidInit();
    UART_voidInit(UART_CH0);
    SYSTICK_voidInit();

    NVIC_voidEnableGlobal();

    for (;;)
    {
        TS_voidStep(SYSTICK_u32GetTick());
    }
}

/******************************************************************************
 * File   : SCHED.c
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Periodic task timing from the tick value passed by main
 *          (REQ SYS-03, docs/architecture.md sections 2.2 and 4.3).
 *          SCHED does not read the hardware tick directly; main passes
 *          the tick value.
 *****************************************************************************/

#include "std_types.h"
#include "SCHED_cfg.h"
#include "SCHED.h"

#if (SCHED_TASK_COUNT != 3U)
#error "SCHED: SCHED_TASK_COUNT must match Global_au32Period entries (3)"
#endif

static u32 Global_au32Last[SCHED_TASK_COUNT];

static const u32 Global_au32Period[SCHED_TASK_COUNT] =
{
    SCHED_PERIOD_10MS_MS,
    SCHED_PERIOD_100MS_MS,
    SCHED_PERIOD_1S_MS
};

void SCHED_voidInit(u32 Copy_u32Now)
{
    u8 Local_u8Index;

    for (Local_u8Index = 0U; Local_u8Index < SCHED_TASK_COUNT; Local_u8Index++)
    {
        Global_au32Last[Local_u8Index] = Copy_u32Now;
    }
}

/* REQ-SYS-03: non-blocking periodic task check using unsigned tick diff. */
u8 SCHED_u8IsDue(u8 Copy_u8Task, u32 Copy_u32Now)
{
    u8  Local_u8Due = SCHED_NOT_DUE;
    u32 Local_u32Period;

    if (Copy_u8Task < SCHED_TASK_COUNT)
    {
        Local_u32Period = Global_au32Period[Copy_u8Task];
        /* Unsigned subtraction is correct across the 32-bit tick wrap
           (49.7 days). Advancing "last += period" keeps the 1 s report on
           a fixed grid; if the loop was late by several periods, the next
           calls return SCHED_DUE once per missed period (catch-up).
           ASSUMPTION: decision 30 */
        if ((Copy_u32Now - Global_au32Last[Copy_u8Task]) >= Local_u32Period)
        {
            Global_au32Last[Copy_u8Task] += Local_u32Period;
            Local_u8Due = SCHED_DUE;
        }
    }

    return Local_u8Due;
}

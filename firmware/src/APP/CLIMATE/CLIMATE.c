/******************************************************************************
 * File   : CLIMATE.c
 * Layer  : APP
 * Author : Omar Khaled
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Moving-average temperature state and threshold alarm logic
 *          (REQ TMP-02, LIM-01, LIM-02; docs/architecture.md section 6.5,
 *          decisions 16, 17, 36 and 37).
 *****************************************************************************/

#include "std_types.h"
#include "LM35.h"
#include "MAVG.h"
#include "CLIMATE_cfg.h"
#include "CLIMATE.h"

static MAVG_t Global_stWindow;
static s16    Global_s16TempX10     = 0;
static s16    Global_s16LimitC      = CLIMATE_DEFAULT_LIMIT_C;
static u8     Global_u8Alarm        = CLIMATE_ALARM_OFF;
static u8     Global_u8EventPending = 0U;
static u8     Global_u8EventValue   = CLIMATE_ALARM_OFF;

/* Evaluate current average against current limit and record change event. */
static void CLIMATE_voidEvaluate(void)
{
    u8 Local_u8New = (CLIMATE_u8IsAboveLimit(Global_s16TempX10, Global_s16LimitC) != 0U)
                   ? CLIMATE_ALARM_ON : CLIMATE_ALARM_OFF;

    if (Local_u8New != Global_u8Alarm)
    {
        Global_u8Alarm        = Local_u8New;
        Global_u8EventPending = 1U;
        Global_u8EventValue   = Local_u8New;
    }
}

void CLIMATE_voidInit(void)
{
    s16 Local_s16Sample = 0;
    u8  Local_u8Index;

    MAVG_voidInit(&Global_stWindow);
    Global_s16TempX10     = 0;
    Global_s16LimitC      = CLIMATE_DEFAULT_LIMIT_C;
    Global_u8Alarm        = CLIMATE_ALARM_OFF;
    Global_u8EventPending = 0U;
    Global_u8EventValue   = CLIMATE_ALARM_OFF;

    if (LM35_u8ReadBlocking(&Local_s16Sample) == LM35_OK)
    {
        /* REQ-TMP-02: seed full window so the first 1 s report is valid. */
        for (Local_u8Index = 0U; Local_u8Index < MAVG_WINDOW_SIZE; Local_u8Index++)
        {
            MAVG_voidAdd(&Global_stWindow, Local_s16Sample);
        }
        Global_s16TempX10 = Local_s16Sample;
    }
    else
    {
        /* LM35_TIMEOUT: window stays empty and temp = 0; the first 1 s
           average uses the samples that arrive by then.
           ASSUMPTION: decision 36 */
    }

    LM35_voidStartSample();
    /* No alarm evaluation at init; first evaluation runs at 1 s (decision 16). */
}

/* REQ-TMP-02: collect one sample every 100 ms and start the next conversion. */
void CLIMATE_voidSampleTask(void)
{
    s16 Local_s16Sample = 0;

    if (LM35_u8GetTempX10(&Local_s16Sample) == LM35_OK)
    {
        MAVG_voidAdd(&Global_stWindow, Local_s16Sample);
    }

    /* Ignored automatically by LM35 if a conversion is still pending. */
    LM35_voidStartSample();
}

/* REQ-TMP-02, REQ-LIM-02: compute 1 s average and evaluate alarm. */
void CLIMATE_voidSecondTask(void)
{
    if (MAVG_u8GetCount(&Global_stWindow) > 0U)
    {
        Global_s16TempX10 = MAVG_s16Get(&Global_stWindow);
    }

    CLIMATE_voidEvaluate();
}

/* REQ-LIM-01, REQ-LIM-02: update limit and re-evaluate immediately. */
void CLIMATE_voidSetLimit(s16 Copy_s16LimitC)
{
    Global_s16LimitC = Copy_s16LimitC;
    CLIMATE_voidEvaluate();
}

s16 CLIMATE_s16GetTempX10(void)
{
    return Global_s16TempX10;
}

s16 CLIMATE_s16GetLimit(void)
{
    return Global_s16LimitC;
}

u8 CLIMATE_u8GetAlarm(void)
{
    return Global_u8Alarm;
}

u8 CLIMATE_u8GetAlarmEvent(u8 *Copy_pu8Alarm)
{
    u8 Local_u8HasEvent = 0U;

    if ((Global_u8EventPending != 0U) && (Copy_pu8Alarm != NULL_PTR))
    {
        *Copy_pu8Alarm        = Global_u8EventValue;
        Global_u8EventPending = 0U;
        Local_u8HasEvent      = 1U;
    }

    return Local_u8HasEvent;
}

/* REQ-LIM-02: strictly > limit triggers alarm; <= limit clears (decision 17). */
u8 CLIMATE_u8IsAboveLimit(s16 Copy_s16TempX10, s16 Copy_s16LimitC)
{
    /* Computed in s32 because Copy_s16LimitC * 10 overflows s16 for
       |limit| > 3276. ASSUMPTION: decision 37 */
    return ((s32)Copy_s16TempX10 > ((s32)Copy_s16LimitC * 10L)) ? 1U : 0U;
}

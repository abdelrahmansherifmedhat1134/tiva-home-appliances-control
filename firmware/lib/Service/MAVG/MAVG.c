/******************************************************************************
 * File   : MAVG.c
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Moving average over the last MAVG_WINDOW_SIZE s16 samples
 *          (REQ TMP-02, docs/architecture.md sections 4.3 and 6.5).
 *****************************************************************************/

#include "std_types.h"
#include "MAVG_cfg.h"
#include "MAVG.h"

#if (MAVG_WINDOW_SIZE < 1U) || (MAVG_WINDOW_SIZE > 32U)
#error "MAVG: MAVG_WINDOW_SIZE must be 1..32"
#endif

void MAVG_voidInit(MAVG_t *Copy_pstAvg)
{
    u8 Local_u8Index;

    if (Copy_pstAvg == NULL_PTR)
    {
        return;
    }

    for (Local_u8Index = 0U; Local_u8Index < MAVG_WINDOW_SIZE; Local_u8Index++)
    {
        Copy_pstAvg->as16Window[Local_u8Index] = 0;
    }
    Copy_pstAvg->s32Sum  = 0L;
    Copy_pstAvg->u8Count = 0U;
    Copy_pstAvg->u8Index = 0U;
}

/* REQ-TMP-02: maintain running sum of the last MAVG_WINDOW_SIZE samples. */
void MAVG_voidAdd(MAVG_t *Copy_pstAvg, s16 Copy_s16Value)
{
    if (Copy_pstAvg == NULL_PTR)
    {
        return;
    }

    if (Copy_pstAvg->u8Count >= MAVG_WINDOW_SIZE)
    {
        Copy_pstAvg->s32Sum -= (s32)Copy_pstAvg->as16Window[Copy_pstAvg->u8Index];
    }
    else
    {
        Copy_pstAvg->u8Count++;
    }

    Copy_pstAvg->as16Window[Copy_pstAvg->u8Index] = Copy_s16Value;
    Copy_pstAvg->s32Sum += (s32)Copy_s16Value;

    Copy_pstAvg->u8Index++;
    if (Copy_pstAvg->u8Index >= MAVG_WINDOW_SIZE)
    {
        Copy_pstAvg->u8Index = 0U;
    }
}

s16 MAVG_s16Get(const MAVG_t *Copy_pstAvg)
{
    s16 Local_s16Result = 0;

    if ((Copy_pstAvg != NULL_PTR) && (Copy_pstAvg->u8Count > 0U))
    {
        /* C99 integer division truncates toward zero (decision 9),
           so -3 / 2 = -1. */
        Local_s16Result = (s16)(Copy_pstAvg->s32Sum / (s32)Copy_pstAvg->u8Count);
    }

    return Local_s16Result;
}

u8 MAVG_u8GetCount(const MAVG_t *Copy_pstAvg)
{
    u8 Local_u8Count = 0U;

    if (Copy_pstAvg != NULL_PTR)
    {
        Local_u8Count = Copy_pstAvg->u8Count;
    }

    return Local_u8Count;
}

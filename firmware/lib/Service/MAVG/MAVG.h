/******************************************************************************
 * File   : MAVG.h
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Fixed-window moving average of s16 samples (REQ TMP-02).
 *          Pure C, no hardware access, no dynamic allocation.
 *****************************************************************************/

#ifndef MAVG_H_
#define MAVG_H_

#include "MAVG_cfg.h"

typedef struct
{
    s16 as16Window[MAVG_WINDOW_SIZE];
    s32 s32Sum;
    u8  u8Count;        /* values stored, 0 ... MAVG_WINDOW_SIZE */
    u8  u8Index;        /* place of the next value                */
} MAVG_t;

/* Clear the window, sum, count and index. */
void MAVG_voidInit(MAVG_t *Copy_pstAvg);

/* Push one sample into the circular window, evicting the oldest if full. */
void MAVG_voidAdd(MAVG_t *Copy_pstAvg, s16 Copy_s16Value);

/* Return the truncated integer mean of stored samples (0 when empty). */
s16  MAVG_s16Get(const MAVG_t *Copy_pstAvg);

/* Return the number of samples currently in the window. */
u8   MAVG_u8GetCount(const MAVG_t *Copy_pstAvg);

#endif /* MAVG_H_ */

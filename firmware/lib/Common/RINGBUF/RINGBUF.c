/******************************************************************************
 * File   : RINGBUF.c
 * Layer  : Common (used by MCAL UART; no hardware access)
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Single-producer / single-consumer byte ring (see RINGBUF.h).
 *          Count = head - tail in u8 arithmetic: because the size divides
 *          256, the difference is correct across the 255 -> 0 wrap of the
 *          counters. The array index is counter & (size - 1).
 *          On the Cortex-M4 a u8 load or store is a single instruction, so
 *          each side sees the other's counter either before or after an
 *          update, never half-written.
 *****************************************************************************/

#include "std_types.h"
#include "RINGBUF.h"

void RINGBUF_voidInit(RINGBUF_t *Copy_pstRing, volatile u8 *Copy_pu8Storage, u8 Copy_u8Size)
{
    Copy_pstRing->pu8Data = Copy_pu8Storage;
    Copy_pstRing->u8Mask  = (u8)(Copy_u8Size - 1U);
    Copy_pstRing->u8Head  = 0U;
    Copy_pstRing->u8Tail  = 0U;
}

u8 RINGBUF_u8Push(RINGBUF_t *Copy_pstRing, u8 Copy_u8Byte)
{
    u8 Local_u8Head = Copy_pstRing->u8Head;
    u8 Local_u8Status;

    if ((u8)(Local_u8Head - Copy_pstRing->u8Tail) > Copy_pstRing->u8Mask)
    {
        /* count == size: full, refuse the byte. */
        Local_u8Status = RINGBUF_FULL;
    }
    else
    {
        /* Data first, then the head: the consumer never sees a slot that
           is counted but not yet written. */
        Copy_pstRing->pu8Data[Local_u8Head & Copy_pstRing->u8Mask] = Copy_u8Byte;
        Copy_pstRing->u8Head = (u8)(Local_u8Head + 1U);
        Local_u8Status = RINGBUF_OK;
    }
    return Local_u8Status;
}

u8 RINGBUF_u8Pop(RINGBUF_t *Copy_pstRing, u8 *Copy_pu8Byte)
{
    u8 Local_u8Tail = Copy_pstRing->u8Tail;
    u8 Local_u8Status;

    if (Local_u8Tail == Copy_pstRing->u8Head)
    {
        Local_u8Status = RINGBUF_EMPTY;
    }
    else
    {
        /* Data first, then the tail: the producer never overwrites a slot
           that is still being read. */
        *Copy_pu8Byte = Copy_pstRing->pu8Data[Local_u8Tail & Copy_pstRing->u8Mask];
        Copy_pstRing->u8Tail = (u8)(Local_u8Tail + 1U);
        Local_u8Status = RINGBUF_OK;
    }
    return Local_u8Status;
}

u8 RINGBUF_u8GetCount(const RINGBUF_t *Copy_pstRing)
{
    /* One volatile read per statement: the order of two volatile reads in
       one expression is not defined by C. */
    u8 Local_u8Head = Copy_pstRing->u8Head;
    u8 Local_u8Tail = Copy_pstRing->u8Tail;

    return (u8)(Local_u8Head - Local_u8Tail);
}

u8 RINGBUF_u8GetFree(const RINGBUF_t *Copy_pstRing)
{
    /* size - count; size = mask + 1. */
    return (u8)((u8)(Copy_pstRing->u8Mask + 1U) - RINGBUF_u8GetCount(Copy_pstRing));
}

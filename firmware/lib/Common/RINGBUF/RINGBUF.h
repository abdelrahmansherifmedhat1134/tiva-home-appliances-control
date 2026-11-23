/******************************************************************************
 * File   : RINGBUF.h
 * Layer  : Common (used by MCAL UART; no hardware access)
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Byte ring buffer (FIFO) for one producer and one consumer, for
 *          example an interrupt handler on one side and the main loop on
 *          the other (docs/architecture.md section 5).
 *          - The caller owns the storage array and gives its size, which
 *            must be a power of two from 2 to 128 (RINGBUF_SIZE_IS_VALID).
 *          - Head and tail are free-running u8 counters: only the producer
 *            writes the head, only the consumer writes the tail. The data
 *            byte is stored before the head moves, and read before the tail
 *            moves, so no critical section is needed.
 *          - The ring holds exactly "size" bytes. A push into a full ring
 *            is refused (RINGBUF_FULL) and the byte is not stored.
 *****************************************************************************/

#ifndef RINGBUF_H_
#define RINGBUF_H_

/* Return values of RINGBUF_u8Push / RINGBUF_u8Pop. */
#define RINGBUF_OK              0U
#define RINGBUF_FULL            1U
#define RINGBUF_EMPTY           2U

/* Compile-time size check for the caller's _cfg.h:
   #if !RINGBUF_SIZE_IS_VALID(MY_SIZE)  #error ...  #endif
   A power of two divides 256, so the free-running u8 counters wrap
   cleanly; 128 is the largest size whose count still fits in a u8. */
#define RINGBUF_SIZE_IS_VALID(SIZE) \
    (((SIZE) >= 2U) && ((SIZE) <= 128U) && (((SIZE) & ((SIZE) - 1U)) == 0U))

typedef struct
{
    volatile u8 *pu8Data;       /* caller's storage, "size" bytes          */
    u8           u8Mask;        /* size - 1                                */
    volatile u8  u8Head;        /* bytes ever pushed (mod 256): producer  */
    volatile u8  u8Tail;        /* bytes ever popped (mod 256): consumer  */
} RINGBUF_t;

/* Make the ring empty. Call before either side uses it (init only). */
void RINGBUF_voidInit(RINGBUF_t *Copy_pstRing, volatile u8 *Copy_pu8Storage, u8 Copy_u8Size);

/* Producer side. RINGBUF_OK, or RINGBUF_FULL (byte not stored). */
u8   RINGBUF_u8Push(RINGBUF_t *Copy_pstRing, u8 Copy_u8Byte);

/* Consumer side. RINGBUF_OK with *Copy_pu8Byte set, or RINGBUF_EMPTY. */
u8   RINGBUF_u8Pop(RINGBUF_t *Copy_pstRing, u8 *Copy_pu8Byte);

/* Number of bytes stored. Safe from either side: the value can only grow
   for the consumer and only shrink for the producer while it is used. */
u8   RINGBUF_u8GetCount(const RINGBUF_t *Copy_pstRing);

/* Number of free places (for the producer, to queue a whole message). */
u8   RINGBUF_u8GetFree(const RINGBUF_t *Copy_pstRing);

#endif /* RINGBUF_H_ */

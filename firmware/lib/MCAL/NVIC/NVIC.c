/******************************************************************************
 * File   : NVIC.c
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : NVIC interrupt enable/pending and global interrupt control.
 *
 * Datasheet [DS] TI SPMS376E, sections used:
 *   - Table 2-9 "Interrupts": IRQ number = vector number - 16.
 *   - 3.1.2 "Nested Vectored Interrupt Controller (NVIC)".
 *   - 3.4 NVIC registers: EN0/EN1 (offset 0x100/0x104) and PEND0/PEND1
 *     (offset 0x200/0x204). Writing 1 sets the bit, writing 0 has no
 *     effect, so a plain write (no read-modify-write) is safe from any
 *     context. Bit n of EN0 = interrupt n, bit 0 of EN1 = interrupt 32.
 *   - 2.3.4 "Register Descriptions", Register 18 PRIMASK: masks every
 *     exception with programmable priority; changed with CPSIE I /
 *     CPSID I, which the IAR intrinsics __enable_interrupt /
 *     __disable_interrupt emit.
 * Errata [ER] TI SPMZ849F, silicon revision 7: no NVIC or core-interrupt
 *   advisory in the list; none apply.
 *****************************************************************************/

#include <intrinsics.h>

#include "std_types.h"
#include "Bit_math.h"
#include "NVIC.h"
#include "tm4c123gh6pm.h"

#define NVIC_BITS_PER_REG       32U

void NVIC_voidEnableIrq(u8 Copy_u8Irq)
{
    /* [DS] 3.4 EN0/EN1: write 1 to enable; zeros are ignored. */
    if (Copy_u8Irq < NVIC_BITS_PER_REG)
    {
        NVIC_EN0_R = (1UL << Copy_u8Irq);
    }
    else if (Copy_u8Irq <= NVIC_IRQ_MAX)
    {
        NVIC_EN1_R = (1UL << (Copy_u8Irq - NVIC_BITS_PER_REG));
    }
    else
    {
        /* Not used by this project: ignored. */
    }
}

void NVIC_voidSetPendingIrq(u8 Copy_u8Irq)
{
    /* [DS] 3.4 PEND0/PEND1: write 1 to set pending; zeros are ignored. */
    if (Copy_u8Irq < NVIC_BITS_PER_REG)
    {
        NVIC_PEND0_R = (1UL << Copy_u8Irq);
    }
    else if (Copy_u8Irq <= NVIC_IRQ_MAX)
    {
        NVIC_PEND1_R = (1UL << (Copy_u8Irq - NVIC_BITS_PER_REG));
    }
    else
    {
        /* Not used by this project: ignored. */
    }
}

void NVIC_voidEnableGlobal(void)
{
    __enable_interrupt();           /* CPSIE I: PRIMASK = 0 */
}

void NVIC_voidDisableGlobal(void)
{
    __disable_interrupt();          /* CPSID I: PRIMASK = 1 */
}

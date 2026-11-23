/******************************************************************************
 * File   : NVIC.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Nested Vectored Interrupt Controller: enable one peripheral
 *          interrupt, mark one pending, and enable/disable all interrupts.
 *          The IRQ number is the "Interrupt Number (bit in interrupt
 *          registers)" of [DS] Table 2-9, i.e. vector number - 16
 *          (UART0 = 5, UART1 = 6). This module is the only one that uses
 *          compiler intrinsics.
 *****************************************************************************/

#ifndef NVIC_H_
#define NVIC_H_

/* Highest IRQ number handled by this driver (EN0/EN1 and PEND0/PEND1).
   The project only uses UART0 (5) and UART1 (6). */
#define NVIC_IRQ_MAX            63U

/* Enable peripheral interrupt Copy_u8Irq in the NVIC (ENn set register).
   Numbers above NVIC_IRQ_MAX are ignored. */
void NVIC_voidEnableIrq(u8 Copy_u8Irq);

/* Set peripheral interrupt Copy_u8Irq pending (PENDn set register): its
   handler runs as soon as it is enabled and interrupts are on. */
void NVIC_voidSetPendingIrq(u8 Copy_u8Irq);

/* All interrupts on (PRIMASK = 0) / off (PRIMASK = 1). */
void NVIC_voidEnableGlobal(void);
void NVIC_voidDisableGlobal(void);

#endif /* NVIC_H_ */

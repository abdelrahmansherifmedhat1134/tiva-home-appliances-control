/******************************************************************************
 * File   : SYSTICK.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : 1 ms system tick (REQ SYS-03). SysTick_Handler only increments
 *          a volatile u32 counter; the main loop reads it with
 *          SYSTICK_u32GetTick (an aligned 32-bit load, atomic on the
 *          Cortex-M4). The counter wraps after 2^32 ms (49.7 days); use
 *          unsigned differences (now - last) to compare times.
 *****************************************************************************/

#ifndef SYSTICK_H_
#define SYSTICK_H_

/* Start the tick: reload SYSCLK_HZ / SYSTICK_TICK_HZ - 1, system clock
   source, interrupt on. The handler runs once interrupts are enabled
   (NVIC_voidEnableGlobal); SysTick needs no NVIC enable bit. */
void SYSTICK_voidInit(void);

/* Ticks (ms) since SYSTICK_voidInit. */
u32  SYSTICK_u32GetTick(void);

#endif /* SYSTICK_H_ */

/******************************************************************************
 * File   : SYSTICK_cfg.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : SysTick tick rate. The counter runs on the system clock
 *          (SYSCLK_HZ, SYS_cfg.h) and the reload value is computed from it.
 *****************************************************************************/

#ifndef SYSTICK_CFG_H_
#define SYSTICK_CFG_H_

/* Ticks per second: 1000 = 1 ms tick (docs/specification.md section 5). */
#define SYSTICK_TICK_HZ         1000UL

#endif /* SYSTICK_CFG_H_ */

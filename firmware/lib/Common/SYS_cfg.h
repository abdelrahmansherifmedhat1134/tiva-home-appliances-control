/******************************************************************************
 * File   : SYS_cfg.h
 * Layer  : Common (system configuration, included by every layer)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : The one system clock define (CLAUDE.md REQ SYS-04).
 *          Every baud rate, SysTick reload and ADC timing is derived from
 *          SYSCLK_HZ at compile time.
 *          16 MHz = PIOSC, the clock source after reset (TM4C123GH6PM
 *          datasheet, System Control, "Clock Control": RCC reset value
 *          selects the precision internal oscillator, PLL bypassed).
 *          No PLL is used.
 *****************************************************************************/

#ifndef SYS_CFG_H_
#define SYS_CFG_H_

#define SYSCLK_HZ           16000000UL

#endif /* SYS_CFG_H_ */

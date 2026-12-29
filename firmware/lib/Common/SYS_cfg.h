/******************************************************************************
 * File   : SYS_cfg.h
 * Layer  : Common (system configuration, included by every layer)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : The one system clock define (docs/specification.md REQ SYS-04).
 *          Every baud rate, SysTick reload and ADC timing is derived from
 *          SYSCLK_HZ at compile time.
 *          16 MHz = the main oscillator (MOSC) with the 16 MHz crystal Y2
 *          of the LaunchPad (SPMU296 §2.2.3), selected by CLK_voidInit
 *          with the PLL bypassed (docs/architecture.md §3).
 *          From reset until CLK_voidInit runs, the clock is the 16 MHz
 *          PIOSC (TM4C123GH6PM datasheet, System Control, "Clock
 *          Control": RCC reset value), so the value is the same before
 *          and after the switch; test_base runs on that reset clock.
 *          The PLL never clocks the CPU; it is only kept powered for the
 *          ADC (CLK_voidSetAdcClockPiosc).
 *****************************************************************************/

#ifndef SYS_CFG_H_
#define SYS_CFG_H_

#define SYSCLK_HZ           16000000UL

#endif /* SYS_CFG_H_ */

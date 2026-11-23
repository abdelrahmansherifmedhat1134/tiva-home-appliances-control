/******************************************************************************
 * File   : CLK_cfg.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Clock driver configuration. The system clock is the 16 MHz
 *          crystal Y2 on the MOSC ([UG] SPMU296 2.2.3), PLL bypassed, so
 *          SYSCLK_HZ (SYS_cfg.h) must be 16 MHz.
 *          The two wait limits only bound the init-time polling of a
 *          hardware status bit; they are not delays. One poll iteration
 *          takes at least 4 cycles (load, test, branch), i.e. >= 0.25 us
 *          at 16 MHz.
 *****************************************************************************/

#ifndef CLK_CFG_H_
#define CLK_CFG_H_

#if SYSCLK_HZ != 16000000UL
#error "CLK: the MOSC crystal of the LaunchPad is 16 MHz and the PLL is bypassed: SYSCLK_HZ must be 16000000UL"
#endif

/* Polls of RIS.MOSCPUPRIS before giving up on the MOSC (>= 0.5 s; the
   bit is set by a hardware timer after the MOSC start-up time). */
#define CLK_MOSC_WAIT_LOOPS     2000000UL

/* Polls of PLLSTAT.LOCK after powering up the PLL for the ADC clock
   switch (>= 5 ms; lock takes 512 reference clocks = 32 us at 16 MHz,
   [DS] Table 24-13). */
#define CLK_PLL_WAIT_LOOPS      20000UL

#endif /* CLK_CFG_H_ */

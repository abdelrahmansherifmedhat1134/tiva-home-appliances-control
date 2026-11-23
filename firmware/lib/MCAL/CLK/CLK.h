/******************************************************************************
 * File   : CLK.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : System clock and ADC clock (docs/architecture.md section 3).
 *          CLK_voidInit: 16 MHz MOSC crystal as system clock, PLL bypassed.
 *          CLK_voidSetAdcClockPiosc: PIOSC as ADC clock (errata ADC#08);
 *          called by ADC_voidInit after the ADC0 clock is enabled.
 *          If the crystal does not start, the system keeps running on the
 *          16 MHz PIOSC and CLK_u8GetSysClkSource reports CLK_SOURCE_PIOSC.
 *****************************************************************************/

#ifndef CLK_H_
#define CLK_H_

/* Return values of CLK_u8GetSysClkSource. */
#define CLK_SOURCE_MOSC         0U      /* crystal, as designed          */
#define CLK_SOURCE_PIOSC        1U      /* reset clock / MOSC failed     */
#define CLK_SOURCE_OTHER        2U      /* PLL or another source         */

/* Switch the system clock to the 16 MHz MOSC crystal. Call first in main,
   before any peripheral init. Waits (init only) for the MOSC power-up
   status, bounded by CLK_MOSC_WAIT_LOOPS. */
void CLK_voidInit(void);

/* Select the PIOSC as ADC clock: PLL power-up, ADCCC.CS = PIOSC; the PLL
   stays powered (bypassed), because the ADC does not convert without it
   ([DS] 13.4.1, measured). Precondition: the ADC0 module clock is
   enabled and ready (RCGCADC/PRADC), because ADCCC is an ADC0 register. */
void CLK_voidSetAdcClockPiosc(void);

/* Which oscillator drives the system clock now: CLK_SOURCE_MOSC,
   CLK_SOURCE_PIOSC or CLK_SOURCE_OTHER. */
u8   CLK_u8GetSysClkSource(void);

#endif /* CLK_H_ */

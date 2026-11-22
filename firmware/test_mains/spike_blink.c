/******************************************************************************
 * File   : spike_blink.c
 * Layer  : Test program (Phase 0 toolchain spike)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Proves that the IAR project builds and flashes register-level
 *          code: the red LED (PF1) blinks at about 2 Hz.
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port. Nothing on the headers.
 * Wiring : none (PF1 drives the on-board RGB LED, red channel;
 *          EK-TM4C123GXL user's guide SPMU296, schematic).
 * Expect : red LED on/off about twice per second after Download and Debug
 *          (Ctrl+D) and Go (F5), or after a reset.
 *
 * PHASE 0 EXCEPTION: registers are accessed directly here (no MCAL yet),
 * and a busy-wait delay is used. Neither is allowed anywhere else.
 *****************************************************************************/

#include "tm4c123gh6pm.h"

#define SPIKE_RED_LED_PF1    0x02UL      /* PF1 = bit 1 of port F */

/* Crude delay: one loop pass takes a few CPU cycles at 16 MHz (PIOSC, reset
   default), so this gives roughly 0.25 s per LED toggle. Not calibrated. */
#define SPIKE_DELAY_LOOPS    400000UL

int main(void)
{
    volatile unsigned long ulDelay;

    /* Enable the clock of GPIO port F, then wait until the port is ready
       (datasheet: RCGCGPIO and PRGPIO registers, System Control). */
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R5;
    while ((SYSCTL_PRGPIO_R & SYSCTL_PRGPIO_R5) == 0UL)
    {
    }

    /* PF1: digital output, LED off. */
    GPIO_PORTF_DATA_R &= ~SPIKE_RED_LED_PF1;
    GPIO_PORTF_DIR_R  |=  SPIKE_RED_LED_PF1;
    GPIO_PORTF_DEN_R  |=  SPIKE_RED_LED_PF1;

    for (;;)
    {
        GPIO_PORTF_DATA_R ^= SPIKE_RED_LED_PF1;

        /* PHASE 0 EXCEPTION: busy-wait delay (spike only). */
        for (ulDelay = 0UL; ulDelay < SPIKE_DELAY_LOOPS; ulDelay++)
        {
        }
    }
}

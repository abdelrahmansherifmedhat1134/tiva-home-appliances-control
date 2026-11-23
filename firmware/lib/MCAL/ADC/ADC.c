/******************************************************************************
 * File   : ADC.c
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : ADC0 / SS3 / AIN0, processor trigger, polled (no interrupt).
 *
 * Datasheet [DS] TI SPMS376E, sections used:
 *   - 13.3.1 "Sample Sequencers": SS3 holds one sample, FIFO depth 1.
 *   - 13.3.2.6 "Module Clocking": PIOSC as ADC clock (done by
 *     CLK_voidSetAdcClockPiosc after the ADC0 clock is on).
 *   - 13.3.3 "Hardware Sample Averaging Circuit": ADCSAC, 2^AVG samples
 *     per FIFO entry.
 *   - 13.3.4.1 "Voltage Reference": internal VREFP = VDDA (3.3 V), so
 *     0..3.3 V gives 0..4095.
 *   - 13.4.1 "Module Initialization": RCGCADC, GPIO clock, AFSEL, DEN
 *     clear, AMSEL set.
 *   - 13.4.2 "Sample Sequencer Configuration": ASEN3 = 0, EMUX, SSMUX3,
 *     SSCTL3 (END0 must be set), IM, ASEN3 = 1.
 *   - 13.6 Registers 1 ADCACTSS, 2 ADCRIS (INR3), 4 ADCISC (IN3, write 1
 *     to clear), 6 ADCEMUX (EM3 = 0x0 processor), 11 ADCPSSI (SS3),
 *     12 ADCSAC, 20 ADCSSFIFO3, 35 ADCSSMUX3, 36 ADCSSCTL3.
 *   - 5.5 Register 52 SRADC: hold the module in reset with 1, release
 *     with 0. Register 68 RCGCADC, Register 116 PRADC.
 *   - Table 23-5: PE3 analog function AIN0.
 *
 * Errata [ER] TI SPMZ849F, silicon revision 7, checked:
 *   - ADC#14: the first two samples after the ADC clock is enabled may be
 *     wrong -> ADC0 is reset with SRADC after RCGCADC and before it is
 *     configured.
 *   - ADC#08: no sampling if the same oscillator is system and ADC clock
 *     -> PIOSC ADC clock with the MOSC system clock and the PLL kept
 *     powered (CLK module; without the PLL the sequencer stays BUSY).
 *   - ADC#01: retriggering a running sequencer makes it sample
 *     continuously -> ADC_voidStartConversion does nothing while a
 *     conversion is running (Global_u8Busy).
 *   - ADC#07: sequencer priority bug when SS2 and SS3 are both used ->
 *     only SS3 is used.
 *   - ADC#13: glitch on PE3 when PE3 is a GPIO; PE3 is AIN0 here and the
 *     LM35 output is low impedance, so no effect on the measurement.
 *   - ADC#11: ADCCTL.DITHER does not work -> not used.
 *   - ADC#03/#04/#16 (digital comparator, phase offset) and ADC#09
 *     (internal temperature sensor): features not used.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "ADC_cfg.h"
#include "GPIO.h"
#include "CLK.h"
#include "ADC.h"
#include "tm4c123gh6pm.h"

#if ADC_HW_AVERAGE_LOG2 > 6U
#error "ADC: ADC_HW_AVERAGE_LOG2 must be 0..6 (ADCSAC.AVG = 7 is unpredictable)"
#endif

/* 1 from the start of a conversion until its result is collected.
   Used only by the main loop (no interrupt). */
static u8 Global_u8Busy = 0U;

void ADC_voidInit(void)
{
    /* [DS] 13.4.1 step 1: ADC0 clock; wait (init only) for PRADC. */
    SYSCTL_RCGCADC_R |= SYSCTL_RCGCADC_R0;
    while ((SYSCTL_PRADC_R & SYSCTL_PRADC_R0) == 0UL)
    {
    }

    /* Errata ADC#14 / [DS] SRADC: reset ADC0 before configuring it. */
    SYSCTL_SRADC_R |=  SYSCTL_SRADC_R0;
    SYSCTL_SRADC_R &= ~SYSCTL_SRADC_R0;
    while ((SYSCTL_PRADC_R & SYSCTL_PRADC_R0) == 0UL)
    {
    }

    /* Errata ADC#08 / [DS] 13.3.2.6 / 13.4.1: ADC clock = PIOSC, PLL kept
       powered (after the reset, which would clear ADCCC). */
    CLK_voidSetAdcClockPiosc();

    /* [DS] 13.4.1 steps 2-5: PE3 = analog input AIN0. */
    GPIO_voidInitPort(ADC_GPIO_PORT);
    GPIO_voidSetPinAnalog(ADC_GPIO_PORT, ADC_GPIO_PIN);

    /* [DS] 13.4.2: sample sequencer 3. */
    ADC0_ACTSS_R &= ~ADC_ACTSS_ASEN3;                       /* 1. disable   */
    ADC0_EMUX_R   = (ADC0_EMUX_R & ~ADC_EMUX_EM3_M)
                  | ADC_EMUX_EM3_PROCESSOR;                 /* 2. trigger   */
    ADC0_SSMUX3_R = ADC_INPUT_CHANNEL;                      /* 4. AIN0      */
    ADC0_SSCTL3_R = ADC_SSCTL3_IE0 | ADC_SSCTL3_END0;       /* 5. one step:
                                                               end + flag   */
    ADC0_SAC_R    = ADC_HW_AVERAGE_LOG2;                    /* averaging    */
    ADC0_IM_R    &= ~ADC_IM_MASK3;                          /* 6. polled    */
    ADC0_ISC_R    = ADC_ISC_IN3;                            /* clear flag   */
    ADC0_ACTSS_R |= ADC_ACTSS_ASEN3;                        /* 7. enable    */

    Global_u8Busy = 0U;
}

void ADC_voidStartConversion(void)
{
    if (Global_u8Busy == 0U)
    {
        /* Errata ADC#01: only when the previous conversion is collected. */
        ADC0_PSSI_R   = ADC_PSSI_SS3;                       /* [DS] ADCPSSI */
        Global_u8Busy = 1U;
    }
}

u8 ADC_u8GetResult(u16 *Copy_pu16Result)
{
    u8 Local_u8Status;

    if (Global_u8Busy == 0U)
    {
        Local_u8Status = ADC_NO_RESULT;
    }
    else if ((ADC0_RIS_R & ADC_RIS_INR3) == 0UL)
    {
        Local_u8Status = ADC_BUSY;                          /* [DS] ADCRIS */
    }
    else
    {
        /* [DS] ADCSSFIFO3 (12-bit DATA), then clear INR3 via ADCISC. */
        *Copy_pu16Result = (u16)(ADC0_SSFIFO3_R & ADC_SSFIFO3_DATA_M);
        ADC0_ISC_R       = ADC_ISC_IN3;
        Global_u8Busy    = 0U;
        Local_u8Status   = ADC_OK;
    }
    return Local_u8Status;
}

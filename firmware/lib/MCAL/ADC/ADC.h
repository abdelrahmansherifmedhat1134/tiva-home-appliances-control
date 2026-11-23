/******************************************************************************
 * File   : ADC.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : ADC0, sample sequencer 3, one input (AIN0 = PE3), processor
 *          trigger, hardware averaging, polled and non-blocking (REQ
 *          TMP-01, SYS-03): start a conversion, then collect the result in
 *          a later call. A new conversion is never started while one is
 *          running (errata ADC#01). Result: 12 bits, 0..4095 for 0..3.3 V.
 *****************************************************************************/

#ifndef ADC_H_
#define ADC_H_

/* Return values of ADC_u8GetResult. */
#define ADC_OK                  0U      /* *Copy_pu16Result is a new result */
#define ADC_BUSY                1U      /* conversion still running         */
#define ADC_NO_RESULT           2U      /* no conversion started            */

#define ADC_MAX_VALUE           4095U

/* ADC0 clock (+ errata ADC#14 reset), PIOSC ADC clock (CLK, errata ADC#08),
   PE3 analog, SS3 = one sample of AIN0, averaging. Waits (init only) for
   the ADC0 ready bit. */
void ADC_voidInit(void);

/* Start one conversion; ignored while a conversion is running. */
void ADC_voidStartConversion(void);

/* Collect the result of the conversion started last: ADC_OK, ADC_BUSY or
   ADC_NO_RESULT. A result is returned once. */
u8   ADC_u8GetResult(u16 *Copy_pu16Result);

#endif /* ADC_H_ */

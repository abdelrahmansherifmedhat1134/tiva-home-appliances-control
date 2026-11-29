/******************************************************************************
 * File   : LM35.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : LM35 temperature sensor on the ADC (REQ TMP-01). Temperatures
 *          are s16 in tenths of a degree Celsius (275 = 27.5 degC),
 *          truncated toward zero (docs/architecture.md decision 9).
 *          Non-blocking use (REQ SYS-03), every 100 ms:
 *              LM35_u8GetTempX10(&t);   collect the last sample
 *              LM35_voidStartSample();  start the next one
 *          LM35_u8ReadBlocking is for init only (it seeds the average).
 *****************************************************************************/

#ifndef LM35_H_
#define LM35_H_

/* Return values. */
#define LM35_OK                 0U      /* *Copy_ps16TempX10 is a new value  */
#define LM35_BUSY               1U      /* sample still being converted      */
#define LM35_NO_SAMPLE          2U      /* no sample started                 */
#define LM35_TIMEOUT            3U      /* blocking read: no result in time  */
#define LM35_INVALID            4U      /* NULL pointer                      */

/* ADC0 on PE3 (ADC_voidInit: ADC clock, pin, sequencer). */
void LM35_voidInit(void);

/* Start one sample; ignored while a sample is not yet collected. */
void LM35_voidStartSample(void);

/* Collect the sample started last: LM35_OK (value written), LM35_BUSY,
   LM35_NO_SAMPLE or LM35_INVALID. A sample is returned once. */
u8   LM35_u8GetTempX10(s16 *Copy_ps16TempX10);

/* Init only: start a sample and poll for it at most LM35_BLOCKING_MAX_POLLS
   times. LM35_OK (value written), LM35_TIMEOUT (*Copy_ps16TempX10 left
   unchanged) or LM35_INVALID. Never waits without a bound. */
u8   LM35_u8ReadBlocking(s16 *Copy_ps16TempX10);

#endif /* LM35_H_ */

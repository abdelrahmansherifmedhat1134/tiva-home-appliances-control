/******************************************************************************
 * File   : LM35_cfg.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : LM35 conversion constants (REQ TMP-01). The sensor output is on
 *          PE3 = AIN0 (J3.9); the pin and the ADC input are set in the MCAL
 *          file ADC_cfg.h, because ADC_voidInit configures them.
 *          LM35: 10 mV per degC, so 1 mV = 0.1 degC: the input in mV is
 *          already the temperature in tenths of a degree.
 *****************************************************************************/

#ifndef LM35_CFG_H_
#define LM35_CFG_H_

/* ADC reference (VREFP = 3.3 V on this chip, [DS] 13.3.4.1) and full-scale
   count of the 12-bit result: mV = counts * 3300 / 4096. */
#define LM35_VREF_MV            3300UL
#define LM35_ADC_COUNTS         4096UL

/* LM35_u8ReadBlocking (init only): how many times the result is polled
   before giving up. One conversion takes about 16 us (16x hardware
   averaging); one poll is a few dozen CPU cycles at 16 MHz, so 20000 polls
   are several milliseconds, far longer than a conversion. */
#define LM35_BLOCKING_MAX_POLLS 20000UL

#endif /* LM35_CFG_H_ */

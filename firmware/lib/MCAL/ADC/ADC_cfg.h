/******************************************************************************
 * File   : ADC_cfg.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : ADC0 input and averaging. The LM35 output is on PE3 = AIN0,
 *          fixed by the brief (REQ TMP-01; [DS] Table 23-5: PE3 analog
 *          function AIN0). The pin macros use GPIO.h names; they are
 *          expanded in ADC.c, which includes GPIO.h.
 *****************************************************************************/

#ifndef ADC_CFG_H_
#define ADC_CFG_H_

#define ADC_GPIO_PORT           GPIO_PORTE
#define ADC_GPIO_PIN            GPIO_PIN3
#define ADC_INPUT_CHANNEL       0U          /* AIN0 */

/* Hardware averaging, ADCSAC.AVG: 2^AVG samples per result (0..6).
   4 = 16 samples, one result in about 16 us at 1 Msps ([DS] 13.3.3). */
#define ADC_HW_AVERAGE_LOG2     4U

#endif /* ADC_CFG_H_ */

/******************************************************************************
 * File   : LED_cfg.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Pins and polarity of the on-board RGB LED (status and debug
 *          only, docs/specification.md section 7). [UG] SPMU296 Table 2-2: PF1 red,
 *          PF2 blue, PF3 green; each colour is driven through a transistor,
 *          so a high pin lights it.
 *          The pin macros use GPIO.h names; they are expanded in LED.c,
 *          which includes GPIO.h.
 *****************************************************************************/

#ifndef LED_CFG_H_
#define LED_CFG_H_

#define LED_PORT                GPIO_PORTF
#define LED_RED_PIN             GPIO_PIN1
#define LED_BLUE_PIN            GPIO_PIN2
#define LED_GREEN_PIN           GPIO_PIN3

/* Pin level that lights a colour (GPIO_HIGH or GPIO_LOW). */
#define LED_ON_LEVEL            GPIO_HIGH

#endif /* LED_CFG_H_ */

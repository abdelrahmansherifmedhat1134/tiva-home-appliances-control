/******************************************************************************
 * File   : LED.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : On-board RGB LED, one colour per call (status and test results,
 *          docs/test_plan.md section 1). The caller names a colour, never
 *          a pin; the pins are in LED_cfg.h.
 *****************************************************************************/

#ifndef LED_H_
#define LED_H_

/* Colours (Copy_u8Color). */
#define LED_RED                 0U
#define LED_BLUE                1U
#define LED_GREEN               2U
#define LED_COLOR_COUNT         3U

/* States (Copy_u8State). */
#define LED_OFF                 0U
#define LED_ON                  1U

/* Port clock and the three pins as outputs, all off from the first
   driven level (GPIO_voidInitOutputPin). */
void LED_voidInit(void);

/* Switch one colour on or off (LED_ON / LED_OFF). Unknown colours are
   ignored. */
void LED_voidSet(u8 Copy_u8Color, u8 Copy_u8State);

/* Invert one colour. Unknown colours are ignored. */
void LED_voidToggle(u8 Copy_u8Color);

#endif /* LED_H_ */

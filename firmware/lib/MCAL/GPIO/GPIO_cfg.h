/******************************************************************************
 * File   : GPIO_cfg.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Pins the GPIO driver refuses to configure (bit n = pin n).
 *          Board facts, not application choices (docs/specification.md section 7.1,
 *          docs/pin_map.md section 3):
 *          - PB6/PB7 and PD0/PD1: tied together by the 0 ohm R9/R10
 *            ([UG] SPMU296 Tables 2-4, 2-5).
 *          - PC0..PC3: JTAG/SWD to the on-board ICDI ([UG] Table 2-7;
 *            errata GPIO#01 for PC0/TCK).
 *          - PD7 and PF0: locked by GPIOLOCK/GPIOCR at reset ([DS] Table
 *            10-1); this project does not unlock them.
 *          A configuration call (direction, pull-up, open-drain, alternate
 *          function, analog) on one of these pins does nothing.
 *****************************************************************************/

#ifndef GPIO_CFG_H_
#define GPIO_CFG_H_

#define GPIO_RESERVED_PINS_PORTA    0x00U
#define GPIO_RESERVED_PINS_PORTB    0xC0U   /* PB6, PB7 (R9/R10)          */
#define GPIO_RESERVED_PINS_PORTC    0x0FU   /* PC0..PC3 (JTAG/SWD)        */
#define GPIO_RESERVED_PINS_PORTD    0x83U   /* PD0, PD1 (R9/R10), PD7     */
#define GPIO_RESERVED_PINS_PORTE    0x00U
#define GPIO_RESERVED_PINS_PORTF    0x01U   /* PF0 (locked, SW2)          */

#endif /* GPIO_CFG_H_ */

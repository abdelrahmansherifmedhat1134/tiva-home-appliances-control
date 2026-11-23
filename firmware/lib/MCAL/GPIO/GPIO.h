/******************************************************************************
 * File   : GPIO.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : General-purpose I/O, ports A..F on the APB aperture, one pin per
 *          call. Configuration functions are for init (they read-modify-
 *          write port registers and must not be called from an interrupt
 *          handler). GPIO_voidSetPinValue / GPIO_u8GetPinValue use the
 *          masked DATA address and are safe from any context.
 *          Safe start (REQ SYS-02): use GPIO_voidInitOutputPin, which sets
 *          the level while the pin does not drive yet. A value written with
 *          GPIO_voidSetPinValue while the pin is an input is NOT kept by
 *          the hardware (measured, T-MCAL-04).
 *          Invalid ports/pins and the reserved pins of GPIO_cfg.h are
 *          ignored.
 *****************************************************************************/

#ifndef GPIO_H_
#define GPIO_H_

/* Ports (Copy_u8Port). */
#define GPIO_PORTA              0U
#define GPIO_PORTB              1U
#define GPIO_PORTC              2U
#define GPIO_PORTD              3U
#define GPIO_PORTE              4U
#define GPIO_PORTF              5U

/* Pins (Copy_u8Pin). */
#define GPIO_PIN0               0U
#define GPIO_PIN1               1U
#define GPIO_PIN2               2U
#define GPIO_PIN3               3U
#define GPIO_PIN4               4U
#define GPIO_PIN5               5U
#define GPIO_PIN6               6U
#define GPIO_PIN7               7U

/* Direction. */
#define GPIO_INPUT              0U
#define GPIO_OUTPUT             1U

/* Pin level. */
#define GPIO_LOW                0U
#define GPIO_HIGH               1U

/* Pull-up / open-drain. */
#define GPIO_DISABLE            0U
#define GPIO_ENABLE             1U

/* Enable the port clock and wait (init only) until the port is ready. */
void GPIO_voidInitPort(u8 Copy_u8Port);

/* Plain digital GPIO: alternate function and analog mode off, direction
   set, digital enable on. DATA is not changed: an output starts with the
   level last written while it was an output (low after reset). */
void GPIO_voidSetPinDirection(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Direction);

/* Digital output whose first driven level is Copy_u8Level (GPIO_LOW /
   GPIO_HIGH), with no glitch (REQ SYS-02): digital enable off, output,
   level, digital enable on. */
void GPIO_voidInitOutputPin(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Level);

/* Write the output level (GPIO_LOW / GPIO_HIGH) of one pin. */
void GPIO_voidSetPinValue(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Value);

/* Read one pin: GPIO_LOW or GPIO_HIGH (GPIO_LOW for an invalid pin). */
u8   GPIO_u8GetPinValue(u8 Copy_u8Port, u8 Copy_u8Pin);

/* Internal pull-up on/off (GPIO_ENABLE / GPIO_DISABLE). */
void GPIO_voidSetPinPullUp(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Enable);

/* Open-drain output on/off (GPIO_ENABLE / GPIO_DISABLE). */
void GPIO_voidSetPinOpenDrain(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Enable);

/* Peripheral function: AFSEL on, GPIOPCTL field = Copy_u8Pmc (1..15,
   [DS] Table 23-5), analog mode off, digital enable on. */
void GPIO_voidSetPinAltFunc(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Pmc);

/* Analog input (ADC): AFSEL on, digital enable off, analog mode on. */
void GPIO_voidSetPinAnalog(u8 Copy_u8Port, u8 Copy_u8Pin);

#endif /* GPIO_H_ */

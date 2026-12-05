/******************************************************************************
 * File   : LED.c
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : On-board RGB LED on PF1/PF2/PF3 through MCAL GPIO only.
 *          Toggle reads the pin back: for an output pin GPIODATA returns
 *          the level last written ([DS] SPMS376E 10.5, checked on the
 *          board by T-MCAL-03).
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "GPIO.h"
#include "LED_cfg.h"
#include "LED.h"

/* Level that switches a colour off: the other one. */
#define LED_OFF_LEVEL           ((LED_ON_LEVEL == GPIO_HIGH) ? GPIO_LOW : GPIO_HIGH)

#if (LED_ON_LEVEL != GPIO_HIGH) && (LED_ON_LEVEL != GPIO_LOW)
#error "LED: LED_ON_LEVEL must be GPIO_HIGH or GPIO_LOW"
#endif

/* Pin of each colour, indexed by LED_RED / LED_BLUE / LED_GREEN. */
static const u8 Global_au8Pin[LED_COLOR_COUNT] =
{
    LED_RED_PIN,
    LED_BLUE_PIN,
    LED_GREEN_PIN
};

void LED_voidInit(void)
{
    u8 Local_u8Color;

    GPIO_voidInitPort(LED_PORT);
    for (Local_u8Color = 0U; Local_u8Color < LED_COLOR_COUNT; Local_u8Color++)
    {
        GPIO_voidInitOutputPin(LED_PORT, Global_au8Pin[Local_u8Color], LED_OFF_LEVEL);
    }
}

void LED_voidSet(u8 Copy_u8Color, u8 Copy_u8State)
{
    if (Copy_u8Color < LED_COLOR_COUNT)
    {
        GPIO_voidSetPinValue(LED_PORT, Global_au8Pin[Copy_u8Color],
                             (Copy_u8State == LED_ON) ? LED_ON_LEVEL : LED_OFF_LEVEL);
    }
}

void LED_voidToggle(u8 Copy_u8Color)
{
    u8 Local_u8Level;

    if (Copy_u8Color < LED_COLOR_COUNT)
    {
        Local_u8Level = GPIO_u8GetPinValue(LED_PORT, Global_au8Pin[Copy_u8Color]);
        GPIO_voidSetPinValue(LED_PORT, Global_au8Pin[Copy_u8Color],
                             (Local_u8Level == GPIO_HIGH) ? GPIO_LOW : GPIO_HIGH);
    }
}

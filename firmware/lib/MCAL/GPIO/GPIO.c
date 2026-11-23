/******************************************************************************
 * File   : GPIO.c
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : GPIO ports A..F through the APB aperture (GPIOHBCTL reset value;
 *          the port bases are the vendor header's GPIO_PORTx_DATA_BITS_R).
 *
 * Datasheet [DS] TI SPMS376E, sections used:
 *   - 10.2.1.1 "Data Direction Operation" and 10.2.1.2 "Data Register
 *     Operation": address bits [9:2] are a mask, so a write to
 *     base + (1 << pin) * 4 changes only that pin, in one store.
 *   - 10.2.4 "Commit Control", Table 10-1: PC[3:0], PD7 and PF0 are locked
 *     (GPIOCR = 0); they are in GPIO_cfg.h's reserved masks.
 *   - 10.3 "Initialization and Configuration": RCGCGPIO, then DIR, AFSEL
 *     (+ PCTL), drive, PUR/PDR/ODR, DEN or AMSEL, in this order.
 *   - 10.4 Table 10-6 "GPIO Register Map": offsets used below.
 *   - 10.5 Register 1 GPIODATA: "values written in the GPIODATA register
 *     are transferred onto the GPIO port pins if the respective pins have
 *     been configured as outputs through the GPIODIR register".
 *     Measured on this board (T-MCAL-04): a value written while the pin is
 *     an input is NOT kept; when the pin becomes an output it drives the
 *     level last written while it was an output (0 after reset).
 *   - 10.5 Register 18 GPIODEN: with DEN = 0 the pin is "undriven
 *     (tristate)" and does "not drive a logic value on the pin".
 *     Safe start (REQ SYS-02) therefore uses GPIO_voidInitOutputPin:
 *     DEN = 0 (pin floats), DIR = output, DATA = level (accepted now that
 *     the pin is an output), DEN = 1: the first level the pin drives is the
 *     requested one. T-MCAL-04 checks it on the real pins.
 *   - 10.5 GPIOPUR: setting a PUR bit clears the matching PDR bit.
 *   - 5.5 Register 60 RCGCGPIO / Register 108 PRGPIO: clock gate and
 *     peripheral-ready status of each port.
 *
 * Errata [ER] TI SPMZ849F, silicon revision 7, checked:
 *   - GPIO#01: PC0/TCK must not be used as GPIO: PC0..PC3 are reserved.
 *   - GPIO#08: PD4/PD5 (64-pin) have fixed 4 mA drive and no open drain;
 *     not used by this project.
 *   - GPIO#10: edges faster than 2 ns can cause high current; a wiring
 *     matter (short wires, solid ground), no software action.
 *   - GPIO#07: ports P and Q only; not on this device. None other apply.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "GPIO_cfg.h"
#include "GPIO.h"
#include "tm4c123gh6pm.h"

#define GPIO_PORT_COUNT         6U
#define GPIO_PIN_COUNT          8U

/* [DS] Table 10-6: register offsets from the port base, in 32-bit words. */
#define GPIO_OFS_DIR            (0x400UL / 4UL)
#define GPIO_OFS_AFSEL          (0x420UL / 4UL)
#define GPIO_OFS_ODR            (0x50CUL / 4UL)
#define GPIO_OFS_PUR            (0x510UL / 4UL)
#define GPIO_OFS_DEN            (0x51CUL / 4UL)
#define GPIO_OFS_AMSEL          (0x528UL / 4UL)
#define GPIO_OFS_PCTL           (0x52CUL / 4UL)

#define GPIO_PCTL_FIELD_BITS    4U
#define GPIO_PCTL_FIELD_MASK    0xFUL

/* Port base addresses (APB), from the vendor header. Index = GPIO_PORTx. */
static volatile unsigned long * const Global_apu32PortBase[GPIO_PORT_COUNT] =
{
    GPIO_PORTA_DATA_BITS_R,
    GPIO_PORTB_DATA_BITS_R,
    GPIO_PORTC_DATA_BITS_R,
    GPIO_PORTD_DATA_BITS_R,
    GPIO_PORTE_DATA_BITS_R,
    GPIO_PORTF_DATA_BITS_R
};

static const u8 Global_au8ReservedPins[GPIO_PORT_COUNT] =
{
    GPIO_RESERVED_PINS_PORTA,
    GPIO_RESERVED_PINS_PORTB,
    GPIO_RESERVED_PINS_PORTC,
    GPIO_RESERVED_PINS_PORTD,
    GPIO_RESERVED_PINS_PORTE,
    GPIO_RESERVED_PINS_PORTF
};

/* 1 if the port/pin pair exists. */
static u8 GPIO_u8IsValid(u8 Copy_u8Port, u8 Copy_u8Pin)
{
    return (u8)((Copy_u8Port < GPIO_PORT_COUNT) && (Copy_u8Pin < GPIO_PIN_COUNT));
}

/* 1 if the pin may be configured (valid and not reserved). */
static u8 GPIO_u8IsConfigurable(u8 Copy_u8Port, u8 Copy_u8Pin)
{
    u8 Local_u8Ok = 0U;

    if (GPIO_u8IsValid(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        Local_u8Ok = (u8)(GET_BIT(Global_au8ReservedPins[Copy_u8Port], Copy_u8Pin) == 0UL);
    }
    return Local_u8Ok;
}

void GPIO_voidInitPort(u8 Copy_u8Port)
{
    if (Copy_u8Port < GPIO_PORT_COUNT)
    {
        /* [DS] 10.3 step 1: RCGCGPIO bit n = port n (A = 0 ... F = 5). */
        SET_BIT(SYSCTL_RCGCGPIO_R, Copy_u8Port);
        /* [DS] PRGPIO: wait (init only) until the port can be accessed. */
        while (GET_BIT(SYSCTL_PRGPIO_R, Copy_u8Port) == 0UL)
        {
        }
    }
}

void GPIO_voidSetPinDirection(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Direction)
{
    volatile unsigned long *Local_pu32Base;

    if (GPIO_u8IsConfigurable(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        Local_pu32Base = Global_apu32PortBase[Copy_u8Port];

        /* [DS] 10.3 steps 2, 3, 6. DATA is not written: an output starts
           with the level last written while it was an output (use
           GPIO_voidInitOutputPin to choose the first level, SYS-02). */
        if (Copy_u8Direction == GPIO_OUTPUT)
        {
            SET_BIT(Local_pu32Base[GPIO_OFS_DIR], Copy_u8Pin);
        }
        else
        {
            CLR_BIT(Local_pu32Base[GPIO_OFS_DIR], Copy_u8Pin);
        }
        CLR_BIT(Local_pu32Base[GPIO_OFS_AFSEL], Copy_u8Pin);
        CLR_BIT(Local_pu32Base[GPIO_OFS_AMSEL], Copy_u8Pin);
        SET_BIT(Local_pu32Base[GPIO_OFS_DEN],   Copy_u8Pin);
    }
}

void GPIO_voidInitOutputPin(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Level)
{
    volatile unsigned long *Local_pu32Base;

    if (GPIO_u8IsConfigurable(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        Local_pu32Base = Global_apu32PortBase[Copy_u8Port];

        /* REQ SYS-02. [DS] 10.5 GPIODEN: DEN = 0 -> the pin does not drive. */
        CLR_BIT(Local_pu32Base[GPIO_OFS_DEN],   Copy_u8Pin);
        CLR_BIT(Local_pu32Base[GPIO_OFS_AFSEL], Copy_u8Pin);
        CLR_BIT(Local_pu32Base[GPIO_OFS_AMSEL], Copy_u8Pin);
        /* Output, still undriven; the DATA write is kept now ([DS] 10.5
           GPIODATA, measured by T-MCAL-04). */
        SET_BIT(Local_pu32Base[GPIO_OFS_DIR], Copy_u8Pin);
        GPIO_voidSetPinValue(Copy_u8Port, Copy_u8Pin, Copy_u8Level);
        /* Drive: the first driven level is Copy_u8Level. */
        SET_BIT(Local_pu32Base[GPIO_OFS_DEN], Copy_u8Pin);
    }
}

void GPIO_voidSetPinValue(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Value)
{
    if (GPIO_u8IsValid(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        /* [DS] 10.2.1.2: word index (1 << pin) = address mask bit [pin + 2];
           only this pin's DATA bit changes. */
        Global_apu32PortBase[Copy_u8Port][1UL << Copy_u8Pin] =
            (Copy_u8Value == GPIO_LOW) ? 0UL : (1UL << Copy_u8Pin);
    }
}

u8 GPIO_u8GetPinValue(u8 Copy_u8Port, u8 Copy_u8Pin)
{
    u8 Local_u8Value = GPIO_LOW;

    if (GPIO_u8IsValid(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        /* [DS] 10.2.1.2: the masked read returns 0 for all other pins. */
        if (Global_apu32PortBase[Copy_u8Port][1UL << Copy_u8Pin] != 0UL)
        {
            Local_u8Value = GPIO_HIGH;
        }
    }
    return Local_u8Value;
}

void GPIO_voidSetPinPullUp(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Enable)
{
    if (GPIO_u8IsConfigurable(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        /* [DS] 10.3 step 5, GPIOPUR. */
        if (Copy_u8Enable == GPIO_ENABLE)
        {
            SET_BIT(Global_apu32PortBase[Copy_u8Port][GPIO_OFS_PUR], Copy_u8Pin);
        }
        else
        {
            CLR_BIT(Global_apu32PortBase[Copy_u8Port][GPIO_OFS_PUR], Copy_u8Pin);
        }
    }
}

void GPIO_voidSetPinOpenDrain(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Enable)
{
    if (GPIO_u8IsConfigurable(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        /* [DS] 10.3 step 5, GPIOODR. */
        if (Copy_u8Enable == GPIO_ENABLE)
        {
            SET_BIT(Global_apu32PortBase[Copy_u8Port][GPIO_OFS_ODR], Copy_u8Pin);
        }
        else
        {
            CLR_BIT(Global_apu32PortBase[Copy_u8Port][GPIO_OFS_ODR], Copy_u8Pin);
        }
    }
}

void GPIO_voidSetPinAltFunc(u8 Copy_u8Port, u8 Copy_u8Pin, u8 Copy_u8Pmc)
{
    volatile unsigned long *Local_pu32Base;
    u32 Local_u32Pctl;
    u32 Local_u32Shift;

    if (GPIO_u8IsConfigurable(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        Local_pu32Base = Global_apu32PortBase[Copy_u8Port];
        Local_u32Shift = (u32)Copy_u8Pin * GPIO_PCTL_FIELD_BITS;

        /* [DS] 10.3 step 3: AFSEL, then the PMCx field of GPIOPCTL. */
        SET_BIT(Local_pu32Base[GPIO_OFS_AFSEL], Copy_u8Pin);
        Local_u32Pctl  = Local_pu32Base[GPIO_OFS_PCTL];
        Local_u32Pctl &= ~(GPIO_PCTL_FIELD_MASK << Local_u32Shift);
        Local_u32Pctl |= (((u32)Copy_u8Pmc & GPIO_PCTL_FIELD_MASK) << Local_u32Shift);
        Local_pu32Base[GPIO_OFS_PCTL] = Local_u32Pctl;
        /* [DS] 10.3 step 6: digital function. */
        CLR_BIT(Local_pu32Base[GPIO_OFS_AMSEL], Copy_u8Pin);
        SET_BIT(Local_pu32Base[GPIO_OFS_DEN],   Copy_u8Pin);
    }
}

void GPIO_voidSetPinAnalog(u8 Copy_u8Port, u8 Copy_u8Pin)
{
    volatile unsigned long *Local_pu32Base;

    if (GPIO_u8IsConfigurable(Copy_u8Port, Copy_u8Pin) != 0U)
    {
        Local_pu32Base = Global_apu32PortBase[Copy_u8Port];

        /* [DS] 13.4.1 steps 3-5 (ADC module initialization). */
        CLR_BIT(Local_pu32Base[GPIO_OFS_DIR],   Copy_u8Pin);
        SET_BIT(Local_pu32Base[GPIO_OFS_AFSEL], Copy_u8Pin);
        CLR_BIT(Local_pu32Base[GPIO_OFS_DEN],   Copy_u8Pin);
        SET_BIT(Local_pu32Base[GPIO_OFS_AMSEL], Copy_u8Pin);
    }
}

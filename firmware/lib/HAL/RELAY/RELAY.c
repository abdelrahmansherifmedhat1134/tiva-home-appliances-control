/******************************************************************************
 * File   : RELAY.c
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Lamp relay (PA2) and plug relay (PA3) through MCAL GPIO only.
 *
 * Safe start (REQ SYS-02, docs/architecture.md decision 25):
 *   From reset until RELAY_voidInit the pins are inputs with the digital
 *   function off ([DS] SPMS376E 10.5 GPIODIR / GPIODEN reset values), so
 *   they drive nothing and an active-low module stays released.
 *   GPIO_voidInitOutputPin then clears DEN, makes the pin an output, writes
 *   the OFF level and only then sets DEN: the first level the pin drives is
 *   OFF. Writing the level while the pin is still an input does not work on
 *   this chip (the write is ignored, T-MCAL-04).
 *
 * Open-drain (RELAY_DRIVE_OPEN_DRAIN = 1, decision 20):
 *   [DS] 10.3 "Initialization and Configuration" sets GPIOODR (step 5)
 *   before the digital enable GPIODEN (step 6). GPIO_voidSetPinOpenDrain
 *   is called right after the port clock, while the pin is still an input
 *   (GPIODIR = 0 after reset) with DEN = 0: it drives nothing, so setting
 *   ODR cannot make an edge. GPIO_voidInitOutputPin does not touch ODR, so
 *   the pin's first driven state is already open-drain at the OFF level
 *   (released for an active-low module). [DS] 10.5 Register 14 GPIOODR:
 *   with ODR set, a high output is released (not driven); PA2/PA3 are
 *   5 V tolerant ([DS] 10.1, Table 24-1), so the module may pull IN to 5 V.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "GPIO.h"
#include "RELAY_cfg.h"
#include "RELAY.h"

#if (RELAY_ACTIVE_LEVEL != GPIO_HIGH) && (RELAY_ACTIVE_LEVEL != GPIO_LOW)
#error "RELAY: RELAY_ACTIVE_LEVEL must be GPIO_HIGH or GPIO_LOW"
#endif

#if (RELAY_DRIVE_OPEN_DRAIN != 0U) && (RELAY_DRIVE_OPEN_DRAIN != 1U)
#error "RELAY: RELAY_DRIVE_OPEN_DRAIN must be 0 or 1"
#endif

/* Open-drain can only pull low: it can switch on an active-low module, but
   never an active-high one. */
#if (RELAY_DRIVE_OPEN_DRAIN == 1U) && (RELAY_ACTIVE_LEVEL != GPIO_LOW)
#error "RELAY: open-drain drive needs an active-low module (RELAY_ACTIVE_LEVEL GPIO_LOW)"
#endif

/* Level that de-energises a relay: the other one. */
#define RELAY_OFF_LEVEL         ((RELAY_ACTIVE_LEVEL == GPIO_HIGH) ? GPIO_LOW : GPIO_HIGH)

/* Pin of each relay, indexed by RELAY_LAMP / RELAY_PLUG. */
static const u8 Global_au8Pin[RELAY_COUNT] =
{
    RELAY_LAMP_PIN,
    RELAY_PLUG_PIN
};

void RELAY_voidInit(void)
{
    u8 Local_u8Id;

    GPIO_voidInitPort(RELAY_PORT);
    for (Local_u8Id = 0U; Local_u8Id < RELAY_COUNT; Local_u8Id++)
    {
#if RELAY_DRIVE_OPEN_DRAIN == 1U
        /* Before the pin drives (see file header). */
        GPIO_voidSetPinOpenDrain(RELAY_PORT, Global_au8Pin[Local_u8Id], GPIO_ENABLE);
#endif
        /* REQ SYS-02: first driven level = OFF. */
        GPIO_voidInitOutputPin(RELAY_PORT, Global_au8Pin[Local_u8Id], RELAY_OFF_LEVEL);
    }
}

/* REQ LMP-01, PLG-01 */
void RELAY_voidSet(u8 Copy_u8Id, u8 Copy_u8State)
{
    if (Copy_u8Id < RELAY_COUNT)
    {
        GPIO_voidSetPinValue(RELAY_PORT, Global_au8Pin[Copy_u8Id],
                             (Copy_u8State == RELAY_ON) ? RELAY_ACTIVE_LEVEL : RELAY_OFF_LEVEL);
    }
}

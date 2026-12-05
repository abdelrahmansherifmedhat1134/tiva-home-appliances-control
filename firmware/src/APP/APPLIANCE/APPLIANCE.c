/******************************************************************************
 * File   : APPLIANCE.c
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Lamp and plug relay state ownership (REQ LMP-01, PLG-01, LMP-02,
 *          SYS-02; docs/architecture.md section 6.2).
 *****************************************************************************/

#include "std_types.h"
#include "RELAY.h"
#include "APPLIANCE_cfg.h"
#include "APPLIANCE.h"

static u8 Global_u8LampState = APPLIANCE_OFF;
static u8 Global_u8PlugState = APPLIANCE_OFF;

/* Normalise state (anything other than ON becomes OFF), store it, and write
   the relay. Writing the same state again is harmless (architecture 6.2). */
static void APPLIANCE_voidSetChannel(u8 Copy_u8RelayId, u8 *Copy_pu8State, u8 Copy_u8State)
{
    u8 Local_u8Norm = (Copy_u8State == APPLIANCE_ON) ? APPLIANCE_ON : APPLIANCE_OFF;

    *Copy_pu8State = Local_u8Norm;
    RELAY_voidSet(Copy_u8RelayId, (Local_u8Norm == APPLIANCE_ON) ? RELAY_ON : RELAY_OFF);
}

void APPLIANCE_voidInit(void)
{
    /* REQ-SYS-02: RELAY_voidInit was called before this by main/test. */
    APPLIANCE_voidSetChannel(RELAY_LAMP, &Global_u8LampState, APPLIANCE_OFF);
    APPLIANCE_voidSetChannel(RELAY_PLUG, &Global_u8PlugState, APPLIANCE_OFF);
}

void APPLIANCE_voidSetLamp(u8 Copy_u8State)
{
    /* REQ-LMP-01 */
    APPLIANCE_voidSetChannel(RELAY_LAMP, &Global_u8LampState, Copy_u8State);
}

void APPLIANCE_voidSetPlug(u8 Copy_u8State)
{
    /* REQ-PLG-01 */
    APPLIANCE_voidSetChannel(RELAY_PLUG, &Global_u8PlugState, Copy_u8State);
}

u8 APPLIANCE_u8GetLamp(void)
{
    /* REQ-LMP-02: returns the relay state, not the physical lamp. */
    return Global_u8LampState;
}

u8 APPLIANCE_u8GetPlug(void)
{
    /* REQ-PLG-01 */
    return Global_u8PlugState;
}

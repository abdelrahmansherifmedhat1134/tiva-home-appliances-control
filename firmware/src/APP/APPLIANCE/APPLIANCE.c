/******************************************************************************
 * File   : APPLIANCE.c
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Lamp and plug relay state ownership (REQ LMP-01, PLG-01, LMP-02,
 *          SYS-02; docs/architecture.md section 6.2, decision 47).
 *
 *          Lamp XOR (REQ LMP-02, decision 47): lamp = A XOR S, where S is
 *          the manual switch position and A the app's share. Kept here in
 *          the equivalent "two-way switch" form:
 *            - the switch changes (S flips)      -> lamp toggles;
 *            - the app sends LAMP:x              -> lamp = x
 *              (A is set to x XOR S, so the lamp follows the command).
 *          So either the switch or the app can always turn the lamp on or
 *          off, whatever the other one did last.
 *****************************************************************************/

#include "std_types.h"
#include "RELAY.h"
#include "LAMPSW.h"
#include "APPLIANCE_cfg.h"
#include "APPLIANCE.h"

static u8 Global_u8LampState = APPLIANCE_OFF;
static u8 Global_u8PlugState = APPLIANCE_OFF;
static u8 Global_u8SwitchRef = LAMPSW_UNKNOWN;  /* last debounced switch    */
static u8 Global_u8LampEvent = 0U;              /* 1 = switch changed lamp  */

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
    Global_u8SwitchRef = LAMPSW_UNKNOWN;
    Global_u8LampEvent = 0U;
}

/* REQ-LMP-02: manual switch XOR app command (decision 47). */
void APPLIANCE_voidTask(void)
{
    u8 Local_u8Switch;

    LAMPSW_voidUpdate();
    Local_u8Switch = LAMPSW_u8GetState();

    if (Local_u8Switch != LAMPSW_UNKNOWN)
    {
        if (Global_u8SwitchRef == LAMPSW_UNKNOWN)
        {
            /* First debounced position after reset: reference only, the
               lamp stays OFF (REQ-SYS-02). */
            Global_u8SwitchRef = Local_u8Switch;
        }
        else if (Local_u8Switch != Global_u8SwitchRef)
        {
            /* The switch was flipped: toggle the lamp. */
            Global_u8SwitchRef = Local_u8Switch;
            APPLIANCE_voidSetChannel(RELAY_LAMP, &Global_u8LampState,
                                     (Global_u8LampState == APPLIANCE_ON) ? APPLIANCE_OFF : APPLIANCE_ON);
            Global_u8LampEvent = 1U;
        }
        else
        {
            /* Switch unchanged. */
        }
    }
}

void APPLIANCE_voidSetLamp(u8 Copy_u8State)
{
    /* REQ-LMP-01: the app command sets the lamp; the next switch flip
       toggles it again (decision 47). */
    APPLIANCE_voidSetChannel(RELAY_LAMP, &Global_u8LampState, Copy_u8State);
}

void APPLIANCE_voidSetPlug(u8 Copy_u8State)
{
    /* REQ-PLG-01 */
    APPLIANCE_voidSetChannel(RELAY_PLUG, &Global_u8PlugState, Copy_u8State);
}

u8 APPLIANCE_u8GetLamp(void)
{
    /* REQ-LMP-02: the relay is the only path to the lamp, so this is the
       real lamp state (decision 47). */
    return Global_u8LampState;
}

u8 APPLIANCE_u8GetPlug(void)
{
    /* REQ-PLG-01 */
    return Global_u8PlugState;
}

u8 APPLIANCE_u8GetLampEvent(u8 *Copy_pu8State)
{
    u8 Local_u8HasEvent = 0U;

    if ((Copy_pu8State != NULL_PTR) && (Global_u8LampEvent != 0U))
    {
        *Copy_pu8State     = Global_u8LampState;
        Global_u8LampEvent = 0U;
        Local_u8HasEvent   = 1U;
    }

    return Local_u8HasEvent;
}

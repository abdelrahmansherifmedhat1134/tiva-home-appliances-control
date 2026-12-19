/******************************************************************************
 * File   : LAMPSW.c
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Manual lamp switch on PA7 through MCAL GPIO only: input with the
 *          internal pull-up (open contact = high), sampled every 10 ms and
 *          debounced exactly like the door switch (docs/architecture.md
 *          section 6.3):
 *
 *   State          Raw sample each call                   Next
 *   UNKNOWN        LAMPSW_STABLE_COUNT equal samples      OPEN or CLOSED
 *   OPEN/CLOSED    raw = stable                           same, counter = 0
 *   OPEN/CLOSED    raw != stable, counter < STABLE_COUNT  same, counter + 1
 *   OPEN/CLOSED    raw != stable, counter reaches it      other, counter = 0
 *
 *          A bounce shorter than LAMPSW_STABLE_COUNT samples resets the
 *          counter and never changes the state, so one flip of the switch
 *          toggles the lamp exactly once (REQ LMP-02).
 *          All state is used by the main loop only; no interrupt.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "GPIO.h"
#include "LAMPSW_cfg.h"
#include "LAMPSW.h"

#if (LAMPSW_CLOSED_LEVEL != GPIO_HIGH) && (LAMPSW_CLOSED_LEVEL != GPIO_LOW)
#error "LAMPSW: LAMPSW_CLOSED_LEVEL must be GPIO_HIGH or GPIO_LOW"
#endif

#if (LAMPSW_STABLE_COUNT < 1U) || (LAMPSW_STABLE_COUNT > 255U)
#error "LAMPSW: LAMPSW_STABLE_COUNT must be 1..255"
#endif

static u8 Global_u8State     = LAMPSW_UNKNOWN;  /* debounced state          */
static u8 Global_u8Candidate = LAMPSW_UNKNOWN;  /* raw state being counted  */
static u8 Global_u8Count     = 0U;              /* equal samples so far     */

/* Pin level -> switch state, polarity from LAMPSW_cfg.h. */
static u8 LAMPSW_u8ReadRaw(void)
{
    return (GPIO_u8GetPinValue(LAMPSW_PORT, LAMPSW_PIN) == LAMPSW_CLOSED_LEVEL)
           ? LAMPSW_CLOSED : LAMPSW_OPEN;
}

void LAMPSW_voidInit(void)
{
    GPIO_voidInitPort(LAMPSW_PORT);
    GPIO_voidSetPinDirection(LAMPSW_PORT, LAMPSW_PIN, GPIO_INPUT);
    GPIO_voidSetPinPullUp(LAMPSW_PORT, LAMPSW_PIN, GPIO_ENABLE);

    Global_u8State     = LAMPSW_UNKNOWN;
    Global_u8Candidate = LAMPSW_UNKNOWN;
    Global_u8Count     = 0U;
}

/* REQ-LMP-02: debounce of the manual switch. */
void LAMPSW_voidUpdate(void)
{
    u8 Local_u8Raw = LAMPSW_u8ReadRaw();

    if (Global_u8State == LAMPSW_UNKNOWN)
    {
        /* Start-up: count equal samples in a row. */
        if (Local_u8Raw == Global_u8Candidate)
        {
            Global_u8Count++;
        }
        else
        {
            Global_u8Candidate = Local_u8Raw;
            Global_u8Count     = 1U;
        }
        if (Global_u8Count >= LAMPSW_STABLE_COUNT)
        {
            Global_u8State = Global_u8Candidate;
            Global_u8Count = 0U;
        }
    }
    else if (Local_u8Raw == Global_u8State)
    {
        /* Back to the stable state: a bounce, forget it. */
        Global_u8Count = 0U;
    }
    else
    {
        /* Differs from the stable state (with two states, every such
           sample is the same other state). */
        Global_u8Count++;
        if (Global_u8Count >= LAMPSW_STABLE_COUNT)
        {
            Global_u8State = Local_u8Raw;
            Global_u8Count = 0U;
        }
    }
}

u8 LAMPSW_u8GetState(void)
{
    return Global_u8State;
}

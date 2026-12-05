/******************************************************************************
 * File   : DOORSW.c
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Magnetic door switch on PA4 through MCAL GPIO only: input with
 *          the internal pull-up (open contact = high), sampled every 10 ms
 *          and debounced (docs/architecture.md section 6.3):
 *
 *   State          Raw sample each call                   Next
 *   UNKNOWN        DOORSW_STABLE_COUNT equal samples      OPEN or CLOSED
 *   OPEN/CLOSED    raw = stable                           same, counter = 0
 *   OPEN/CLOSED    raw != stable, counter < STABLE_COUNT  same, counter + 1
 *   OPEN/CLOSED    raw != stable, counter reaches it      other, counter = 0
 *
 *          A bounce shorter than DOORSW_STABLE_COUNT samples resets the
 *          counter and never changes the state (REQ DOR-02).
 *          All state is used by the main loop only; no interrupt.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "GPIO.h"
#include "DOORSW_cfg.h"
#include "DOORSW.h"

#if (DOORSW_CLOSED_LEVEL != GPIO_HIGH) && (DOORSW_CLOSED_LEVEL != GPIO_LOW)
#error "DOORSW: DOORSW_CLOSED_LEVEL must be GPIO_HIGH or GPIO_LOW"
#endif

#if (DOORSW_STABLE_COUNT < 1U) || (DOORSW_STABLE_COUNT > 255U)
#error "DOORSW: DOORSW_STABLE_COUNT must be 1..255"
#endif

static u8 Global_u8State     = DOORSW_UNKNOWN;  /* debounced state          */
static u8 Global_u8Candidate = DOORSW_UNKNOWN;  /* raw state being counted  */
static u8 Global_u8Count     = 0U;              /* equal samples so far     */

/* REQ DOR-01: pin level -> door state, polarity from DOORSW_cfg.h. */
static u8 DOORSW_u8ReadRaw(void)
{
    return (GPIO_u8GetPinValue(DOORSW_PORT, DOORSW_PIN) == DOORSW_CLOSED_LEVEL)
           ? DOORSW_CLOSED : DOORSW_OPEN;
}

void DOORSW_voidInit(void)
{
    GPIO_voidInitPort(DOORSW_PORT);
    GPIO_voidSetPinDirection(DOORSW_PORT, DOORSW_PIN, GPIO_INPUT);
    GPIO_voidSetPinPullUp(DOORSW_PORT, DOORSW_PIN, GPIO_ENABLE);

    Global_u8State     = DOORSW_UNKNOWN;
    Global_u8Candidate = DOORSW_UNKNOWN;
    Global_u8Count     = 0U;
}

/* REQ DOR-02: debounce. */
void DOORSW_voidUpdate(void)
{
    u8 Local_u8Raw = DOORSW_u8ReadRaw();

    if (Global_u8State == DOORSW_UNKNOWN)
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
        if (Global_u8Count >= DOORSW_STABLE_COUNT)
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
        if (Global_u8Count >= DOORSW_STABLE_COUNT)
        {
            Global_u8State = Local_u8Raw;
            Global_u8Count = 0U;
        }
    }
}

u8 DOORSW_u8GetState(void)
{
    return Global_u8State;
}

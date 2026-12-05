/******************************************************************************
 * File   : DOOR.c
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Door state machine and change-event FIFO (REQ DOR-02;
 *          docs/architecture.md section 6.4, decisions 15 and 34).
 *****************************************************************************/

#include "std_types.h"
#include "DOORSW.h"
#include "DOOR_cfg.h"
#include "DOOR.h"

#if (DOOR_EVENT_QUEUE_SIZE < 1U) || (DOOR_EVENT_QUEUE_SIZE > 255U)
#error "DOOR: DOOR_EVENT_QUEUE_SIZE must be 1..255"
#endif

static u8 Global_u8State = DOOR_STATE_UNKNOWN;
static u8 Global_au8Queue[DOOR_EVENT_QUEUE_SIZE];
static u8 Global_u8Head  = 0U;
static u8 Global_u8Tail  = 0U;
static u8 Global_u8Count = 0U;

void DOOR_voidInit(void)
{
    Global_u8State = DOOR_STATE_UNKNOWN;
    Global_u8Head  = 0U;
    Global_u8Tail  = 0U;
    Global_u8Count = 0U;
}

/* REQ-DOR-02: sample DOORSW every 10 ms and queue OPEN <-> CLOSED transitions. */
void DOOR_voidTask(void)
{
    u8 Local_u8Raw;
    u8 Local_u8New;

    DOORSW_voidUpdate();
    Local_u8Raw = DOORSW_u8GetState();

    if (Local_u8Raw == DOORSW_OPEN)
    {
        Local_u8New = DOOR_STATE_OPEN;
    }
    else if (Local_u8Raw == DOORSW_CLOSED)
    {
        Local_u8New = DOOR_STATE_CLOSED;
    }
    else
    {
        Local_u8New = DOOR_STATE_UNKNOWN;
    }

    if (Local_u8New != DOOR_STATE_UNKNOWN)
    {
        if (Global_u8State == DOOR_STATE_UNKNOWN)
        {
            /* First debounced state after start-up is not a change (decision 15). */
            Global_u8State = Local_u8New;
        }
        else if (Local_u8New != Global_u8State)
        {
            Global_u8State = Local_u8New;
            if (Global_u8Count < DOOR_EVENT_QUEUE_SIZE)
            {
                Global_au8Queue[Global_u8Tail] = Local_u8New;
                Global_u8Tail = (u8)((Global_u8Tail + 1U) % DOOR_EVENT_QUEUE_SIZE);
                Global_u8Count++;
            }
            else
            {
                /* Queue full: drop the new event. Cannot happen in practice
                   (debounce needs 30 ms while PROTO empties every 10 ms).
                   ASSUMPTION: decision 34 */
            }
        }
        else
        {
            /* State unchanged. */
        }
    }
}

u8 DOOR_u8GetState(void)
{
    return Global_u8State;
}

u8 DOOR_u8GetEvent(u8 *Copy_pu8State)
{
    u8 Local_u8HasEvent = 0U;

    if ((Copy_pu8State != NULL_PTR) && (Global_u8Count > 0U))
    {
        *Copy_pu8State = Global_au8Queue[Global_u8Head];
        Global_u8Head = (u8)((Global_u8Head + 1U) % DOOR_EVENT_QUEUE_SIZE);
        Global_u8Count--;
        Local_u8HasEvent = 1U;
    }

    return Local_u8HasEvent;
}

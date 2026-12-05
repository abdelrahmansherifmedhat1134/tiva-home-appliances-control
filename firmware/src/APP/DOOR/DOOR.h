/******************************************************************************
 * File   : DOOR.h
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Door state tracking and change-event queue over DOORSW
 *          (REQ DOR-02, docs/architecture.md section 6.4).
 *****************************************************************************/

#ifndef DOOR_H_
#define DOOR_H_

#define DOOR_STATE_UNKNOWN      0U
#define DOOR_STATE_OPEN         1U
#define DOOR_STATE_CLOSED       2U

/* Reset tracked door state to UNKNOWN and empty the event queue. */
void DOOR_voidInit(void);

/* Update DOORSW and enqueue any OPEN <-> CLOSED transition. Call every 10 ms. */
void DOOR_voidTask(void);

/* Return last known door state (DOOR_STATE_UNKNOWN until debounced). */
u8   DOOR_u8GetState(void);

/* Pop one door-change event into *Copy_pu8State. Returns 1 if an event was
   available, 0 if empty or Copy_pu8State is NULL_PTR. */
u8   DOOR_u8GetEvent(u8 *Copy_pu8State);

#endif /* DOOR_H_ */

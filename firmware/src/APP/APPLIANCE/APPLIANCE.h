/******************************************************************************
 * File   : APPLIANCE.h
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Lamp and plug appliance state over RELAY (REQ LMP-01, PLG-01,
 *          LMP-02, SYS-02). Owns the relay states; RELAY has no state
 *          getter (docs/architecture.md decision 29).
 *          Lamp = app command XOR manual switch (decision 47): every flip
 *          of the manual switch (LAMPSW) toggles the lamp, every LAMP:x
 *          command sets it. The lamp relay is the only path to the lamp,
 *          so the lamp state reported is the real lamp state.
 *****************************************************************************/

#ifndef APPLIANCE_H_
#define APPLIANCE_H_

#define APPLIANCE_OFF           0U
#define APPLIANCE_ON            1U

/* Initialise both appliance states to OFF and command both relays OFF.
   RELAY_voidInit and LAMPSW_voidInit must be called before this function
   (REQ SYS-02). */
void APPLIANCE_voidInit(void);

/* Manual lamp switch step (REQ LMP-02). Call every 10 ms, before
   PROTO_voidTask: debounces the switch and toggles the lamp on each change.
   The first debounced position after reset is taken as the reference and
   does not toggle the lamp (REQ SYS-02: the lamp stays OFF). */
void APPLIANCE_voidTask(void);

/* Set the lamp to APPLIANCE_ON or APPLIANCE_OFF (other = OFF). */
void APPLIANCE_voidSetLamp(u8 Copy_u8State);

/* Set the plug relay to APPLIANCE_ON or APPLIANCE_OFF (other = OFF). */
void APPLIANCE_voidSetPlug(u8 Copy_u8State);

/* Return the lamp state (lamp relay = lamp, REQ LMP-02). */
u8   APPLIANCE_u8GetLamp(void);

/* Return the commanded plug RELAY state (REQ PLG-01). */
u8   APPLIANCE_u8GetPlug(void);

/* Lamp change made by the manual switch, for the report to the app:
   returns 1 and writes the new lamp state if the switch changed the lamp
   since the last call, else returns 0. */
u8   APPLIANCE_u8GetLampEvent(u8 *Copy_pu8State);

#endif /* APPLIANCE_H_ */

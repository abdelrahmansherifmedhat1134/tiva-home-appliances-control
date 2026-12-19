/******************************************************************************
 * File   : APPLIANCE.h
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Lamp and plug appliance state over RELAY (REQ LMP-01, PLG-01,
 *          LMP-02, SYS-02). Owns the commanded relay states; RELAY has no
 *          state getter (docs/architecture.md decision 29).
 *****************************************************************************/

#ifndef APPLIANCE_H_
#define APPLIANCE_H_

#define APPLIANCE_OFF           0U
#define APPLIANCE_ON            1U

/* Initialise both appliance states to OFF and command both relays OFF.
   RELAY_voidInit must be called before this function (REQ SYS-02). */
void APPLIANCE_voidInit(void);

/* Set the lamp relay to APPLIANCE_ON or APPLIANCE_OFF (other = OFF). */
void APPLIANCE_voidSetLamp(u8 Copy_u8State);

/* Set the plug relay to APPLIANCE_ON or APPLIANCE_OFF (other = OFF). */
void APPLIANCE_voidSetPlug(u8 Copy_u8State);

/* Return the commanded lamp RELAY state, not the lamp itself (REQ LMP-02). */
u8   APPLIANCE_u8GetLamp(void);

/* Return the commanded plug RELAY state (REQ PLG-01). */
u8   APPLIANCE_u8GetPlug(void);

#endif /* APPLIANCE_H_ */

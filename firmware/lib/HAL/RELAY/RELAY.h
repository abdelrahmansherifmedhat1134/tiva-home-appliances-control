/******************************************************************************
 * File   : RELAY.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : The two relay channels, lamp and plug (REQ LMP-01, PLG-01).
 *          The caller says ON or OFF; the pin level that means ON (module
 *          polarity) and the drive mode are hidden in RELAY_cfg.h.
 *          The relay state is what this module commands, not whether the
 *          lamp is lit: the manual switch can light the lamp while the
 *          relay is OFF (REQ LMP-02).
 *          Safe start (REQ SYS-02): RELAY_voidInit is the first module
 *          init after CLK_voidInit; both relays drive OFF from their first
 *          driven level.
 *****************************************************************************/

#ifndef RELAY_H_
#define RELAY_H_

/* Relays (Copy_u8Id). */
#define RELAY_LAMP              0U
#define RELAY_PLUG              1U
#define RELAY_COUNT             2U

/* States (Copy_u8State). */
#define RELAY_OFF               0U
#define RELAY_ON                1U

/* Port clock and both relay pins as outputs that start at the OFF level
   (REQ SYS-02). Safe to call first after CLK_voidInit. */
void RELAY_voidInit(void);

/* Switch one relay (RELAY_ON / RELAY_OFF; any other value means OFF).
   Unknown relays are ignored. */
void RELAY_voidSet(u8 Copy_u8Id, u8 Copy_u8State);

#endif /* RELAY_H_ */

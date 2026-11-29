/******************************************************************************
 * File   : RELAY_cfg.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Relay pins, polarity and drive mode (docs/pin_map.md sections 1
 *          and 6, docs/hardware_safety.md section 4).
 *          Fixed pin map of the brief: lamp relay IN = PA2 (J2.10), plug
 *          relay IN = PA3 (J2.9).
 *          The pin macros use GPIO.h names; they are expanded in RELAY.c,
 *          which includes GPIO.h.
 *****************************************************************************/

#ifndef RELAY_CFG_H_
#define RELAY_CFG_H_

#define RELAY_PORT              GPIO_PORTA
#define RELAY_LAMP_PIN          GPIO_PIN2       /* REQ LMP-01 */
#define RELAY_PLUG_PIN          GPIO_PIN3       /* REQ PLG-01 */

/* Pin level that energises a relay: GPIO_LOW (active-low module) or
   GPIO_HIGH (active-high module).
   ASSUMPTION: active-low until the real module is tested at Stage 3
   (CLAUDE.md section 11 item 6, T-HAL-02). */
#define RELAY_ACTIVE_LEVEL      GPIO_LOW

/* 0 = push-pull output (3.3 V high, 0 V low).
   1 = open-drain output: low = relay ON, released = the module pulls IN up
       to its own 5 V (PA2/PA3 are 5 V tolerant, [DS] 10.1). Only for an
       active-low module that does not release at 3.3 V
       (docs/architecture.md decision 20).
   ASSUMPTION: push-pull until T-HAL-02 shows the module releases at 3.3 V. */
#define RELAY_DRIVE_OPEN_DRAIN  0U

#endif /* RELAY_CFG_H_ */

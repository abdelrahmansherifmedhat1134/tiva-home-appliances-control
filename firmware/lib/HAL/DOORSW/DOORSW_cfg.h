/******************************************************************************
 * File   : DOORSW_cfg.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Door switch pin, polarity and debounce (docs/pin_map.md sections
 *          1 and 6, docs/architecture.md section 6.3).
 *          Fixed pin map of the brief: magnetic door switch on PA4 (J2.8),
 *          other wire to GND; internal pull-up (REQ DOR-01).
 *          The pin macros use GPIO.h names; they are expanded in DOORSW.c,
 *          which includes GPIO.h.
 *****************************************************************************/

#ifndef DOORSW_CFG_H_
#define DOORSW_CFG_H_

#define DOORSW_PORT             GPIO_PORTA
#define DOORSW_PIN              GPIO_PIN4

/* Pin level that means "door closed" (GPIO_LOW or GPIO_HIGH).
   ASSUMPTION: magnet near the sensor = contact closed = PA4 pulled to GND
   = door CLOSED (docs/architecture.md decision 5). NOT YET TESTED on the
   bench: the magnetic switch is not bought yet; T-HAL-03/04 are run when
   it arrives. */
#define DOORSW_CLOSED_LEVEL     GPIO_LOW

/* Equal raw samples, one per DOORSW_voidUpdate call (every 10 ms), needed
   to accept a state: 3 = the contact must be steady for 30 ms
   (docs/specification.md section 9). Range 1..255. */
#define DOORSW_STABLE_COUNT     3U

#endif /* DOORSW_CFG_H_ */

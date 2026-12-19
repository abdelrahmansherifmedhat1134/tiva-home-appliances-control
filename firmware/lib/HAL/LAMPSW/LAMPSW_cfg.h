/******************************************************************************
 * File   : LAMPSW_cfg.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Manual lamp switch pin, polarity and debounce (docs/pin_map.md
 *          section 1.2, docs/architecture.md decision 47).
 *          The wall switch no longer carries mains: it is a low-voltage
 *          contact read on PA7 (J1.10, no on-board connection, [UG]
 *          Table 2-3), other wire to GND; internal pull-up. The lamp is
 *          switched by the lamp relay only, and APPLIANCE combines the
 *          switch and the app command by XOR (REQ LMP-02).
 *          The pin macros use GPIO.h names; they are expanded in LAMPSW.c,
 *          which includes GPIO.h.
 *****************************************************************************/

#ifndef LAMPSW_CFG_H_
#define LAMPSW_CFG_H_

#define LAMPSW_PORT             GPIO_PORTA
#define LAMPSW_PIN              GPIO_PIN7

/* Pin level that means "switch closed" (GPIO_LOW or GPIO_HIGH): the closed
   contact pulls PA7 to GND. Only changes of the switch matter for the
   XOR, so a reversed polarity still toggles the lamp correctly. */
#define LAMPSW_CLOSED_LEVEL     GPIO_LOW

/* Equal raw samples, one per LAMPSW_voidUpdate call (every 10 ms), needed
   to accept a state: 3 = the contact must be steady for 30 ms, as for the
   door switch (CLAUDE.md section 9). Range 1..255. */
#define LAMPSW_STABLE_COUNT     3U

#endif /* LAMPSW_CFG_H_ */

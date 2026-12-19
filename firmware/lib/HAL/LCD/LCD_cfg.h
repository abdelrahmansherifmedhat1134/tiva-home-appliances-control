/******************************************************************************
 * File   : LCD_cfg.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bonus 16x2 character LCD (HD44780-compatible, 4-bit bus):
 *          pins, size and timing (REQ LCD-01, docs/pin_map.md sections
 *          1.1, 4 and 5, docs/architecture.md decisions 40-44).
 *          RS = PA5 (J1.8), E = PA6 (J1.9), D4..D7 = PC4..PC7 (J4.4..J4.7),
 *          RW tied to GND: the LCD is only written and never drives a pin.
 *          The pin macros use GPIO.h names; they are expanded in LCD.c,
 *          which includes GPIO.h and SYS_cfg.h.
 *****************************************************************************/

#ifndef LCD_CFG_H_
#define LCD_CFG_H_

/* REQ LCD-01: pins with no on-board connection ([UG] Tables 2-3, 2-6).
   PC0..PC3 (JTAG/SWD) are never touched: each write uses the masked DATA
   address of its own pin. */
#define LCD_RS_PORT             GPIO_PORTA
#define LCD_RS_PIN              GPIO_PIN5
#define LCD_E_PORT              GPIO_PORTA
#define LCD_E_PIN               GPIO_PIN6
#define LCD_D4_PORT             GPIO_PORTC
#define LCD_D4_PIN              GPIO_PIN4
#define LCD_D5_PORT             GPIO_PORTC
#define LCD_D5_PIN              GPIO_PIN5
#define LCD_D6_PORT             GPIO_PORTC
#define LCD_D6_PIN              GPIO_PIN6
#define LCD_D7_PORT             GPIO_PORTC
#define LCD_D7_PIN              GPIO_PIN7

/* ASSUMPTION: the module accepts the 3.3 V high of the Tiva pins while it
   runs at 5 V (HD44780U VIH1 >= 2.2 V; decision 44). Verified by T-LCD-01;
   if it fails, a 74HCT245 at 5 V goes between the pins and the LCD (the
   pins do not change). */

/* Display size. Row 0 starts at DDRAM address 0x00, row 1 at 0x40. */
#define LCD_ROWS                2U
#define LCD_COLS                16U

/* Start-up wait, in LCD_voidTask calls (10 ms each). The first call can
   come right after LCD_voidInit, so 6 calls give >= 50 ms; the HD44780U
   needs >= 40 ms after VDD reaches 4.5 V. */
#define LCD_POWER_ON_WAIT_TASKS 6U

/* Bus timing, with a wide margin over the HD44780U minimums (tAS 140 ns,
   PWEH 450 ns) because the 3.3 V signals reach a 5 V LCD over jumper
   wires: slow edges and weak contacts need time to settle (bench T-LCD,
   2026-12-19: single wrong bits on D6/D7 with a 1 us pulse).
   One pass of the empty volatile loop takes at least 3 CPU cycles.
   Setup: RS and D4..D7 settle >= 2 us before E rises
   (SYSCLK_HZ / 1 500 000 passes + 1; 16 MHz: 11 passes).
   E pulse: E high >= 5 us (SYSCLK_HZ / 600 000 passes + 1; 16 MHz: 27).
   About 14 us of busy-wait per byte, once per 10 ms call. */
#define LCD_SETUP_LOOPS         ((SYSCLK_HZ / 1500000UL) + 1UL)
#define LCD_E_PULSE_LOOPS       ((SYSCLK_HZ / 600000UL) + 1UL)

/* Self-repair: after this many LCD_voidTask calls in the ready state
   (500 x 10 ms = 5 s), the driver repeats the 4-bit handshake (without
   clear, so the text does not flicker) and redraws every cell. A wrong
   character or a lost half-byte (nibble) caused by a bad contact or
   noise is then repaired within 5 s. Range 50..65535. */
#define LCD_RESYNC_PERIOD_TASKS 500U

#endif /* LCD_CFG_H_ */

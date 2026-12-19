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

/* E pulse: E high >= 450 ns (HD44780U PWEH), about 1 us here.
   One pass of the empty volatile loop takes at least 3 CPU cycles, so
   SYSCLK_HZ / 3 000 000 passes (+1) last >= 1 us at any clock
   (16 MHz: 6 passes, >= 18 cycles = 1.1 us). */
#define LCD_E_PULSE_LOOPS       ((SYSCLK_HZ / 3000000UL) + 1UL)

#endif /* LCD_CFG_H_ */

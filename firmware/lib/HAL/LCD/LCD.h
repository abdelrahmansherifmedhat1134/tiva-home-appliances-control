/******************************************************************************
 * File   : LCD.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bonus 16x2 character LCD, write-only, non-blocking
 *          (REQ LCD-01, LCD-04; docs/architecture.md 4.2 and 6.8).
 *          The caller writes text into a buffer; LCD_voidTask, called
 *          every 10 ms, sends at most one byte per call to the display.
 *          Pins and timing are hidden in LCD_cfg.h. Nothing waits for the
 *          display.
 *****************************************************************************/

#ifndef LCD_H_
#define LCD_H_

/* Status of LCD_u8WriteText. */
#define LCD_OK                  0U
#define LCD_INVALID             1U      /* row, column or NULL pointer       */

/* Port clocks, the six pins as outputs driving low, buffers filled with
   spaces, start-up state machine armed. Sends nothing and never waits. */
void LCD_voidInit(void);

/* Call every 10 ms. Runs the start-up sequence (one step per call), then
   sends at most one byte per call: a set-address command or the next
   changed character. */
void LCD_voidTask(void);

/* Copy text into the wanted buffer at (row, column), clipped at the end of
   the row (no wrap to the other row). Row 0..1, column 0..15.
   LCD_OK, or LCD_INVALID (nothing copied). Works before the LCD is ready;
   the text is shown once start-up is done. */
u8 LCD_u8WriteText(u8 Copy_u8Row, u8 Copy_u8Col, const char *Copy_pcText);

/* Fill the wanted buffer with spaces; LCD_voidTask then erases the cells
   that are not blank (no clear command is sent). */
void LCD_voidClear(void);

/* 1 once the start-up sequence is done, 0 before. */
u8 LCD_u8IsReady(void);

#endif /* LCD_H_ */

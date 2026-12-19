/******************************************************************************
 * File   : DISPLAY.h
 * Layer  : APP
 * Author : Omar Khaled
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bonus LCD content (REQ LCD-02, LCD-03): row 1 the room
 *          temperature (average of the TEMP: values of the last
 *          DISPLAY_TEMP_PERIOD_S seconds, refreshed once per period),
 *          row 2 the limit and the alarm state (each second). Never sends on the Bluetooth link.
 *****************************************************************************/

#ifndef DISPLAY_H_
#define DISPLAY_H_

/* Write the start texts ("Temp: --.-", default limit) into the LCD
   buffer. Call after LCD_voidInit and CLIMATE_voidInit. */
void DISPLAY_voidInit(void);

/* Every second, after CLIMATE_voidSecondTask: row 2 each call, row 1
   once per DISPLAY_TEMP_PERIOD_S calls. */
void DISPLAY_voidSecondTask(void);

#endif /* DISPLAY_H_ */

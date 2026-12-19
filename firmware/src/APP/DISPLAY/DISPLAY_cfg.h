/******************************************************************************
 * File   : DISPLAY_cfg.h
 * Layer  : APP
 * Author : Omar Khaled
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Configuration for DISPLAY, the two rows of the bonus LCD
 *          (REQ LCD-02, LCD-03; docs/architecture.md 4.4, decision 45).
 *****************************************************************************/

#ifndef DISPLAY_CFG_H_
#define DISPLAY_CFG_H_

/* Characters per LCD row (same as LCD_COLS in LCD_cfg.h). */
#define DISPLAY_COLS                16U

/* Degree sign in the HD44780 character ROM (A00). */
#define DISPLAY_DEGREE_CHAR         ((char)0xDF)

/* Temperature row period, in seconds (1..10). The row shows the average
   of the per-second CLIMATE values of the period, so it changes at most
   once per period and does not jitter. Row 2 (limit, alarm) still
   follows each second, so an alarm is shown at once. */
#define DISPLAY_TEMP_PERIOD_S       3U

/* Column where the alarm text ("HIGH" / "  OK") starts on row 2. */
#define DISPLAY_ALARM_COL           12U

#endif /* DISPLAY_CFG_H_ */

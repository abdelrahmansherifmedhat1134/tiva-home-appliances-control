/******************************************************************************
 * File   : CLIMATE.h
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Temperature averaging, limit tracking and alarm evaluation over
 *          LM35 and MAVG (REQ TMP-02, LIM-01, LIM-02; docs/architecture.md
 *          section 6.5).
 *****************************************************************************/

#ifndef CLIMATE_H_
#define CLIMATE_H_

#define CLIMATE_ALARM_OFF           0U
#define CLIMATE_ALARM_ON            1U

/* Initialise window, limit, and alarm; seed average with bounded LM35 read. */
void CLIMATE_voidInit(void);

/* Collect latest LM35 sample into MAVG and start next sample. Call every 100 ms. */
void CLIMATE_voidSampleTask(void);

/* Update reported average and evaluate alarm. Call every 1 s. */
void CLIMATE_voidSecondTask(void);

/* Store new limit in whole degrees C and re-evaluate alarm at once (REQ LIM-02). */
void CLIMATE_voidSetLimit(s16 Copy_s16LimitC);

/* Return last 1 s average temperature in tenths of a degree C. */
s16  CLIMATE_s16GetTempX10(void);

/* Return current limit in whole degrees C. */
s16  CLIMATE_s16GetLimit(void);

/* Return current alarm state: CLIMATE_ALARM_OFF or CLIMATE_ALARM_ON. */
u8   CLIMATE_u8GetAlarm(void);

/* Pop pending alarm-change event into *Copy_pu8Alarm. Returns 1 once per
   change, 0 if none or Copy_pu8Alarm is NULL_PTR. */
u8   CLIMATE_u8GetAlarmEvent(u8 *Copy_pu8Alarm);

/* Pure comparison helper: 1 if Copy_s16TempX10 > Copy_s16LimitC * 10, else 0. */
u8   CLIMATE_u8IsAboveLimit(s16 Copy_s16TempX10, s16 Copy_s16LimitC);

#endif /* CLIMATE_H_ */

/******************************************************************************
 * File   : DOORSW.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Debounced magnetic door switch (REQ DOR-01, DOR-02).
 *          DOORSW_voidUpdate samples the pin once per call and must be
 *          called every 10 ms (the 10 ms task); the debounced state is
 *          read with DOORSW_u8GetState. Reporting changes to the phone is
 *          the job of the APP module DOOR, not of this driver.
 *****************************************************************************/

#ifndef DOORSW_H_
#define DOORSW_H_

/* Debounced states (DOORSW_u8GetState). */
#define DOORSW_UNKNOWN          0U      /* after reset, until the first
                                           DOORSW_STABLE_COUNT equal samples */
#define DOORSW_OPEN             1U
#define DOORSW_CLOSED           2U

/* Port clock, pin as input with the internal pull-up; state UNKNOWN. */
void DOORSW_voidInit(void);

/* One debounce step (docs/architecture.md section 6.3). Call every 10 ms. */
void DOORSW_voidUpdate(void);

/* Debounced state: DOORSW_UNKNOWN, DOORSW_OPEN or DOORSW_CLOSED. */
u8   DOORSW_u8GetState(void);

#endif /* DOORSW_H_ */

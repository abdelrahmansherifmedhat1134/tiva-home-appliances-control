/******************************************************************************
 * File   : LAMPSW.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Debounced manual lamp switch (REQ LMP-02, docs/architecture.md
 *          decision 47). LAMPSW_voidUpdate samples the pin once per call
 *          and must be called every 10 ms (the 10 ms task); the debounced
 *          position is read with LAMPSW_u8GetState. What a change of the
 *          switch does to the lamp is decided by the APP module APPLIANCE.
 *****************************************************************************/

#ifndef LAMPSW_H_
#define LAMPSW_H_

/* Debounced states (LAMPSW_u8GetState). */
#define LAMPSW_UNKNOWN          0U      /* after reset, until the first
                                           LAMPSW_STABLE_COUNT equal samples */
#define LAMPSW_OPEN             1U      /* contact open                     */
#define LAMPSW_CLOSED           2U      /* contact closed                   */

/* Port clock, pin as input with the internal pull-up; state UNKNOWN. */
void LAMPSW_voidInit(void);

/* One debounce step (same scheme as DOORSW). Call every 10 ms. */
void LAMPSW_voidUpdate(void);

/* Debounced state: LAMPSW_UNKNOWN, LAMPSW_OPEN or LAMPSW_CLOSED. */
u8   LAMPSW_u8GetState(void);

#endif /* LAMPSW_H_ */

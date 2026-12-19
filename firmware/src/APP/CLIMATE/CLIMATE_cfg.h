/******************************************************************************
 * File   : CLIMATE_cfg.h
 * Layer  : APP
 * Author : Omar Khaled
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Configuration for CLIMATE (REQ TMP-02, LIM-01).
 *          The averaging window size (MAVG_WINDOW_SIZE) lives in MAVG_cfg.h
 *          and the sample period (SCHED_PERIOD_100MS_MS) lives in SCHED_cfg.h.
 *****************************************************************************/

#ifndef CLIMATE_CFG_H_
#define CLIMATE_CFG_H_

/* Default temperature limit (whole degrees C) before the phone sets one. */
#define CLIMATE_DEFAULT_LIMIT_C     30  /* ASSUMPTION: section 11 item 2 (the brief's example) */

#endif /* CLIMATE_CFG_H_ */

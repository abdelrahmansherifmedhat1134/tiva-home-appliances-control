/******************************************************************************
 * File   : SCHED_cfg.h
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Task IDs, task count and task periods (ms) for SCHED
 *          (REQ SYS-03, docs/architecture.md section 5).
 *****************************************************************************/

#ifndef SCHED_CFG_H_
#define SCHED_CFG_H_

#define SCHED_TASK_10MS         0U
#define SCHED_TASK_100MS        1U
#define SCHED_TASK_1S           2U
#define SCHED_TASK_COUNT        3U

#define SCHED_PERIOD_10MS_MS    10UL
#define SCHED_PERIOD_100MS_MS   100UL
#define SCHED_PERIOD_1S_MS      1000UL

#endif /* SCHED_CFG_H_ */

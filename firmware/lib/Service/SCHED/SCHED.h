/******************************************************************************
 * File   : SCHED.h
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Cooperative periodic scheduler based on caller-supplied tick
 *          values in milliseconds (REQ SYS-03). Pure C, no hardware access.
 *****************************************************************************/

#ifndef SCHED_H_
#define SCHED_H_

#define SCHED_NOT_DUE           0U
#define SCHED_DUE               1U

/* Initialise every task timestamp to Copy_u32Now. */
void SCHED_voidInit(u32 Copy_u32Now);

/* Return SCHED_DUE if Copy_u8Task's period elapsed since its last due time,
   otherwise SCHED_NOT_DUE. Invalid task index returns SCHED_NOT_DUE. */
u8   SCHED_u8IsDue(u8 Copy_u8Task, u32 Copy_u32Now);

#endif /* SCHED_H_ */

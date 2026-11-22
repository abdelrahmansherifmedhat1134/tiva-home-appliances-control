/******************************************************************************
 * File   : std_types.h
 * Layer  : Common (included by every layer)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Fixed-size integer types used by the whole project.
 *          On the Cortex-M4 with IAR: char = 8, short = 16, int = long = 32
 *          bits. u32 is "unsigned long" so it matches the register type of
 *          the vendor header tm4c123gh6pm.h without conversions.
 *****************************************************************************/

#ifndef STD_TYPES_H_
#define STD_TYPES_H_

typedef unsigned char       u8;
typedef unsigned short      u16;
typedef unsigned long       u32;

typedef signed char         s8;
typedef signed short        s16;
typedef signed long         s32;

#define NULL_PTR            ((void *)0)

#endif /* STD_TYPES_H_ */

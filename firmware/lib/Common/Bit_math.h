/******************************************************************************
 * File   : Bit_math.h
 * Layer  : Common (included by every layer)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Single-bit operations on a variable or register.
 *          BIT is a bit number 0..31. A register write with these macros is
 *          a read-modify-write: do not use them on a variable that an ISR
 *          also changes unless interrupts are disabled around the call.
 *****************************************************************************/

#ifndef BIT_MATH_H_
#define BIT_MATH_H_

#define SET_BIT(REG, BIT)   ((REG) |=  (1UL << (BIT)))
#define CLR_BIT(REG, BIT)   ((REG) &= ~(1UL << (BIT)))
#define TOG_BIT(REG, BIT)   ((REG) ^=  (1UL << (BIT)))
#define GET_BIT(REG, BIT)   (((REG) >> (BIT)) & 1UL)

#endif /* BIT_MATH_H_ */

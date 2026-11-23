/******************************************************************************
 * File   : SYSTICK.c
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : SysTick as a 1 ms tick counter.
 *
 * Datasheet [DS] TI SPMS376E, sections used:
 *   - 3.1.1 "System Timer (SysTick)": 24-bit down counter; reload and
 *     current values are undefined at reset; initialization sequence:
 *     1. program STRELOAD, 2. clear STCURRENT by writing any value,
 *     3. configure STCTRL. "When the processor is halted for debugging,
 *     the counter does not decrement."
 *   - 3.3 Registers 1-3 STCTRL (CLK_SRC = 1: system clock, INTEN, ENABLE),
 *     STRELOAD (RELOAD [23:0]), STCURRENT.
 *   - Table 2-9: SysTick is exception 15 (system exception, always
 *     enabled in the NVIC; masked only by PRIMASK).
 *   Period = (RELOAD + 1) / SYSCLK_HZ: 16 000 / 16 MHz = 1 ms; with the
 *   MOSC crystal the tick is as accurate as the crystal.
 *
 * Errata [ER] TI SPMZ849F, silicon revision 7: no SysTick advisory; none
 *   apply. (ELEC#05 PIOSC accuracy is avoided by the MOSC system clock.)
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "SYS_cfg.h"
#include "SYSTICK_cfg.h"
#include "SYSTICK.h"
#include "tm4c123gh6pm.h"

/* Reload value (REQ SYS-04: derived from SYSCLK_HZ at compile time). */
#define SYSTICK_RELOAD          ((SYSCLK_HZ / SYSTICK_TICK_HZ) - 1UL)

#if (SYSCLK_HZ % SYSTICK_TICK_HZ) != 0UL
#error "SYSTICK: SYSCLK_HZ is not a whole multiple of SYSTICK_TICK_HZ"
#endif

#if SYSTICK_RELOAD > 0x00FFFFFFUL
#error "SYSTICK: reload value does not fit the 24-bit STRELOAD register"
#endif

/* Milliseconds since init. Written only by SysTick_Handler. */
static volatile u32 Global_u32Tick = 0UL;

void SYSTICK_voidInit(void)
{
    /* [DS] 3.1.1: stop, then the three-step initialization. */
    NVIC_ST_CTRL_R    = 0UL;
    NVIC_ST_RELOAD_R  = SYSTICK_RELOAD;                     /* step 1 */
    NVIC_ST_CURRENT_R = 0UL;                                /* step 2 */
    Global_u32Tick    = 0UL;
    NVIC_ST_CTRL_R    = NVIC_ST_CTRL_CLK_SRC                /* step 3 */
                      | NVIC_ST_CTRL_INTEN
                      | NVIC_ST_CTRL_ENABLE;
}

u32 SYSTICK_u32GetTick(void)
{
    return Global_u32Tick;
}

/* Exception 15 (name from startup/startup_ewarm.c): only counts. */
void SysTick_Handler(void)
{
    Global_u32Tick++;
}

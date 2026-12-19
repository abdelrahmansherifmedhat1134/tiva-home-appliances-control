/******************************************************************************
 * File   : main.c
 * Layer  : APP
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Application entry point. Initialises MCAL, HAL, SERVICE, and APP
 *          modules in the safe-start order (REQ-SYS-02), enables global
 *          interrupts, and runs the cooperative super-loop dispatching the
 *          10 ms, 100 ms, and 1 s scheduler tasks (REQ-SYS-03).
 *          Bonus LCD (REQ LCD-01..04): built only when APP_LCD_ENABLE is 1,
 *          which the IAR configuration "app_lcd" defines (preprocessor
 *          symbol). Configuration "app" leaves it 0: the application
 *          without the LCD, identical to the version before the bonus.
 *****************************************************************************/

#include "std_types.h"

#include "CLK.h"
#include "NVIC.h"
#include "SYSTICK.h"

#include "RELAY.h"
#include "LED.h"
#include "DOORSW.h"
#include "LAMPSW.h"
#include "LM35.h"
#include "BT.h"

#include "SCHED_cfg.h"
#include "SCHED.h"

#include "APPLIANCE.h"
#include "DOOR.h"
#include "CLIMATE.h"
#include "PROTO.h"

/* 1 = bonus LCD on (IAR configuration app_lcd), 0 = off (app). */
#ifndef APP_LCD_ENABLE
#define APP_LCD_ENABLE 0
#endif

#if (APP_LCD_ENABLE != 0) && (APP_LCD_ENABLE != 1)
#error "main: APP_LCD_ENABLE must be 0 or 1"
#endif

#if APP_LCD_ENABLE == 1
#include "LCD.h"
#include "DISPLAY.h"
#endif

int main(void)
{
    u32 Local_u32Now;

    /* No interrupt until every driver is initialised (PRIMASK = 0 after
       reset, [DS] 2.3.4 PRIMASK). */
    NVIC_voidDisableGlobal();

    CLK_voidInit();                 /* first: MOSC 16 MHz */
    RELAY_voidInit();               /* REQ-SYS-02: safe start OFF right after clock */
    LED_voidInit();
    DOORSW_voidInit();
    LAMPSW_voidInit();              /* manual lamp switch, PA7 (decision 47) */
    LM35_voidInit();
    BT_voidInit();
#if APP_LCD_ENABLE == 1
    LCD_voidInit();                 /* pins low, start-up armed; never waits */
#endif

    APPLIANCE_voidInit();
    DOOR_voidInit();
    CLIMATE_voidInit();             /* bounded blocking LM35 seed */
    PROTO_voidInit();
#if APP_LCD_ENABLE == 1
    DISPLAY_voidInit();             /* "Temp: --.-" until the first second */
#endif

    SYSTICK_voidInit();
    SCHED_voidInit(SYSTICK_u32GetTick());
    NVIC_voidEnableGlobal();

    /* REQ-SYS-03: cooperative super-loop, no blocking after init. */
    for (;;)
    {
        Local_u32Now = SYSTICK_u32GetTick();
        if (SCHED_u8IsDue(SCHED_TASK_10MS, Local_u32Now) == SCHED_DUE)
        {
            DOOR_voidTask();
            APPLIANCE_voidTask();   /* lamp = app XOR manual switch */
            PROTO_voidTask();
#if APP_LCD_ENABLE == 1
            LCD_voidTask();         /* REQ LCD-04: at most one byte */
#endif
        }
        if (SCHED_u8IsDue(SCHED_TASK_100MS, Local_u32Now) == SCHED_DUE)
        {
            CLIMATE_voidSampleTask();
        }
        if (SCHED_u8IsDue(SCHED_TASK_1S, Local_u32Now) == SCHED_DUE)
        {
            CLIMATE_voidSecondTask();
            PROTO_voidSecondTask();
#if APP_LCD_ENABLE == 1
            DISPLAY_voidSecondTask();   /* after CLIMATE: same TEMP value */
#endif
        }
    }
}

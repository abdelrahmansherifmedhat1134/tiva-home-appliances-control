/******************************************************************************
 * File   : CLK.c
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : System clock = 16 MHz MOSC crystal, PLL bypassed; ADC clock =
 *          PIOSC, with the PLL kept powered (docs/architecture.md section 3,
 *          decisions 7 and 24). REQ SYS-04: the frequency is SYSCLK_HZ.
 *
 * Datasheet [DS] TI SPMS376E, sections used:
 *   - 5.2.5.1 "Fundamental Clock Sources", Table 5-3: MOSC as SysClk with
 *     BYPASS = 1, OSCSRC = 0x0. "If the main oscillator is required,
 *     software must enable the main oscillator following reset and allow
 *     the main oscillator to stabilize before changing the clock
 *     reference."
 *   - 5.2.5.2 "Clock Configuration": RCC is used while RCC2.USERCC2 = 0
 *     (its reset value), so RCC2 is not written. The "Important" note of
 *     this section says the MOSCDIS bit "must be set prior to reselecting
 *     the MOSC"; MOSCDIS = 1 disables the MOSC (RCC register table), so
 *     this driver follows the field description: the MOSC is enabled
 *     (MOSCDIS = 0) and has started before OSCSRC selects it.
 *   - Register 8 RCC (offset 0x060, reset 0x078E.3AD1): XTAL [10:6] = 0x15
 *     for 16 MHz, BYPASS [11], PWRDN [13], OSCSRC [5:4], MOSCDIS [0],
 *     USESYSDIV [22] = 0 (no divider: SysClk = 16 MHz).
 *   - Register 4 RIS (offset 0x050): MOSCPUPRIS [8] = "sufficient time has
 *     passed for the MOSC to reach the expected frequency" (a timer, not
 *     a check that the crystal oscillates); MOFRIS [3] = MOSC failure.
 *   - 5.2.5.9 "Main Oscillator Verification Circuit" and Register 11
 *     MOSCCTL (offset 0x07C): CVAL = 1 enables the monitor; with
 *     MOSCIM = 1 a failure switches the system clock to the PIOSC and sets
 *     RIS.MOFRIS (no reset). With MOSCIM = 0 a failure would cause a
 *     power-on reset into the NMI handler, which this project does not use.
 *   - 5.2.5.8 "PLL Operation", Table 24-13: PLL lock (TREADY) after power-up
 *     is at most 512 reference clocks; PLLSTAT.LOCK shows it.
 *   - 13.3.2.6 "Module Clocking" (ADC): "To use the PIOSC to clock the ADC,
 *     first power up the PLL and then enable the PIOSC in the CS bit field
 *     in the ADCCC register, then disable the PLL." The system clock
 *     (16 MHz) must be at least the ADC clock (16 MHz).
 *   - 13.4.1 "Module Initialization": "In order for the ADC module to be
 *     used, the PLL must be enabled".
 *   Measured on this board (silicon revision 7, test_mains/diag_adc.c):
 *   with ADCCC = PIOSC the conversion finishes only while the PLL is
 *   powered; after the "then disable the PLL" step of 13.3.2.6 the
 *   sequencer stays BUSY forever and ADC0 cannot even be reset (PRADC never
 *   returns). This driver therefore follows 13.4.1: the PLL is powered up
 *   and stays powered (locked, but bypassed: it never clocks the CPU).
 *
 * What happens if the crystal does not start: MOSCPUPRIS still sets (it
 *   is a timer). CVAL is then enabled; the monitor sees no valid MOSC,
 *   sets MOFRIS and keeps the PIOSC as system clock, and this driver does
 *   not select the MOSC. The board runs on the 16 MHz PIOSC (+/-3 %,
 *   ELEC#05) and CLK_u8GetSysClkSource returns CLK_SOURCE_PIOSC, which
 *   test_mcal reports as a failure; the ADC then does not sample (ADC#08),
 *   but nothing blocks. If MOSCPUPRIS never sets, the wait ends after
 *   CLK_MOSC_WAIT_LOOPS polls with the same result.
 *
 * Errata [ER] TI SPMZ849F, silicon revision 7, checked:
 *   - ADC#08: ADC does not sample if the MOSC or the PIOSC is both system
 *     and ADC clock. Workaround 2 used: MOSC system clock, PIOSC ADC clock,
 *     plus the PLL left powered (see above).
 *   - ELEC#05: PIOSC may vary more than +/-3 %. Workaround 1 used: the MOSC
 *     is the system clock (UART baud and SysTick are crystal-accurate).
 *   - SYSCTL#03: the MOSC verification circuit does not detect a loss of
 *     clock after the MOSC has been running correctly. Only a crystal that
 *     never starts is caught. The TI workaround (watchdog 1 on the PIOSC)
 *     is not used: no watchdog is in the scope of the brief.
 *   - SYSCTL#14: MOSC single-ended mode power; not applicable (crystal).
 *   - SYSCTL#16 / SYSCTL#21: LDO start-up and RESC; no software action.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "SYS_cfg.h"
#include "CLK_cfg.h"
#include "CLK.h"
#include "tm4c123gh6pm.h"

void CLK_voidInit(void)
{
    u32 Local_u32Rcc;
    u32 Local_u32Loops = 0UL;

    /* Step 1 [DS] RCC: crystal = 16 MHz, MOSC enabled, still running from
       the PIOSC, PLL bypassed and powered down, no system clock divider. */
    Local_u32Rcc  = SYSCTL_RCC_R;
    Local_u32Rcc &= ~(SYSCTL_RCC_XTAL_M | SYSCTL_RCC_OSCSRC_M | SYSCTL_RCC_MOSCDIS | SYSCTL_RCC_USESYSDIV);
    Local_u32Rcc |=  (SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_INT | SYSCTL_RCC_BYPASS | SYSCTL_RCC_PWRDN);
    SYSCTL_RCC_R  = Local_u32Rcc;

    /* Step 2 [DS] RIS.MOSCPUPRIS: wait (init only, bounded) until the MOSC
       start-up time has passed. */
    while (((SYSCTL_RIS_R & SYSCTL_RIS_MOSCPUPRIS) == 0UL) && (Local_u32Loops < CLK_MOSC_WAIT_LOOPS))
    {
        Local_u32Loops++;
    }

    /* Step 3 [DS] 5.2.5.9, MOSCCTL: enable the MOSC monitor now that the
       MOSC runs (enabling it while the MOSC was off would flag a failure).
       MOSCIM = 1: a failure falls back to the PIOSC without a reset. */
    SYSCTL_MOSCCTL_R = SYSCTL_MOSCCTL_CVAL | SYSCTL_MOSCCTL_MOSCIM;

    /* Step 4 [DS] Table 5-3: select the MOSC (OSCSRC = 0, BYPASS = 1) only
       if it started and the monitor reports no failure. */
    if (((SYSCTL_RIS_R & SYSCTL_RIS_MOSCPUPRIS) != 0UL) && ((SYSCTL_RIS_R & SYSCTL_RIS_MOFRIS) == 0UL))
    {
        Local_u32Rcc &= ~SYSCTL_RCC_OSCSRC_M;
        Local_u32Rcc |=  SYSCTL_RCC_OSCSRC_MAIN;
        SYSCTL_RCC_R  =  Local_u32Rcc;
    }
    else
    {
        /* Crystal failed: stay on the PIOSC (see the file header). */
    }
}

void CLK_voidSetAdcClockPiosc(void)
{
    u32 Local_u32Loops = 0UL;

    /* [DS] 13.3.2.6 step 1 / 13.4.1: power up the PLL. BYPASS stays 1, so
       the system clock is still the MOSC. */
    SYSCTL_RCC_R &= ~SYSCTL_RCC_PWRDN;

    /* [DS] 5.2.5.8: wait (init only, bounded) for the PLL to lock. */
    while (((SYSCTL_PLLSTAT_R & SYSCTL_PLLSTAT_LOCK) == 0UL) && (Local_u32Loops < CLK_PLL_WAIT_LOOPS))
    {
        Local_u32Loops++;
    }

    /* [DS] 13.3.2.6 step 2, Register 58 ADCCC: ADC clock = PIOSC. */
    ADC0_CC_R = ADC_CC_CS_PIOSC;

    /* [DS] 13.3.2.6 step 3 ("then disable the PLL") is NOT done: on this
       silicon the ADC stops converting when the PLL is powered down
       (measured with diag_adc, see the file header; [DS] 13.4.1). */
}

u8 CLK_u8GetSysClkSource(void)
{
    u32 Local_u32Rcc = SYSCTL_RCC_R;
    u8  Local_u8Source;

    if ((SYSCTL_RIS_R & SYSCTL_RIS_MOFRIS) != 0UL)
    {
        /* [DS] MOSCCTL: after a MOSC failure the hardware runs from the
           PIOSC whatever RCC.OSCSRC still reads. */
        Local_u8Source = CLK_SOURCE_PIOSC;
    }
    else if ((Local_u32Rcc & SYSCTL_RCC_BYPASS) == 0UL)
    {
        Local_u8Source = CLK_SOURCE_OTHER;          /* PLL */
    }
    else if ((Local_u32Rcc & SYSCTL_RCC_OSCSRC_M) == SYSCTL_RCC_OSCSRC_MAIN)
    {
        Local_u8Source = CLK_SOURCE_MOSC;
    }
    else if ((Local_u32Rcc & SYSCTL_RCC_OSCSRC_M) == SYSCTL_RCC_OSCSRC_INT)
    {
        Local_u8Source = CLK_SOURCE_PIOSC;
    }
    else
    {
        Local_u8Source = CLK_SOURCE_OTHER;          /* PIOSC/4 or LFIOSC */
    }
    return Local_u8Source;
}

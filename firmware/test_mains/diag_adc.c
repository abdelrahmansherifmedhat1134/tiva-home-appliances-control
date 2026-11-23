/******************************************************************************
 * File   : diag_adc.c
 * Layer  : Diagnostic program (isolates the ADC clock set-up)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : test_mcal reported that ADC0 never finishes a conversion with the
 *          16 MHz MOSC as system clock. This program tries the ADC clock
 *          set-up in several variants, one after the other, and prints for
 *          each one whether SS3 finished a conversion, the result, and the
 *          clock/ADC registers, so the cause can be seen instead of guessed.
 *          Variants (each starts with ADC0 reset by SRADC, errata ADC#14),
 *          run once after reset in this order (least risky first, because
 *          a variant that leaves the ADC stuck busy can block the next
 *          reset of ADC0):
 *            V2  ADCCC = PIOSC with PLL up, PLL left running
 *            V5  ADCCC = system clock (MOSC) with PLL left running
 *            V3  ADCCC = PIOSC written without powering the PLL
 *            V1  ADCCC = PIOSC with PLL up, then PLL down ([DS] 13.3.2.6;
 *                what the ADC driver does; seen stuck busy)
 *            V4  ADCCC = system clock (MOSC), PLL down (errata ADC#08 says
 *                this does not sample: control case)
 *          Every wait is bounded (at most about 50 ms) and reported; a
 *          "start" line is printed before each step. This is a one-off
 *          diagnostic, not part of the firmware.
 *
 * DIAGNOSTIC EXCEPTION: like test_base, this file accesses the ADC and
 * clock registers directly (it must try set-ups the ADC driver does not
 * offer). Printing, clock and tick use the MCAL drivers.
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port. One jumper wire.
 * Wiring : PE3 to 3.3V (not VBUS). Without the wire the conversions still
 *          finish or not; only the value is meaningless.
 * Expect : terminal 115200 8N1: one block per variant, "done=yes" or
 *          "done=no", the result and the registers. Runs once; press the
 *          RESET button to run again. LED: none.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "SYS_cfg.h"
#include "CLK.h"
#include "GPIO.h"
#include "NVIC.h"
#include "SYSTICK.h"
#include "UART.h"
#include "tm4c123gh6pm.h"

#define DG_POLL_MAX             200000UL    /* ~50 ms at 16 MHz          */
#define DG_VARIANTS             5U

/* Run order (see the header). */
static const u8 Global_au8Order[DG_VARIANTS] = { 2U, 5U, 3U, 1U, 4U };

static char Global_acLine[100];
static u8   Global_u8Len = 0U;

static void DG_voidClear(void)
{
    Global_u8Len = 0U;
    Global_acLine[0] = '\0';
}

static void DG_voidText(const char *Copy_pcText)
{
    while ((*Copy_pcText != '\0') && (Global_u8Len < 95U))
    {
        Global_acLine[Global_u8Len] = *Copy_pcText;
        Global_u8Len++;
        Copy_pcText++;
    }
    Global_acLine[Global_u8Len] = '\0';
}

static void DG_voidDec(u32 Copy_u32Value)
{
    char Local_acDigits[10];
    u8   Local_u8Count = 0U;
    char Local_acOne[2];

    do
    {
        Local_acDigits[Local_u8Count] = (char)('0' + (char)(Copy_u32Value % 10UL));
        Local_u8Count++;
        Copy_u32Value /= 10UL;
    } while (Copy_u32Value != 0UL);

    Local_acOne[1] = '\0';
    while (Local_u8Count > 0U)
    {
        Local_u8Count--;
        Local_acOne[0] = Local_acDigits[Local_u8Count];
        DG_voidText(Local_acOne);
    }
}

static void DG_voidHex(u32 Copy_u32Value)
{
    static const char Local_acHex[] = "0123456789ABCDEF";
    char Local_acOne[2];
    u8   Local_u8Digit = 8U;

    Local_acOne[1] = '\0';
    DG_voidText("0x");
    while (Local_u8Digit > 0U)
    {
        Local_u8Digit--;
        Local_acOne[0] = Local_acHex[(Copy_u32Value >> (4U * Local_u8Digit)) & 0xFUL];
        DG_voidText(Local_acOne);
    }
}

/* Diagnostic only: wait until the whole line fits in the TX ring. */
static void DG_voidSend(void)
{
    DG_voidText("\r\n");
    while (UART_u8SendString(UART_CH0, Global_acLine) != UART_OK)
    {
    }
}

/* Bounded wait for PRADC; 1 = ready. */
static u8 DG_u8WaitAdcReady(void)
{
    u32 Local_u32Loops = 0UL;

    while (((SYSCTL_PRADC_R & SYSCTL_PRADC_R0) == 0UL) && (Local_u32Loops < DG_POLL_MAX))
    {
        Local_u32Loops++;
    }
    return (u8)((SYSCTL_PRADC_R & SYSCTL_PRADC_R0) != 0UL);
}

static void DG_voidRunVariant(u8 Copy_u8Variant)
{
    u32 Local_u32Loops = 0UL;
    u32 Local_u32Done;

    DG_voidClear();
    DG_voidText("V");
    DG_voidDec(Copy_u8Variant);
    DG_voidText(" start");
    DG_voidSend();

    /* ADC0 clock, ready, reset (errata ADC#14), ready again. */
    SYSCTL_RCGCADC_R |= SYSCTL_RCGCADC_R0;
    if (DG_u8WaitAdcReady() == 0U)
    {
        DG_voidClear();
        DG_voidText("    PRADC not ready after clock enable: variant skipped");
        DG_voidSend();
        return;
    }
    SYSCTL_SRADC_R |=  SYSCTL_SRADC_R0;
    SYSCTL_SRADC_R &= ~SYSCTL_SRADC_R0;
    if (DG_u8WaitAdcReady() == 0U)
    {
        DG_voidClear();
        DG_voidText("    PRADC not ready after SRADC reset: variant skipped");
        DG_voidSend();
        return;
    }
    DG_voidClear();
    DG_voidText("    ADC0 reset ok");
    DG_voidSend();

    /* Clock variant. */
    switch (Copy_u8Variant)
    {
        case 1U:
            SYSCTL_RCC_R &= ~SYSCTL_RCC_PWRDN;
            while (((SYSCTL_PLLSTAT_R & SYSCTL_PLLSTAT_LOCK) == 0UL) && (Local_u32Loops < DG_POLL_MAX))
            {
                Local_u32Loops++;
            }
            ADC0_CC_R = ADC_CC_CS_PIOSC;
            SYSCTL_RCC_R |= SYSCTL_RCC_PWRDN;
            break;
        case 2U:
            SYSCTL_RCC_R &= ~SYSCTL_RCC_PWRDN;
            while (((SYSCTL_PLLSTAT_R & SYSCTL_PLLSTAT_LOCK) == 0UL) && (Local_u32Loops < DG_POLL_MAX))
            {
                Local_u32Loops++;
            }
            ADC0_CC_R = ADC_CC_CS_PIOSC;
            break;
        case 3U:
            SYSCTL_RCC_R |= SYSCTL_RCC_PWRDN;
            ADC0_CC_R = ADC_CC_CS_PIOSC;
            break;
        case 5U:
            SYSCTL_RCC_R &= ~SYSCTL_RCC_PWRDN;
            while (((SYSCTL_PLLSTAT_R & SYSCTL_PLLSTAT_LOCK) == 0UL) && (Local_u32Loops < DG_POLL_MAX))
            {
                Local_u32Loops++;
            }
            ADC0_CC_R = ADC_CC_CS_SYSPLL;
            break;
        default:
            SYSCTL_RCC_R |= SYSCTL_RCC_PWRDN;
            ADC0_CC_R = ADC_CC_CS_SYSPLL;
            break;
    }

    /* PE3 = AIN0 (analog), SS3 one sample, processor trigger, 16x average. */
    GPIO_voidInitPort(GPIO_PORTE);
    GPIO_voidSetPinAnalog(GPIO_PORTE, GPIO_PIN3);
    ADC0_ACTSS_R &= ~ADC_ACTSS_ASEN3;
    ADC0_EMUX_R   = (ADC0_EMUX_R & ~ADC_EMUX_EM3_M) | ADC_EMUX_EM3_PROCESSOR;
    ADC0_SSMUX3_R = 0UL;
    ADC0_SSCTL3_R = ADC_SSCTL3_IE0 | ADC_SSCTL3_END0;
    ADC0_SAC_R    = ADC_SAC_AVG_16X;
    ADC0_IM_R    &= ~ADC_IM_MASK3;
    ADC0_ISC_R    = ADC_ISC_IN3;
    ADC0_ACTSS_R |= ADC_ACTSS_ASEN3;

    /* One conversion, bounded wait. */
    ADC0_PSSI_R = ADC_PSSI_SS3;
    Local_u32Loops = 0UL;
    while (((ADC0_RIS_R & ADC_RIS_INR3) == 0UL) && (Local_u32Loops < DG_POLL_MAX))
    {
        Local_u32Loops++;
    }
    Local_u32Done = ADC0_RIS_R & ADC_RIS_INR3;

    DG_voidClear();
    DG_voidText("V");
    DG_voidDec(Copy_u8Variant);
    DG_voidText((Local_u32Done != 0UL) ? " result: done=yes after " : " result: done=no after ");
    DG_voidDec(Local_u32Loops);
    DG_voidText(" polls, result=");
    DG_voidDec((Local_u32Done != 0UL) ? (ADC0_SSFIFO3_R & ADC_SSFIFO3_DATA_M) : 0UL);
    DG_voidSend();

    DG_voidClear();
    DG_voidText("    RCC=");
    DG_voidHex(SYSCTL_RCC_R);
    DG_voidText(" RCC2=");
    DG_voidHex(SYSCTL_RCC2_R);
    DG_voidText(" PLLSTAT=");
    DG_voidHex(SYSCTL_PLLSTAT_R);
    DG_voidSend();

    DG_voidClear();
    DG_voidText("    ADCCC=");
    DG_voidHex(ADC0_CC_R);
    DG_voidText(" ACTSS=");
    DG_voidHex(ADC0_ACTSS_R);
    DG_voidText(" RIS=");
    DG_voidHex(ADC0_RIS_R);
    DG_voidText(" PC=");
    DG_voidHex(ADC0_PC_R);
    DG_voidSend();

    DG_voidClear();
    DG_voidText("    MOSCCTL=");
    DG_voidHex(SYSCTL_MOSCCTL_R);
    DG_voidText(" RIS(sys)=");
    DG_voidHex(SYSCTL_RIS_R);
    DG_voidText(" CLK src=");
    DG_voidDec(CLK_u8GetSysClkSource());
    DG_voidText(" (0=MOSC)");
    DG_voidSend();

    ADC0_ISC_R = ADC_ISC_IN3;
}

int main(void)
{
    u8 Local_u8Index;

    NVIC_voidDisableGlobal();
    CLK_voidInit();
    UART_voidInit(UART_CH0);
    SYSTICK_voidInit();
    NVIC_voidEnableGlobal();

    DG_voidClear();
    DG_voidText("=== diag_adc: ADC0 SS3 clock variants (PE3 on 3.3V) ===");
    DG_voidSend();
    for (Local_u8Index = 0U; Local_u8Index < DG_VARIANTS; Local_u8Index++)
    {
        DG_voidRunVariant(Global_au8Order[Local_u8Index]);
    }
    DG_voidClear();
    DG_voidText("=== diag_adc finished; press RESET to run again ===");
    DG_voidSend();

    for (;;)
    {
    }
}

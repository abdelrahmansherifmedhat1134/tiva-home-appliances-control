/******************************************************************************
 * File   : test_base.c
 * Layer  : Test program (Phase 0 board smoke test)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Proves toolchain -> flash -> board -> PC terminal before any
 *          driver is written: system clock, SysTick 1 ms tick, RGB LED,
 *          UART0 to the PC, and the chip identity (DID0/DID1).
 *
 * Parts  : LaunchPad + USB cable in the DEBUG port (POWER SELECT = DEBUG).
 * Wiring : none. Only on-board parts are used (SPMU296 schematic):
 *          RGB LED PF1 red / PF2 blue / PF3 green,
 *          UART0 PA0 (U0Rx) / PA1 (U0Tx) -> ICDI virtual COM port.
 * Terminal: the LaunchPad virtual COM port (COM9 here), 115200 8N1.
 *
 * Expect : 1. LED cycles red -> green -> blue, 500 ms per colour.
 *          2. After reset the terminal shows the banner, the clock and UART
 *             settings, DID0 and DID1 (raw hex and decoded).
 *          3. "tick=<seconds>" once per second (1, 2, 3, ...).
 *          4. Every character typed in the terminal is echoed back
 *             (Enter gives a new line).
 *
 * PHASE 0 EXCEPTION: this file accesses registers directly (no MCAL exists
 * yet) and waits on the UART TX FIFO when it is full. Neither is allowed in
 * any other file. The timing of the LED and the tick output comes from the
 * SysTick tick, not from delays.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "SYS_cfg.h"
#include "tm4c123gh6pm.h"

/*---------------------------------------------------------------------------
 * Configuration
 *-------------------------------------------------------------------------*/
#if SYSCLK_HZ != 16000000UL
#error "test_base expects the 16 MHz PIOSC reset clock (SYS_cfg.h)"
#endif

#define TB_TICK_HZ              1000UL      /* 1 ms tick */
#define TB_LED_STEP_MS          500UL
#define TB_PRINT_PERIOD_MS      1000UL
#define TB_UART0_BAUD           115200UL

/* SysTick counts SYSCLK cycles (CLK_SRC = 1); reload = N - 1
   (datasheet, Cortex-M4 peripherals, "System Timer (SysTick)").
   16 MHz / 1000 - 1 = 15999. */
#define TB_SYSTICK_RELOAD       ((SYSCLK_HZ / TB_TICK_HZ) - 1UL)

/* UART baud divisor (datasheet, UART, "Baud-Rate Generation", HSE = 0):
     BRD  = SYSCLK / (16 * baud) = 16 000 000 / 1 843 200 = 8.6806
     IBRD = integer part                                = 8
     FBRD = round(fraction * 64) = round(43.56)          = 44
   Computed once in 1/64 units with rounding:
     BRD64 = (SYSCLK * 4 + baud / 2) / baud = 556 -> IBRD = 556 / 64 = 8,
                                                     FBRD = 556 % 64 = 44
   Real baud = 16 000 000 / (16 * (8 + 44/64)) = 115 108 -> error -0.08 %. */
#define TB_UART0_BRD64          (((SYSCLK_HZ * 4UL) + (TB_UART0_BAUD / 2UL)) / TB_UART0_BAUD)
#define TB_UART0_IBRD           (TB_UART0_BRD64 / 64UL)
#define TB_UART0_FBRD           (TB_UART0_BRD64 % 64UL)

/* On-board RGB LED pins on port F (SPMU296 schematic). */
#define TB_LED_RED_PIN          1U          /* PF1 */
#define TB_LED_BLUE_PIN         2U          /* PF2 */
#define TB_LED_GREEN_PIN        3U          /* PF3 */
#define TB_LED_ALL_MASK         ((1UL << TB_LED_RED_PIN) | (1UL << TB_LED_BLUE_PIN) | (1UL << TB_LED_GREEN_PIN))

/* UART0 pins on port A. */
#define TB_U0RX_PIN             0U          /* PA0 */
#define TB_U0TX_PIN             1U          /* PA1 */
#define TB_U0_PINS_MASK         ((1UL << TB_U0RX_PIN) | (1UL << TB_U0TX_PIN))
#define TB_U0_PCTL_MASK         0x000000FFUL

/* Expected chip identity: DID1.PRTNO for TM4C123GH6PM (vendor header,
   SYSCTL_DID1_PRTNO_TM4C123GH6PM; datasheet, DID1 register). */
#define TB_EXPECTED_PARTNO      0xA1UL

/*---------------------------------------------------------------------------
 * Shared with the SysTick ISR
 *-------------------------------------------------------------------------*/
/* Milliseconds since start. Written only by SysTick_Handler; a 32-bit aligned
   read in the loop is atomic on the Cortex-M4. */
static volatile u32 Global_u32TickMs = 0UL;

/*---------------------------------------------------------------------------
 * Local functions
 *-------------------------------------------------------------------------*/
static void TB_voidInitLed(void);
static void TB_voidSetLed(u8 Copy_u8Step);
static void TB_voidInitSysTick(void);
static void TB_voidInitUart0(void);
static void TB_voidSendChar(u8 Copy_u8Char);
static void TB_voidSendString(const char *Copy_pcText);
static void TB_voidSendDec(u32 Copy_u32Value);
static void TB_voidSendHex(u32 Copy_u32Value, u8 Copy_u8Digits);
static void TB_voidPrintIdentity(void);

/* SysTick ISR: only counts (name from startup_ewarm.c). */
void SysTick_Handler(void)
{
    Global_u32TickMs++;
}

int main(void)
{
    u32 Local_u32Now;
    u32 Local_u32LastLedMs   = 0UL;
    u32 Local_u32LastPrintMs = 0UL;
    u32 Local_u32Seconds     = 0UL;
    u8  Local_u8LedStep      = 0U;
    u8  Local_u8Rx;

    /* Clock: nothing to do, the 16 MHz PIOSC runs from reset (SYS_cfg.h). */

    TB_voidInitLed();
    TB_voidInitUart0();

    TB_voidSendString("\r\n=== test_base: EK-TM4C123GXL smoke test ===\r\n");
    TB_voidSendString("SYSCLK_HZ=");
    TB_voidSendDec(SYSCLK_HZ);
    TB_voidSendString("  UART0 ");
    TB_voidSendDec(TB_UART0_BAUD);
    TB_voidSendString(" 8N1 IBRD=");
    TB_voidSendDec(TB_UART0_IBRD);
    TB_voidSendString(" FBRD=");
    TB_voidSendDec(TB_UART0_FBRD);
    TB_voidSendString("  SysTick reload=");
    TB_voidSendDec(TB_SYSTICK_RELOAD);
    TB_voidSendString("\r\n");
    TB_voidPrintIdentity();
    TB_voidSendString("Type in this terminal: characters are echoed.\r\n");

    /* Interrupts are enabled after reset (PRIMASK = 0), so starting SysTick
       is enough for SysTick_Handler to run. */
    TB_voidInitSysTick();
    TB_voidSetLed(Local_u8LedStep);

    for (;;)
    {
        Local_u32Now = Global_u32TickMs;

        /* RGB LED: next colour every 500 ms. */
        if ((Local_u32Now - Local_u32LastLedMs) >= TB_LED_STEP_MS)
        {
            Local_u32LastLedMs += TB_LED_STEP_MS;
            Local_u8LedStep = (u8)((Local_u8LedStep + 1U) % 3U);
            TB_voidSetLed(Local_u8LedStep);
        }

        /* Seconds counter once per second. */
        if ((Local_u32Now - Local_u32LastPrintMs) >= TB_PRINT_PERIOD_MS)
        {
            Local_u32LastPrintMs += TB_PRINT_PERIOD_MS;
            Local_u32Seconds++;
            TB_voidSendString("tick=");
            TB_voidSendDec(Local_u32Seconds);
            TB_voidSendString("\r\n");
        }

        /* Echo: read a character only if one is waiting (no waiting here). */
        if ((UART0_FR_R & UART_FR_RXFE) == 0UL)
        {
            Local_u8Rx = (u8)(UART0_DR_R & 0xFFUL);
            TB_voidSendChar(Local_u8Rx);
            if (Local_u8Rx == (u8)'\r')
            {
                TB_voidSendChar((u8)'\n');
            }
        }
    }
}

/*---------------------------------------------------------------------------
 * LED: PF1/PF2/PF3 digital outputs, all off.
 *-------------------------------------------------------------------------*/
static void TB_voidInitLed(void)
{
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R5;               /* port F clock */
    while ((SYSCTL_PRGPIO_R & SYSCTL_PRGPIO_R5) == 0UL)    /* port F ready */
    {
    }
    GPIO_PORTF_DATA_R &= ~TB_LED_ALL_MASK;
    GPIO_PORTF_DIR_R  |=  TB_LED_ALL_MASK;
    GPIO_PORTF_DEN_R  |=  TB_LED_ALL_MASK;
}

/* Step 0 = red, 1 = green, 2 = blue. */
static void TB_voidSetLed(u8 Copy_u8Step)
{
    u32 Local_u32Data = GPIO_PORTF_DATA_R & ~TB_LED_ALL_MASK;

    switch (Copy_u8Step)
    {
        case 0U:  SET_BIT(Local_u32Data, TB_LED_RED_PIN);   break;
        case 1U:  SET_BIT(Local_u32Data, TB_LED_GREEN_PIN); break;
        default:  SET_BIT(Local_u32Data, TB_LED_BLUE_PIN);  break;
    }
    GPIO_PORTF_DATA_R = Local_u32Data;
}

/*---------------------------------------------------------------------------
 * SysTick: 1 ms, system clock source, interrupt on.
 *-------------------------------------------------------------------------*/
static void TB_voidInitSysTick(void)
{
    NVIC_ST_CTRL_R    = 0UL;                                /* stop */
    NVIC_ST_RELOAD_R  = TB_SYSTICK_RELOAD & NVIC_ST_RELOAD_M;
    NVIC_ST_CURRENT_R = 0UL;                                /* clear count */
    NVIC_ST_CTRL_R    = NVIC_ST_CTRL_CLK_SRC | NVIC_ST_CTRL_INTEN | NVIC_ST_CTRL_ENABLE;
}

/*---------------------------------------------------------------------------
 * UART0: PA0/PA1, 115200 8N1, FIFOs on, clock = system clock
 * (datasheet, UART, "Initialization and Configuration").
 *-------------------------------------------------------------------------*/
static void TB_voidInitUart0(void)
{
    SYSCTL_RCGCUART_R |= SYSCTL_RCGCUART_R0;
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R0;
    while ((SYSCTL_PRUART_R & SYSCTL_PRUART_R0) == 0UL)
    {
    }
    while ((SYSCTL_PRGPIO_R & SYSCTL_PRGPIO_R0) == 0UL)
    {
    }

    UART0_CTL_R  &= ~UART_CTL_UARTEN;                       /* disable while configuring */
    UART0_IBRD_R  = TB_UART0_IBRD;
    UART0_FBRD_R  = TB_UART0_FBRD;
    UART0_LCRH_R  = UART_LCRH_WLEN_8 | UART_LCRH_FEN;      /* 8 bits, no parity, 1 stop */
    UART0_CC_R    = 0UL;                                    /* baud clock = system clock */
    UART0_CTL_R   = UART_CTL_UARTEN | UART_CTL_TXE | UART_CTL_RXE;

    GPIO_PORTA_AFSEL_R |= TB_U0_PINS_MASK;
    GPIO_PORTA_PCTL_R   = (GPIO_PORTA_PCTL_R & ~TB_U0_PCTL_MASK)
                        | GPIO_PCTL_PA0_U0RX | GPIO_PCTL_PA1_U0TX;
    GPIO_PORTA_DEN_R   |= TB_U0_PINS_MASK;
    GPIO_PORTA_AMSEL_R &= ~TB_U0_PINS_MASK;
}

/* PHASE 0 EXCEPTION: waits only while the 16-byte TX FIFO is full. */
static void TB_voidSendChar(u8 Copy_u8Char)
{
    while ((UART0_FR_R & UART_FR_TXFF) != 0UL)
    {
    }
    UART0_DR_R = (u32)Copy_u8Char;
}

static void TB_voidSendString(const char *Copy_pcText)
{
    while (*Copy_pcText != '\0')
    {
        TB_voidSendChar((u8)*Copy_pcText);
        Copy_pcText++;
    }
}

/* Unsigned decimal, no leading zeros. */
static void TB_voidSendDec(u32 Copy_u32Value)
{
    char Local_acDigits[10];                                /* u32 max = 10 digits */
    u8   Local_u8Count = 0U;

    do
    {
        Local_acDigits[Local_u8Count] = (char)('0' + (char)(Copy_u32Value % 10UL));
        Local_u8Count++;
        Copy_u32Value /= 10UL;
    } while (Copy_u32Value != 0UL);

    while (Local_u8Count > 0U)
    {
        Local_u8Count--;
        TB_voidSendChar((u8)Local_acDigits[Local_u8Count]);
    }
}

/* Hex with a fixed number of digits (1..8), upper case, no "0x". */
static void TB_voidSendHex(u32 Copy_u32Value, u8 Copy_u8Digits)
{
    static const char Local_acHex[] = "0123456789ABCDEF";
    u8 Local_u8Nibble;

    while (Copy_u8Digits > 0U)
    {
        Copy_u8Digits--;
        Local_u8Nibble = (u8)((Copy_u32Value >> (4U * Copy_u8Digits)) & 0xFUL);
        TB_voidSendChar((u8)Local_acHex[Local_u8Nibble]);
    }
}

/*---------------------------------------------------------------------------
 * Chip identity (datasheet, System Control: DID0 and DID1 registers).
 *   DID0: VER [30:28], CLASS [23:16] (0x05 = TM4C123), MAJOR [15:8]
 *         (0 = rev A, 1 = rev B, ...), MINOR [7:0] (metal layer change).
 *   DID1: VER [31:28], FAM [27:24] (0 = Tiva), PARTNO [23:16]
 *         (0xA1 = TM4C123GH6PM), PINCNT [15:13] (3 = 64 pins).
 *-------------------------------------------------------------------------*/
static void TB_voidPrintIdentity(void)
{
    u32 Local_u32Did0   = SYSCTL_DID0_R;
    u32 Local_u32Did1   = SYSCTL_DID1_R;
    u32 Local_u32Major  = (Local_u32Did0 >> 8U)  & 0xFFUL;
    u32 Local_u32Minor  =  Local_u32Did0         & 0xFFUL;
    u32 Local_u32PartNo = (Local_u32Did1 >> 16U) & 0xFFUL;

    TB_voidSendString("DID0=0x");
    TB_voidSendHex(Local_u32Did0, 8U);
    TB_voidSendString("  VER=");
    TB_voidSendDec((Local_u32Did0 >> 28U) & 0x7UL);
    TB_voidSendString(" CLASS=0x");
    TB_voidSendHex((Local_u32Did0 >> 16U) & 0xFFUL, 2U);
    TB_voidSendString(" MAJOR=");
    TB_voidSendDec(Local_u32Major);
    TB_voidSendString(" MINOR=");
    TB_voidSendDec(Local_u32Minor);
    TB_voidSendString(" -> revision ");
    TB_voidSendChar((u8)('A' + (char)Local_u32Major));
    TB_voidSendDec(Local_u32Minor);
    TB_voidSendString("\r\n");

    TB_voidSendString("DID1=0x");
    TB_voidSendHex(Local_u32Did1, 8U);
    TB_voidSendString("  VER=");
    TB_voidSendDec((Local_u32Did1 >> 28U) & 0xFUL);
    TB_voidSendString(" FAM=");
    TB_voidSendDec((Local_u32Did1 >> 24U) & 0xFUL);
    TB_voidSendString(" PARTNO=0x");
    TB_voidSendHex(Local_u32PartNo, 2U);
    TB_voidSendString((Local_u32PartNo == TB_EXPECTED_PARTNO) ? " (TM4C123GH6PM)" : " (NOT TM4C123GH6PM!)");
    TB_voidSendString(" PINCNT=");
    TB_voidSendDec((Local_u32Did1 >> 13U) & 0x7UL);
    TB_voidSendString(((Local_u32Did1 & SYSCTL_DID1_PINCNT_M) == SYSCTL_DID1_PINCNT_64) ? " (64-pin)" : "");
    TB_voidSendString("\r\n");
}

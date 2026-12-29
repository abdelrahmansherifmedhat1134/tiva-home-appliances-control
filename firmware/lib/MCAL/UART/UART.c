/******************************************************************************
 * File   : UART.c
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : UART0 / UART1 with RX and TX ring buffers (REQ COM-01, SYS-03).
 *
 *          Data flow and ownership (single producer / single consumer):
 *          - RX: the handler moves every byte from the RX FIFO into the RX
 *            ring (producer); UART_u8ReceiveByte takes them (consumer).
 *            A byte that arrives while the RX ring is full is dropped.
 *          - TX: UART_u8SendString puts bytes into the TX ring (producer);
 *            only the handler takes them and writes the TX FIFO (consumer).
 *          - Starting a transmission: the TX interrupt fires only when the
 *            TX FIFO level passes the trigger level ([DS] 14.3.9), so an
 *            idle UART with an empty FIFO never raises it by itself. After
 *            queuing, UART_u8SendString therefore sets the channel's IRQ
 *            pending in the NVIC (a write-1 register, no read-modify-write);
 *            the handler then fills the FIFO, and the FIFO-level interrupt
 *            keeps it filled until the ring is empty. TXIM stays enabled,
 *            so UARTIM is written only at init and needs no protection.
 *
 * Datasheet [DS] TI SPMS376E, sections used:
 *   - 14.3.2 "Baud-Rate Generation": BRD = UARTSysClk / (16 * baud)
 *     (HSE = 0); FBRD = integer(BRDF * 64 + 0.5); IBRD/FBRD take effect on
 *     the following LCRH write.
 *   - 14.3.8 "FIFO Operation": 16-byte FIFOs, enabled by LCRH.FEN; IFLS
 *     trigger levels.
 *   - 14.3.9 "Interrupts": RX at the RX trigger level, receive timeout
 *     (RX FIFO not empty and 32 bit periods idle), TX on a transition
 *     through the TX trigger level; ICR clears.
 *   - 14.4 "Initialization and Configuration": RCGCUART, RCGCGPIO, AFSEL,
 *     PCTL; then UARTEN = 0, IBRD, FBRD, LCRH, CC, UARTEN = 1.
 *   - 14.5 Table 14-3 "UART Register Map": offsets used below.
 *   - 5.5 Register 63 RCGCUART, Register 111 PRUART.
 *   - Table 23-5: PA0/PA1 = U0Rx/U0Tx and PB0/PB1 = U1Rx/U1Tx with PMC 1.
 *   - Table 2-9: UART0 = interrupt 5, UART1 = interrupt 6 (vendor header
 *     INT_UARTn = vector number = interrupt + 16).
 *   - 10.1 "Signal Description": all GPIOs are 5 V tolerant except PD4,
 *     PD5, PB0 and PB1 -> PB0 (U1Rx) must not see more than 3.6 V.
 *
 * Baud divisors at SYSCLK_HZ = 16 MHz (BRD64 = (SYSCLK * 4 + baud/2) / baud):
 *   115200: BRD64 = 556  -> IBRD 8,   FBRD 44 -> 115 108 baud, error -0.08 %
 *     9600: BRD64 = 6667 -> IBRD 104, FBRD 11 ->   9 599.5 baud, error -0.005 %
 *   (well inside the +/-2 % an 8N1 link tolerates).
 *
 * Errata [ER] TI SPMZ849F, silicon revision 7, checked:
 *   - UART#01: SIR mode with uDMA burst; SIR and uDMA are not used. None
 *     other apply. ELEC#05 (PIOSC accuracy) is avoided: UARTCC = system
 *     clock = MOSC crystal.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "SYS_cfg.h"
#include "UART_cfg.h"
#include "GPIO.h"
#include "NVIC.h"
#include "RINGBUF.h"
#include "UART.h"
#include "tm4c123gh6pm.h"

#define UART_CHANNEL_COUNT      2U

/* [DS] Table 14-3: register offsets from the UART base, in 32-bit words. */
#define UART_OFS_DR             (0x000UL / 4UL)
#define UART_OFS_FR             (0x018UL / 4UL)
#define UART_OFS_IBRD           (0x024UL / 4UL)
#define UART_OFS_FBRD           (0x028UL / 4UL)
#define UART_OFS_LCRH           (0x02CUL / 4UL)
#define UART_OFS_CTL            (0x030UL / 4UL)
#define UART_OFS_IFLS           (0x034UL / 4UL)
#define UART_OFS_IM             (0x038UL / 4UL)
#define UART_OFS_MIS            (0x040UL / 4UL)
#define UART_OFS_ICR            (0x044UL / 4UL)
#define UART_OFS_CC             (0xFC8UL / 4UL)

/* [DS] Table 2-9: interrupt number = vector number - 16. */
#define UART_IRQ_OFFSET         16U
#define UART0_IRQ               ((u8)(INT_UART0 - UART_IRQ_OFFSET))
#define UART1_IRQ               ((u8)(INT_UART1 - UART_IRQ_OFFSET))

/* [DS] 14.3.2 baud divisor in 1/64 units, rounded (REQ SYS-04). */
#define UART_BRD64(BAUD)        (((SYSCLK_HZ * 4UL) + ((BAUD) / 2UL)) / (BAUD))
#define UART_IBRD(BAUD)         (UART_BRD64(BAUD) / 64UL)
#define UART_FBRD(BAUD)         (UART_BRD64(BAUD) % 64UL)

#if (UART_IBRD(UART0_BAUD) < 1UL) || (UART_IBRD(UART0_BAUD) > 0xFFFFUL)
#error "UART0: baud rate out of range for SYSCLK_HZ"
#endif
#if (UART_IBRD(UART1_BAUD) < 1UL) || (UART_IBRD(UART1_BAUD) > 0xFFFFUL)
#error "UART1: baud rate out of range for SYSCLK_HZ"
#endif
#if !RINGBUF_SIZE_IS_VALID(UART0_RX_RING_SIZE) || !RINGBUF_SIZE_IS_VALID(UART0_TX_RING_SIZE)
#error "UART0: ring sizes must be powers of two from 2 to 128"
#endif
#if !RINGBUF_SIZE_IS_VALID(UART1_RX_RING_SIZE) || !RINGBUF_SIZE_IS_VALID(UART1_TX_RING_SIZE)
#error "UART1: ring sizes must be powers of two from 2 to 128"
#endif

/* Ring storage and state, one set per channel (data shared with the ISRs). */
static volatile u8 Global_au8Uart0RxData[UART0_RX_RING_SIZE];
static volatile u8 Global_au8Uart0TxData[UART0_TX_RING_SIZE];
static volatile u8 Global_au8Uart1RxData[UART1_RX_RING_SIZE];
static volatile u8 Global_au8Uart1TxData[UART1_TX_RING_SIZE];

static RINGBUF_t Global_astRxRing[UART_CHANNEL_COUNT];
static RINGBUF_t Global_astTxRing[UART_CHANNEL_COUNT];

/* UART bases (vendor header: DR is at offset 0). Index = UART_CHx. */
static volatile unsigned long * const Global_apu32UartBase[UART_CHANNEL_COUNT] =
{
    &UART0_DR_R,
    &UART1_DR_R
};

static const u8 Global_au8Irq[UART_CHANNEL_COUNT] = { UART0_IRQ, UART1_IRQ };

static void UART_voidHandleIrq(u8 Copy_u8Channel);

void UART_voidInit(u8 Copy_u8Channel)
{
    volatile unsigned long *Local_pu32Base;
    u8  Local_u8Port;
    u8  Local_u8RxPin;
    u8  Local_u8TxPin;
    u8  Local_u8Pmc;
    u32 Local_u32Ibrd;
    u32 Local_u32Fbrd;

    if (Copy_u8Channel == UART_CH0)
    {
        RINGBUF_voidInit(&Global_astRxRing[UART_CH0], Global_au8Uart0RxData, UART0_RX_RING_SIZE);
        RINGBUF_voidInit(&Global_astTxRing[UART_CH0], Global_au8Uart0TxData, UART0_TX_RING_SIZE);
        Local_u8Port  = UART0_GPIO_PORT;
        Local_u8RxPin = UART0_RX_PIN;
        Local_u8TxPin = UART0_TX_PIN;
        Local_u8Pmc   = UART0_PIN_PMC;
        Local_u32Ibrd = UART_IBRD(UART0_BAUD);
        Local_u32Fbrd = UART_FBRD(UART0_BAUD);
    }
    else if (Copy_u8Channel == UART_CH1)
    {
        RINGBUF_voidInit(&Global_astRxRing[UART_CH1], Global_au8Uart1RxData, UART1_RX_RING_SIZE);
        RINGBUF_voidInit(&Global_astTxRing[UART_CH1], Global_au8Uart1TxData, UART1_TX_RING_SIZE);
        Local_u8Port  = UART1_GPIO_PORT;
        Local_u8RxPin = UART1_RX_PIN;
        Local_u8TxPin = UART1_TX_PIN;
        Local_u8Pmc   = UART1_PIN_PMC;
        Local_u32Ibrd = UART_IBRD(UART1_BAUD);
        Local_u32Fbrd = UART_FBRD(UART1_BAUD);
    }
    else
    {
        return;                                     /* unknown channel */
    }
    Local_pu32Base = Global_apu32UartBase[Copy_u8Channel];

    /* [DS] 14.4 step 1: UART module clock; wait (init only) for PRUART.
       RCGCUART / PRUART bit n = UARTn. */
    SET_BIT(SYSCTL_RCGCUART_R, Copy_u8Channel);
    while (GET_BIT(SYSCTL_PRUART_R, Copy_u8Channel) == 0UL)
    {
    }

    /* [DS] 14.4 steps 2-5: GPIO clock, AFSEL, PCTL (and DEN). */
    GPIO_voidInitPort(Local_u8Port);
    GPIO_voidSetPinAltFunc(Local_u8Port, Local_u8RxPin, Local_u8Pmc);
    GPIO_voidSetPinAltFunc(Local_u8Port, Local_u8TxPin, Local_u8Pmc);

    /* [DS] 14.4 configuration order. */
    Local_pu32Base[UART_OFS_CTL] &= ~UART_CTL_UARTEN;   /* disable while configuring */
    Local_pu32Base[UART_OFS_IBRD] = Local_u32Ibrd;
    Local_pu32Base[UART_OFS_FBRD] = Local_u32Fbrd;
    Local_pu32Base[UART_OFS_LCRH] = UART_LCRH_WLEN_8 | UART_LCRH_FEN;   /* 8N1, FIFOs */
    Local_pu32Base[UART_OFS_CC]   = UART_CC_CS_SYSCLK;                  /* baud clock = SysClk */

    /* [DS] 14.3.8 / 14.3.9: RX interrupt at 1/2 full (8 bytes) plus the
       receive timeout for shorter bursts; TX interrupt when the FIFO drains
       to 1/2. Clear old flags, then unmask RX, RX timeout and TX. */
    Local_pu32Base[UART_OFS_IFLS] = UART_IFLS_RX4_8 | UART_IFLS_TX4_8;
    Local_pu32Base[UART_OFS_ICR]  = UART_ICR_RXIC | UART_ICR_RTIC | UART_ICR_TXIC;
    Local_pu32Base[UART_OFS_IM]   = UART_IM_RXIM | UART_IM_RTIM | UART_IM_TXIM;

    Local_pu32Base[UART_OFS_CTL]  = UART_CTL_UARTEN | UART_CTL_TXE | UART_CTL_RXE;

    /* [DS] 3.4 EN0: the channel's interrupt line (runs once PRIMASK = 0). */
    NVIC_voidEnableIrq(Global_au8Irq[Copy_u8Channel]);
}

u8 UART_u8ReceiveByte(u8 Copy_u8Channel, u8 *Copy_pu8Byte)
{
    u8 Local_u8Status = UART_INVALID;

    if ((Copy_u8Channel < UART_CHANNEL_COUNT) && (Copy_pu8Byte != NULL_PTR))
    {
        Local_u8Status = (RINGBUF_u8Pop(&Global_astRxRing[Copy_u8Channel], Copy_pu8Byte) == RINGBUF_OK)
                       ? UART_OK : UART_NO_DATA;
    }
    return Local_u8Status;
}

u8 UART_u8SendString(u8 Copy_u8Channel, const char *Copy_pcText)
{
    u8  Local_u8Status = UART_INVALID;
    u16 Local_u16Length = 0U;
    u16 Local_u16Index;
    u8  Local_u8Free;

    if ((Copy_u8Channel < UART_CHANNEL_COUNT) && (Copy_pcText != NULL_PTR))
    {
        /* The free space can only grow while we look (the handler is the
           only consumer), so "fits now" stays true until the bytes are in. */
        Local_u8Free = RINGBUF_u8GetFree(&Global_astTxRing[Copy_u8Channel]);
        while ((Copy_pcText[Local_u16Length] != '\0') && (Local_u16Length <= (u16)Local_u8Free))
        {
            Local_u16Length++;
        }

        if (Local_u16Length > (u16)Local_u8Free)
        {
            Local_u8Status = UART_BUSY;             /* refused whole (decision 18) */
        }
        else
        {
            for (Local_u16Index = 0U; Local_u16Index < Local_u16Length; Local_u16Index++)
            {
                (void)RINGBUF_u8Push(&Global_astTxRing[Copy_u8Channel], (u8)Copy_pcText[Local_u16Index]);
            }
            /* Start (or keep) the transmission: see the file header. */
            NVIC_voidSetPendingIrq(Global_au8Irq[Copy_u8Channel]);
            Local_u8Status = UART_OK;
        }
    }
    return Local_u8Status;
}

u8 UART_u8GetTxFree(u8 Copy_u8Channel)
{
    u8 Local_u8Free = 0U;

    if (Copy_u8Channel < UART_CHANNEL_COUNT)
    {
        Local_u8Free = RINGBUF_u8GetFree(&Global_astTxRing[Copy_u8Channel]);
    }
    return Local_u8Free;
}

/* Common handler body: only moves bytes (docs/specification.md section 4). */
static void UART_voidHandleIrq(u8 Copy_u8Channel)
{
    volatile unsigned long *Local_pu32Base = Global_apu32UartBase[Copy_u8Channel];
    u8 Local_u8Byte;

    /* [DS] 14.3.9: clear the RX, RX-timeout and TX causes first; a new
       event after this point raises the interrupt again. */
    Local_pu32Base[UART_OFS_ICR] = UART_ICR_RXIC | UART_ICR_RTIC | UART_ICR_TXIC;

    /* RX FIFO -> RX ring (a byte is dropped if the ring is full). */
    while ((Local_pu32Base[UART_OFS_FR] & UART_FR_RXFE) == 0UL)
    {
        Local_u8Byte = (u8)(Local_pu32Base[UART_OFS_DR] & UART_DR_DATA_M);
        (void)RINGBUF_u8Push(&Global_astRxRing[Copy_u8Channel], Local_u8Byte);
    }

    /* TX ring -> TX FIFO, until the FIFO is full or the ring is empty. */
    while ((Local_pu32Base[UART_OFS_FR] & UART_FR_TXFF) == 0UL)
    {
        if (RINGBUF_u8Pop(&Global_astTxRing[Copy_u8Channel], &Local_u8Byte) != RINGBUF_OK)
        {
            break;
        }
        Local_pu32Base[UART_OFS_DR] = (u32)Local_u8Byte;
    }
}

/* Vector names from startup/startup_ewarm.c. */
void UART0_Handler(void)
{
    UART_voidHandleIrq(UART_CH0);
}

void UART1_Handler(void)
{
    UART_voidHandleIrq(UART_CH1);
}

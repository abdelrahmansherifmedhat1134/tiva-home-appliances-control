/******************************************************************************
 * File   : UART.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Interrupt-driven UART0 (debug, 115200) and UART1 (HC-05, 9600),
 *          8N1, FIFOs on. Every channel has an RX ring (filled by its
 *          interrupt handler) and a TX ring (emptied into the TX FIFO by
 *          its interrupt handler). No function waits for the hardware
 *          (REQ SYS-03).
 *          The interrupts run only after NVIC_voidEnableGlobal; UART_voidInit
 *          enables the channel's IRQ line in the NVIC.
 *****************************************************************************/

#ifndef UART_H_
#define UART_H_

/* Channels (Copy_u8Channel). */
#define UART_CH0                0U      /* PA0/PA1, virtual COM port     */
#define UART_CH1                1U      /* PB0/PB1, HC-05                */

/* Return values. */
#define UART_OK                 0U
#define UART_NO_DATA            1U      /* receive: RX ring empty        */
#define UART_BUSY               2U      /* send: not enough room, nothing queued */
#define UART_INVALID            3U      /* unknown channel or NULL text  */

/* Clocks, pins, baud, 8N1, FIFOs, interrupts (RX, RX timeout, TX) and the
   channel's NVIC line. Waits (init only) for the clocks to be ready. */
void UART_voidInit(u8 Copy_u8Channel);

/* Take one received byte: UART_OK (*Copy_pu8Byte set) or UART_NO_DATA. */
u8   UART_u8ReceiveByte(u8 Copy_u8Channel, u8 *Copy_pu8Byte);

/* Queue a '\0'-terminated string for sending. The whole string is queued,
   or nothing (UART_BUSY) if it does not fit in the free TX ring space
   (docs/architecture.md decision 18). An empty string returns UART_OK. */
u8   UART_u8SendString(u8 Copy_u8Channel, const char *Copy_pcText);

/* Free places in the TX ring (to pace large outputs). */
u8   UART_u8GetTxFree(u8 Copy_u8Channel);

#endif /* UART_H_ */

/******************************************************************************
 * File   : UART_cfg.h
 * Layer  : MCAL
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : UART channels, baud rates, pins and ring sizes.
 *          UART0: PA0 = U0Rx, PA1 = U0Tx -> ICDI virtual COM port (debug,
 *                 [UG] SPMU296 Table 2-8).
 *          UART1: PB0 = U1Rx (HC-05 TXD), PB1 = U1Tx (HC-05 RXD), fixed pin
 *                 map of the brief (REQ COM-01). PB0/PB1 are NOT 5 V
 *                 tolerant ([DS] 10.1; docs/pin_map.md section 4): the
 *                 HC-05 TXD level must stay <= 3.6 V.
 *          Pin mux: PMC = 1 for U0Rx/U0Tx/U1Rx/U1Tx ([DS] Table 23-5).
 *          Ring sizes: powers of two, 2..128 (RINGBUF.h).
 *          The pin macros use GPIO.h names; they are expanded in UART.c,
 *          which includes GPIO.h.
 *****************************************************************************/

#ifndef UART_CFG_H_
#define UART_CFG_H_

/* UART0: debug / test output on the PC terminal. */
#define UART0_BAUD              115200UL
#define UART0_RX_RING_SIZE      16U
#define UART0_TX_RING_SIZE      128U
#define UART0_GPIO_PORT         GPIO_PORTA
#define UART0_RX_PIN            GPIO_PIN0
#define UART0_TX_PIN            GPIO_PIN1
#define UART0_PIN_PMC           1U

/* UART1: HC-05 Bluetooth module (REQ COM-01: 9600 8N1).
   ASSUMPTION: the module still has its factory baud rate 9600 (checked
   at Stage 2, T-HAL-08). */
#define UART1_BAUD              9600UL
#define UART1_RX_RING_SIZE      64U
#define UART1_TX_RING_SIZE      128U
#define UART1_GPIO_PORT         GPIO_PORTB
#define UART1_RX_PIN            GPIO_PIN0
#define UART1_TX_PIN            GPIO_PIN1
#define UART1_PIN_PMC           1U

#endif /* UART_CFG_H_ */

/******************************************************************************
 * File   : BT_cfg.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : HC-05 link settings (REQ COM-01). The HC-05 is on UART1:
 *          PB0 = U1Rx <- HC-05 TXD (J1.3), PB1 = U1Tx -> HC-05 RXD (J1.4).
 *          Pins, baud (9600) and ring sizes are in the MCAL file
 *          UART_cfg.h, because UART_voidInit configures them.
 *          The channel macro uses a UART.h name; it is expanded in BT.c,
 *          which includes UART.h.
 *****************************************************************************/

#ifndef BT_CFG_H_
#define BT_CFG_H_

#define BT_UART_CHANNEL         UART_CH1

/* Longest line BT_u8SendLine accepts, without the '\n' it adds. The
   longest protocol line is "ACK:" + a 31-character command (CMD line
   buffer of 32) = 35 characters. Must stay below the UART1 TX ring size
   (128, UART_cfg.h) so that a whole line can ever fit. */
#define BT_LINE_MAX             48U

#endif /* BT_CFG_H_ */

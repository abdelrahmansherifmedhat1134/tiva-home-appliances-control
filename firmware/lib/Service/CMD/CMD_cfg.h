/******************************************************************************
 * File   : CMD_cfg.h
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Line buffer size for CMD (REQ COM-02, docs/uart_protocol.md
 *          section 4).
 *****************************************************************************/

#ifndef CMD_CFG_H_
#define CMD_CFG_H_

#define CMD_LINE_SIZE   32U     /* 31 characters + terminating 0 (uart_protocol.md 4) */

#endif /* CMD_CFG_H_ */

/******************************************************************************
 * File   : PROTO_cfg.h
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Configuration for PROTO (REQ COM-02..04, docs/uart_protocol.md
 *          section 6).
 *****************************************************************************/

#ifndef PROTO_CFG_H_
#define PROTO_CFG_H_

#define PROTO_LINE_MAX              40U /* longest line built here; must be <= BT_LINE_MAX (48) */
#define PROTO_MAX_BYTES_PER_PASS    64U /* RX bytes handled per 10 ms pass (= RX ring size)     */

#endif /* PROTO_CFG_H_ */

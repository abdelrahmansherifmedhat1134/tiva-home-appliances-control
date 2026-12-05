/******************************************************************************
 * File   : PROTO.h
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bluetooth ASCII protocol dispatcher and periodic reporter
 *          (REQ LMP-01, PLG-01, LIM-01, LIM-02, TMP-02, DOR-02, COM-02..04).
 *          Only PROTO sends on the Bluetooth link.
 *****************************************************************************/

#ifndef PROTO_H_
#define PROTO_H_

/* Reset command line assembler and pending status-reply state. */
void PROTO_voidInit(void);

/* Drain RX bytes, dispatch commands, and emit DOOR/ALARM/STATUS lines.
   Call every 10 ms. */
void PROTO_voidTask(void);

/* Send periodic TEMP:xx.x line and toggle the blue heartbeat LED.
   Call every 1 s (after CLIMATE_voidSecondTask). */
void PROTO_voidSecondTask(void);

#endif /* PROTO_H_ */

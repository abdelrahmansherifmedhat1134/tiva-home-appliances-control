/******************************************************************************
 * File   : CMD.h
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Line assembly and command parsing for the Bluetooth ASCII
 *          protocol (REQ COM-02, LMP-01, PLG-01, LIM-01, COM-03).
 *          Pure C, no hardware access; CMD never transmits replies.
 *****************************************************************************/

#ifndef CMD_H_
#define CMD_H_

#include "CMD_cfg.h"

/* Return values of CMD_u8PutChar. */
#define CMD_NO_LINE     0U
#define CMD_LINE_READY  1U

/* Command types (CMD_t.u8Type). */
#define CMD_INVALID     0U
#define CMD_LAMP        1U
#define CMD_PLUG        2U
#define CMD_LIMIT       3U
#define CMD_STATUS      4U

typedef struct
{
    u8   u8Type;                    /* CMD_INVALID ... CMD_STATUS          */
    s16  s16Value;                  /* 0/1 for LAMP/PLUG, limit for LIMIT  */
    char acText[CMD_LINE_SIZE];     /* the line as received, without \r,
                                       0-terminated (for the ACK: echo)     */
} CMD_t;

/* Reset the line assembler state machine and clear any pending line. */
void CMD_voidInit(void);

/* Feed one received byte into the line assembler (docs/architecture.md
   section 6.6). Returns CMD_LINE_READY when '\n' completes a non-empty
   line, otherwise CMD_NO_LINE. */
u8   CMD_u8PutChar(u8 Copy_u8Char);

/* Parse the completed line into *Copy_pstCmd and release the internal
   line buffer for the next line. */
void CMD_voidParse(CMD_t *Copy_pstCmd);

#endif /* CMD_H_ */

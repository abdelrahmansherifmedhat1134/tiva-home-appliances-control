/******************************************************************************
 * File   : BT.h
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : HC-05 Bluetooth module, classic SPP, as a byte/line link
 *          (REQ COM-01, COM-02). Receiving is byte by byte (line assembly
 *          is the SERVICE module CMD); sending is one whole line at a
 *          time, ended by '\n' (docs/architecture.md decision 4).
 *          Nothing waits for the hardware (REQ SYS-03).
 *****************************************************************************/

#ifndef BT_H_
#define BT_H_

/* Return values. */
#define BT_OK                   0U
#define BT_NO_DATA              1U      /* read: nothing received            */
#define BT_BUSY                 2U      /* send: no room, nothing queued     */
#define BT_TOO_LONG             3U      /* send: longer than BT_LINE_MAX     */
#define BT_INVALID              4U      /* NULL pointer                      */

/* UART1 at 9600 8N1 with its interrupt (UART_voidInit). The interrupt runs
   once main enables interrupts globally. */
void BT_voidInit(void);

/* Take one received byte: BT_OK (*Copy_pu8Byte set), BT_NO_DATA or
   BT_INVALID. */
u8   BT_u8ReadByte(u8 *Copy_pu8Byte);

/* Queue Copy_pcText followed by '\n'. The whole line is queued or nothing
   (BT_BUSY): a line is never cut in two (decision 18). Copy_pcText must
   not contain '\n'. BT_TOO_LONG / BT_INVALID: nothing queued. */
u8   BT_u8SendLine(const char *Copy_pcText);

#endif /* BT_H_ */

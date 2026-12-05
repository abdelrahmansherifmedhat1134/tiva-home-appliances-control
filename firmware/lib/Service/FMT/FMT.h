/******************************************************************************
 * File   : FMT.h
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Integer and tenths-of-degree formatting without stdio/printf
 *          (REQ TMP-02, docs/uart_protocol.md sections 2.2 and 3).
 *          Pure C, no hardware access.
 *****************************************************************************/

#ifndef FMT_H_
#define FMT_H_

#define FMT_S16_BUF_SIZE    7U      /* "-32768" + 0   */
#define FMT_TEMP_BUF_SIZE   8U      /* "-3276.8" + 0  */

/* Format signed 16-bit integer into Copy_pcBuf (caller buffer >=
   FMT_S16_BUF_SIZE). Returns string length without terminating 0. */
u8 FMT_u8S16ToText(s16 Copy_s16Value, char *Copy_pcBuf);

/* Format tenths of a degree into Copy_pcBuf, e.g. 275 -> "27.5" (caller
   buffer >= FMT_TEMP_BUF_SIZE). Returns length without terminating 0. */
u8 FMT_u8TempX10ToText(s16 Copy_s16TempX10, char *Copy_pcBuf);

#endif /* FMT_H_ */

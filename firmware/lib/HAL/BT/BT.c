/******************************************************************************
 * File   : BT.c
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : HC-05 on UART1 through MCAL UART only (REQ COM-01).
 *          PB0/PB1 are not 5 V tolerant ([DS] 10.1): the HC-05 TXD level
 *          is measured <= 3.6 V before it is wired to PB0 (T-HAL-10,
 *          docs/pin_map.md section 4).
 *
 * Whole line or nothing (BT_u8SendLine):
 *   The text and its '\n' are copied into one local buffer and queued with
 *   ONE call to UART_u8SendString, which queues the whole string or
 *   nothing. Two calls (text, then "\n") could leave a line without its
 *   end if the second call found the TX ring full, and the phone would
 *   join it to the next line. One buffer of BT_LINE_MAX + 2 bytes on the
 *   stack is the price.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "UART.h"
#include "BT_cfg.h"
#include "BT.h"

#if (BT_LINE_MAX < 1U) || (BT_LINE_MAX > 120U)
#error "BT: BT_LINE_MAX must be 1..120 (below the 128-byte UART1 TX ring)"
#endif

void BT_voidInit(void)
{
    UART_voidInit(BT_UART_CHANNEL);
}

u8 BT_u8ReadByte(u8 *Copy_pu8Byte)
{
    u8 Local_u8Status = BT_INVALID;

    if (Copy_pu8Byte != NULL_PTR)
    {
        Local_u8Status = (UART_u8ReceiveByte(BT_UART_CHANNEL, Copy_pu8Byte) == UART_OK)
                         ? BT_OK : BT_NO_DATA;
    }
    return Local_u8Status;
}

/* REQ COM-02: every line ends with '\n'. */
u8 BT_u8SendLine(const char *Copy_pcText)
{
    char Local_acLine[BT_LINE_MAX + 2U];        /* text + '\n' + '\0' */
    u8   Local_u8Len    = 0U;
    u8   Local_u8Status = BT_INVALID;

    if (Copy_pcText != NULL_PTR)
    {
        /* Copy at most BT_LINE_MAX characters. */
        while ((Copy_pcText[Local_u8Len] != '\0') && (Local_u8Len < BT_LINE_MAX))
        {
            Local_acLine[Local_u8Len] = Copy_pcText[Local_u8Len];
            Local_u8Len++;
        }

        if (Copy_pcText[Local_u8Len] != '\0')
        {
            Local_u8Status = BT_TOO_LONG;
        }
        else
        {
            Local_acLine[Local_u8Len]      = '\n';
            Local_acLine[Local_u8Len + 1U] = '\0';
            Local_u8Status = (UART_u8SendString(BT_UART_CHANNEL, Local_acLine) == UART_OK)
                             ? BT_OK : BT_BUSY;
        }
    }
    return Local_u8Status;
}

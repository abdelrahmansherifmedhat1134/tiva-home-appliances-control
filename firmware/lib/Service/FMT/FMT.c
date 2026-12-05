/******************************************************************************
 * File   : FMT.c
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Convert s16 integers and tenths of a degree to 0-terminated ASCII
 *          strings without stdio (REQ TMP-02, docs/architecture.md 4.3).
 *          The caller must supply a buffer of at least FMT_S16_BUF_SIZE or
 *          FMT_TEMP_BUF_SIZE bytes; FMT does not check the buffer size.
 *****************************************************************************/

#include "std_types.h"
#include "FMT.h"

#define FMT_RADIX               10UL
#define FMT_MAX_S16_DIGITS      5U

/* Write '-' if Copy_s16Value < 0 and store its magnitude in *Copy_pu32Abs
   via an s32 copy so -32768 negates safely. Return bytes written (0 or 1). */
static u8 FMT_u8WriteSign(s16 Copy_s16Value, char *Copy_pcBuf, u32 *Copy_pu32Abs)
{
    u8  Local_u8Len   = 0U;
    s32 Local_s32Copy = (s32)Copy_s16Value;

    if (Local_s32Copy < 0L)
    {
        Copy_pcBuf[0] = '-';
        Local_u8Len   = 1U;
        *Copy_pu32Abs = (u32)(-Local_s32Copy);
    }
    else
    {
        *Copy_pu32Abs = (u32)Local_s32Copy;
    }

    return Local_u8Len;
}

/* Format Copy_u32Value in base 10 without leading zeros ("0" for 0).
   Returns the number of digit characters written. */
static u8 FMT_u8AppendU32(u32 Copy_u32Value, char *Copy_pcBuf)
{
    char Local_acDigits[FMT_MAX_S16_DIGITS];
    u8   Local_u8Count = 0U;
    u8   Local_u8Index = 0U;

    do
    {
        Local_acDigits[Local_u8Count] = (char)('0' + (char)(Copy_u32Value % FMT_RADIX));
        Local_u8Count++;
        Copy_u32Value /= FMT_RADIX;
    } while (Copy_u32Value != 0UL);

    while (Local_u8Count > 0U)
    {
        Local_u8Count--;
        Copy_pcBuf[Local_u8Index] = Local_acDigits[Local_u8Count];
        Local_u8Index++;
    }

    return Local_u8Index;
}

u8 FMT_u8S16ToText(s16 Copy_s16Value, char *Copy_pcBuf)
{
    u8  Local_u8Len = 0U;
    u32 Local_u32Abs;

    if (Copy_pcBuf != NULL_PTR)
    {
        /* Caller ensures >= FMT_S16_BUF_SIZE bytes (unchecked by FMT). */
        Local_u8Len  = FMT_u8WriteSign(Copy_s16Value, Copy_pcBuf, &Local_u32Abs);
        Local_u8Len += FMT_u8AppendU32(Local_u32Abs, &Copy_pcBuf[Local_u8Len]);
        Copy_pcBuf[Local_u8Len] = '\0';
    }

    return Local_u8Len;
}

/* REQ-TMP-02: format tenths of a degree with one decimal digit. */
u8 FMT_u8TempX10ToText(s16 Copy_s16TempX10, char *Copy_pcBuf)
{
    u8  Local_u8Len = 0U;
    u32 Local_u32Abs;

    if (Copy_pcBuf != NULL_PTR)
    {
        /* Caller ensures >= FMT_TEMP_BUF_SIZE bytes (unchecked by FMT). */
        Local_u8Len  = FMT_u8WriteSign(Copy_s16TempX10, Copy_pcBuf, &Local_u32Abs);
        Local_u8Len += FMT_u8AppendU32(Local_u32Abs / FMT_RADIX, &Copy_pcBuf[Local_u8Len]);
        Copy_pcBuf[Local_u8Len] = '.';
        Local_u8Len++;
        Copy_pcBuf[Local_u8Len] = (char)('0' + (char)(Local_u32Abs % FMT_RADIX));
        Local_u8Len++;
        Copy_pcBuf[Local_u8Len] = '\0';
    }

    return Local_u8Len;
}

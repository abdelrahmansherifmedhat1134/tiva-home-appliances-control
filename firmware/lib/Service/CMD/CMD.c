/******************************************************************************
 * File   : CMD.c
 * Layer  : SERVICE
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Line assembly state machine (COLLECT / DISCARD) and exact-grammar
 *          command parser (REQ COM-02, LMP-01, PLG-01, LIM-01, COM-03;
 *          docs/architecture.md section 6.6, docs/uart_protocol.md sections
 *          2 and 4).
 *****************************************************************************/

#include "std_types.h"
#include "CMD_cfg.h"
#include "CMD.h"

#if (CMD_LINE_SIZE < 2U) || (CMD_LINE_SIZE > 255U)
#error "CMD: CMD_LINE_SIZE must be 2..255"
#endif

#define CMD_STATE_COLLECT       0U
#define CMD_STATE_DISCARD       1U

#define CMD_MATCH_PREFIX        0U
#define CMD_MATCH_EXACT         1U

#define CMD_LIMIT_MAX_DIGITS    5U
#define CMD_LIMIT_MIN           (-32767L - 1L)
#define CMD_LIMIT_MAX           32767L

static u8   Global_u8State     = CMD_STATE_COLLECT;
static char Global_acBuffer[CMD_LINE_SIZE];
static u8   Global_u8Length    = 0U;
static u8   Global_u8LineReady = 0U;

/* Return length of Copy_pcPrefix if Copy_pcLine starts with it (and ends at
   '\0' when Copy_u8Exact != 0U), else 0U. Copy_pcPrefix must be non-empty. */
static u8 CMD_u8StartsWith(const char *Copy_pcLine, const char *Copy_pcPrefix, u8 Copy_u8Exact)
{
    u8 Local_u8Index = 0U;
    u8 Local_u8Match = 1U;

    while ((Copy_pcPrefix[Local_u8Index] != '\0') && (Local_u8Match != 0U))
    {
        if (Copy_pcLine[Local_u8Index] != Copy_pcPrefix[Local_u8Index])
        {
            Local_u8Match = 0U;
        }
        else
        {
            Local_u8Index++;
        }
    }

    if ((Copy_u8Exact != CMD_MATCH_PREFIX) && (Copy_pcLine[Local_u8Index] != '\0'))
    {
        Local_u8Match = 0U;
    }

    return (Local_u8Match != 0U) ? Local_u8Index : 0U;
}

void CMD_voidInit(void)
{
    Global_u8State     = CMD_STATE_COLLECT;
    Global_u8Length    = 0U;
    Global_u8LineReady = 0U;
    Global_acBuffer[0] = '\0';
}

/* REQ-COM-02: line assembly, \r ignored, empty lines ignored, overflow resync. */
u8 CMD_u8PutChar(u8 Copy_u8Char)
{
    u8 Local_u8Status = CMD_NO_LINE;

    if (Global_u8LineReady != 0U)
    {
        /* A ready line that was not parsed yet is dropped when the next byte
           arrives. ASSUMPTION: decision 33 */
        Global_u8Length    = 0U;
        Global_u8LineReady = 0U;
    }

    if (Copy_u8Char == (u8)'\r')
    {
        /* '\r' (0x0D) is ignored in every state. */
    }
    else if (Global_u8State == CMD_STATE_DISCARD)
    {
        if (Copy_u8Char == (u8)'\n')
        {
            /* End of overlong line: resync for the next line. */
            Global_u8State = CMD_STATE_COLLECT;
        }
    }
    else
    {
        if (Copy_u8Char == (u8)'\n')
        {
            if (Global_u8Length > 0U)
            {
                Global_acBuffer[Global_u8Length] = '\0';
                Global_u8LineReady = 1U;
                Local_u8Status     = CMD_LINE_READY;
            }
        }
        else if (Global_u8Length < (u8)(CMD_LINE_SIZE - 1U))
        {
            Global_acBuffer[Global_u8Length] = (char)Copy_u8Char;
            Global_u8Length++;
        }
        else
        {
            /* Line exceeds 31 chars: drop and wait for '\n'. */
            Global_u8Length = 0U;
            Global_u8State  = CMD_STATE_DISCARD;
        }
    }

    return Local_u8Status;
}

void CMD_voidParse(CMD_t *Copy_pstCmd)
{
    u8   Local_u8Index;
    u8   Local_u8Pos;
    u8   Local_u8Neg    = 0U;
    u8   Local_u8Digits = 0U;
    u8   Local_u8Ok     = 1U;
    s32  Local_s32Value = 0L;
    char Local_cChar;

    if (Copy_pstCmd == NULL_PTR)
    {
        return;
    }

    Copy_pstCmd->u8Type   = CMD_INVALID;
    Copy_pstCmd->s16Value = 0;

    if (Global_u8LineReady == 0U)
    {
        Copy_pstCmd->acText[0] = '\0';
        return;
    }

    /* Copy the completed line into acText so PROTO can echo it after the
       internal buffer is reused. ASSUMPTION: decision 32 */
    for (Local_u8Index = 0U; Local_u8Index <= Global_u8Length; Local_u8Index++)
    {
        Copy_pstCmd->acText[Local_u8Index] = Global_acBuffer[Local_u8Index];
    }
    Global_u8Length    = 0U;
    Global_u8LineReady = 0U;

    if (CMD_u8StartsWith(Copy_pstCmd->acText, "LAMP:0", CMD_MATCH_EXACT) != 0U)
    {
        /* REQ-LMP-01 */
        Copy_pstCmd->u8Type   = CMD_LAMP;
        Copy_pstCmd->s16Value = 0;
    }
    else if (CMD_u8StartsWith(Copy_pstCmd->acText, "LAMP:1", CMD_MATCH_EXACT) != 0U)
    {
        /* REQ-LMP-01 */
        Copy_pstCmd->u8Type   = CMD_LAMP;
        Copy_pstCmd->s16Value = 1;
    }
    else if (CMD_u8StartsWith(Copy_pstCmd->acText, "PLUG:0", CMD_MATCH_EXACT) != 0U)
    {
        /* REQ-PLG-01 */
        Copy_pstCmd->u8Type   = CMD_PLUG;
        Copy_pstCmd->s16Value = 0;
    }
    else if (CMD_u8StartsWith(Copy_pstCmd->acText, "PLUG:1", CMD_MATCH_EXACT) != 0U)
    {
        /* REQ-PLG-01 */
        Copy_pstCmd->u8Type   = CMD_PLUG;
        Copy_pstCmd->s16Value = 1;
    }
    else if (CMD_u8StartsWith(Copy_pstCmd->acText, "STATUS?", CMD_MATCH_EXACT) != 0U)
    {
        /* REQ-COM-03 */
        Copy_pstCmd->u8Type   = CMD_STATUS;
        Copy_pstCmd->s16Value = 0;
    }
    else
    {
        Local_u8Pos = CMD_u8StartsWith(Copy_pstCmd->acText, "LIMIT:", CMD_MATCH_PREFIX);
        if (Local_u8Pos != 0U)
        {
            if (Copy_pstCmd->acText[Local_u8Pos] == '-')
            {
                Local_u8Neg = 1U;
                Local_u8Pos++;
            }

            while (Copy_pstCmd->acText[Local_u8Pos] != '\0')
            {
                Local_cChar = Copy_pstCmd->acText[Local_u8Pos];
                if ((Local_cChar >= '0') && (Local_cChar <= '9') &&
                    (Local_u8Digits < CMD_LIMIT_MAX_DIGITS))
                {
                    Local_s32Value = (Local_s32Value * 10L) + (s32)(Local_cChar - '0');
                    Local_u8Digits++;
                }
                else
                {
                    Local_u8Ok = 0U;
                }
                Local_u8Pos++;
            }

            if ((Local_u8Ok != 0U) && (Local_u8Digits >= 1U))
            {
                if (Local_u8Neg != 0U)
                {
                    Local_s32Value = -Local_s32Value;
                }
                if ((Local_s32Value >= CMD_LIMIT_MIN) && (Local_s32Value <= CMD_LIMIT_MAX))
                {
                    /* REQ-LIM-01: leading zeros allowed (e.g. LIMIT:007 -> 7,
                       LIMIT:-0 -> 0). ASSUMPTION: decision 31 */
                    Copy_pstCmd->u8Type   = CMD_LIMIT;
                    Copy_pstCmd->s16Value = (s16)Local_s32Value;
                }
            }
        }
    }
}

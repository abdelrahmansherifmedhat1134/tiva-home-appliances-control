/******************************************************************************
 * File   : PROTO.c
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Bluetooth command dispatch, ACK, STATUS? reply and periodic
 *          reporting (REQ LMP-01, PLG-01, LIM-01, LIM-02, TMP-02, DOR-02,
 *          COM-02..04; docs/uart_protocol.md, docs/architecture.md 6.7).
 *****************************************************************************/

#include "std_types.h"
#include "BT.h"
#include "LED.h"
#include "CMD.h"
#include "FMT.h"
#include "APPLIANCE.h"
#include "DOOR.h"
#include "CLIMATE.h"
#include "PROTO_cfg.h"
#include "PROTO.h"

#if (PROTO_LINE_MAX < 16U)
#error "PROTO: PROTO_LINE_MAX too small for protocol messages"
#endif

static u8 Global_u8StatusPending = 0U;

/* Build Copy_pcA + Copy_pcB (bounded by PROTO_LINE_MAX) and queue it whole. */
static void PROTO_voidSend2(const char *Copy_pcA, const char *Copy_pcB)
{
    char Local_acBuf[PROTO_LINE_MAX + 1U];
    u8   Local_u8Len = 0U;

    if (Copy_pcA != NULL_PTR)
    {
        while ((*Copy_pcA != '\0') && (Local_u8Len < PROTO_LINE_MAX))
        {
            Local_acBuf[Local_u8Len] = *Copy_pcA;
            Local_u8Len++;
            Copy_pcA++;
        }
    }

    if (Copy_pcB != NULL_PTR)
    {
        while ((*Copy_pcB != '\0') && (Local_u8Len < PROTO_LINE_MAX))
        {
            Local_acBuf[Local_u8Len] = *Copy_pcB;
            Local_u8Len++;
            Copy_pcB++;
        }
    }

    Local_acBuf[Local_u8Len] = '\0';

    /* If BT_u8SendLine returns BT_BUSY, the line is dropped whole
       (docs/architecture.md decision 18). */
    (void)BT_u8SendLine(Local_acBuf);
}

static const char *PROTO_pcDoorText(u8 Copy_u8DoorState)
{
    return (Copy_u8DoorState == DOOR_STATE_OPEN) ? "OPEN" : "CLOSED";
}

static const char *PROTO_pcAlarmText(u8 Copy_u8AlarmState)
{
    return (Copy_u8AlarmState == CLIMATE_ALARM_ON) ? "1" : "0";
}

static void PROTO_voidDispatchCmd(const CMD_t *Copy_pstCmd)
{
    u8 Local_u8Alarm = CLIMATE_ALARM_OFF;

    switch (Copy_pstCmd->u8Type)
    {
        case CMD_LAMP:
            /* REQ-LMP-01, REQ-COM-04: ACK sent after relay is switched. */
            APPLIANCE_voidSetLamp((Copy_pstCmd->s16Value != 0) ? APPLIANCE_ON : APPLIANCE_OFF);
            PROTO_voidSend2("ACK:", Copy_pstCmd->acText);
            break;

        case CMD_PLUG:
            /* REQ-PLG-01, REQ-COM-04: ACK sent after relay is switched. */
            APPLIANCE_voidSetPlug((Copy_pstCmd->s16Value != 0) ? APPLIANCE_ON : APPLIANCE_OFF);
            PROTO_voidSend2("ACK:", Copy_pstCmd->acText);
            break;

        case CMD_LIMIT:
            /* REQ-LIM-01, REQ-LIM-02, REQ-COM-04 */
            CLIMATE_voidSetLimit(Copy_pstCmd->s16Value);
            PROTO_voidSend2("ACK:", Copy_pstCmd->acText);
            if (CLIMATE_u8GetAlarmEvent(&Local_u8Alarm) != 0U)
            {
                /* Emit ALARM right after ACK:LIMIT in the same pass.
                   ASSUMPTION: decision 38 */
                PROTO_voidSend2("ALARM:", PROTO_pcAlarmText(Local_u8Alarm));
            }
            break;

        case CMD_STATUS:
            /* REQ-COM-03 */
            Global_u8StatusPending = 1U;
            break;

        case CMD_INVALID:
        default:
            /* Unknown or malformed lines are ignored silently (decision 3). */
            break;
    }
}

static void PROTO_voidSendStatus(void)
{
    char Local_acTemp[FMT_TEMP_BUF_SIZE];

    /* REQ-COM-03, docs/uart_protocol.md section 2.3: exact 5-line order. */
    PROTO_voidSend2("LAMP:",  (APPLIANCE_u8GetLamp() == APPLIANCE_ON) ? "1" : "0");
    PROTO_voidSend2("PLUG:",  (APPLIANCE_u8GetPlug() == APPLIANCE_ON) ? "1" : "0");
    PROTO_voidSend2("DOOR:",  PROTO_pcDoorText(DOOR_u8GetState()));
    (void)FMT_u8TempX10ToText(CLIMATE_s16GetTempX10(), Local_acTemp);
    PROTO_voidSend2("TEMP:",  Local_acTemp);
    PROTO_voidSend2("ALARM:", PROTO_pcAlarmText(CLIMATE_u8GetAlarm()));
}

void PROTO_voidInit(void)
{
    CMD_voidInit();
    Global_u8StatusPending = 0U;
}

/* REQ-COM-02, REQ-COM-03, REQ-COM-04, REQ-DOR-02, REQ-LIM-02 */
void PROTO_voidTask(void)
{
    u8    Local_u8Count;
    u8    Local_u8Byte = 0U;
    u8    Local_u8Door = DOOR_STATE_UNKNOWN;
    u8    Local_u8Lamp = APPLIANCE_OFF;
    u8    Local_u8Alarm = CLIMATE_ALARM_OFF;
    CMD_t Local_stCmd;

    /* 1. Drain RX bytes and handle each completed line immediately
       (decision 33 drops an unparsed ready line when the next byte arrives). */
    for (Local_u8Count = 0U; Local_u8Count < PROTO_MAX_BYTES_PER_PASS; Local_u8Count++)
    {
        if (BT_u8ReadByte(&Local_u8Byte) != BT_OK)
        {
            break;
        }
        if (CMD_u8PutChar(Local_u8Byte) == CMD_LINE_READY)
        {
            CMD_voidParse(&Local_stCmd);
            PROTO_voidDispatchCmd(&Local_stCmd);
        }
    }

    /* 1b. Lamp toggled by the manual switch: report the new lamp state with
       the LAMP:x line of the STATUS? reply (REQ-LMP-02, decision 47). */
    if (APPLIANCE_u8GetLampEvent(&Local_u8Lamp) != 0U)
    {
        PROTO_voidSend2("LAMP:", (Local_u8Lamp == APPLIANCE_ON) ? "1" : "0");
    }

    /* 2. Forward debounced door transitions in order (REQ-DOR-02). */
    while (DOOR_u8GetEvent(&Local_u8Door) != 0U)
    {
        PROTO_voidSend2("DOOR:", PROTO_pcDoorText(Local_u8Door));
    }

    /* 3. Forward any alarm change from the 1 s evaluation (REQ-LIM-02). */
    if (CLIMATE_u8GetAlarmEvent(&Local_u8Alarm) != 0U)
    {
        PROTO_voidSend2("ALARM:", PROTO_pcAlarmText(Local_u8Alarm));
    }

    /* 4. Reply to STATUS? once door state is known (REQ-COM-03).
       While door is UNKNOWN (first 30 ms after reset), wait instead of
       dropping or sending an invalid state. ASSUMPTION: decision 35 */
    if ((Global_u8StatusPending != 0U) && (DOOR_u8GetState() != DOOR_STATE_UNKNOWN))
    {
        PROTO_voidSendStatus();
        Global_u8StatusPending = 0U;
    }
}

/* REQ-TMP-02: send averaged temperature every 1 s and toggle heartbeat LED. */
void PROTO_voidSecondTask(void)
{
    char Local_acTemp[FMT_TEMP_BUF_SIZE];

    (void)FMT_u8TempX10ToText(CLIMATE_s16GetTempX10(), Local_acTemp);
    PROTO_voidSend2("TEMP:", Local_acTemp);

    /* Heartbeat (docs/architecture.md section 5). */
    LED_voidToggle(LED_BLUE);
}

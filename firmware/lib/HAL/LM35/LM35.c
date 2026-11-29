/******************************************************************************
 * File   : LM35.c
 * Layer  : HAL
 * Author : Omar Ashraf
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : LM35 on PE3 (AIN0) through MCAL ADC only (REQ TMP-01). The LM35
 *          is powered from the external 5 V supply with a common ground
 *          (docs/pin_map.md section 5); its output stays below 1.5 V in
 *          this project's range, inside the 0..3.3 V ADC input range.
 *
 * Conversion (docs/architecture.md section 4.2):
 *   temp_x10 = counts * 3300 / 4096, computed in u32.
 *   - Largest product: 4095 * 3300 = 13 513 500, far below 2^32.
 *   - Largest result: 13 513 500 / 4096 = 3299 tenths = 329.9 degC, which
 *     fits in s16 (max 32767).
 *   - The LM35 in this circuit gives no negative output, so the result is
 *     never negative and the integer division truncates toward zero
 *     (decision 9). Resolution: 0.08 degC per count.
 *****************************************************************************/

#include "std_types.h"
#include "Bit_math.h"
#include "ADC.h"
#include "LM35_cfg.h"
#include "LM35.h"

#if ((ADC_MAX_VALUE * LM35_VREF_MV) / LM35_ADC_COUNTS) > 32767UL
#error "LM35: the largest temperature does not fit in s16"
#endif

#if LM35_BLOCKING_MAX_POLLS < 1UL
#error "LM35: LM35_BLOCKING_MAX_POLLS must be at least 1"
#endif

/* ADC counts -> tenths of a degree (see the file header). */
static s16 LM35_s16CountsToTempX10(u16 Copy_u16Counts)
{
    u32 Local_u32Mv = ((u32)Copy_u16Counts * LM35_VREF_MV) / LM35_ADC_COUNTS;

    return (s16)Local_u32Mv;        /* 10 mV/degC: 1 mV = 0.1 degC */
}

void LM35_voidInit(void)
{
    ADC_voidInit();
}

void LM35_voidStartSample(void)
{
    ADC_voidStartConversion();
}

u8 LM35_u8GetTempX10(s16 *Copy_ps16TempX10)
{
    u8  Local_u8Status = LM35_INVALID;
    u8  Local_u8Adc;
    u16 Local_u16Counts;

    if (Copy_ps16TempX10 != NULL_PTR)
    {
        Local_u8Adc = ADC_u8GetResult(&Local_u16Counts);
        if (Local_u8Adc == ADC_OK)
        {
            *Copy_ps16TempX10 = LM35_s16CountsToTempX10(Local_u16Counts);
            Local_u8Status = LM35_OK;
        }
        else if (Local_u8Adc == ADC_BUSY)
        {
            Local_u8Status = LM35_BUSY;
        }
        else
        {
            Local_u8Status = LM35_NO_SAMPLE;
        }
    }
    return Local_u8Status;
}

u8 LM35_u8ReadBlocking(s16 *Copy_ps16TempX10)
{
    u32 Local_u32Poll  = 0UL;
    u8  Local_u8Status = LM35_INVALID;

    if (Copy_ps16TempX10 != NULL_PTR)
    {
        /* If a sample is already running, this start is ignored and the
           poll collects that sample instead. */
        LM35_voidStartSample();
        Local_u8Status = LM35_BUSY;
        /* Bounded wait (init only): at most LM35_BLOCKING_MAX_POLLS polls. */
        while ((Local_u8Status == LM35_BUSY) && (Local_u32Poll < LM35_BLOCKING_MAX_POLLS))
        {
            Local_u8Status = LM35_u8GetTempX10(Copy_ps16TempX10);
            Local_u32Poll++;
        }
        if (Local_u8Status != LM35_OK)
        {
            Local_u8Status = LM35_TIMEOUT;
        }
    }
    return Local_u8Status;
}

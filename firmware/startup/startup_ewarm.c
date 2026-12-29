/******************************************************************************
 * File   : startup_ewarm.c
 * Layer  : Startup (IAR EWARM toolchain file, not part of any layer)
 * Author : Abdelrahman Sherif Medhat
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Vector table and reset entry for IAR EWARM.
 *          - Entry 0 is the top of the CSTACK block defined in the linker
 *            configuration (tm4c123gh6pm.icf).
 *          - Reset_Handler hands over to the IAR runtime start-up
 *            (__iar_program_start), which initialises .data/.bss and then
 *            calls main().
 *          - Every handler is a weak alias of Default_Handler, so a driver
 *            only has to define a function with the same name
 *            (e.g. SysTick_Handler, UART1_Handler) to take the vector.
 *
 * Note   : This is the only C file that uses IAR language extensions
 *          (@ placement, __root, __sfe, #pragma weak). They are enabled
 *          here with "#pragma language=extended"; the rest of the project
 *          compiles in strict ISO C.
 *****************************************************************************/

#pragma language = extended
#pragma segment = "CSTACK"

/* IAR runtime start-up: initialises data, then calls main(). */
extern void __iar_program_start(void);

/* One vector table entry: the stack pointer or a handler address. */
typedef union
{
    void (*pfHandler)(void);
    void *pvStackTop;
} VectorEntry_t;

void Reset_Handler(void);
void Default_Handler(void);

/* Handler prototypes: the names the drivers define (docs/specification.md Section 4). */
void NMI_Handler(void);
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
void SVC_Handler(void);
void DebugMon_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);
void GPIOA_Handler(void);
void GPIOB_Handler(void);
void GPIOC_Handler(void);
void GPIOD_Handler(void);
void GPIOE_Handler(void);
void UART0_Handler(void);
void UART1_Handler(void);
void SSI0_Handler(void);
void I2C0_Handler(void);
void PWM0_FAULT_Handler(void);
void PWM0_0_Handler(void);
void PWM0_1_Handler(void);
void PWM0_2_Handler(void);
void QEI0_Handler(void);
void ADC0SS0_Handler(void);
void ADC0SS1_Handler(void);
void ADC0SS2_Handler(void);
void ADC0SS3_Handler(void);
void WDT0_Handler(void);
void TIMER0A_Handler(void);
void TIMER0B_Handler(void);
void TIMER1A_Handler(void);
void TIMER1B_Handler(void);
void TIMER2A_Handler(void);
void TIMER2B_Handler(void);
void COMP0_Handler(void);
void COMP1_Handler(void);
void SYSCTL_Handler(void);
void FLASH_Handler(void);
void GPIOF_Handler(void);
void UART2_Handler(void);
void SSI1_Handler(void);
void TIMER3A_Handler(void);
void TIMER3B_Handler(void);
void I2C1_Handler(void);
void QEI1_Handler(void);
void CAN0_Handler(void);
void CAN1_Handler(void);
void HIB_Handler(void);
void USB0_Handler(void);
void PWM0_3_Handler(void);
void UDMA_Handler(void);
void UDMAERR_Handler(void);
void ADC1SS0_Handler(void);
void ADC1SS1_Handler(void);
void ADC1SS2_Handler(void);
void ADC1SS3_Handler(void);
void SSI2_Handler(void);
void SSI3_Handler(void);
void UART3_Handler(void);
void UART4_Handler(void);
void UART5_Handler(void);
void UART6_Handler(void);
void UART7_Handler(void);
void I2C2_Handler(void);
void I2C3_Handler(void);
void TIMER4A_Handler(void);
void TIMER4B_Handler(void);
void TIMER5A_Handler(void);
void TIMER5B_Handler(void);
void WTIMER0A_Handler(void);
void WTIMER0B_Handler(void);
void WTIMER1A_Handler(void);
void WTIMER1B_Handler(void);
void WTIMER2A_Handler(void);
void WTIMER2B_Handler(void);
void WTIMER3A_Handler(void);
void WTIMER3B_Handler(void);
void WTIMER4A_Handler(void);
void WTIMER4B_Handler(void);
void WTIMER5A_Handler(void);
void WTIMER5B_Handler(void);
void FPU_Handler(void);
void PWM1_0_Handler(void);
void PWM1_1_Handler(void);
void PWM1_2_Handler(void);
void PWM1_3_Handler(void);
void PWM1_FAULT_Handler(void);

/* A handler that no module defines falls back to Default_Handler. */
#pragma weak NMI_Handler = Default_Handler
#pragma weak HardFault_Handler = Default_Handler
#pragma weak MemManage_Handler = Default_Handler
#pragma weak BusFault_Handler = Default_Handler
#pragma weak UsageFault_Handler = Default_Handler
#pragma weak SVC_Handler = Default_Handler
#pragma weak DebugMon_Handler = Default_Handler
#pragma weak PendSV_Handler = Default_Handler
#pragma weak SysTick_Handler = Default_Handler
#pragma weak GPIOA_Handler = Default_Handler
#pragma weak GPIOB_Handler = Default_Handler
#pragma weak GPIOC_Handler = Default_Handler
#pragma weak GPIOD_Handler = Default_Handler
#pragma weak GPIOE_Handler = Default_Handler
#pragma weak UART0_Handler = Default_Handler
#pragma weak UART1_Handler = Default_Handler
#pragma weak SSI0_Handler = Default_Handler
#pragma weak I2C0_Handler = Default_Handler
#pragma weak PWM0_FAULT_Handler = Default_Handler
#pragma weak PWM0_0_Handler = Default_Handler
#pragma weak PWM0_1_Handler = Default_Handler
#pragma weak PWM0_2_Handler = Default_Handler
#pragma weak QEI0_Handler = Default_Handler
#pragma weak ADC0SS0_Handler = Default_Handler
#pragma weak ADC0SS1_Handler = Default_Handler
#pragma weak ADC0SS2_Handler = Default_Handler
#pragma weak ADC0SS3_Handler = Default_Handler
#pragma weak WDT0_Handler = Default_Handler
#pragma weak TIMER0A_Handler = Default_Handler
#pragma weak TIMER0B_Handler = Default_Handler
#pragma weak TIMER1A_Handler = Default_Handler
#pragma weak TIMER1B_Handler = Default_Handler
#pragma weak TIMER2A_Handler = Default_Handler
#pragma weak TIMER2B_Handler = Default_Handler
#pragma weak COMP0_Handler = Default_Handler
#pragma weak COMP1_Handler = Default_Handler
#pragma weak SYSCTL_Handler = Default_Handler
#pragma weak FLASH_Handler = Default_Handler
#pragma weak GPIOF_Handler = Default_Handler
#pragma weak UART2_Handler = Default_Handler
#pragma weak SSI1_Handler = Default_Handler
#pragma weak TIMER3A_Handler = Default_Handler
#pragma weak TIMER3B_Handler = Default_Handler
#pragma weak I2C1_Handler = Default_Handler
#pragma weak QEI1_Handler = Default_Handler
#pragma weak CAN0_Handler = Default_Handler
#pragma weak CAN1_Handler = Default_Handler
#pragma weak HIB_Handler = Default_Handler
#pragma weak USB0_Handler = Default_Handler
#pragma weak PWM0_3_Handler = Default_Handler
#pragma weak UDMA_Handler = Default_Handler
#pragma weak UDMAERR_Handler = Default_Handler
#pragma weak ADC1SS0_Handler = Default_Handler
#pragma weak ADC1SS1_Handler = Default_Handler
#pragma weak ADC1SS2_Handler = Default_Handler
#pragma weak ADC1SS3_Handler = Default_Handler
#pragma weak SSI2_Handler = Default_Handler
#pragma weak SSI3_Handler = Default_Handler
#pragma weak UART3_Handler = Default_Handler
#pragma weak UART4_Handler = Default_Handler
#pragma weak UART5_Handler = Default_Handler
#pragma weak UART6_Handler = Default_Handler
#pragma weak UART7_Handler = Default_Handler
#pragma weak I2C2_Handler = Default_Handler
#pragma weak I2C3_Handler = Default_Handler
#pragma weak TIMER4A_Handler = Default_Handler
#pragma weak TIMER4B_Handler = Default_Handler
#pragma weak TIMER5A_Handler = Default_Handler
#pragma weak TIMER5B_Handler = Default_Handler
#pragma weak WTIMER0A_Handler = Default_Handler
#pragma weak WTIMER0B_Handler = Default_Handler
#pragma weak WTIMER1A_Handler = Default_Handler
#pragma weak WTIMER1B_Handler = Default_Handler
#pragma weak WTIMER2A_Handler = Default_Handler
#pragma weak WTIMER2B_Handler = Default_Handler
#pragma weak WTIMER3A_Handler = Default_Handler
#pragma weak WTIMER3B_Handler = Default_Handler
#pragma weak WTIMER4A_Handler = Default_Handler
#pragma weak WTIMER4B_Handler = Default_Handler
#pragma weak WTIMER5A_Handler = Default_Handler
#pragma weak WTIMER5B_Handler = Default_Handler
#pragma weak FPU_Handler = Default_Handler
#pragma weak PWM1_0_Handler = Default_Handler
#pragma weak PWM1_1_Handler = Default_Handler
#pragma weak PWM1_2_Handler = Default_Handler
#pragma weak PWM1_3_Handler = Default_Handler
#pragma weak PWM1_FAULT_Handler = Default_Handler

/* Vector table: TM4C123GH6PM datasheet, Table 2-9 "Interrupts";
   IRQ numbers as in the INT_xxx assignments of tm4c123gh6pm.h. */
__root const VectorEntry_t __vector_table[] @ ".intvec" =
{
    { .pvStackTop = __sfe("CSTACK") },      /*   0          initial stack pointer */
    { Reset_Handler },                      /*   1          reset */
    { NMI_Handler },                        /*   2          NMI */
    { HardFault_Handler },                  /*   3          HardFault */
    { MemManage_Handler },                  /*   4          MemManage */
    { BusFault_Handler },                   /*   5          BusFault */
    { UsageFault_Handler },                 /*   6          UsageFault */
    { 0 },                                  /*   7          reserved */
    { 0 },                                  /*   8          reserved */
    { 0 },                                  /*   9          reserved */
    { 0 },                                  /*  10          reserved */
    { SVC_Handler },                        /*  11          SVC */
    { DebugMon_Handler },                   /*  12          DebugMon */
    { 0 },                                  /*  13          reserved */
    { PendSV_Handler },                     /*  14          PendSV */
    { SysTick_Handler },                    /*  15          SysTick */
    { GPIOA_Handler },                      /*  16 IRQ   0  GPIOA */
    { GPIOB_Handler },                      /*  17 IRQ   1  GPIOB */
    { GPIOC_Handler },                      /*  18 IRQ   2  GPIOC */
    { GPIOD_Handler },                      /*  19 IRQ   3  GPIOD */
    { GPIOE_Handler },                      /*  20 IRQ   4  GPIOE */
    { UART0_Handler },                      /*  21 IRQ   5  UART0 */
    { UART1_Handler },                      /*  22 IRQ   6  UART1 */
    { SSI0_Handler },                       /*  23 IRQ   7  SSI0 */
    { I2C0_Handler },                       /*  24 IRQ   8  I2C0 */
    { PWM0_FAULT_Handler },                 /*  25 IRQ   9  PWM0_FAULT */
    { PWM0_0_Handler },                     /*  26 IRQ  10  PWM0_0 */
    { PWM0_1_Handler },                     /*  27 IRQ  11  PWM0_1 */
    { PWM0_2_Handler },                     /*  28 IRQ  12  PWM0_2 */
    { QEI0_Handler },                       /*  29 IRQ  13  QEI0 */
    { ADC0SS0_Handler },                    /*  30 IRQ  14  ADC0SS0 */
    { ADC0SS1_Handler },                    /*  31 IRQ  15  ADC0SS1 */
    { ADC0SS2_Handler },                    /*  32 IRQ  16  ADC0SS2 */
    { ADC0SS3_Handler },                    /*  33 IRQ  17  ADC0SS3 */
    { WDT0_Handler },                       /*  34 IRQ  18  WDT0 */
    { TIMER0A_Handler },                    /*  35 IRQ  19  TIMER0A */
    { TIMER0B_Handler },                    /*  36 IRQ  20  TIMER0B */
    { TIMER1A_Handler },                    /*  37 IRQ  21  TIMER1A */
    { TIMER1B_Handler },                    /*  38 IRQ  22  TIMER1B */
    { TIMER2A_Handler },                    /*  39 IRQ  23  TIMER2A */
    { TIMER2B_Handler },                    /*  40 IRQ  24  TIMER2B */
    { COMP0_Handler },                      /*  41 IRQ  25  COMP0 */
    { COMP1_Handler },                      /*  42 IRQ  26  COMP1 */
    { 0 },                                  /*  43 IRQ  27  reserved */
    { SYSCTL_Handler },                     /*  44 IRQ  28  SYSCTL */
    { FLASH_Handler },                      /*  45 IRQ  29  FLASH */
    { GPIOF_Handler },                      /*  46 IRQ  30  GPIOF */
    { 0 },                                  /*  47 IRQ  31  reserved */
    { 0 },                                  /*  48 IRQ  32  reserved */
    { UART2_Handler },                      /*  49 IRQ  33  UART2 */
    { SSI1_Handler },                       /*  50 IRQ  34  SSI1 */
    { TIMER3A_Handler },                    /*  51 IRQ  35  TIMER3A */
    { TIMER3B_Handler },                    /*  52 IRQ  36  TIMER3B */
    { I2C1_Handler },                       /*  53 IRQ  37  I2C1 */
    { QEI1_Handler },                       /*  54 IRQ  38  QEI1 */
    { CAN0_Handler },                       /*  55 IRQ  39  CAN0 */
    { CAN1_Handler },                       /*  56 IRQ  40  CAN1 */
    { 0 },                                  /*  57 IRQ  41  reserved */
    { 0 },                                  /*  58 IRQ  42  reserved */
    { HIB_Handler },                        /*  59 IRQ  43  HIB */
    { USB0_Handler },                       /*  60 IRQ  44  USB0 */
    { PWM0_3_Handler },                     /*  61 IRQ  45  PWM0_3 */
    { UDMA_Handler },                       /*  62 IRQ  46  UDMA */
    { UDMAERR_Handler },                    /*  63 IRQ  47  UDMAERR */
    { ADC1SS0_Handler },                    /*  64 IRQ  48  ADC1SS0 */
    { ADC1SS1_Handler },                    /*  65 IRQ  49  ADC1SS1 */
    { ADC1SS2_Handler },                    /*  66 IRQ  50  ADC1SS2 */
    { ADC1SS3_Handler },                    /*  67 IRQ  51  ADC1SS3 */
    { 0 },                                  /*  68 IRQ  52  reserved */
    { 0 },                                  /*  69 IRQ  53  reserved */
    { 0 },                                  /*  70 IRQ  54  reserved */
    { 0 },                                  /*  71 IRQ  55  reserved */
    { 0 },                                  /*  72 IRQ  56  reserved */
    { SSI2_Handler },                       /*  73 IRQ  57  SSI2 */
    { SSI3_Handler },                       /*  74 IRQ  58  SSI3 */
    { UART3_Handler },                      /*  75 IRQ  59  UART3 */
    { UART4_Handler },                      /*  76 IRQ  60  UART4 */
    { UART5_Handler },                      /*  77 IRQ  61  UART5 */
    { UART6_Handler },                      /*  78 IRQ  62  UART6 */
    { UART7_Handler },                      /*  79 IRQ  63  UART7 */
    { 0 },                                  /*  80 IRQ  64  reserved */
    { 0 },                                  /*  81 IRQ  65  reserved */
    { 0 },                                  /*  82 IRQ  66  reserved */
    { 0 },                                  /*  83 IRQ  67  reserved */
    { I2C2_Handler },                       /*  84 IRQ  68  I2C2 */
    { I2C3_Handler },                       /*  85 IRQ  69  I2C3 */
    { TIMER4A_Handler },                    /*  86 IRQ  70  TIMER4A */
    { TIMER4B_Handler },                    /*  87 IRQ  71  TIMER4B */
    { 0 },                                  /*  88 IRQ  72  reserved */
    { 0 },                                  /*  89 IRQ  73  reserved */
    { 0 },                                  /*  90 IRQ  74  reserved */
    { 0 },                                  /*  91 IRQ  75  reserved */
    { 0 },                                  /*  92 IRQ  76  reserved */
    { 0 },                                  /*  93 IRQ  77  reserved */
    { 0 },                                  /*  94 IRQ  78  reserved */
    { 0 },                                  /*  95 IRQ  79  reserved */
    { 0 },                                  /*  96 IRQ  80  reserved */
    { 0 },                                  /*  97 IRQ  81  reserved */
    { 0 },                                  /*  98 IRQ  82  reserved */
    { 0 },                                  /*  99 IRQ  83  reserved */
    { 0 },                                  /* 100 IRQ  84  reserved */
    { 0 },                                  /* 101 IRQ  85  reserved */
    { 0 },                                  /* 102 IRQ  86  reserved */
    { 0 },                                  /* 103 IRQ  87  reserved */
    { 0 },                                  /* 104 IRQ  88  reserved */
    { 0 },                                  /* 105 IRQ  89  reserved */
    { 0 },                                  /* 106 IRQ  90  reserved */
    { 0 },                                  /* 107 IRQ  91  reserved */
    { TIMER5A_Handler },                    /* 108 IRQ  92  TIMER5A */
    { TIMER5B_Handler },                    /* 109 IRQ  93  TIMER5B */
    { WTIMER0A_Handler },                   /* 110 IRQ  94  WTIMER0A */
    { WTIMER0B_Handler },                   /* 111 IRQ  95  WTIMER0B */
    { WTIMER1A_Handler },                   /* 112 IRQ  96  WTIMER1A */
    { WTIMER1B_Handler },                   /* 113 IRQ  97  WTIMER1B */
    { WTIMER2A_Handler },                   /* 114 IRQ  98  WTIMER2A */
    { WTIMER2B_Handler },                   /* 115 IRQ  99  WTIMER2B */
    { WTIMER3A_Handler },                   /* 116 IRQ 100  WTIMER3A */
    { WTIMER3B_Handler },                   /* 117 IRQ 101  WTIMER3B */
    { WTIMER4A_Handler },                   /* 118 IRQ 102  WTIMER4A */
    { WTIMER4B_Handler },                   /* 119 IRQ 103  WTIMER4B */
    { WTIMER5A_Handler },                   /* 120 IRQ 104  WTIMER5A */
    { WTIMER5B_Handler },                   /* 121 IRQ 105  WTIMER5B */
    { FPU_Handler },                        /* 122 IRQ 106  FPU */
    { 0 },                                  /* 123 IRQ 107  reserved */
    { 0 },                                  /* 124 IRQ 108  reserved */
    { 0 },                                  /* 125 IRQ 109  reserved */
    { 0 },                                  /* 126 IRQ 110  reserved */
    { 0 },                                  /* 127 IRQ 111  reserved */
    { 0 },                                  /* 128 IRQ 112  reserved */
    { 0 },                                  /* 129 IRQ 113  reserved */
    { 0 },                                  /* 130 IRQ 114  reserved */
    { 0 },                                  /* 131 IRQ 115  reserved */
    { 0 },                                  /* 132 IRQ 116  reserved */
    { 0 },                                  /* 133 IRQ 117  reserved */
    { 0 },                                  /* 134 IRQ 118  reserved */
    { 0 },                                  /* 135 IRQ 119  reserved */
    { 0 },                                  /* 136 IRQ 120  reserved */
    { 0 },                                  /* 137 IRQ 121  reserved */
    { 0 },                                  /* 138 IRQ 122  reserved */
    { 0 },                                  /* 139 IRQ 123  reserved */
    { 0 },                                  /* 140 IRQ 124  reserved */
    { 0 },                                  /* 141 IRQ 125  reserved */
    { 0 },                                  /* 142 IRQ 126  reserved */
    { 0 },                                  /* 143 IRQ 127  reserved */
    { 0 },                                  /* 144 IRQ 128  reserved */
    { 0 },                                  /* 145 IRQ 129  reserved */
    { 0 },                                  /* 146 IRQ 130  reserved */
    { 0 },                                  /* 147 IRQ 131  reserved */
    { 0 },                                  /* 148 IRQ 132  reserved */
    { 0 },                                  /* 149 IRQ 133  reserved */
    { PWM1_0_Handler },                     /* 150 IRQ 134  PWM1_0 */
    { PWM1_1_Handler },                     /* 151 IRQ 135  PWM1_1 */
    { PWM1_2_Handler },                     /* 152 IRQ 136  PWM1_2 */
    { PWM1_3_Handler },                     /* 153 IRQ 137  PWM1_3 */
    { PWM1_FAULT_Handler },                 /* 154 IRQ 138  PWM1_FAULT */
};

/* Reset: start the IAR runtime, which ends in main(). */
void Reset_Handler(void)
{
    __iar_program_start();
}

/* Any interrupt without its own handler stops here, so a missing handler
   is visible in the debugger instead of running random code. */
void Default_Handler(void)
{
    for (;;)
    {
    }
}

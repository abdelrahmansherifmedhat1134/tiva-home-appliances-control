# Problems and fixes

Every problem met during the project, its cause and the fix. Source for the report section "Problems faced and how the team solved them".

| Date | Problem | Cause | Fix |
|---|---|---|---|
| 2026-11-23 | PlatformIO's Tiva platform (`titiva` 3.1.0) offers only the Arduino and libopencm3 frameworks, a 2014 GCC (4.8) and OpenOCD upload; the course labs use IAR. | Two possible toolchains; the submission may be checked in IAR. | IAR EWARM chosen as the only firmware toolchain; PlatformIO not used. |
| 2026-11-23 | The course lab IAR project selects device TM4C123GE6PM (128 KB flash loader). | Lab template made for a different part. | Project device set to TM4C123GH6PM with its flash loader (`FlashTC4_H6_o.board`) and debugger file. |
| 2026-11-23 | Build error `Pe001: last line of file ends without a newline` in `tm4c123gh6pm.h` with "Strict" language conformance. | The vendor header ends without a newline; in strict mode IAR reports it as an error that cannot be suppressed. The header must not be edited. | Language conformance "Standard" (IAR extensions still off), `Pe001` suppressed, warnings still errors. |
| 2026-11-23 | `test_base` flashed but the terminal stayed empty. | The workspace configuration was still `spike` (PF1 blink, no UART); opening `test_base.c` in the editor does not change what IAR builds. | Selected `test_base` in the Workspace drop-down and flashed again; banner, DID0/DID1, ticks and echo confirmed on COM9. |
| 2026-11-23 | Errata ADC#08: the ADC does not sample when the PIOSC is both system clock and ADC clock, which is the planned 16 MHz PIOSC setup. ELEC#05: PIOSC may vary more than ±3 %. | Silicon revision 7 design exceptions (SPMZ849F). | Found before the ADC driver was written; clock source decision recorded in CLAUDE.md Section 11. |
| 2026-11-23 | IAR's default vector table only names the Cortex-M core exceptions, so peripheral interrupts (UART1, ADC) would have no named handler. | No device start-up file in the lab project. | Own `startup/startup_ewarm.c` with the full TM4C123GH6PM vector table (155 entries) and weak default handlers. |

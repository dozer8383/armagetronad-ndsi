// Nintendo DS(i) port: CPU exception entry points (see nds_crash.cpp).
//
// In DSi mode the BIOS exception vectors are endless loops, so libnds'
// handler (which expects the BIOS exception frame) never runs. These entries
// are installed in libnds' ITCM vector table (SystemVectors, alternate vector
// base 0x00000000). They save the registers to nds_crashRegs and call
// nds_CrashReport() in system mode on a private stack; it never returns.
//
// nds_crashRegs layout (words): r0-r12, sp, lr (of the crashing mode),
// pc (faulting instruction), cpsr (of the crashing mode), type.

    .syntax unified
    .arch   armv5te
    .cpu    arm946e-s
    .arm

    .section .itcm, "ax", %progbits

    .global nds_ExcDataAbort
nds_ExcDataAbort:
    ldr     sp, =nds_crashRegs
    stmia   sp, {r0-r12}
    mov     r0, #0
    sub     r1, lr, #8              // data abort: lr = instruction + 8
    b       nds_ExcCommon

    .global nds_ExcPrefetchAbort
nds_ExcPrefetchAbort:
    ldr     sp, =nds_crashRegs
    stmia   sp, {r0-r12}
    mov     r0, #1
    sub     r1, lr, #4              // prefetch abort: lr = instruction + 4
    b       nds_ExcCommon

    .global nds_ExcUndefined
nds_ExcUndefined:
    ldr     sp, =nds_crashRegs
    stmia   sp, {r0-r12}
    mov     r0, #2
    mrs     r2, spsr
    tst     r2, #0x20               // Thumb: lr = instruction + 2, ARM: + 4
    subne   r1, lr, #2
    subeq   r1, lr, #4

nds_ExcCommon:
    // sp = nds_crashRegs
    str     r1, [sp, #60]           // pc
    mrs     r2, spsr
    str     r2, [sp, #64]           // cpsr of the crashing mode
    str     r0, [sp, #68]           // type

    // banked sp/lr of the crashing mode (user mode: read them in system mode)
    mrs     r3, cpsr
    and     r4, r2, #0x1f
    cmp     r4, #0x10
    moveq   r4, #0x1f
    bic     r5, r3, #0x1f
    orr     r5, r5, r4
    ldr     r6, =nds_crashRegs
    msr     cpsr_c, r5
    str     sp, [r6, #52]
    str     lr, [r6, #56]
    msr     cpsr_c, r3

    // report in system mode, IRQs off, on our own stack
    bic     r3, r3, #0x1f
    orr     r3, r3, #0x9f
    msr     cpsr_c, r3
    ldr     sp, =nds_crashStackTop
    ldr     r12, =nds_CrashReport
    blx     r12
1:  b       1b

    .pool

    .bss
    .align  3
nds_crashStack:
    .space  4096
    .global nds_crashStackTop
nds_crashStackTop:

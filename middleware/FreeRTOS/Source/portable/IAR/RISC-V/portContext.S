/*
 * Copyright (c) 2025 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include "portContextInternal.h"

    PUBLIC freertos_vector_save_context
    PUBLIC freertos_vector_restore_context
    PUBLIC freertos_restore_context_from_stack

    SECTION `.isr_vector`:CODE:NOROOT(2)
    ALIGN 2
    CODE
freertos_vector_save_context:

    store_x x5,  3  * portWORD_SIZE( sp )
    store_x x6,  4  * portWORD_SIZE( sp )
    store_x x7,  5  * portWORD_SIZE( sp )
    store_x x8,  6  * portWORD_SIZE( sp )
    store_x x9,  7  * portWORD_SIZE( sp )
    store_x x10, 8  * portWORD_SIZE( sp )
    store_x x11, 9  * portWORD_SIZE( sp )
    store_x x12, 10 * portWORD_SIZE( sp )
    store_x x13, 11 * portWORD_SIZE( sp )
    store_x x14, 12 * portWORD_SIZE( sp )
    store_x x15, 13 * portWORD_SIZE( sp )
#ifndef __riscv_32e
    store_x x16, 14 * portWORD_SIZE( sp )
    store_x x17, 15 * portWORD_SIZE( sp )
    store_x x18, 16 * portWORD_SIZE( sp )
    store_x x19, 17 * portWORD_SIZE( sp )
    store_x x20, 18 * portWORD_SIZE( sp )
    store_x x21, 19 * portWORD_SIZE( sp )
    store_x x22, 20 * portWORD_SIZE( sp )
    store_x x23, 21 * portWORD_SIZE( sp )
    store_x x24, 22 * portWORD_SIZE( sp )
    store_x x25, 23 * portWORD_SIZE( sp )
    store_x x26, 24 * portWORD_SIZE( sp )
    store_x x27, 25 * portWORD_SIZE( sp )
    store_x x28, 26 * portWORD_SIZE( sp )
    store_x x29, 27 * portWORD_SIZE( sp )
    store_x x30, 28 * portWORD_SIZE( sp )
    store_x x31, 29 * portWORD_SIZE( sp )
#endif /* ifndef __riscv_32e */

    load_x t0, xCriticalNesting                                   /* Load the value of xCriticalNesting into t0. */
    store_x t0, portCRITICAL_NESTING_OFFSET * portWORD_SIZE( sp ) /* Store the critical nesting value to the stack. */

#ifdef __riscv_flen
    csrr t0, CSR_MSTATUS
    srl t1, t0, MSTATUS_FS_OFFSET
    andi t1, t1, 3
    addi t2, x0, 3
    bne t1, t2, skip_fpu_save /* If FPU status is not dirty, do not save FPU registers. */

    portcontexSAVE_FPU_CONTEXT
skip_fpu_save:
#endif


    csrr t0, CSR_MSTATUS
    store_x t0, 1 * portWORD_SIZE( sp )

    portasmSAVE_ADDITIONAL_REGISTERS /* Defined in freertos_risc_v_chip_specific_extensions.h to save any registers unique to the RISC-V implementation. */

#ifdef __riscv_flen
    /* Mark the FPU as clean, if it was dirty and we saved FPU registers. */
    srl t1, t0, MSTATUS_FS_OFFSET
    andi t1, t1, 3
    addi t2, x0, 3
    bne t1, t2, fpu_marked_clean

    li t1, ~MSTATUS_FS_MASK
    and t0, t0, t1
    li t1, MSTATUS_FS_CLEAN
    or t0, t0, t1
    csrw CSR_MSTATUS, t0
fpu_marked_clean:
#endif


#if portIRQ_PREEMPTIVE                   /* If we enable irq preemptive */
    csrr t0, mscratch                    /* Only save SP in not nested situation */
    bne t0, x0, skip_save_sp
#endif
    load_x  t0, pxCurrentTCB             /* Load pxCurrentTCB. */
    store_x  sp, 0( t0 )                 /* Write sp to first TCB member. */
#if portIRQ_PREEMPTIVE
skip_save_sp:
#endif
    ret

    SECTION `.isr_vector`:CODE:NOROOT(2)
    ALIGN 2
    CODE
freertos_vector_restore_context:
    csrr t0, mscratch
    /* mscrach needs to be updated */
    addi t0, t0, -1
    csrw mscratch, t0
#if portIRQ_PREEMPTIVE
    beqz t0, load_task_sp
    mv sp, s0                          /* Discard nested-handler alignment padding. */
    j freertos_restore_context_from_stack
load_task_sp:
#endif
    load_x  t1, pxCurrentTCB                /* Load pxCurrentTCB. */
    load_x  sp, 0( t1 )                     /* Read sp from first TCB member. */
freertos_restore_context_from_stack:
    /* First-task startup also enters here, without decrementing mscratch. */
    load_x t0, 0( sp )
    csrw mepc, t0

    /* Defined in freertos_risc_v_chip_specific_extensions.h to restore any registers unique to the RISC-V implementation. */
    portasmRESTORE_ADDITIONAL_REGISTERS

    /* Restore mstatus register. Use a4 instead of the LTS t3 for RV32E. */
    load_x a4, 1 * portWORD_SIZE( sp )
    csrw CSR_MSTATUS, a4

#ifdef __riscv_flen
    srl t1, a4, MSTATUS_FS_OFFSET
    andi t1, t1, 3
    li t2, ( MSTATUS_FS_INITIAL >> MSTATUS_FS_OFFSET )
    beq t1, t2, initialise_fpu
    li t2, ( MSTATUS_FS_DIRTY >> MSTATUS_FS_OFFSET )
    bne t1, t2, skip_fpu_restore

    portcontextRESTORE_FPU_CONTEXT
    j skip_fpu_restore
initialise_fpu:
    portcontextINITIALISE_FPU
    /* Keep the initial state until the task modifies the FPU. */
    csrw CSR_MSTATUS, a4
skip_fpu_restore:
#endif /* __riscv_flen */

    load_x t0, portCRITICAL_NESTING_OFFSET * portWORD_SIZE( sp ) /* Obtain xCriticalNesting value for this task from task's stack. */
    load_x t1, pxCriticalNesting                                 /* Load the address of xCriticalNesting into t1. */
    store_x t0, 0 ( t1 )                                         /* Restore the critical nesting value for this task. */

    load_x x1,  2  * portWORD_SIZE( sp )
    load_x x5,  3  * portWORD_SIZE( sp )
    load_x x6,  4  * portWORD_SIZE( sp )
    load_x x7,  5  * portWORD_SIZE( sp )
    load_x x8,  6  * portWORD_SIZE( sp )
    load_x x9,  7  * portWORD_SIZE( sp )
    load_x x10, 8  * portWORD_SIZE( sp )
    load_x x11, 9  * portWORD_SIZE( sp )
    load_x x12, 10 * portWORD_SIZE( sp )
    load_x x13, 11 * portWORD_SIZE( sp )
    load_x x14, 12 * portWORD_SIZE( sp )
    load_x x15, 13 * portWORD_SIZE( sp )
#ifndef __riscv_32e
    load_x x16, 14 * portWORD_SIZE( sp )
    load_x x17, 15 * portWORD_SIZE( sp )
    load_x x18, 16 * portWORD_SIZE( sp )
    load_x x19, 17 * portWORD_SIZE( sp )
    load_x x20, 18 * portWORD_SIZE( sp )
    load_x x21, 19 * portWORD_SIZE( sp )
    load_x x22, 20 * portWORD_SIZE( sp )
    load_x x23, 21 * portWORD_SIZE( sp )
    load_x x24, 22 * portWORD_SIZE( sp )
    load_x x25, 23 * portWORD_SIZE( sp )
    load_x x26, 24 * portWORD_SIZE( sp )
    load_x x27, 25 * portWORD_SIZE( sp )
    load_x x28, 26 * portWORD_SIZE( sp )
    load_x x29, 27 * portWORD_SIZE( sp )
    load_x x30, 28 * portWORD_SIZE( sp )
    load_x x31, 29 * portWORD_SIZE( sp )
#endif /* ifndef __riscv_32e */
    addi sp, sp, portCONTEXT_SIZE

    mret
    END

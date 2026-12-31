/*
 * FreeRTOS Kernel V11.3.1
 * Copyright (C) 2021 Amazon.com, Inc. or its affiliates. All Rights Reserved.
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
 * the Software, and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * https://www.FreeRTOS.org
 * https://github.com/FreeRTOS
 *
 */


#ifndef PORT_CONTEXT_INTERNAL_H
#define PORT_CONTEXT_INTERNAL_H

#if __riscv_xlen == 64
    #define portWORD_SIZE 8
    #define store_x sd
    #define load_x ld
#elif __riscv_xlen == 32
    #define store_x sw
    #define load_x lw
    #define portWORD_SIZE 4
#else
    #error Assembler did not define __riscv_xlen
#endif
  EXTERN pxCurrentTCB
  EXTERN xISRStackTop
  EXTERN xCriticalNesting
  EXTERN pxCriticalNesting

#include "freertos_risc_v_chip_specific_extensions.h"
#if !defined(DISABLE_IRQ_PREEMPTIVE) || (DISABLE_IRQ_PREEMPTIVE == 0)
#define portIRQ_PREEMPTIVE   1
#else
#define portIRQ_PREEMPTIVE   0
#endif

/* Only the standard core registers are stored by default.  Any additional
 * registers must be saved by the portasmSAVE_ADDITIONAL_REGISTERS and
 * portasmRESTORE_ADDITIONAL_REGISTERS macros - which can be defined in a chip
 * specific version of freertos_risc_v_chip_specific_extensions.h.  See the
 * notes at the top of portASM.S file. */
#ifdef __riscv_32e
    #define portCONTEXT_SIZE ( 15 * portWORD_SIZE )
    #define portCRITICAL_NESTING_OFFSET 14
#else
    #define portCONTEXT_SIZE ( 31 * portWORD_SIZE )
    #define portCRITICAL_NESTING_OFFSET 30
#endif
#define portMSTATUS_OFFSET 1
#ifdef __riscv_32e
    #define portISR_STACK_ALIGNMENT 4
#else
    #define portISR_STACK_ALIGNMENT 16
#endif

#ifdef __riscv_flen
    /* Bit [14:13] in the mstatus encode the status of FPU state which is one of
     * the following values:
     * 1. Value: 0, Meaning: Off.
     * 2. Value: 1, Meaning: Initial.
     * 3. Value: 2, Meaning: Clean.
     * 4. Value: 3, Meaning: Dirty.
     */
    #define MSTATUS_FS_MASK                 0x6000
    #define MSTATUS_FS_INITIAL              0x2000
    #define MSTATUS_FS_CLEAN                0x4000
    #define MSTATUS_FS_DIRTY                0x6000
    #define MSTATUS_FS_OFFSET               13


    /* HPM: retain compiler-based FPU detection used by SDK configurations. */
    #if __riscv_flen == 32
        #define load_f                  flw
        #define store_f                 fsw
    #elif __riscv_flen == 64
        #define load_f                  fld
        #define store_f                 fsd
    #else
        #error Assembler did not define __riscv_flen
    #endif

    #define portFPU_REG_SIZE                ( __riscv_flen / 8 )
    #define portFPU_REG_COUNT               32
    #define portFPU_REG_OFFSET( regIndex )  ( ( 2 * portWORD_SIZE ) + ( regIndex * portFPU_REG_SIZE ) )
    /* HPM: only add the payload, reusing the preceding mepc/mstatus slots.
     * fcsr occupies one integer word, including when XLEN differs from FLEN. */
    #define portFPU_CONTEXT_SIZE            ( ( portFPU_REG_SIZE * portFPU_REG_COUNT ) + portWORD_SIZE )
    #define portFPU_FCSR                    0x003 /* Standard fcsr CSR number. */

    #if __riscv_flen == 64
        #define portINITIALISE_FPU_REGISTER(reg) fcvt.d.w reg, zero
    #else
        #define portINITIALISE_FPU_REGISTER(reg) fmv.w.x reg, zero
    #endif

portcontextINITIALISE_FPU MACRO
    csrw portFPU_FCSR, zero
    portINITIALISE_FPU_REGISTER(f0)
    portINITIALISE_FPU_REGISTER(f1)
    portINITIALISE_FPU_REGISTER(f2)
    portINITIALISE_FPU_REGISTER(f3)
    portINITIALISE_FPU_REGISTER(f4)
    portINITIALISE_FPU_REGISTER(f5)
    portINITIALISE_FPU_REGISTER(f6)
    portINITIALISE_FPU_REGISTER(f7)
    portINITIALISE_FPU_REGISTER(f8)
    portINITIALISE_FPU_REGISTER(f9)
    portINITIALISE_FPU_REGISTER(f10)
    portINITIALISE_FPU_REGISTER(f11)
    portINITIALISE_FPU_REGISTER(f12)
    portINITIALISE_FPU_REGISTER(f13)
    portINITIALISE_FPU_REGISTER(f14)
    portINITIALISE_FPU_REGISTER(f15)
    portINITIALISE_FPU_REGISTER(f16)
    portINITIALISE_FPU_REGISTER(f17)
    portINITIALISE_FPU_REGISTER(f18)
    portINITIALISE_FPU_REGISTER(f19)
    portINITIALISE_FPU_REGISTER(f20)
    portINITIALISE_FPU_REGISTER(f21)
    portINITIALISE_FPU_REGISTER(f22)
    portINITIALISE_FPU_REGISTER(f23)
    portINITIALISE_FPU_REGISTER(f24)
    portINITIALISE_FPU_REGISTER(f25)
    portINITIALISE_FPU_REGISTER(f26)
    portINITIALISE_FPU_REGISTER(f27)
    portINITIALISE_FPU_REGISTER(f28)
    portINITIALISE_FPU_REGISTER(f29)
    portINITIALISE_FPU_REGISTER(f30)
    portINITIALISE_FPU_REGISTER(f31)
    ENDM

portcontexSAVE_FPU_CONTEXT MACRO
    addi sp, sp, -( portFPU_CONTEXT_SIZE )
/* Store the FPU registers. */
    store_f f0,  portFPU_REG_OFFSET( 0  )( sp )
    store_f f1,  portFPU_REG_OFFSET( 1  )( sp )
    store_f f2,  portFPU_REG_OFFSET( 2  )( sp )
    store_f f3,  portFPU_REG_OFFSET( 3  )( sp )
    store_f f4,  portFPU_REG_OFFSET( 4  )( sp )
    store_f f5,  portFPU_REG_OFFSET( 5  )( sp )
    store_f f6,  portFPU_REG_OFFSET( 6  )( sp )
    store_f f7,  portFPU_REG_OFFSET( 7  )( sp )
    store_f f8,  portFPU_REG_OFFSET( 8  )( sp )
    store_f f9,  portFPU_REG_OFFSET( 9  )( sp )
    store_f f10, portFPU_REG_OFFSET( 10 )( sp )
    store_f f11, portFPU_REG_OFFSET( 11 )( sp )
    store_f f12, portFPU_REG_OFFSET( 12 )( sp )
    store_f f13, portFPU_REG_OFFSET( 13 )( sp )
    store_f f14, portFPU_REG_OFFSET( 14 )( sp )
    store_f f15, portFPU_REG_OFFSET( 15 )( sp )
    store_f f16, portFPU_REG_OFFSET( 16 )( sp )
    store_f f17, portFPU_REG_OFFSET( 17 )( sp )
    store_f f18, portFPU_REG_OFFSET( 18 )( sp )
    store_f f19, portFPU_REG_OFFSET( 19 )( sp )
    store_f f20, portFPU_REG_OFFSET( 20 )( sp )
    store_f f21, portFPU_REG_OFFSET( 21 )( sp )
    store_f f22, portFPU_REG_OFFSET( 22 )( sp )
    store_f f23, portFPU_REG_OFFSET( 23 )( sp )
    store_f f24, portFPU_REG_OFFSET( 24 )( sp )
    store_f f25, portFPU_REG_OFFSET( 25 )( sp )
    store_f f26, portFPU_REG_OFFSET( 26 )( sp )
    store_f f27, portFPU_REG_OFFSET( 27 )( sp )
    store_f f28, portFPU_REG_OFFSET( 28 )( sp )
    store_f f29, portFPU_REG_OFFSET( 29 )( sp )
    store_f f30, portFPU_REG_OFFSET( 30 )( sp )
    store_f f31, portFPU_REG_OFFSET( 31 )( sp )
    csrr t0, portFPU_FCSR
    store_x t0,  portFPU_REG_OFFSET( 32 )( sp )
    ENDM

portcontextRESTORE_FPU_CONTEXT MACRO
/* Restore the FPU registers. */
    load_f f0,  portFPU_REG_OFFSET( 0  )( sp )
    load_f f1,  portFPU_REG_OFFSET( 1  )( sp )
    load_f f2,  portFPU_REG_OFFSET( 2  )( sp )
    load_f f3,  portFPU_REG_OFFSET( 3  )( sp )
    load_f f4,  portFPU_REG_OFFSET( 4  )( sp )
    load_f f5,  portFPU_REG_OFFSET( 5  )( sp )
    load_f f6,  portFPU_REG_OFFSET( 6  )( sp )
    load_f f7,  portFPU_REG_OFFSET( 7  )( sp )
    load_f f8,  portFPU_REG_OFFSET( 8  )( sp )
    load_f f9,  portFPU_REG_OFFSET( 9  )( sp )
    load_f f10, portFPU_REG_OFFSET( 10 )( sp )
    load_f f11, portFPU_REG_OFFSET( 11 )( sp )
    load_f f12, portFPU_REG_OFFSET( 12 )( sp )
    load_f f13, portFPU_REG_OFFSET( 13 )( sp )
    load_f f14, portFPU_REG_OFFSET( 14 )( sp )
    load_f f15, portFPU_REG_OFFSET( 15 )( sp )
    load_f f16, portFPU_REG_OFFSET( 16 )( sp )
    load_f f17, portFPU_REG_OFFSET( 17 )( sp )
    load_f f18, portFPU_REG_OFFSET( 18 )( sp )
    load_f f19, portFPU_REG_OFFSET( 19 )( sp )
    load_f f20, portFPU_REG_OFFSET( 20 )( sp )
    load_f f21, portFPU_REG_OFFSET( 21 )( sp )
    load_f f22, portFPU_REG_OFFSET( 22 )( sp )
    load_f f23, portFPU_REG_OFFSET( 23 )( sp )
    load_f f24, portFPU_REG_OFFSET( 24 )( sp )
    load_f f25, portFPU_REG_OFFSET( 25 )( sp )
    load_f f26, portFPU_REG_OFFSET( 26 )( sp )
    load_f f27, portFPU_REG_OFFSET( 27 )( sp )
    load_f f28, portFPU_REG_OFFSET( 28 )( sp )
    load_f f29, portFPU_REG_OFFSET( 29 )( sp )
    load_f f30, portFPU_REG_OFFSET( 30 )( sp )
    load_f f31, portFPU_REG_OFFSET( 31 )( sp )
    load_x t0,  portFPU_REG_OFFSET( 32 )( sp )
    csrw portFPU_FCSR, t0
    addi sp, sp, ( portFPU_CONTEXT_SIZE )
    ENDM
#endif /* __riscv_flen */
/*-----------------------------------------------------------*/

portcontextSAVE_CONTEXT_INTERNAL MACRO
    addi sp, sp, -portCONTEXT_SIZE
    store_x x1, 2 * portWORD_SIZE( sp )  /* Save x1(ra) before enter the real context save function */
    call freertos_vector_save_context
    ENDM
/*-----------------------------------------------------------*/

portcontextSAVE_EXCEPTION_CONTEXT MACRO
    LOCAL increase_isr_nest_cnt1
    portcontextSAVE_CONTEXT_INTERNAL
    csrr a0, mcause
    csrr a1, mepc
    addi a1, a1, 4                      /* Synchronous so update exception return address to the instruction after the instruction that generated the exception. */
    store_x a1, 0( sp )                 /* Save updated exception return address. */
    csrr t0, mscratch                   /* Only save SP in not nested situation */
#if portIRQ_PREEMPTIVE                  /* If we enable irq preemptive */
    mv s0, sp                          /* C callees preserve this nested-frame pointer. */
    bne t0, x0, increase_isr_nest_cnt1
#endif
    load_x sp, xISRStackTop             /* Switch to ISR stack. */
increase_isr_nest_cnt1:
    andi sp, sp, -portISR_STACK_ALIGNMENT
    addi t0, t0, 1
    csrw mscratch, t0                   /* Increase nested value */
    ENDM
/*-----------------------------------------------------------*/

portcontextSAVE_INTERRUPT_CONTEXT MACRO
    LOCAL increase_isr_nest_cnt2
    portcontextSAVE_CONTEXT_INTERNAL
    csrr a0, mcause
    csrr a1, mepc
    store_x a1, 0( sp )                 /* Asynchronous interrupt so save unmodified exception return address. */
    csrr t0, mscratch                   /* Only save SP in not nested situation */
#if portIRQ_PREEMPTIVE                  /* If we enable irq preemptive */
    mv s0, sp                          /* C callees preserve this nested-frame pointer. */
    bne t0, x0, increase_isr_nest_cnt2
#endif
    load_x sp, xISRStackTop             /* Switch to ISR stack. */
increase_isr_nest_cnt2:
    andi sp, sp, -portISR_STACK_ALIGNMENT
    addi t0, t0, 1
    csrw mscratch, t0                   /* Increase nested value */
    ENDM
#endif /* PORT_CONTEXT_INTERNAL_H */

/*
 * Copyright (c) 2021-2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */


#ifndef __FREERTOS_RISC_V_EXTENSIONS_H__
#define __FREERTOS_RISC_V_EXTENSIONS_H__

#include "hpm_csr_regs.h"

#define portasmHAS_SIFIVE_CLINT         0
#if defined(USE_NONVECTOR_MODE) && (USE_NONVECTOR_MODE != 0)
#define portasmHANDLE_INTERRUPT         freertos_handle_interrupt
  .extern freertos_handle_interrupt
#else
#define portasmHANDLE_INTERRUPT         irq_handler_trap
#endif
#ifndef portasmHAS_MTIME
#define portasmHAS_MTIME                0
#endif

.equ  HPMICRO_PLIC_M_THRESHOLD,      0xE4200000

.extern irq_handler_trap

#ifdef __riscv_dsp
#define portasmADDITIONAL_CONTEXT_DSP_SIZE 1
#else
#define portasmADDITIONAL_CONTEXT_DSP_SIZE 0
#endif

#define portasmADDITIONAL_CONTEXT_MCCTL_SIZE 2

#define portasmADDITIONAL_CONTEXT_SIZE  (portasmADDITIONAL_CONTEXT_DSP_SIZE + portasmADDITIONAL_CONTEXT_MCCTL_SIZE)

.macro portasmSAVE_ADDITIONAL_REGISTERS
    /* Leave mstatus above the extension, as in LTS. Reuse the preceding
     * mepc slot for the last register and reserve offset 0 for the new mepc.
     * Preserve t1 for the LTS FPU-clean sequence. */
    addi sp, sp, -(portWORD_SIZE * portasmADDITIONAL_CONTEXT_SIZE)
    csrr t1, CSR_MCCTLBEGINADDR
    store_x t1, 1 * portWORD_SIZE( sp )
    csrr t1, CSR_MCCTLDATA
    store_x t1, 2 * portWORD_SIZE( sp )
#ifdef __riscv_dsp
    csrr t1, CSR_UCODE                 /* DSP overflow state, also read by rdov. */
    store_x t1, 3 * portWORD_SIZE( sp )
#endif
    .endm

.macro portasmRESTORE_ADDITIONAL_REGISTERS
#ifdef __riscv_dsp
    load_x t0, 3 * portWORD_SIZE( sp )
    csrw CSR_UCODE, t0
#endif
    load_x t0, 2 * portWORD_SIZE( sp )
    csrw CSR_MCCTLDATA, t0
    load_x t0, 1 * portWORD_SIZE( sp )
    csrw CSR_MCCTLBEGINADDR, t0
    addi sp, sp, (portWORD_SIZE * portasmADDITIONAL_CONTEXT_SIZE)
    .endm

#endif /* __FREERTOS_RISC_V_EXTENSIONS_H__ */

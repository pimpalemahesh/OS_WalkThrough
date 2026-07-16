#ifndef EMBER_RISCV_H
#define EMBER_RISCV_H
/*
 * Access to the RISC-V control & status registers (CSRs) — the special
 * registers that configure the CPU itself (mtvec, mstatus, mcause, mepc, ...).
 * These can only be touched with the csrr/csrw family of instructions, so we
 * wrap them in macros.
 */
#include <stdint.h>

#define READ_CSR(reg) ({ uint32_t v_; __asm__ volatile ("csrr %0, " #reg : "=r"(v_)); v_; })
#define WRITE_CSR(reg, val)  __asm__ volatile ("csrw " #reg ", %0" :: "r"((uint32_t)(val)))
#define SET_CSR(reg, bits)   __asm__ volatile ("csrs " #reg ", %0" :: "r"((uint32_t)(bits)))
#define CLEAR_CSR(reg, bits) __asm__ volatile ("csrc " #reg ", %0" :: "r"((uint32_t)(bits)))

#endif /* EMBER_RISCV_H */

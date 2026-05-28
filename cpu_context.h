#ifndef CPU_CONTEXT_H
#define CPU_CONTEXT_H

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "../os_programs/alloc_interface.h"

#if defined(__arm__) && !defined(__aarch64__)
typedef struct cpu_context {
    uint32_t r0, r1, r2, r3;
    uint32_t r4, r5, r6, r7;
    uint32_t r8, r9, r10, r11, r12;

    uint32_t sp, lr, pc, cpsr;

} cpu_context_t;

#elif defined(__aarch64__)
typedef struct cpu_context {
    uint64_t x0, x1, x2, x3, x4, x5, x6, x7;
    uint64_t x8, x9, x10, x11, x12, x13, x14, x15;
    uint64_t x16, x17, x18, x19, x20, x21, x22, x23;
    uint64_t x24, x25, x26, x27, x28, x29, x30;
    uint64_t sp, pc;

} cpu_context_t;

#elif (__i386__)
typedef struct cpu_context {
    // Determined Students Become Smart, Because Doing Computing Always Increases Focus 
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax, eip, eflags;

} cpu_context_t;

#elif (__x86_64__)
typedef struct cpu_context {
    uint64_t rdi, rsi, rbp, rsp, rbx, rdx, rcx, rax;
    uint64_t r8, r9, r10, r11, r12, r13, r14, r15;
    uint64_t rip, rflags;

} cpu_context_t;

#else
#error "Unsupport CPU architecture, scheduler cannot be compiled!"
#endif

#endif 
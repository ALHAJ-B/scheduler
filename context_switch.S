#if defined(__x86_64__)
    .global switch_context
    .type switch_context, @function

    # void switch_context(cpu_context_t *old_context, cpu_context_t *new_context);
    # In the System V x86_64 ABI:
    # %rdi = old_context pointer
    # %rsi = new_context pointer

    switch_context:
    # =========================================================
    # PART 1: FREEZE THE CURRENT THREAD (Save to old_context)
    # =========================================================
    
    # Save the 6 callee-saved registers. 
    # The numbers (16, 32, etc.) are the exact byte offsets in your cpu_context_t struct!
    movq %rbp, 16(%rdi)
    movq %rbx, 32(%rdi)
    movq %r12, 96(%rdi)
    movq %r13, 104(%rdi)
    movq %r14, 112(%rdi)
    movq %r15, 120(%rdi)

    # When switch_context was called, the CPU automatically pushed the return 
    # address onto the stack. We pop it off, and save it as our old RIP!
    popq %rcx
    movq %rcx, 128(%rdi)

    # Now that we popped the return address, the stack is exactly where 
    # the C code left it. Save the Stack Pointer (RSP).
    movq %rsp, 24(%rdi)


    # =========================================================
    # PART 2: WAKE UP THE NEXT THREAD (Load from new_context)
    # =========================================================
    
    # Swap out the stack pointer! We are now physically operating on the new thread's stack.
    movq 24(%rsi), %rsp

    # Restore the new thread's registers
    movq 16(%rsi), %rbp
    movq 32(%rsi), %rbx
    movq 96(%rsi), %r12
    movq 104(%rsi), %r13
    movq 112(%rsi), %r14
    movq 120(%rsi), %r15

    # Get the new Instruction Pointer (RIP)
    movq 128(%rsi), %rcx

    # Teleport to the new thread! 
    # If it's a new thread, this jumps to the worker function.
    # If it's a paused thread, this jumps right back into thread_yield.
    jmp *%rcx

#elif defined(__i386__)
    .global switch_context
    .type switch_context, @function

    # void switch_context(cpu_context_t *old_context, cpu_context_t *new_context);
    # i386 passes arguments on the stack:
    # [esp]   = Return Address (EIP)
    # [esp+4] = old_context pointer
    # [esp+8] = new_context pointer

    switch_context:
    # Fetch our pointers from the stack into temporary registers
    movl 4(%esp), %eax  # eax = old_context
    movl 8(%esp), %edx  # edx = new_context

    # =========================================================
    # PART 1: FREEZE THE CURRENT THREAD (Save to eax)
    # =========================================================
    
    # Save the callee-saved registers (Offsets match your i386 struct)
    movl %edi, 0(%eax)
    movl %esi, 4(%eax)
    movl %ebp, 8(%eax)
    movl %ebx, 16(%eax)

    # Save the Return Address (EIP), which is sitting at the very top of the stack
    movl (%esp), %ecx
    movl %ecx, 32(%eax)

    # Save the Stack Pointer (ESP)
    # We add 4 to it, to simulate where the stack will be AFTER this function returns
    leal 4(%esp), %ecx
    movl %ecx, 12(%eax)


    # =========================================================
    # PART 2: WAKE UP THE NEXT THREAD (Load from edx)
    # =========================================================

    # Swap the stack pointer to the new thread's stack!
    movl 12(%edx), %esp

    # Restore the new thread's registers
    movl 0(%edx), %edi
    movl 4(%edx), %esi
    movl 8(%edx), %ebp
    movl 16(%edx), %ebx

    # Grab the new Instruction Pointer (EIP)
    movl 32(%edx), %ecx

    # Teleport!
    jmp *%ecx

#elif defined(__arm__) && !defined(__aarch64__)
    .global switch_context
    .type switch_context, %function

    @ void switch_context(cpu_context_t *old_context, cpu_context_t *new_context);
    @ r0 = old_context pointer
    @ r1 = new_context pointer

    switch_context:
    @ =========================================================
    @ PART 1: FREEZE THE CURRENT THREAD (Save to r0)
    @ =========================================================
    
    @ Save callee-saved registers r4-r12. 
    @ (Offsets 16 through 48 match your ARM struct)
    str r4, [r0, #16]
    str r5, [r0, #20]
    str r6, [r0, #24]
    str r7, [r0, #28]
    str r8, [r0, #32]
    str r9, [r0, #36]
    str r10, [r0, #40]
    str r11, [r0, #44]
    str r12, [r0, #48]

    @ Save the Stack Pointer (SP)
    str sp, [r0, #52]

    @ Save the Link Register (LR) as BOTH the old LR and the old PC!
    @ The LR holds the address of the code that called switch_context().
    @ So when we wake this thread back up, we want its PC to jump there.
    str lr, [r0, #56] 
    str lr, [r0, #60] 


    @ =========================================================
    @ PART 2: WAKE UP THE NEXT THREAD (Load from r1)
    @ =========================================================
    
    @ Restore registers
    ldr r4, [r1, #16]
    ldr r5, [r1, #20]
    ldr r6, [r1, #24]
    ldr r7, [r1, #28]
    ldr r8, [r1, #32]
    ldr r9, [r1, #36]
    ldr r10, [r1, #40]
    ldr r11, [r1, #44]
    ldr r12, [r1, #48]

    @ Swap out the Stack Pointer (SP)
    ldr sp, [r1, #52]
    
    @ Restore the Link Register (LR)
    ldr lr, [r1, #56]

    @ Teleport! 
    @ On ARM, simply loading a memory address directly into the PC register 
    @ instantly causes the CPU to jump there. It's awesome.
    ldr pc, [r1, #60]

#elif defined(__aarch64__)
    .global switch_context
    .type switch_context, %function

    // void switch_context(cpu_context_t *old_context, cpu_context_t *new_context);
    // x0 = old_context pointer
    // x1 = new_context pointer

    switch_context:
    // =========================================================
    // PART 1: FREEZE THE CURRENT THREAD (Save to x0)
    // =========================================================
    
    // Save callee-saved registers x19-x29 using Store Pair (stp)
    // This writes 16 bytes (two 64-bit registers) at a time!
    stp x19, x20, [x0, #0]
    stp x21, x22, [x0, #16]
    stp x23, x24, [x0, #32]
    stp x25, x26, [x0, #48]
    stp x27, x28, [x0, #64]
    
    // Store x29 (Frame Pointer)
    str x29, [x0, #80]

    // AArch64 won't let us store the 'sp' register directly to memory using str.
    // We have to move it to a temporary register (x2) first.
    mov x2, sp
    str x2, [x0, #88]

    // Save the Link Register (x30), which holds our return address!
    str x30, [x0, #96]


    // =========================================================
    // PART 2: WAKE UP THE NEXT THREAD (Load from x1)
    // =========================================================
    
    // Restore callee-saved registers using Load Pair (ldp)
    ldp x19, x20, [x1, #0]
    ldp x21, x22, [x1, #16]
    ldp x23, x24, [x1, #32]
    ldp x25, x26, [x1, #48]
    ldp x27, x28, [x1, #64]
    ldr x29, [x1, #80]

    // Restore the Stack Pointer
    ldr x2, [x1, #88]
    mov sp, x2

    // Restore the new thread's Instruction Pointer into the Link Register (x30)
    ldr x30, [x1, #96]

    // Teleport! 
    // 'ret' automatically jumps to whatever memory address is stored in x30.
    ret


#endif

    .section .note.GNU-stack,"",@progbits
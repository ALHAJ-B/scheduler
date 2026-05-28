#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include "../../os_programs/alloc_interface.h"
#include "../../os_programs/allocator/allocator_helpers.h"
#include "../../os_programs/allocator/allocator_helpers.c"
#include "../../os_programs/allocator/allocator.c"
#include "../../scheduler/cpu_context.h"
#include "tcb_v2.h"
// #include "../../scheduler/components/hal.h"
#include "../components/hal.c"

tcb_t *thread_table[MAX_THREADS];
int thread_count = 0;
int main_thread_id = -1;
int scheduler_active = 0;

volatile uint64_t system_ticks = 0;
volatile tcb_t *current_thread = NULL;
tcb_t ideal_thread = {0};
tcb_t *thread_registry[MAX_THREADS] = {NULL};

thread_queue_t ready_queue = {NULL, NULL, 0};
thread_queue_t waiting_queue = {NULL, NULL, 0};
thread_queue_t sleeping_queue = {NULL, NULL, 0};

scheduler_policy_t scheduler_policy;

volatile uint32_t scheduler_lock = 0;

void init_allocator(void){
    if (GlobalHeapAllocator.state == NULL){
        HeapState *heap = heap_state_create();
        if (!heap){
            fprintf(stderr, "Failed to initialize global heap allocator\n");
            exit(1);
        }
        GlobalHeapAllocator.state = (void *)heap;
    }
}

void queue_init(thread_queue_t *queue){
    if (queue == NULL) return;
    queue->head = NULL;
    queue->tail = NULL;
    queue->count = 0;
}

void enqueue(thread_queue_t *queue, tcb_t *thread){
    if (queue == NULL || thread == NULL) return;

    interrupts_enable();
    thread->next = NULL;
    if (queue-> tail == NULL || queue-> count == 0) {
        queue ->head = thread;
        queue ->tail = thread;
    } else {
        queue->tail->next = thread;
        queue->tail = thread;
    }
    queue->count++;
    interrupts_disable();
}

tcb_t* dequeue(thread_queue_t *queue){
    if (queue == NULL || queue-> count == 0) return NULL;

    interrupts_enable();
    tcb_t *thread = queue-> head;
    queue->head = thread-> next;
    if (queue->head == NULL){
        queue->tail = NULL;
    }
    queue->count--;
    thread->next = NULL;

    interrupts_disable();
    return thread;
}

extern void switch_context(cpu_context_t *old_context, cpu_context_t *new_context);

void scheduler_init(void){
    queue_init(&ready_queue);
    queue_init(&waiting_queue);
    queue_init(&sleeping_queue);

    tcb_t *main_thread = (tcb_t *)GlobalHeapAllocator.alloc(&GlobalHeapAllocator, sizeof(tcb_t));
    if (!main_thread){
        fprintf(stderr, "fatal: failed to allocate memory for main thread\n");
        exit(1);
    }
    main_thread->tid = thread_count;
    main_thread->state = RUNNING;
    main_thread->stack = NULL;
    memset(&main_thread->context, 0, sizeof(cpu_context_t));
    // main_thread->priority = 0;
    thread_registry[main_thread->tid] = main_thread;
    current_thread = main_thread;
    thread_count++;

}

tcb_t* create_thread( void (*function)(void), uint32_t priority){
    if (thread_count >= MAX_THREADS){
        fprintf(stderr, "Maximum thread limit reached\n");
        return NULL;
    }

    tcb_t *thread = (tcb_t *)GlobalHeapAllocator.alloc(&GlobalHeapAllocator, sizeof(tcb_t));
    if (!thread){
        fprintf(stderr, "Failed to allocate memory for thread\n");
        return NULL;
    }

    void *stack_ptr = GlobalHeapAllocator.alloc(&GlobalHeapAllocator, STACK_SIZE);
    if (!stack_ptr){
        fprintf(stderr, "failed to allocate stack for thread\n");
        GlobalHeapAllocator.free(&GlobalHeapAllocator, thread);
        return NULL;
    }

    memset(&thread->context, 0, sizeof(cpu_context_t));
    uintptr_t stack_top = (uintptr_t)stack_ptr + STACK_SIZE;
    stack_top &= ~0xF;

    thread->state = READY;
    thread->stack = (uintptr_t *)stack_ptr;
    thread->priority = priority;
    thread->tid = thread_count;

    #if defined(__x86_64__)
        thread->context.rsp = stack_top;
        thread->context.rip = (uintptr_t)function;
        thread->context.rflags = 0x202; // Set the interrupt flag

    #elif defined(__i386__)
        thread->context.esp = stack_top;
        thread->context.eip = (uintptr_t)function;
        thread->context.eflags = 0x202; // Set the interrupt flag

    #elif defined(__arm__) && !defined(__aarch64__)
        thread->context.sp = stack_top;
        thread->context.pc = (uintptr_t)function;
        thread->context.cpsr = 0x10; // User mode

    #elif defined(__aarch64__)
        thread->context.sp = stack_top;
        thread->context.pc = (uintptr_t)function;
        // No specific flags needed for AArch64 in this context
    #else
    #error "Unsupported architecture"
    #endif

    thread_registry[thread->tid] = thread;
    thread_count++;

    // add thread to ready queue
    enqueue(&ready_queue, thread);
    return thread;
}

void thread_yield(void){
    reap_zombies();
    if (thread_count == 0 || current_thread == NULL || ready_queue.count == 0) return;

    tcb_t *next_thread = dequeue(&ready_queue);
    if (next_thread == NULL) return;

    tcb_t *prev_thread = (tcb_t *)current_thread;
    if (prev_thread->state == RUNNING){
        prev_thread->state = READY;
        enqueue(&ready_queue, prev_thread);
    }

    next_thread->state = RUNNING;
    current_thread = next_thread;
    switch_context(&prev_thread->context, &next_thread->context);

}

void thread_exit_v2(uint32_t exit_code){
    if (current_thread == NULL) return;

    current_thread->state = ZOMBIE;
    current_thread->exit_code = exit_code;
    printf("Thread %u exited with code %u\n", current_thread->tid, exit_code);

    thread_yield();
    printf("Thread %u: should never reach here after exit\n", current_thread->tid);
    while(1) {
        // Infinite loop to prevent returning to a non-existent context
    }

}

void reap_zombies(void){
    for (uint32_t i = 0; i < MAX_THREADS; i++){
        tcb_t *thread = thread_registry[i];
        if (thread != NULL && thread->state == ZOMBIE){
            printf("Reaping thread %u with exit code %u\n", thread->tid, thread->exit_code);
            if (thread->stack != NULL) {
                GlobalHeapAllocator.free(&GlobalHeapAllocator, thread->stack);
            }
            GlobalHeapAllocator.free(&GlobalHeapAllocator, thread);
            thread_registry[i] = NULL;
        }
    }
}

void interrupt_handler(int signum){
    //  policy switching logic


    thread_yield();
}

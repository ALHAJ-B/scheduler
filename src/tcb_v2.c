#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include "../../os_programs/alloc_interface.h"
#include "../../os_programs/allocator/allocator_helpers.c"
#include "../../os_programs/allocator/allocator.c"
#include "../../scheduler/cpu_context.h"
#include "tcb_v2.h"
#include "../components/hal.h"

extern void switch_context(cpu_context_t *old_context, cpu_context_t *new_context);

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

    thread->next = NULL;
    if (queue-> tail == NULL || queue-> count == 0) {
        queue ->head = thread;
        queue ->tail = thread;
    } else {
        queue->tail->next = thread;
        queue->tail = thread;
    }
    queue->count++;
}

tcb_t* dequeue(thread_queue_t *queue){
    if (queue == NULL || queue-> count == 0) return NULL;

    tcb_t *thread = queue-> head;
    queue->head = thread-> next;
    if (queue->head == NULL){
        queue->tail = NULL;
    }
    queue->count--;
    thread->next = NULL;
    return thread;
}

void mutex_init(mutex_t *mutex){
    if (mutex == NULL) return;
    mutex->locked = 0;
    mutex->owner_tid = 0;
    queue_init(&mutex->waiting_threads);
}

void mutex_lock(mutex_t *mutex){
    interrupts_disable();
    if (mutex == NULL || current_thread == NULL) {
        interrupts_enable();
        return;
    }

    if (mutex->locked == 0){
        mutex-> locked = 1;
        mutex-> owner_tid = current_thread->tid;
        interrupts_enable();
        return;
    } else {
        current_thread->state = BLOCKED;
        enqueue(&mutex->waiting_threads, (tcb_t *)current_thread);
        thread_yield();
    }
}

void mutex_unlock(mutex_t *mutex){
    interrupts_disable();
    if (mutex == NULL || current_thread == NULL) {
        interrupts_enable();
        return;
    }

    if (mutex->locked == 0 || mutex->owner_tid != current_thread->tid){
        fprintf(stderr, "Error: Thread %u tried to unlock a mutex it doesn't own\n", current_thread->tid);
        interrupts_enable();
        return;
    }

    if (mutex->waiting_threads.count > 0){
        tcb_t *next_thread = dequeue(&mutex->waiting_threads);
        next_thread->state = READY;
        mutex->owner_tid = next_thread->tid;
        enqueue(&ready_queue, next_thread);
    } else {
        mutex->locked = 0;
        mutex->owner_tid = 0;
    }
    interrupts_enable();
}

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
    interrupts_disable();
    if (thread_count >= MAX_THREADS){
        fprintf(stderr, "Maximum thread limit reached\n");
        interrupts_enable();
        return NULL;
    }

    tcb_t *thread = (tcb_t *)GlobalHeapAllocator.alloc(&GlobalHeapAllocator, sizeof(tcb_t));
    if (!thread){
        fprintf(stderr, "Failed to allocate memory for thread\n");
        interrupts_enable();
        return NULL;
    }

    void *stack_ptr = GlobalHeapAllocator.alloc(&GlobalHeapAllocator, STACK_SIZE);
    if (!stack_ptr){
        fprintf(stderr, "failed to allocate stack for thread\n");
        GlobalHeapAllocator.free(&GlobalHeapAllocator, thread);
        interrupts_enable();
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
    interrupts_enable();
    return thread;
}

void thread_yield(void){
    interrupts_disable();
    if (thread_count == 0 || current_thread == NULL || ready_queue.count == 0) {
        interrupts_enable();
        return;
    }

    tcb_t *next_thread = dequeue(&ready_queue);
    if (next_thread == NULL) {
        interrupts_enable();
        return;
    }

    tcb_t *prev_thread = (tcb_t *)current_thread;
    if (prev_thread->state == RUNNING){
        prev_thread->state = READY;
        enqueue(&ready_queue, prev_thread);
    }

    next_thread->state = RUNNING;
    current_thread = next_thread;   
    switch_context(&prev_thread->context, &next_thread->context);
    interrupts_enable(); 
    reap_zombies();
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
    interrupts_disable();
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
    interrupts_enable();
}

void thread_sleep(uint64_t ticks){
    interrupts_disable();
    if (current_thread == NULL) {
        interrupts_enable();
        return;
    }
    current_thread->wake_up_time = system_ticks + ticks;
    current_thread->state = SLEEPING;
    enqueue(&sleeping_queue, (tcb_t *)current_thread);

    interrupts_enable();
    thread_yield();
}

void wake_sleeping_threads(void){
    uint64_t current_time = system_ticks;
    uint32_t count = sleeping_queue.count;

    for (uint32_t i = 0; i < count && current_thread != NULL; i++){
        tcb_t *thread = dequeue(&sleeping_queue);
        if (thread->wake_up_time <= current_time){
            thread->state = READY;
            enqueue(&ready_queue, thread);
        } else {
            enqueue(&sleeping_queue, thread);   
        }
    }
}



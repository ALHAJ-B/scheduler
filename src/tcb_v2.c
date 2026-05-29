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

// thread_queue_t ready_queue = {NULL, NULL, 0};
thread_queue_t ready_queues[MAX_PRIORITIES];
thread_queue_t waiting_queue = {NULL, NULL, 0};
thread_queue_t sleeping_queue = {NULL, NULL, 0};

scheduler_policy_t scheduler_policy;
mutex_t registry_mutex;
cond_t death_cond_queue;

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

void enqueue_ready(tcb_t *thread) {
    int p = thread->priority;
    if (p >= MAX_PRIORITIES) p = MAX_PRIORITIES - 1;
    if (p < 0) p = 0;

    enqueue(&ready_queues[p], thread);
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
        // enqueue(&ready_queue, next_thread);
        enqueue_ready(next_thread);
    } else {
        mutex->locked = 0;
        mutex->owner_tid = 0;
    }
    interrupts_enable();
}

void scheduler_init(void){
    for (int i = 0; i < MAX_PRIORITIES; i++) {
        queue_init(&ready_queues[i]);
    }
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
    thread->priority = MAX_PRIORITIES - 1;
    thread->ticks_left = TIME_ALLOTMENTS[thread->priority];
    thread->tid = thread_count;
    thread->base_stack = (uintptr_t *)stack_ptr;
    thread->entry_point = function;

    #if defined(__x86_64__)
        thread->context.rsp = stack_top;
        thread->context.rip = (uintptr_t)kernel_thread_wrapper;
        thread->context.rflags = 0x202; // Set the interrupt flag

    #elif defined(__i386__)
        thread->context.esp = stack_top;
        thread->context.eip = (uintptr_t)kernel_thread_wrapper;
        thread->context.eflags = 0x202; // Set the interrupt flag

    #elif defined(__arm__) && !defined(__aarch64__)
        thread->context.sp = stack_top;
        thread->context.pc = (uintptr_t)kernel_thread_wrapper;
        thread->context.cpsr = 0x10; // User mode

    #elif defined(__aarch64__)
        thread->context.sp = stack_top;
        thread->context.pc = (uintptr_t)kernel_thread_wrapper;
        // No specific flags needed for AArch64 in this context
    #else
    #error "Unsupported architecture"
    #endif

    thread_registry[thread->tid] = thread;
    thread_count++;

    // add thread to ready queue
    // enqueue(&ready_queue, thread);
    enqueue_ready(thread);
    interrupts_enable();
    return thread;
}

void thread_yield(void){
    interrupts_disable();

    // 1. Edge case safety (Removed ready_queue.count check since it's an array now)
    if (thread_count == 0 || current_thread == NULL) {
        interrupts_enable();
        return;
    }

    // tcb_t *prev_thread = current_thread;
    tcb_t *prev_thread = (tcb_t *)(uintptr_t)current_thread;

    // 2. Put the current thread away FIRST (Fixes duplicate pointer bug)
    if (prev_thread->state == RUNNING){
        prev_thread->state = READY;
        enqueue_ready(prev_thread);
    }

    // 3. Search for the VIP (Fixes inverted loop bug)
    tcb_t *next_thread = NULL;
    for (int i = MAX_PRIORITIES - 1; i >= 0; i--) {
        if (ready_queues[i].count > 0) {
            next_thread = dequeue(&ready_queues[i]);
            break;
        }
    }

    // 4. Edge Case: If EVERYTHING is completely empty (all threads blocked)
    if (next_thread == NULL) {
        next_thread = prev_thread; 
    }

    // 5. Execute the Switch
    if (prev_thread != next_thread) {
        next_thread->state = RUNNING;
        current_thread = next_thread;   
        switch_context(&prev_thread->context, &next_thread->context);
    } else {
        // If we picked ourselves up again, just keep running
        current_thread->state = RUNNING;
    }

    interrupts_enable(); 
    // reap_zombies() removed! Let the main loop handle garbage collection.
}

void thread_exit_v2(uint32_t exit_code) {
    interrupts_disable(); // Shield the exit process!
    mutex_lock(&registry_mutex);
    
    current_thread->state = ZOMBIE;
    current_thread->exit_code = exit_code;
    
    cond_broadcast(&death_cond_queue); // Wake up anyone waiting on this thread to die
    
    mutex_unlock(&registry_mutex);
    
    // DO NOT ENABLE INTERRUPTS HERE.
    // We are a zombie now. We let thread_yield safely bury us forever.
    thread_yield(); 
}

void reap_zombies(void){
    interrupts_disable();
    for (uint32_t i = 0; i < MAX_THREADS; i++){
        tcb_t *thread = thread_registry[i];
        if (thread != NULL && thread->state == ZOMBIE){
            printf("Reaping thread %u with exit code %u\n", thread->tid, thread->exit_code);
            if (thread->base_stack != NULL) {
                GlobalHeapAllocator.free(&GlobalHeapAllocator, thread->base_stack);
            }
            GlobalHeapAllocator.free(&GlobalHeapAllocator, thread);
            thread_registry[i] = NULL;
            thread_count--;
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

void thread_join(uint32_t target_tid) {
    interrupts_disable(); // Shield the management process
    mutex_lock(&registry_mutex);

    tcb_t *target = NULL;
    int target_index = -1;

    for (int i = 0; i < MAX_THREADS; i++) {
        if (thread_registry[i] != NULL && thread_registry[i]->tid == target_tid) {
            target = thread_registry[i];
            target_index = i;
            break;
        }
    }

    if (target == NULL) {
        mutex_unlock(&registry_mutex);
        interrupts_enable();
        return;
    }

    while (target->state != ZOMBIE) {
        cond_wait(&death_cond_queue, &registry_mutex);
    }

    // --- REAPING AND CURE FOR THE LEAK ---
    if (target->base_stack != NULL) {
        GlobalHeapAllocator.free(&GlobalHeapAllocator, target->base_stack);
    }
    GlobalHeapAllocator.free(&GlobalHeapAllocator, target);
    thread_registry[target_index] = NULL;
    
    thread_count--; // <--- THIS PREVENTS THE HEAP COLLISION

    mutex_unlock(&registry_mutex);
    interrupts_enable(); // Re-enable only when completely done
}

void wake_sleeping_threads(void){
    uint64_t current_time = system_ticks;
    uint32_t count = sleeping_queue.count;

    for (uint32_t i = 0; i < count && current_thread != NULL; i++){
        tcb_t *thread = dequeue(&sleeping_queue);
        if (thread->wake_up_time <= current_time){
            thread->state = READY;
            // enqueue(&ready_queue, thread);
            enqueue_ready(thread);
        } else {
            enqueue(&sleeping_queue, thread);   
        }
    }
}

void boost_threads(void) {
    for (int i = 0; i < MAX_PRIORITIES - 1; i++) {
        
        while (ready_queues[i].count > 0) {
            // Pull them out of the low-priority line
            tcb_t *thread = dequeue(&ready_queues[i]);
            
            // Give them the VIP treatment
            thread->priority = MAX_PRIORITIES - 1;
            thread->ticks_left = TIME_ALLOTMENTS[thread->priority];
            
            // Put them into the top-tier queue
            // enqueue(&ready_queues[MAX_PRIORITIES - 1], thread);
            enqueue_ready(thread);
        }
    }
}

void kernel_thread_wrapper(void) {

    interrupts_enable();
    if (current_thread->entry_point != NULL) {
        current_thread->entry_point();
    }

    thread_exit_v2(0);
}

void cond_init(cond_t *cond){
    if (cond == NULL) return;
    queue_init(&cond->waiting_threads);
}

void cond_wait(cond_t *cond, mutex_t *mutex){
    interrupts_disable();
    if (cond == NULL || mutex == NULL){
        interrupts_enable();
        return;
    }

    if (mutex->waiting_threads.count > 0 ){
        tcb_t *next_thread = dequeue(&mutex->waiting_threads);
        next_thread->state = READY;
        // enqueue(&ready_queue, next_thread);
        enqueue_ready(next_thread);
    } else {
        mutex->locked = 0;
        mutex->owner_tid = 0;
    }

    thread_yield();
    mutex_lock(mutex);
    
}

void cond_signal(cond_t *cond){
    interrupts_disable();
    if (cond == NULL){
        interrupts_enable();
        return;
    }
    if (cond->waiting_threads.count > 0){
        tcb_t *thread = dequeue(&cond->waiting_threads);
        thread->state = READY;
        // enqueue(&ready_queue, thread);
        enqueue_ready(thread);
    }
    interrupts_enable();
}

void cond_broadcast(cond_t *cond){
    interrupts_disable();
    if (cond == NULL){
        interrupts_enable();
        return;
    }
    while (cond->waiting_threads.count > 0){
        tcb_t *thread = dequeue(&cond->waiting_threads);
        thread->state = READY;
        // enqueue(&ready_queue, thread);
        enqueue_ready(thread);
    }
    interrupts_enable();
}

void mailbox_init(mailbox_t *mb){
    if (mb == NULL) return;
    mb->head = 0;
    mb->tail = 0;
    mb->count = 0;
    mutex_init(&mb->mutex);
    cond_init(&mb->waiting_for_message_cond);
    cond_init(&mb->waiting_for_space_cond);
}

void mailbox_send(mailbox_t *mb, int message){
    if (mb == NULL) return;

    mutex_lock(&mb->mutex);
    while (mb->count == MAILBOX_SIZE){
        cond_wait(&mb->waiting_for_space_cond, &mb->mutex);
    }
    mb->buffer[mb->tail] = (void *)(uintptr_t)message;
    mb->tail = (mb->tail + 1) % MAILBOX_SIZE;
    mb->count++;
    cond_signal(&mb->waiting_for_message_cond);
    mutex_unlock(&mb->mutex);
}

int mailbox_receive(mailbox_t *mb){
    if (mb == NULL) return -1;

    mutex_lock(&mb->mutex);
    while (mb->count == 0){
        cond_wait(&mb->waiting_for_message_cond, &mb->mutex);
    }
    int message = (int)(uintptr_t)mb->buffer[mb->head];
    mb->head = (mb->head + 1) % MAILBOX_SIZE;
    mb->count--;
    cond_signal(&mb->waiting_for_space_cond);
    mutex_unlock(&mb->mutex);
    return message;
}

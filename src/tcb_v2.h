#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include "../../os_programs/alloc_interface.h"
#include "../cpu_context.h"

#ifndef TCB_V2_H
#define TCB_V2_H
#define STACK_SIZE 8192
#define MAX_THREADS 64

typedef enum {
    NEW,
    READY,
    RUNNING,
    BLOCKED,
    SLEEPING,
    ZOMBIE,
    TERMINATED
} thread_state_t;

typedef struct tcb {
    uint32_t tid;
    uint32_t pid;
    uint32_t priority;
    uintptr_t *stack;
    uint32_t exit_code;
    uint32_t time_slice;
    uint64_t wake_up_time;

    thread_state_t state;
    cpu_context_t context;

    struct tcb *next;

}tcb_t ;

typedef struct thread_queue {
    tcb_t *head;
    tcb_t *tail;
    uint32_t count;
} thread_queue_t;

typedef struct mutex{
    uint32_t locked;
    uint32_t owner_tid;
    thread_queue_t waiting_threads;
} mutex_t;

typedef struct scheduler_policy {
    void (*add_thread)(tcb_t *thread);
    tcb_t* (*get_next_thread)(void);
    void (*remove_thread)(tcb_t *thread);
} scheduler_policy_t;

/* ================================= *
 *          MUTEX OPERATIONS         *
 * ================================= */

void mutex_init(mutex_t *mutex);
void mutex_lock(mutex_t *mutex);
void mutex_unlock(mutex_t *mutex);

/* ================================= *
 *          QUEUE OPERATIONS         *
 * ================================= */
void queue_init(thread_queue_t *queue); // Initialize the queue
void enqueue(thread_queue_t *queue, tcb_t *thread); // Add thread to the end of the queue
tcb_t* dequeue(thread_queue_t *queue); // Remove and return the thread at the front of the queue
// void queue_remove(thread_queue_t *queue, tcb_t *thread); 

/* ================================= *
 *  THREAD AND SCHEDULER OPERATIONS  *
 * ================================= */
void scheduler_init(void);
tcb_t* create_thread(void (*function)(void), uint32_t priority);
void thread_exit_v2(uint32_t exit_code);
void thread_yield(void);
void thread_sleep(uint64_t ticks);
void wake_sleeping_threads(void);
void reap_zombies(void);

/* ========================= *
 * Allocator initialization  *
 * ========================= */
void init_allocator(void);

#endif // TCB_V2_H

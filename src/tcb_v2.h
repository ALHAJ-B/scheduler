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
#define MAX_PRIORITIES 5
#define STACK_SIZE 8192
#define MAX_THREADS 1000000
#define MAILBOX_SIZE 256
static const int TIME_ALLOTMENTS[MAX_PRIORITIES] = {16, 8, 4, 2, 1};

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
    uint32_t ticks_left;
    uint64_t wake_up_time;
    uintptr_t *base_stack; // For debugging and cleanup
    void (*entry_point)(void);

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

typedef struct cond {
    thread_queue_t waiting_threads;
} cond_t;

typedef struct mailbox {
    void *buffer[MAILBOX_SIZE];
    int head;
    int tail;
    int count;

    mutex_t mutex;
    cond_t waiting_for_message_cond; // waiting for a message to receive
    cond_t waiting_for_space_cond; // waiting for space to send
} mailbox_t;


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
void enqueue_ready(tcb_t *thread); // Add thread to the appropriate ready queue based on priority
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
void thread_join(uint32_t tid);
void boost_threads(void);

/* ========================= *
 * Allocator initialization  *
 * ========================= */
void init_allocator(void);
void kernel_thread_wrapper(void);

void cond_init (cond_t *cond);
void cond_wait (cond_t *cond, mutex_t *mutex);
void cond_signal (cond_t *cond);
void cond_broadcast (cond_t *cond);

void mailbox_init(mailbox_t *mb);
void mailbox_send(mailbox_t *mb, int message);
int mailbox_receive(mailbox_t *mb);


#endif // TCB_V2_H

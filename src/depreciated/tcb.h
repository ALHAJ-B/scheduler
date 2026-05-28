#ifndef TCB_H
#define TCB_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <ucontext.h>
#include <pthread.h>
#include "../os_programs/alloc_interface.h"

#define STACK_SIZE 8192
#define MAX_THREADS 128

typedef int thread_t;

typedef enum {
    READY,
    RUNNING,
    BLOCKED,
    TERMINATED
} thread_state_t;

typedef struct {
    thread_t thread_id;
    thread_state_t state;
    void *stack_ptr;
    ucontext_t uctx;
} tcb_t;

typedef struct {
    pthread_mutex_t lock;
} mutex_t;

/* Thread management */
thread_t thread_create(void (*function)(void));
void thread_yield(void);
void thread_exit(void);
void scheduler(void);
void init_main_thread(void);
void start_scheduler(void);
void mutex_init(mutex_t *mutex);
void mutex_lock(mutex_t *mutex);
void mutex_unlock(mutex_t *mutex);
void mutex_destroy(mutex_t *mutex);

/* Timer initialization */
void setup_timer(void);

/* Allocator initialization */
void init_allocator(void);

#endif

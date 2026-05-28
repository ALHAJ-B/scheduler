#include "tcb.h"  // v1 header used by main.c
#include <pthread.h>
#include <signal.h>
#include <string.h>

/* Forward declarations for v2 functions (avoid including tcb_v2.h to prevent typedef conflicts) */
extern void init_allocator(void);
extern void scheduler_init(void);
extern void *create_thread(void (*function)(void), unsigned int priority);
extern void thread_yield(void);
extern void thread_exit_v2(unsigned int exit_code);

/* Mutex wrappers using pthread (v1 API expects mutex_t) */
void mutex_init(mutex_t *mutex) {
    if (!mutex) return;
    pthread_mutex_init(&mutex->lock, NULL);
}

void mutex_lock(mutex_t *mutex) {
    if (!mutex) return;
    pthread_mutex_lock(&mutex->lock);
}

void mutex_unlock(mutex_t *mutex) {
    if (!mutex) return;
    pthread_mutex_unlock(&mutex->lock);
}

void mutex_destroy(mutex_t *mutex) {
    if (!mutex) return;
    pthread_mutex_destroy(&mutex->lock);
}

/* Initialize main thread using v2 scheduler */
void init_main_thread(void) {
    init_allocator();
    scheduler_init();
}

/* Create thread (v1 API) using v2 create_thread; return tid or -1 */
thread_t thread_create(void (*function)(void)) {
    void *t = create_thread(function, 0);
    if (!t) return -1;
    /* assume tid is first field (uint32_t) in v2 tcb struct */
    unsigned int tid = *(unsigned int *)t;
    return (thread_t)tid;
}

/* Setup timer: v1 used SIGALRM preemption; for v2 we keep this a no-op to allow cooperative scheduling */
void setup_timer(void) {
    /* No-op for v2 compatibility; threads in examples yield cooperatively */
    (void)0;
}

/* Start scheduler: set scheduler active and yield to next thread */
void start_scheduler(void) {
    /* Assume scheduler already initialized by init_main_thread(); just yield */
    thread_yield();
}

/* v1 thread_exit wrapper calls v2 thread_exit_v2 with exit code 0 */
void thread_exit(void) {
    thread_exit_v2(0);
}

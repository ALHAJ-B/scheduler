#include "tcb.h"
#include <sys/time.h>
#include <errno.h>
#include "../os_programs/allocator/allocator_helpers.h"

#define MAX_THREADS 128
#define STACK_SIZE 8192
#define TIMER_INTERVAL_MS 10

tcb_t *thread_table[MAX_THREADS];
thread_t current_thread = -1;
int thread_count = 0;
int main_thread_id = -1;
int scheduler_active = 0;

/* Global scheduler context */
ucontext_t scheduler_context;

/* Allocator initialization */
void init_allocator(void) {
    if (GlobalHeapAllocator.state == NULL) {
        HeapState *heap = heap_state_create();
        if (!heap) {
            fprintf(stderr, "Failed to initialize global heap allocator\n");
            exit(1);
        }
        GlobalHeapAllocator.state = (void *)heap;
    }
}

/* Signal handler for timer interrupt */
void signal_handler(int sig) {
    if (sig == SIGALRM) {
        if (scheduler_active && current_thread >= 0 && thread_count > 0) {
            /* Save current thread context and switch to scheduler */
            swapcontext(&thread_table[current_thread]->uctx, &scheduler_context);
        }
    }
}

/* Set up the timer to fire every 10ms */
void setup_timer(void) {
    struct sigaction sa;
    struct itimerval timer;

    /* Install signal handler */
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    
    if (sigaction(SIGALRM, &sa, NULL) < 0) {
        perror("sigaction");
        exit(1);
    }

    /* Configure interval timer */
    timer.it_value.tv_sec = 0;
    timer.it_value.tv_usec = TIMER_INTERVAL_MS * 1000;  /* 10ms in microseconds */
    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = TIMER_INTERVAL_MS * 1000;  /* Repeat every 10ms */

    if (setitimer(ITIMER_REAL, &timer, NULL) < 0) {
        perror("setitimer");
        exit(1);
    }
}

/* Scheduler function that runs in scheduler context */
void scheduler_loop(void) {
    while (1) {
        if (thread_count == 0 || current_thread < 0) break;

        /* Clean up any TERMINATED threads */
        for (int i = 0; i < MAX_THREADS; i++) {
            if (thread_table[i] != NULL && thread_table[i]->state == TERMINATED) {
                GlobalHeapAllocator.free(&GlobalHeapAllocator, thread_table[i]->stack_ptr);
                GlobalHeapAllocator.free(&GlobalHeapAllocator, thread_table[i]);
                thread_table[i] = NULL;
            }
        }

        /* Find the next READY thread */
        thread_t next_thread = (current_thread + 1) % thread_count;
        int attempts = 0;
        
        while (attempts < thread_count) {
            if (thread_table[next_thread] != NULL && 
                thread_table[next_thread]->state != TERMINATED) {
                break;
            }
            next_thread = (next_thread + 1) % thread_count;
            attempts++;
        }

        if (attempts == thread_count) {
            /* All threads terminated */
            break;
        }

        current_thread = next_thread;
        tcb_t *next_tcb = thread_table[current_thread];
        next_tcb->state = RUNNING;

        /* Switch to the selected thread */
        swapcontext(&scheduler_context, &next_tcb->uctx);
    }
}

/* Scheduler - round-robin thread selection (DEPRECATED - use scheduler_loop instead) */
void scheduler(void) {
    if (thread_count == 0 || current_thread == -1) return;

    /* Find the next READY thread */
    thread_t next_thread = (current_thread + 1) % thread_count;
    int attempts = 0;
    
    while (attempts < thread_count) {
        if (thread_table[next_thread] != NULL && 
            thread_table[next_thread]->state == READY) {
            break;
        }
        next_thread = (next_thread + 1) % thread_count;
        attempts++;
    }

    if (attempts == thread_count) {
        /* No other ready thread found, stay on current */
        return;
    }

    current_thread = next_thread;
    tcb_t *next_tcb = thread_table[current_thread];
    next_tcb->state = RUNNING;
    
    /* Switch to thread context */
    setcontext(&next_tcb->uctx);
}

/* Create a new thread */
thread_t thread_create(void(*function)(void)) {
    if (thread_count >= MAX_THREADS) {
        fprintf(stderr, "Maximum thread limit reached\n");
        return -1;
    }

    tcb_t *thread = (tcb_t *)GlobalHeapAllocator.alloc(&GlobalHeapAllocator, sizeof(tcb_t));
    if (!thread) {
        fprintf(stderr, "Failed to allocate memory for thread\n");
        return -1;
    }

    void *stack_ptr = GlobalHeapAllocator.alloc(&GlobalHeapAllocator, STACK_SIZE);
    if (!stack_ptr) {
        fprintf(stderr, "Failed to allocate stack for thread\n");
        GlobalHeapAllocator.free(&GlobalHeapAllocator, thread);
        return -1;
    }

    thread->state = READY;
    thread->thread_id = thread_count;
    thread->stack_ptr = stack_ptr;
    
    thread_table[thread->thread_id] = thread;
    thread_count++;

    /* Initialize thread context using ucontext */
    getcontext(&thread->uctx);
    thread->uctx.uc_stack.ss_sp = stack_ptr;
    thread->uctx.uc_stack.ss_size = STACK_SIZE;
    thread->uctx.uc_link = &scheduler_context;  /* Return to scheduler on exit */
    makecontext(&thread->uctx, function, 0);

    return thread->thread_id;
}

/* Yield control to another thread */
void thread_yield(void) {
    if (thread_count == 0 || current_thread < 0) return;

    thread_table[current_thread]->state = READY;
    
    /* Switch back to scheduler */
    swapcontext(&thread_table[current_thread]->uctx, &scheduler_context);
}

/* Exit the current thread */
void thread_exit(void) {
    if (current_thread < 0 || thread_table[current_thread] == NULL) return;

    thread_table[current_thread]->state = TERMINATED;
    
    /* Switch back to scheduler */
    setcontext(&scheduler_context);
}

/* Mutex operations using pthread mutexes */
void mutex_init(mutex_t *mutex) {
    if (mutex == NULL) return;
    pthread_mutex_init(&mutex->lock, NULL);
}

void mutex_lock(mutex_t *mutex) {
    if (mutex == NULL) return;
    pthread_mutex_lock(&mutex->lock);
}

void mutex_unlock(mutex_t *mutex) {
    if (mutex == NULL) return;
    pthread_mutex_unlock(&mutex->lock);
}

void mutex_destroy(mutex_t *mutex) {
    if (mutex == NULL) return;
    pthread_mutex_destroy(&mutex->lock);
}

/* Initialize the main thread */
void init_main_thread(void) {
    if (main_thread_id >= 0) return;

    /* Initialize scheduler context */
    getcontext(&scheduler_context);

    /* Allocate and prepare scheduler stack */
    void *sched_stack = GlobalHeapAllocator.alloc(&GlobalHeapAllocator, STACK_SIZE);
    if (!sched_stack) {
        fprintf(stderr, "Failed to allocate scheduler stack\n");
        exit(1);
    }

    scheduler_context.uc_stack.ss_sp = sched_stack;
    scheduler_context.uc_stack.ss_size = STACK_SIZE;
    scheduler_context.uc_link = NULL;
    makecontext(&scheduler_context, scheduler_loop, 0);

    main_thread_id = 0;
    current_thread = -1;
}

/* Start the scheduler - begin executing the first thread */
void start_scheduler(void) {
    scheduler_active = 1;
    
    if (thread_count <= 0) {
        fprintf(stderr, "No threads to schedule\n");
        return;
    }

    /* Start with the first thread */
    current_thread = 0;
    if (thread_table[0] != NULL) {
        thread_table[0]->state = RUNNING;
        setcontext(&thread_table[0]->uctx);
    }
}
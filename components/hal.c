#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include "../cpu_context.h"
#include "../src/tcb_v2.h"
#include "hal.h"

extern volatile tcb_t *current_thread;
extern volatile uint32_t system_ticks;
extern void wake_sleeping_threads(void);
extern void thread_yield(void);

void hardware_timer_init(void){
    struct sigaction sa;
    struct itimerval timer;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = &interrupts_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGVTALRM, &sa, NULL) < 0) {
        perror("Error setting up signal handler");
        return;
    }
    
    timer.it_value.tv_sec = 0;
    timer.it_value.tv_usec = 100000; // 100ms time slice
    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = 100000; // 100ms interval

    setitimer(ITIMER_VIRTUAL, &timer, NULL);
}

void interrupts_disable(void) {
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGVTALRM);
    sigprocmask(SIG_BLOCK, &set, NULL);
}

void interrupts_enable(void) {
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGVTALRM);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
}

void interrupts_handler(int signum){
    if (signum == SIGVTALRM){
        interrupts_disable();
        system_ticks++;

        if (system_ticks % 20 == 0) {
            boost_threads();
        }
        wake_sleeping_threads();

    } else { 
        fprintf(stderr, "Unknown signal received: %d\n", signum); 
    }

    if (current_thread != NULL && current_thread->state == RUNNING){
        current_thread->ticks_left--;
        if (current_thread->ticks_left <= 0){

            if (current_thread->priority > 0) {
                current_thread->priority--;
            }
            current_thread->ticks_left = TIME_ALLOTMENTS[current_thread->priority];
        }
    }
    thread_yield();
}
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

void hardware_timer_init(void){
    struct sigaction sa;
    struct itimerval timer;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = &interrupts_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_NODEFER; 

    sigaction(SIGALRM, &sa, NULL);
    // if (sigaction(SIGVTALRM, &sa, NULL) < 0) {
    //     perror("Error setting up signal handler");
    //     return;
    //     }
    
    timer.it_value.tv_sec = 0;
    timer.it_value.tv_usec = 100000; // 100ms time slice
    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = 100000; // 100ms interval

    setitimer(ITIMER_REAL, &timer, NULL);
}
void interrupts_disable(void) {
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGVTALRM);
    sigprocmask(SIG_BLOCK, &set, NULL);
    printf("Interrupts disabled\n");
}

void interrupts_enable(void) {
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGVTALRM);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
    printf("Interrupts enabled\n");
}

void interrupts_handler(int signum){
    if (signum == SIGVTALRM){
        printf("Timer interrupt received by thread %u\n", current_thread ? current_thread->tid : 0);
        thread_yield();
    } else { fprintf(stderr, "Unknown signal received: %d\n", signum);  }
}
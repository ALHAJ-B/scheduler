#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
// #include "../../os_programs/alloc_interface.h"
// #include "../../os_programs/allocator/allocator_helpers.h"
#include "../cpu_context.h"
#include "../src/tcb_v2.h"
#include "hal.h"

void hardware_timer_init(void){
    struct sigaction sa;
    struct itimerval timer;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = &interrupt_handler;
    sigaction(SIGALRM, &sa, NULL);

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
}

void interrupts_enable(void) {
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGVTALRM);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
}
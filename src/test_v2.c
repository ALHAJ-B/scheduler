#include <stdio.h>
#include "tcb_v2.h"

void thread1(void) {
    for (int i = 0; i < 5; i++) {
        printf("v2 Thread1: %d\n", i);
        printf("v2 Thread1 yielding...\n");
        thread_yield();
    }
    thread_exit_v2(0);
}

void thread2(void) {
    for (int i = 0; i < 5; i++) {
        printf("v2 Thread2: %d\n", i);
        printf("v2 Thread2 yielding...\n");
        thread_yield();
    }
    thread_exit_v2(0);
}

int main(void) {
    init_allocator();
    scheduler_init();

    create_thread(thread1, 0);
    create_thread(thread2, 0);

    /* Hand control to the scheduler / threads */
    thread_yield();

    printf("v2 test finished\n");
    return 0;
}

#ifndef HAL_H
#define HAL_H

#include "../cpu_context.h"
#include <signal.h>
#include <sys/time.h>

void hardware_timer_init(void);
void hardware_timer_handler(void);

void interrupts_enable(void);
void interrupts_disable(void);
void interrupts_handler(int signum);

#endif
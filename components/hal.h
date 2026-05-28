#ifndef HAL_H
#define HAL_H

#include "../cpu_context.h"
#include <signal.h>
#include <sys/time.h>

void hardware_timer_init(void);
void hardware_timer_handler(void);

void interrupt_enable(void);
void interrupt_disable(void);

#endif
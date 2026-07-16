#ifndef EMBER_TIMER_H
#define EMBER_TIMER_H
#include <stdint.h>
/*
 * SYSTIMER-based periodic timer: fires an interrupt `hz` times per second.
 */
void     timer_init(unsigned int hz);  /* set up + route + enable the periodic interrupt */
uint32_t timer_ticks(void);            /* how many ticks have elapsed since start         */
void     timer_on_interrupt(void);     /* called by the trap handler on each tick         */
#endif /* EMBER_TIMER_H */

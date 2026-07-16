#ifndef EMBER_TRAP_H
#define EMBER_TRAP_H
/* Trap/interrupt setup. */
void trap_init(void);         /* install the trap vector (mtvec)        */
void interrupts_enable(void); /* set mstatus.MIE so interrupts can fire */
#endif /* EMBER_TRAP_H */

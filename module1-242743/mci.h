#ifndef MCI_H
#define MCI_H
void mci_start(void);                          /* listen for ON / OFF */
int  mci_on(void);                             /* 1 while the mode is on */
void mci_report(int patient_id, int priority); /* send status */
void mci_stop(void);                           /* remove our queue */
#endif

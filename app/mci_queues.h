#ifndef MCI_QUEUES_H
#define MCI_QUEUES_H

/* Shared by all modules (POSIX message queues). */
#define MQ_CTRL_M1  "/er_ctrl_m1"   /* controller -> module 1 */
#define MQ_CTRL_M2  "/er_ctrl_m2"
#define MQ_CTRL_M3  "/er_ctrl_m3"
#define MQ_STATUS   "/er_status"    /* modules -> controller */
#define MQ_MSG_SIZE 64
#define MQ_MAX_MSG  10

#define PRIO_NORMAL   1
#define PRIO_CRITICAL 9             /* received first */

#endif

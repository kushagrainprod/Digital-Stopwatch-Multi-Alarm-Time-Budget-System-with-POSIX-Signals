#ifndef SIGNALS_H
#define SIGNALS_H
#include <signal.h>
#include <time.h>

void setup_signals(void);             /* handlers + block signals */
int signals_shutdown_requested(void); /* 1 after SIGINT / SIGTERM */
int signals_alarm_due(void);          /* 1 after SIGALRM */
void signals_clear_alarm(void);
const sigset_t *signals_wait_mask(void); /* mask to pass to pselect() */
void schedule_timer(time_t due);         /* one-shot timer for wall-clock time 'due'; 0 = disarm */
void disarm_timer(void);
void signals_quiet(void); /* shutdown: disarm and ignore SIGALRM */

#endif

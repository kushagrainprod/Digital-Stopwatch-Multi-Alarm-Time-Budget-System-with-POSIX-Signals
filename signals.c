#include <signal.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include "signals.h"

static volatile sig_atomic_t shutdown_flag = 0;
static volatile sig_atomic_t alarm_flag = 0;
static sigset_t orig_mask;
static time_t armed_due = 0; /* wall-clock time the timer is currently set for */

/* Handlers only set a flag: no printf, malloc or file I/O here. */
static void on_shutdown(int sig)
{
    (void)sig;
    shutdown_flag = 1;
}
static void on_alarm(int sig)
{
    (void)sig;
    alarm_flag = 1;
}

void setup_signals(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; /* no SA_RESTART: blocking calls return EINTR */

    sa.sa_handler = on_shutdown;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    sa.sa_handler = on_alarm;
    sigaction(SIGALRM, &sa, NULL);

    /* Block them normally; pselect() unblocks them atomically while it waits,
       so a signal can never slip in between a flag check and the wait. */
    sigset_t block;
    sigemptyset(&block);
    sigaddset(&block, SIGINT);
    sigaddset(&block, SIGTERM);
    sigaddset(&block, SIGALRM);
    sigprocmask(SIG_BLOCK, &block, &orig_mask);
}

int signals_shutdown_requested(void) { return shutdown_flag; }
int signals_alarm_due(void) { return alarm_flag; }

void signals_clear_alarm(void)
{
    alarm_flag = 0;
    armed_due = 0; /* forces the next refresh to re-arm */
}

const sigset_t *signals_wait_mask(void) { return &orig_mask; }

void disarm_timer(void)
{
    struct itimerval it;
    memset(&it, 0, sizeof it);
    setitimer(ITIMER_REAL, &it, NULL);
    armed_due = 0;
}

/* One real timer serves every alarm and budget threshold: arm it for the earliest. */
void schedule_timer(time_t due)
{
    if (due == armed_due)
        return; /* already armed for this moment */
    disarm_timer();
    if (due == 0)
        return;

    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    double delay = (double)due - (now.tv_sec + now.tv_nsec / 1e9);
    if (delay < 0.001)
        delay = 0.001;

    struct itimerval it;
    memset(&it, 0, sizeof it);
    it.it_value.tv_sec = (time_t)delay;
    it.it_value.tv_usec = (suseconds_t)((delay - (double)(time_t)delay) * 1e6);
    if (setitimer(ITIMER_REAL, &it, NULL) == 0)
        armed_due = due;
}

void signals_quiet(void)
{
    disarm_timer();
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = SIG_IGN; /* discards a pending SIGALRM */
    sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);
}

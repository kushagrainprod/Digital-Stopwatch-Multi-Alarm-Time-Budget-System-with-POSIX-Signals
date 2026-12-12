#include <stdio.h>
#include <time.h>
#include "alarm.h"
#include "app.h"
#include "budget.h"
#include "file_manager.h"
#include "logger.h"
#include "signals.h"
#include "stopwatch.h"
#include "ui.h"

/* Arm the single timer for the earliest of all alarms and budget thresholds. */
static void refresh_timer(void)
{
    time_t a = alarm_next_due(), b = budget_next_due(), due;
    if (a && b)
        due = a < b ? a : b;
    else
        due = a ? a : b;
    schedule_timer(due);
}

void app_poll_events(void)
{
    if (signals_alarm_due())
    { /* SIGALRM happened: work out what is due */
        char alarm_msg[160], budget_msg[160], alert[340];
        signals_clear_alarm();
        int na = alarm_process_due(alarm_msg, sizeof alarm_msg);
        int nb = budget_check(budget_msg, sizeof budget_msg);
        if (na > 0 && nb > 0)
        {
            snprintf(alert, sizeof alert, "%s; %s", alarm_msg, budget_msg);
            ui_alert(alert);
        }
        else if (na > 0)
        {
            ui_alert(alarm_msg);
        }
        else if (nb > 0)
        {
            ui_alert(budget_msg);
        }
    }
    refresh_timer();
}

/* Graceful shutdown: stop timers, then save everything in normal (non-signal) context. */
void app_shutdown(void)
{
    signals_quiet(); /* disarm timer, ignore SIGALRM */
    budget_pause();  /* banks usage and saves it */
    if (lap_count() > 0)
        save_session("autosave");

    FILE *f = fopen("logs/session.log", "w");
    if (f)
    {
        static const char *const names[] = {"READY", "RUNNING", "PAUSED"};
        time_t now = time(NULL);
        struct tm t;
        char ts[32];
        localtime_r(&now, &t);
        strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &t);
        fprintf(f, "Shutdown summary %s\nstopwatch=%s elapsed=%.3fs laps=%d\nalarms=%d\n",
                ts, names[sw_get_state()], sw_get_elapsed(), lap_count(), alarm_count());
        fclose(f);
    }
    log_event("INFO", "PROGRAM_EXIT");
}

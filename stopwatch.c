#include <stdio.h>
#include <time.h>
#include "logger.h"
#include "stopwatch.h"

static sw_state_t state = SW_READY;
static double accumulated = 0.0;   /* seconds banked before the current run */
static double segment_start = 0.0; /* monotonic time when the current run began */
static time_t started_wall = 0;
static lap_t laps[MAX_LAPS];
static int nlaps = 0;

static double mono_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

void stopwatch_start(void)
{
    if (state != SW_READY)
        return;
    accumulated = 0.0;
    nlaps = 0;
    segment_start = mono_now();
    started_wall = time(NULL);
    state = SW_RUNNING;
    log_event("INFO", "STOPWATCH_START");
}

void stopwatch_pause(void)
{
    if (state != SW_RUNNING)
        return;
    accumulated += mono_now() - segment_start;
    state = SW_PAUSED;
    log_event("INFO", "STOPWATCH_PAUSE");
}

void stopwatch_resume(void)
{
    if (state != SW_PAUSED)
        return;
    segment_start = mono_now();
    state = SW_RUNNING;
    log_event("INFO", "STOPWATCH_RESUME");
}

void stopwatch_reset(void)
{
    state = SW_READY;
    accumulated = 0.0;
    nlaps = 0;
    started_wall = 0;
    log_event("INFO", "STOPWATCH_RESET");
}

double sw_get_elapsed(void)
{
    return state == SW_RUNNING ? accumulated + (mono_now() - segment_start) : accumulated;
}

sw_state_t sw_get_state(void) { return state; }
time_t stopwatch_started_wall(void) { return started_wall; }

int lap_add(void)
{
    if (state != SW_RUNNING || nlaps >= MAX_LAPS)
        return -1;
    long total = (long)(sw_get_elapsed() * 1000.0 + 0.5);
    long prev = nlaps > 0 ? laps[nlaps - 1].total_ms : 0;
    laps[nlaps].no = nlaps + 1;
    laps[nlaps].total_ms = total;
    laps[nlaps].split_ms = total - prev;
    nlaps++;
    log_event("INFO", "LAP_RECORDED");
    return 0;
}

int lap_undo(void)
{
    if (nlaps == 0)
        return -1;
    nlaps--;
    log_event("INFO", "LAP_UNDONE");
    return 0;
}

int lap_count(void) { return nlaps; }

lap_t lap_get(int i)
{
    lap_t zero = {0, 0, 0};
    return (i >= 0 && i < nlaps) ? laps[i] : zero;
}

int lap_stats(lap_stats_t *out)
{
    if (nlaps == 0)
        return -1;
    long sum = 0;
    out->count = nlaps;
    out->fastest_no = out->slowest_no = laps[0].no;
    out->fastest_ms = out->slowest_ms = laps[0].split_ms;
    for (int i = 0; i < nlaps; i++)
    {
        sum += laps[i].split_ms;
        if (laps[i].split_ms < out->fastest_ms)
        {
            out->fastest_ms = laps[i].split_ms;
            out->fastest_no = laps[i].no;
        }
        if (laps[i].split_ms > out->slowest_ms)
        {
            out->slowest_ms = laps[i].split_ms;
            out->slowest_no = laps[i].no;
        }
    }
    out->average_ms = sum / nlaps;
    return 0;
}

int stopwatch_restore(long total_ms, const lap_t *laps_in, int count)
{
    if (total_ms < 0 || count < 0)
        return -1;
    if (count > MAX_LAPS)
        count = MAX_LAPS;
    for (int i = 0; i < count; i++)
        laps[i] = laps_in[i];
    nlaps = count;
    accumulated = total_ms / 1000.0;
    started_wall = 0;
    state = (total_ms > 0 || count > 0) ? SW_PAUSED : SW_READY;
    log_event("INFO", "SESSION_RESTORED");
    return 0;
}

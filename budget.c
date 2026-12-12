#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "budget.h"
#include "file_manager.h"
#include "logger.h"

#define NBUDGETS 3

static Budget b[NBUDGETS];
static double banked[NBUDGETS]; /* seconds used, not counting the running segment */
static int active = -1;
static int running = 0;
static double segment_start = 0.0; /* monotonic */

static double mono_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static double wall_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static double live_used(int i)
{
    double u = banked[i];
    if (running && i == active)
        u += mono_now() - segment_start;
    return u;
}

static void sync_used(void)
{
    for (int i = 0; i < NBUDGETS; i++)
        b[i].used_sec = (int)live_used(i);
}

/* Move the running segment into banked time and stop counting. */
static void bank(void)
{
    if (running && active >= 0)
        banked[active] = live_used(active);
    running = 0;
    sync_used();
}

static void log_activity(const char *what, int i)
{
    char msg[96];
    snprintf(msg, sizeof msg, "%s activity=%s used=%ds limit=%dmin", what, b[i].name, b[i].used_sec, b[i].limit_min);
    log_event("INFO", msg);
}

void budget_init(void)
{
    static const char *const names[NBUDGETS] = {"Coding", "Studying", "Exercise"};
    static const int limits[NBUDGETS] = {60, 90, 30};
    memset(b, 0, sizeof b);
    for (int i = 0; i < NBUDGETS; i++)
    {
        snprintf(b[i].name, sizeof b[i].name, "%s", names[i]);
        b[i].limit_min = limits[i];
        b[i].warn_pct = 80;
    }
    load_budget_config(b, NBUDGETS); /* may overwrite limits; creates the file if missing */
    load_budget_usage(b, NBUDGETS);  /* today's usage and flags */
    for (int i = 0; i < NBUDGETS; i++)
        banked[i] = b[i].used_sec;
    active = -1;
    running = 0;
}

int budget_count(void) { return NBUDGETS; }

int budget_get(int i, Budget *out)
{
    if (i < 0 || i >= NBUDGETS)
        return -1;
    sync_used();
    *out = b[i];
    return 0;
}

int budget_start(const char *name)
{
    for (int i = 0; i < NBUDGETS; i++)
    {
        if (strcmp(b[i].name, name) == 0)
        {
            if (running && active == i)
                return 0; /* already running */
            bank();
            active = i;
            running = 1;
            segment_start = mono_now();
            log_activity("BUDGET_START", i);
            return 0;
        }
    }
    return -1;
}

void budget_pause(void)
{
    if (!running)
        return;
    bank();
    save_budget_usage(b, NBUDGETS);
    log_activity("BUDGET_PAUSE", active);
}

void budget_stop(void)
{
    if (active < 0)
        return;
    bank();
    save_budget_usage(b, NBUDGETS);
    log_activity("BUDGET_STOP", active);
    active = -1;
}

const char *budget_active(void) { return active >= 0 ? b[active].name : NULL; }
int budget_is_running(void) { return running; }

/* Wall-clock time at which the running budget reaches its next threshold. */
time_t budget_next_due(void)
{
    if (!running || active < 0)
        return 0;
    sync_used();
    int limit = b[active].limit_min * 60;
    int warn = limit * b[active].warn_pct / 100;
    int target;
    if (!b[active].warned)
        target = warn;
    else if (!b[active].exceeded)
        target = limit + 1; /* "exceeded" means used > limit */
    else
        return 0;
    double remaining = target - live_used(active);
    if (remaining < 0.0)
        remaining = 0.0;
    return (time_t)ceil(wall_now() + remaining);
}

/* Records new warnings / exceeded events. Called from the main loop. */
int budget_check(char *msg, size_t size)
{
    int events = 0;
    size_t used = 0;
    if (size > 0)
        msg[0] = '\0';
    sync_used();
    for (int i = 0; i < NBUDGETS; i++)
    {
        int limit = b[i].limit_min * 60;
        int warn = limit * b[i].warn_pct / 100;
        char line[128];
        if (!b[i].warned && b[i].used_sec >= warn)
        {
            b[i].warned = 1;
            events++;
            snprintf(line, sizeof line, "%s reached %d%% of its %d min budget", b[i].name, b[i].warn_pct, b[i].limit_min);
            if (used < size)
            {
                int w = snprintf(msg + used, size - used, "%s%s", used ? "; " : "", line);
                if (w > 0)
                    used += (size_t)w;
            }
            snprintf(line, sizeof line, "BUDGET_%d_PERCENT_WARNING activity=%s used=%ds", b[i].warn_pct, b[i].name, b[i].used_sec);
            log_event("WARNING", line);
        }
        if (!b[i].exceeded && b[i].used_sec > limit)
        {
            b[i].exceeded = 1;
            events++;
            snprintf(line, sizeof line, "BUDGET EXCEEDED: %s (%d min)", b[i].name, b[i].limit_min);
            if (used < size)
            {
                int w = snprintf(msg + used, size - used, "%s%s", used ? "; " : "", line);
                if (w > 0)
                    used += (size_t)w;
            }
            snprintf(line, sizeof line, "BUDGET_EXCEEDED activity=%s used=%ds limit=%dmin", b[i].name, b[i].used_sec, b[i].limit_min);
            log_event("ERROR", line);
        }
    }
    if (events > 0)
        save_budget_usage(b, NBUDGETS);
    return events;
}

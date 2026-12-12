#include <stdio.h>
#include <string.h>
#include <time.h>
#include "alarm.h"
#include "file_manager.h"
#include "logger.h"

#define MAX_ALARMS 10

typedef struct
{
    struct Alarm a;
    time_t due;
} Entry; /* due: next time it should ring */

static Entry list[MAX_ALARMS];
static int n = 0;
static int next_id = 1;

/* Next time (strictly in the future) when the wall clock shows h:m:s. */
static time_t next_occurrence(int h, int m, int s)
{
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    t.tm_hour = h;
    t.tm_min = m;
    t.tm_sec = s;
    t.tm_isdst = -1;
    time_t due = mktime(&t);
    if (due <= now)
    { /* already passed today: ring tomorrow */
        t.tm_mday += 1;
        t.tm_isdst = -1;
        due = mktime(&t);
    }
    return due;
}

static int find(int id)
{
    for (int i = 0; i < n; i++)
        if (list[i].a.id == id)
            return i;
    return -1;
}

static void persist(void)
{
    struct Alarm items[MAX_ALARMS];
    for (int i = 0; i < n; i++)
        items[i] = list[i].a;
    save_alarms(items, n);
}

static void log_alarm(const char *what, const struct Alarm *a)
{
    char msg[96];
    snprintf(msg, sizeof msg, "%s id=%d time=%02d:%02d:%02d", what, a->id, a->hour, a->minute, a->second);
    log_event("INFO", msg);
}

void alarm_init(void)
{
    struct Alarm items[MAX_ALARMS];
    int loaded = load_alarms(items, MAX_ALARMS);
    n = 0;
    next_id = 1;
    if (loaded < 0)
        return;
    for (int i = 0; i < loaded; i++)
    {
        list[n].a = items[i];
        list[n].due = items[i].enabled ? next_occurrence(items[i].hour, items[i].minute, items[i].second) : 0;
        if (items[i].id >= next_id)
            next_id = items[i].id + 1;
        n++;
    }
}

int alarm_count(void) { return n; }

int alarm_get(int i, struct Alarm *out)
{
    if (i < 0 || i >= n)
        return -1;
    *out = list[i].a;
    return 0;
}

int add_alarm(int h, int m, int s)
{
    if (h < 0 || h > 23 || m < 0 || m > 59 || s < 0 || s > 59)
        return -1;
    if (n >= MAX_ALARMS)
        return -1;
    list[n].a = (struct Alarm){next_id, h, m, s, 1};
    list[n].due = next_occurrence(h, m, s);
    log_alarm("ALARM_ADDED", &list[n].a);
    n++;
    persist();
    return next_id++;
}

int delete_alarm(int id)
{
    int k = find(id);
    if (k < 0)
        return -1;
    log_alarm("ALARM_DELETED", &list[k].a);
    for (int j = k; j < n - 1; j++)
        list[j] = list[j + 1];
    n--;
    persist();
    return 0;
}

int enable_alarm(int id)
{
    int k = find(id);
    if (k < 0)
        return -1;
    list[k].a.enabled = 1;
    list[k].due = next_occurrence(list[k].a.hour, list[k].a.minute, list[k].a.second);
    log_alarm("ALARM_ENABLED", &list[k].a);
    persist();
    return 0;
}

int disable_alarm(int id)
{
    int k = find(id);
    if (k < 0)
        return -1;
    list[k].a.enabled = 0;
    list[k].due = 0;
    log_alarm("ALARM_DISABLED", &list[k].a);
    persist();
    return 0;
}

time_t alarm_next_due(void)
{
    time_t best = 0;
    for (int i = 0; i < n; i++)
        if (list[i].a.enabled && list[i].due != 0 && (best == 0 || list[i].due < best))
            best = list[i].due;
    return best;
}

/* Called from the main loop (never from a handler) after SIGALRM. */
int alarm_process_due(char *msg, size_t size)
{
    time_t now = time(NULL);
    int fired = 0;
    size_t used = 0;
    if (size > 0)
        msg[0] = '\0';
    for (int i = 0; i < n; i++)
    {
        if (list[i].a.enabled && list[i].due != 0 && list[i].due <= now)
        {
            struct Alarm *a = &list[i].a;
            if (used < size)
            {
                int w = snprintf(msg + used, size - used, "%sALARM %02d:%02d:%02d",
                                 fired ? "; " : "", a->hour, a->minute, a->second);
                if (w > 0)
                    used += (size_t)w;
            }
            char line[96];
            snprintf(line, sizeof line, "ALARM_TRIGGERED id=%d time=%02d:%02d:%02d", a->id, a->hour, a->minute, a->second);
            log_event("WARNING", line);
            a->enabled = 0; /* one-shot: re-enable it to ring again */
            list[i].due = 0;
            fired++;
        }
    }
    if (fired > 0)
        persist();
    return fired;
}

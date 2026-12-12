#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "file_manager.h"
#include "logger.h"
#include "stopwatch.h"

#define ALARMS_FILE "data/alarms.dat"
#define BUDGET_CFG "data/budgets.cfg"
#define BUDGET_USAGE "data/budget_usage.txt"
#define NAME_LEN 24

/* ---------------- helpers ---------------- */

static void log_io_error(const char *what, const char *path)
{
    char msg[200];
    snprintf(msg, sizeof msg, "%s %s: %s", what, path, strerror(errno)); /* strerror before logging */
    log_event("ERROR", msg);
}

static int valid_name(const char *s)
{
    size_t len = strlen(s);
    if (len == 0 || len > NAME_LEN)
        return 0;
    for (size_t i = 0; i < len; i++)
        if (!isalnum((unsigned char)s[i]) && s[i] != '_')
            return 0;
    return 1;
}

static void today_string(char *buf, size_t n)
{
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    strftime(buf, n, "%Y-%m-%d", &t);
}

/* Write to path.tmp, flush, close, then rename over the real file:
   a crash can never leave a half-written data file. */
static FILE *tmp_open(const char *path, char *tmp, size_t n)
{
    snprintf(tmp, n, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f)
        log_io_error("cannot write", tmp);
    return f;
}

static int tmp_commit(FILE *f, const char *tmp, const char *path)
{
    int ok = (fflush(f) == 0);
    if (fclose(f) != 0)
        ok = 0;
    if (ok && rename(tmp, path) != 0)
        ok = 0;
    if (!ok)
    {
        log_io_error("save failed", path);
        remove(tmp);
        return -1;
    }
    return 0;
}

static void session_path(const char *name, char *buf, size_t n) { snprintf(buf, n, "data/sessions/%s.txt", name); }
static void csv_path(const char *name, char *buf, size_t n) { snprintf(buf, n, "data/%s_laps.csv", name); }

void file_manager_init(void)
{
    mkdir("data", 0755);
    mkdir("data/sessions", 0755);
    mkdir("logs", 0755);
}

/* ---------------- alarms ---------------- */

int save_alarms(const struct Alarm *items, int count)
{
    char tmp[64];
    FILE *f = tmp_open(ALARMS_FILE, tmp, sizeof tmp);
    if (!f)
        return -1;
    fprintf(f, "#IC103 v1\n");
    for (int i = 0; i < count; i++)
        fprintf(f, "%d,%02d,%02d,%02d,%d\n", items[i].id, items[i].hour, items[i].minute, items[i].second, items[i].enabled);
    return tmp_commit(f, tmp, ALARMS_FILE);
}

int load_alarms(struct Alarm *items, int capacity)
{
    FILE *f = fopen(ALARMS_FILE, "r");
    if (!f)
    {
        if (errno == ENOENT)
            return 0; /* first run: no alarms yet */
        log_io_error("cannot read", ALARMS_FILE);
        return -1;
    }
    char line[128];
    int count = 0, skipped = 0;
    while (fgets(line, sizeof line, f))
    {
        int id, h, m, s, en;
        char extra;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
            continue;
        int r = sscanf(line, "%d,%d,%d,%d,%d%c", &id, &h, &m, &s, &en, &extra);
        int ok = (r == 5) || (r == 6 && (extra == '\n' || extra == '\r'));
        if (ok && id > 0 && h >= 0 && h <= 23 && m >= 0 && m <= 59 && s >= 0 && s <= 59 && (en == 0 || en == 1) && count < capacity)
        {
            items[count].id = id;
            items[count].hour = h;
            items[count].minute = m;
            items[count].second = s;
            items[count].enabled = en;
            count++;
        }
        else
        {
            skipped++;
        }
    }
    fclose(f);
    if (skipped > 0)
    {
        char msg[96];
        snprintf(msg, sizeof msg, "alarms.dat: %d loaded, %d malformed lines skipped", count, skipped);
        log_event("WARNING", msg);
    }
    return count;
}

/* ---------------- budgets ---------------- */

int save_budget_config(const Budget *items, int count)
{
    char tmp[64];
    FILE *f = tmp_open(BUDGET_CFG, tmp, sizeof tmp);
    if (!f)
        return -1;
    fprintf(f, "#IC103 v1\n#activity,limit_min,warn_pct\n");
    for (int i = 0; i < count; i++)
        fprintf(f, "%s,%d,%d\n", items[i].name, items[i].limit_min, items[i].warn_pct);
    return tmp_commit(f, tmp, BUDGET_CFG);
}

int load_budget_config(Budget *items, int count)
{
    FILE *f = fopen(BUDGET_CFG, "r");
    if (!f)
    {
        if (errno == ENOENT)
        {
            log_event("INFO", "budgets.cfg missing: created with default limits");
            return save_budget_config(items, count);
        }
        log_io_error("cannot read", BUDGET_CFG);
        return -1;
    }
    char line[128];
    int skipped = 0;
    while (fgets(line, sizeof line, f))
    {
        char name[16];
        int limit, pct;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
            continue;
        int matched = 0;
        if (sscanf(line, "%15[^,],%d,%d", name, &limit, &pct) == 3 && limit > 0 && pct >= 1 && pct <= 100)
        {
            for (int i = 0; i < count; i++)
            {
                if (strcmp(items[i].name, name) == 0)
                {
                    items[i].limit_min = limit;
                    items[i].warn_pct = pct;
                    matched = 1;
                }
            }
        }
        if (!matched)
            skipped++;
    }
    fclose(f);
    if (skipped > 0)
        log_event("WARNING", "budgets.cfg: malformed lines skipped");
    return 0;
}

/* Append-only: every save adds one dated line per activity; loading takes the last one. */
int save_budget_usage(const Budget *items, int count)
{
    FILE *f = fopen(BUDGET_USAGE, "a");
    if (!f)
    {
        log_io_error("cannot append", BUDGET_USAGE);
        return -1;
    }
    char date[16];
    today_string(date, sizeof date);
    for (int i = 0; i < count; i++)
    {
        int limit = items[i].limit_min * 60;
        int over = items[i].used_sec > limit ? items[i].used_sec - limit : 0;
        fprintf(f, "%s,%s,%d,%d,%d,%d\n", date, items[i].name, items[i].used_sec,
                items[i].warned, items[i].exceeded, over);
    }
    int ok = (fflush(f) == 0);
    if (fclose(f) != 0)
        ok = 0;
    if (!ok)
    {
        log_io_error("save failed", BUDGET_USAGE);
        return -1;
    }
    return 0;
}

int load_budget_usage(Budget *items, int count)
{
    FILE *f = fopen(BUDGET_USAGE, "r");
    if (!f)
        return 0; /* no usage yet */
    char today[16], line[160];
    today_string(today, sizeof today);
    while (fgets(line, sizeof line, f))
    {
        char date[16], name[16];
        int used, warned, exceeded, over;
        if (sscanf(line, "%10[^,],%15[^,],%d,%d,%d,%d", date, name, &used, &warned, &exceeded, &over) != 6)
            continue;
        if (strcmp(date, today) != 0)
            continue;
        for (int i = 0; i < count; i++)
        {
            if (strcmp(items[i].name, name) == 0 && used >= 0)
            {
                items[i].used_sec = used;
                items[i].warned = warned != 0;
                items[i].exceeded = exceeded != 0;
            }
        }
    }
    fclose(f);
    return 0;
}

/* ---------------- sessions and CSV ---------------- */

int session_file_exists(const char *name)
{
    char p[128];
    if (!valid_name(name))
        return 0;
    session_path(name, p, sizeof p);
    return access(p, F_OK) == 0;
}

int csv_file_exists(const char *name)
{
    char p[128];
    if (!valid_name(name))
        return 0;
    csv_path(name, p, sizeof p);
    return access(p, F_OK) == 0;
}

int save_session(const char *name)
{
    char path[128], tmp[160];
    if (!valid_name(name))
        return -1;
    session_path(name, path, sizeof path);
    FILE *f = tmp_open(path, tmp, sizeof tmp);
    if (!f)
        return -1;
    fprintf(f, "#IC103 v1\nSESSION=%s\n", name);
    time_t started = stopwatch_started_wall();
    if (started != 0)
    {
        struct tm t;
        char ts[32];
        localtime_r(&started, &t);
        strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &t);
        fprintf(f, "STARTED=%s\n", ts);
    }
    fprintf(f, "TOTAL_MS=%ld\nLAPS=%d\n", (long)(sw_get_elapsed() * 1000.0 + 0.5), lap_count());
    for (int i = 0; i < lap_count(); i++)
    {
        lap_t l = lap_get(i);
        fprintf(f, "LAP,%d,%ld,%ld\n", l.no, l.split_ms, l.total_ms);
    }
    if (tmp_commit(f, tmp, path) != 0)
        return -1;
    char msg[96];
    snprintf(msg, sizeof msg, "SESSION_SAVED name=%s laps=%d", name, lap_count());
    log_event("INFO", msg);
    return 0;
}

int load_session(const char *name)
{
    char path[128];
    static lap_t buf[MAX_LAPS];
    if (!valid_name(name))
        return -1;
    session_path(name, path, sizeof path);
    FILE *f = fopen(path, "r");
    if (!f)
    {
        log_io_error("cannot read", path);
        return -1;
    }

    char line[160];
    if (!fgets(line, sizeof line, f) || strncmp(line, "#IC103 v1", 9) != 0)
    {
        fclose(f);
        log_event("ERROR", "session file has no valid header");
        return -1;
    }
    long total_ms = 0;
    int nlaps = 0, skipped = 0;
    while (fgets(line, sizeof line, f))
    {
        long a, b;
        int no;
        if (strncmp(line, "SESSION=", 8) == 0 || strncmp(line, "STARTED=", 8) == 0 || strncmp(line, "LAPS=", 5) == 0)
            continue;
        if (sscanf(line, "TOTAL_MS=%ld", &a) == 1)
        {
            total_ms = a;
            continue;
        }
        if (sscanf(line, "LAP,%d,%ld,%ld", &no, &a, &b) == 3 && nlaps < MAX_LAPS)
        {
            buf[nlaps].no = no;
            buf[nlaps].split_ms = a;
            buf[nlaps].total_ms = b;
            nlaps++;
            continue;
        }
        skipped++;
    }
    fclose(f);
    if (skipped > 0)
    {
        char msg[96];
        snprintf(msg, sizeof msg, "session %s: %d malformed lines skipped", name, skipped);
        log_event("WARNING", msg);
    }
    return stopwatch_restore(total_ms, buf, nlaps);
}

int export_laps_csv(const char *name)
{
    char path[128], tmp[160];
    if (!valid_name(name))
        return -1;
    csv_path(name, path, sizeof path);
    FILE *f = tmp_open(path, tmp, sizeof tmp);
    if (!f)
        return -1;
    fprintf(f, "lap_no,split_ms,total_ms,delta_ms,faster_slower\n");
    for (int i = 0; i < lap_count(); i++)
    {
        lap_t l = lap_get(i);
        if (i == 0)
        {
            fprintf(f, "%d,%ld,%ld,0,-\n", l.no, l.split_ms, l.total_ms);
        }
        else
        {
            long d = l.split_ms - lap_get(i - 1).split_ms;
            fprintf(f, "%d,%ld,%ld,%ld,%s\n", l.no, l.split_ms, l.total_ms, d, d < 0 ? "faster" : (d > 0 ? "slower" : "same"));
        }
    }
    if (tmp_commit(f, tmp, path) != 0)
        return -1;
    log_event("INFO", "CSV_EXPORTED");
    return 0;
}

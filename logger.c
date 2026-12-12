#include <stdio.h>
#include <time.h>
#include "logger.h"

void log_event(const char *level, const char *message)
{
    FILE *f = fopen("logs/system_activity.log", "a"); /* append: never truncates */
    if (!f)
        return;
    time_t now = time(NULL);
    struct tm tmv;
    char ts[32];
    localtime_r(&now, &tmv);
    strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tmv);
    fprintf(f, "[%s] [%s] %s\n", ts, level, message);
    fflush(f); /* survive a crash */
    fclose(f);
}

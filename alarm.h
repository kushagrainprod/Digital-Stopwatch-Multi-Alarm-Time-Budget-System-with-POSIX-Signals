#ifndef ALARM_H
#define ALARM_H
#include <time.h>

struct Alarm
{
    int id;
    int hour;
    int minute;
    int second;
    int enabled;
};

void alarm_init(void); /* load saved alarms */
int alarm_count(void);
int alarm_get(int index, struct Alarm *out);     /* 0 ok, -1 bad index */
int add_alarm(int hour, int minute, int second); /* new id, or -1 if invalid/full */
int delete_alarm(int id);                        /* 0 ok, -1 not found */
int enable_alarm(int id);
int disable_alarm(int id);
time_t alarm_next_due(void);                /* earliest enabled alarm, 0 if none */
int alarm_process_due(char *msg, size_t n); /* fires due alarms; returns how many */

#endif

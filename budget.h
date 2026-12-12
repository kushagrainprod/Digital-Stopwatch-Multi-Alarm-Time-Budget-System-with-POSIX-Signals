#ifndef BUDGET_H
#define BUDGET_H
#include <stddef.h>
#include <time.h>

typedef struct
{
    char name[16]; /* "Coding", "Studying", "Exercise" */
    int limit_min;
    int warn_pct;
    int used_sec;
    int warned;
    int exceeded;
} Budget;

void budget_init(void); /* defaults, config and today's usage */
int budget_count(void);
int budget_get(int index, Budget *out); /* 0 ok, -1 bad index */
int budget_start(const char *activity); /* 0 ok, -1 unknown */
void budget_pause(void);
void budget_stop(void);
const char *budget_active(void); /* name, or NULL if none */
int budget_is_running(void);
time_t budget_next_due(void);          /* next threshold of the running budget, 0 if none */
int budget_check(char *msg, size_t n); /* records new warnings/exceeded; returns how many */

#endif

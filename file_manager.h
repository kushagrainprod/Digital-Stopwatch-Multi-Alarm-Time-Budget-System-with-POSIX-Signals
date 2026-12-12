#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H
#include "alarm.h"
#include "budget.h"

void file_manager_init(void); /* creates data/, data/sessions/, logs/ */

int save_alarms(const struct Alarm *items, int count);
int load_alarms(struct Alarm *items, int capacity); /* count loaded, -1 on error */

int save_budget_config(const Budget *items, int count);
int load_budget_config(Budget *items, int count); /* creates defaults if missing */
int save_budget_usage(const Budget *items, int count);
int load_budget_usage(Budget *items, int count); /* today's usage only */

/* "name": 1-24 chars, letters/digits/underscore (the UI validates, we check again) */
int save_session(const char *name); /* 0 ok, -1 error */
int load_session(const char *name);
int export_laps_csv(const char *name);
int session_file_exists(const char *name); /* 1 yes, 0 no */
int csv_file_exists(const char *name);

#endif

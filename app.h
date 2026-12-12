#ifndef APP_H
#define APP_H

/* Called once per UI refresh (about every 50 ms) from ui_run(): handles the
   SIGALRM flag (alarms and budget thresholds), shows alerts, re-arms the timer. */
void app_poll_events(void);

/* Called from main() after ui_run() returns: save everything and stop timers. */
void app_shutdown(void);

#endif

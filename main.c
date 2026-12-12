#include "alarm.h"
#include "app.h"
#include "budget.h"
#include "file_manager.h"
#include "logger.h"
#include "signals.h"
#include "ui.h"

int main(void)
{
    file_manager_init(); /* data/, data/sessions/, logs/ */
    setup_signals();     /* handlers, blocked signals, shared timer support */
    alarm_init();        /* load saved alarms */
    budget_init();       /* limits and today's usage */
    log_event("INFO", "PROGRAM_START");

    ui_run(); /* returns on quit, Ctrl+C or SIGTERM */

    app_shutdown(); /* save everything */
    return 0;
}

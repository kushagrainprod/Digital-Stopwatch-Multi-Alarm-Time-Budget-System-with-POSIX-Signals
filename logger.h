#ifndef LOGGER_H
#define LOGGER_H

/* level: "INFO", "WARNING" or "ERROR". Never call from a signal handler. */
void log_event(const char *level, const char *message);

#endif

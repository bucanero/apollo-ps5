#ifndef PS5_H
#define PS5_H

#include <stdbool.h>

// Logs to the kernel log (klog), and to the log file when it's enabled
void apollo_log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

// Opens the kernel log, and sends stdout and stderr there
void init_klog(void);

// Log file: a new one on each start, the last one is kept as apollo.old.log.
// It also gets stdout and stderr (SDL and Mesa messages). Returns its path, or NULL
const char* start_log_file(void);
void stop_log_file(void);

// What was logged before main(), when the system libraries are loaded
const char* get_boot_log(void);

// Save data mounting: not available yet on PS5, these always fail
int createSave(const char *volumePath, const char *volumeKeyPath, int blocks);
int mountSave(const char *volumePath, const char *volumeKeyPath, const char *mountPath);
int umountSave(const char *mountPath, int handle, bool ignoreErrors);

#endif

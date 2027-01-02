/*
	Apollo PS5: platform layer

	The app runs inside its sandbox, with no extra privileges. Everything that
	needs them (save mounting, the system registry) is stubbed here and fails.
*/

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <dbglogger.h>

#include "saves.h"
#include "common.h"
#include "ps5.h"


#define LOG_FILE		"apollo.log"
#define LOG_FILE_OLD	"apollo.old.log"

static int klog_fd = -1;
static char log_path[256];

void init_klog(void)
{
	klog_fd = open("/dev/console", O_WRONLY);

	if (klog_fd < 0)
		return;

	dup2(klog_fd, STDOUT_FILENO);
	dup2(klog_fd, STDERR_FILENO);
}

// Uses the folder only if its parent is there, and a file can be written
static int open_log_file(const char* parent, const char* folder)
{
	char old_path[256];

	if (dir_exists(parent) != SUCCESS || mkdirs(folder) != SUCCESS)
		return -1;

	// keep the log of the last run: it can be the one with the crash
	snprintf(log_path, sizeof(log_path), "%s" LOG_FILE, folder);
	snprintf(old_path, sizeof(old_path), "%s" LOG_FILE_OLD, folder);
	rename(log_path, old_path);

	return open(log_path, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0666);
}

const char* start_log_file(void)
{
	// The first two can be read with the app closed, but the sandbox may hide
	// them. /download0 always works, and is only mounted while the app runs
	const char* folders[][2] = {
		{ "/data",		"/data/apollo-ps5/" },
		{ "/mnt/usb0",	"/mnt/usb0/apollo-ps5/" },
		{ "/mnt/usb1",	"/mnt/usb1/apollo-ps5/" },
		{ "/download0",	APOLLO_PATH },
	};
	int fd = -1;

	if (log_path[0])
		return log_path;

	for (size_t i = 0; fd < 0 && i < sizeof(folders) / sizeof(folders[0]); i++)
		fd = open_log_file(folders[i][0], folders[i][1]);

	if (fd < 0)
	{
		log_path[0] = 0;
		apollo_log("[ERROR] Can't create a log file");
		return NULL;
	}

	// every line is written at once, so nothing is lost in a crash
	setvbuf(stdout, NULL, _IOLBF, 0);
	dup2(fd, STDOUT_FILENO);
	dup2(fd, STDERR_FILENO);
	close(fd);

	dbglogger_init_mode(FILE_LOGGER, log_path, 0);
	apollo_log("Log file: %s", log_path);
	dbglogger_printf("%s", get_boot_log());

	return log_path;
}

void stop_log_file(void)
{
	if (!log_path[0])
		return;

	dbglogger_stop();
	log_path[0] = 0;

	int fd = (klog_fd < 0) ? open("/dev/null", O_WRONLY) : klog_fd;

	if (fd < 0)
		return;

	fflush(stdout);
	dup2(fd, STDOUT_FILENO);
	dup2(fd, STDERR_FILENO);
	if (fd != klog_fd)
		close(fd);
}

void apollo_log(const char* fmt, ...)
{
	char buf[1024], line[1040];
	va_list args;

	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);

	if (klog_fd >= 0)
	{
		snprintf(line, sizeof(line), "[APOLLO] %s\n", buf);
		write(klog_fd, line, strlen(line));
	}

	dbglogger_log("%s", buf);
}

/* Save data */

int createSave(const char *volumePath, const char *volumeKeyPath, int blocks)
{
	return -1;
}

int mountSave(const char *volumePath, const char *volumeKeyPath, const char *mountPath)
{
	return -1;
}

int umountSave(const char *mountPath, int handle, bool ignoreErrors)
{
	return -1;
}

int get_max_pfskey_ver(void)
{
	return 0;
}

const char* get_fw_by_pfskey_ver(int key_ver)
{
	const char* fw[] = {"???", "Any", "4.50+", "4.70+", "5.00+", "5.50+", "6.00+", "6.50+", "7.00+", "7.50+", "8.00+"};
	if (key_ver < 0 || key_ver > 10) key_ver = 0;

	return fw[key_ver];
}

/* System registry: the PS4 keys are not verified on PS5, so it's never read or written */

int regMgr_GetAccountId(int userNumber, uint64_t* psnAccountId)
{
	*psnAccountId = 0;
	return -1;
}

int regMgr_SetAccountId(int userNumber, uint64_t* psnAccountId)
{
	return -1;
}

int regMgr_GetUserName(int userNumber, char* outString)
{
	outString[0] = 0;
	return -1;
}

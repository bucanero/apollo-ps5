/*
	Apollo PS5: system libraries loaded at startup

	The startup code of the SDK loads the libraries before main(), and the app
	exits if one fails, without saying which. These wrappers (ld --wrap) log each
	library, and make the keyboards optional: if the kernel refuses to load them
	by their path (0x80020063, SDK version), the system's loader is tried too.
*/

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>

#include "util.h"
#include "ps5.h"

typedef struct {
	const char* file;
	uint32_t id;			// for sceSysmoduleLoadModule
	uint32_t internal_id;	// for sceSysmoduleLoadModuleInternal
	bool loaded;
} optional_module_t;

enum { MODULE_IME_DIALOG, MODULE_KEYBOARD };

static optional_module_t optional[] = {
	[MODULE_IME_DIALOG] = { "libSceImeDialog.sprx", 0x0096, 0 },
	[MODULE_KEYBOARD]   = { "libSceKeyboard.sprx", 0x0106, 0x80000008 },
};

static char boot_log[4096];

int sceSysmoduleLoadModule(uint16_t id);
int sceSysmoduleLoadModuleInternal(uint32_t id);
int __real_sceKernelLoadStartModule(const char* path, size_t argc, const void* argv, uint32_t flags, void* opt, int* res);

const char* get_boot_log(void)
{
	return boot_log;
}

// Before main(): the kernel log, and kept for the log file
static void modules_log(const char* fmt, ...)
{
	char buf[512], line[540];
	size_t len = strlen(boot_log);
	va_list args;

	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);

	snprintf(boot_log + len, sizeof(boot_log) - len, "%s\n", buf);

	snprintf(line, sizeof(line), "[APOLLO] %s\n", buf);
	sceKernelDebugOutText(0, line);
}

static bool load_optional_module(optional_module_t* module)
{
	int ret = sceSysmoduleLoadModule(module->id);

	modules_log("  sceSysmoduleLoadModule(0x%04X): 0x%08X", module->id, ret);
	if (ret >= 0)
		return true;

	if (!module->internal_id)
		return false;

	ret = sceSysmoduleLoadModuleInternal(module->internal_id);
	modules_log("  sceSysmoduleLoadModuleInternal(0x%08X): 0x%08X", module->internal_id, ret);
	return (ret >= 0);
}

// Loads empty libraries with different parameters and signatures (see tools/sign.py), to
// know which ones the PS5 accepts. Lists the numbers of those
static void probe_modules(char* accepted, size_t size)
{
	char path[64];
	uint32_t sdk = 0;
	int ret;

	accepted[0] = 0;

	for (int i = 0; i < 6; i++)
	{
		snprintf(path, sizeof(path), "/app0/sce_module/probe_%d.so", i);
		ret = __real_sceKernelLoadStartModule(path, 0, NULL, 0, NULL, NULL);
		modules_log("  Probe %d: 0x%08X", i, ret);

		if (ret >= 0)
			snprintf(accepted + strlen(accepted), size - strlen(accepted), " %d", i);
	}

	ret = sceKernelGetCompiledSdkVersion(&sdk);
	modules_log("  SDK version of the app: 0x%08X (0x%08X)", sdk, ret);
}

int __wrap_sceKernelLoadStartModule(const char* path, size_t argc, const void* argv, uint32_t flags, void* opt, int* res)
{
	const char* name = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	optional_module_t* module = NULL;
	char accepted[32];
	int ret;

	for (size_t i = 0; i < sizeof(optional) / sizeof(optional[0]); i++)
		if (strcmp(name, optional[i].file) == 0)
			module = &optional[i];

	ret = __real_sceKernelLoadStartModule(path, argc, argv, flags, opt, res);
	modules_log("Module %s: 0x%08X", path, ret);

	if (module)
	{
		module->loaded = (ret >= 0) || load_optional_module(module);
		if (!module->loaded)
			modules_log("  %s is not available, going on without it", name);

		return (ret < 0) ? 0 : ret;
	}

	// The startup code loads these with sceSysmoduleLoadModuleInternal first
	if (ret < 0 && strncmp(path, "/app0/", 6) != 0)
	{
		modules_log("  Refused by its path, going on: the system has loaded it");
		return 0;
	}

	if (ret < 0)
	{
		modules_log("  [ERROR] The app can't start without %s", name);
		probe_modules(accepted, sizeof(accepted));
		notify_popup(NULL, "Apollo: can't load %s\n0x%08X, probes:%s", name, ret, accepted[0] ? accepted : " none");
	}

	return ret;
}

/* Without its library, calling a function would crash: these return an error instead */

#define OPTIONAL_FUNC(module, error, name, params, args) \
	int __real_##name params; \
	int __wrap_##name params { return optional[module].loaded ? __real_##name args : (error); }

OPTIONAL_FUNC(MODULE_IME_DIALOG, -1, sceImeDialogInit, (const void* param, const void* ext), (param, ext))
OPTIONAL_FUNC(MODULE_IME_DIALOG,  0, sceImeDialogGetStatus, (void), ())
OPTIONAL_FUNC(MODULE_IME_DIALOG, -1, sceImeDialogGetResult, (void* result), (result))
OPTIONAL_FUNC(MODULE_IME_DIALOG, -1, sceImeDialogTerm, (void), ())
OPTIONAL_FUNC(MODULE_KEYBOARD, -1, sceKeyboardInit, (void), ())
OPTIONAL_FUNC(MODULE_KEYBOARD, -1, sceKeyboardOpen, (int user, int type, int index, const void* param), (user, type, index, param))
OPTIONAL_FUNC(MODULE_KEYBOARD, -1, sceKeyboardClose, (int handle), (handle))
OPTIONAL_FUNC(MODULE_KEYBOARD, -1, sceKeyboardReadState, (int handle, void* data), (handle, data))

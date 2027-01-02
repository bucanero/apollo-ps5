#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include <orbis/libkernel.h>
#include <orbis/UserService.h>
#include <mini18n.h>

#include "types.h"
#include "menu.h"
#include "saves.h"
#include "common.h"

#define _i18n(str) (str)
#define ORBIS_USER_SERVICE_USER_ID_INVALID	-1

static const char * db_opt[] = {_i18n("Online DB"), _i18n("FTP Server"), NULL};
static const char * sort_opt[] = {_i18n("Disabled"), _i18n("by Name"), _i18n("by Title ID"), _i18n("by Type"), NULL};
static const char * usb_src[] = {"USB 0", "USB 1", "USB 2", "USB 3", "USB 4", "USB 5", "USB 6", "USB 7", _i18n("Fake USB"), _i18n("Auto-detect"), NULL};

static void usb_callback(int sel);
static void log_callback(int sel);
static void sort_callback(int sel);
static void ani_callback(int sel);
static void db_url_callback(int sel);
static void clearcache_callback(int sel);
static void upd_appdata_callback(int sel);
static void server_callback(int sel);
static void ftp_url_callback(int sel);

menu_option_t menu_options[] = {
	{ .name = _i18n("Background Music"), 
		.options = NULL, 
		.type = APP_OPTION_BOOL, 
		.value = &apollo_config.music, 
		.callback = music_callback 
	},
	{ .name = _i18n("Menu Animations"),
		.options = NULL, 
		.type = APP_OPTION_BOOL, 
		.value = &apollo_config.doAni, 
		.callback = ani_callback 
	},
	{ .name = _i18n("Sort Saves"),
		.options = sort_opt,
		.type = APP_OPTION_LIST,
		.value = &apollo_config.doSort,
		.callback = sort_callback
	},
	{ .name = _i18n("USB Saves Source"),
		.options = usb_src,
		.type = APP_OPTION_LIST,
		.value = &apollo_config.usb_dev,
		.callback = usb_callback
	},
	{ .name = _i18n("Version Update Check"),
		.options = NULL, 
		.type = APP_OPTION_BOOL, 
		.value = &apollo_config.update, 
		.callback = update_callback 
	},
	{ .name = _i18n("Set User FTP Server URL"),
		.options = NULL,
		.type = APP_OPTION_CALL,
		.spacer = 1,
		.value = NULL,
		.callback = ftp_url_callback
	},
	{ .name = _i18n("Online Saves Server"),
		.options = db_opt,
		.type = APP_OPTION_LIST,
		.value = &apollo_config.online_opt,
		.callback = server_callback
	},
	{ .name = _i18n("Update Application Data"),
		.options = NULL, 
		.type = APP_OPTION_CALL, 
		.value = NULL, 
		.callback = upd_appdata_callback 
	},
	{ .name = _i18n("Change Online Database URL"),
		.options = NULL,
		.type = APP_OPTION_CALL,
		.value = NULL,
		.callback = db_url_callback 
	},
	{ .name = _i18n("Clear Local Cache"),
		.options = NULL, 
		.type = APP_OPTION_CALL,
		.spacer = 1,
		.value = NULL, 
		.callback = clearcache_callback 
	},
	{ .name = _i18n("Enable Debug Log"),
		.options = NULL,
		.type = APP_OPTION_BOOL,
		.value = &apollo_config.dbglog,
		.callback = log_callback 
	},
	{ .name = NULL }
};


void music_callback(int sel)
{
	apollo_config.music = !sel;
}

static void sort_callback(int sel)
{
	apollo_config.doSort = sel;
}

static void ani_callback(int sel)
{
	apollo_config.doAni = !sel;
}

static void usb_callback(int sel)
{
	extern save_list_t usb_saves;

	apollo_config.usb_dev = sel;
	reset_usb_source();

	// USB Saves keeps its list: drop it, so the new source is read next time
	if (usb_saves.list)
	{
		UnloadGameList(usb_saves.list);
		usb_saves.list = NULL;
	}
}

static void server_callback(int sel)
{
	apollo_config.online_opt = sel;
	clean_directory(APOLLO_LOCAL_CACHE, ".txt");
}

static void db_url_callback(int sel)
{
	if (!osk_dialog_get_text(_("Enter the Online Database URL"), apollo_config.save_db, sizeof(apollo_config.save_db)))
		return;

	if (apollo_config.save_db[strlen(apollo_config.save_db)-1] != '/')
		strcat(apollo_config.save_db, "/");

	show_message("%s\n%s", _("Online database URL changed to:"), apollo_config.save_db);
}

static void ftp_url_callback(int sel)
{
	int ret;
	char *data;
	char tmp[512];

	strncpy(tmp, apollo_config.ftp_url[0] ? apollo_config.ftp_url : "ftp://user:pass@192.168.0.10:21/folder/", sizeof(tmp));
	if (!osk_dialog_get_text(_("Enter the FTP server URL"), tmp, sizeof(tmp)))
		return;

	strncpy(apollo_config.ftp_url, tmp, sizeof(apollo_config.ftp_url));

	if (apollo_config.ftp_url[strlen(apollo_config.ftp_url)-1] != '/')
		strcat(apollo_config.ftp_url, "/");

	// test the connection
	ftp_init();
	init_loading_screen(_("Testing connection..."));
	ret = ftp_download(apollo_config.ftp_url, "apollo.txt", APOLLO_LOCAL_CACHE "users.ftp", 0);
	data = ret ? readTextFile(APOLLO_LOCAL_CACHE "users.ftp") : strdup("");

	snprintf(tmp, sizeof(tmp), "%016lX", apollo_config.account_id);
	if (strstr(data, tmp) == NULL)
	{
		LOG("Updating users index...");
		FILE* fp = fopen(APOLLO_LOCAL_CACHE "users.ftp", "w");
		if (fp)
		{
			fprintf(fp, "; Apollo Save Tool (" APOLLO_PLATFORM ") v" APOLLO_VERSION "\r\n%s\r\n", tmp);
			fclose(fp);
		}

		ret = ftp_upload(APOLLO_LOCAL_CACHE "users.ftp", apollo_config.ftp_url, "apollo.txt", 0);
	}
	free(data);
	stop_loading_screen();
	ftp_end();

	if (ret)
	{
		server_callback(1);
		show_message("%s\n%s", _("FTP server URL changed to:"), apollo_config.ftp_url);
	}
	else
		show_message("%s\n%s\n\n%s", _("Error! Couldn't connect to FTP server"), apollo_config.ftp_url, _("Check debug logs for more information"));
}

static void clearcache_callback(int sel)
{
	LOG("Cleaning folder '%s'...", APOLLO_LOCAL_CACHE);
	clean_directory(APOLLO_LOCAL_CACHE, "");

	show_message("%s\n%s", _("Local cache folder cleaned:"), APOLLO_LOCAL_CACHE);
}

static void upd_appdata_callback(int sel)
{
	int i;

	if (!http_download(ONLINE_PATCH_URL, "apollo-ps4-update.zip", APOLLO_LOCAL_CACHE "appdata.zip", 1))
		show_message(_("Error! Can't download data update file!"));

	if ((i = extract_zip(APOLLO_LOCAL_CACHE "appdata.zip", APOLLO_DATA_PATH)) > 0)
		show_message(_("Successfully updated %d save patch files!"), i);
	else
		show_message(_("Error! Can't extract data update file!"));

	unlink_secure(APOLLO_LOCAL_CACHE "appdata.zip");
}

void update_callback(int sel)
{
    apollo_config.update = !sel;

    if (!apollo_config.update)
        return;

	LOG("checking latest Apollo version at %s", APOLLO_UPDATE_URL);

	if (!http_download(APOLLO_UPDATE_URL, NULL, APOLLO_LOCAL_CACHE "ver.check", 0))
	{
		LOG("http request to %s failed", APOLLO_UPDATE_URL);
		return;
	}

	char *buffer = readTextFile(APOLLO_LOCAL_CACHE "ver.check");
	if (!buffer)
		return;

	LOG("received %ld bytes", strlen(buffer));

	static const char find[] = "\"name\":\"Apollo Save Tool v";
	const char* start = strstr(buffer, find);
	if (!start)
	{
		LOG("no name found");
		goto end_update;
	}

	LOG("found name");
	start += sizeof(find) - 1;

	char* end = strchr(start, '"');
	if (!end)
	{
		LOG("no end of name found");
		goto end_update;
	}
	*end = 0;
	LOG("latest version is %s", start);

	if (strcasecmp(APOLLO_VERSION, start) == 0)
	{
		LOG("no need to update");
		goto end_update;
	}

	start = strstr(end+1, "\"browser_download_url\":\"");
	if (!start)
		goto end_update;

	start += 24;
	end = strchr(start, '"');
	if (!end)
	{
		LOG("no download URL found");
		goto end_update;
	}

	*end = 0;
	LOG("download URL is %s", start);

	if (show_dialog(DIALOG_TYPE_YESNO, _("New version available! Download update?")))
	{
		char* pkg_path = (dir_exists("/data/pkg") == SUCCESS) ? "/data/pkg/apollo-ps4.pkg" : "/data/apollo-ps4.pkg";
		if (http_download(start, NULL, pkg_path, 1))
			show_message(_("Update downloaded to %s"), pkg_path);
		else
			show_message(_("Download error!"));
	}

end_update:
	free(buffer);
	return;
}

static void log_callback(int sel)
{
	apollo_config.dbglog = !sel;

	if (!apollo_config.dbglog)
	{
		stop_log_file();
		show_message(_("Debug Logging Disabled"));
		return;
	}

	const char* log_file = start_log_file();

	if (!log_file)
	{
		apollo_config.dbglog = 0;
		show_message("[ERROR] Can't create a log file");
		return;
	}

	show_message("%s\n\n%s", _("Debug Logging Enabled!"), log_file);
}

int save_app_settings(app_config_t* config)
{
	LOG("Apollo Save Tool %s v%s - Patch Engine v%s", APOLLO_PLATFORM, APOLLO_VERSION, APOLLO_LIB_VERSION);
	LOG("Saving Settings...");

	if (write_buffer(APOLLO_SETTINGS_FILE, (uint8_t*) config, sizeof(app_config_t)) != SUCCESS)
	{
		LOG("Can't write '%s'", APOLLO_SETTINGS_FILE);
		return 0;
	}

	return 1;
}

int load_app_settings(app_config_t* config)
{
	app_config_t* file_data = NULL;
	size_t file_size = 0;

	sceUserServiceGetNpAccountId(config->user_id, &config->account_id);
	sceKernelGetOpenPsIdForSystem(config->psid);

	LOG("Loading Settings...");
	if (read_buffer(APOLLO_SETTINGS_FILE, (uint8_t**) &file_data, &file_size) != SUCCESS)
	{
		LOG("No settings file, using defaults");
		return 0;
	}

	if (file_size == sizeof(app_config_t))
	{
		file_data->user_id = config->user_id;
		file_data->account_id = config->account_id;
		file_data->psid[0] = config->psid[0];
		file_data->psid[1] = config->psid[1];
		memcpy(config, file_data, file_size);
		LOG("Settings loaded");
	}
	free(file_data);

	return 1;
}

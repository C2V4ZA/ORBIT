#ifndef ORBIT_GOLDHEN_PLUGINS_H
#define ORBIT_GOLDHEN_PLUGINS_H
/* ORBIT 1.3 (PS4): installs / removes the background-notification plugin for GoldHEN.
 *
 * GoldHEN 2.3+ loads the .prx files listed in /data/GoldHEN/plugins.ini into games:
 *   [default]                  <- loaded into every game
 *   /data/GoldHEN/plugins/x.prx
 *   [CUSA12345]                <- only into that game
 * We add exactly one line (our absolute path) directly under [default] (the section is created at
 * the end when there is none) and on removal delete exactly that line; every other line, section
 * and plugin stays as it was. Before the first change a copy plugins.ini.orbit-backup is kept.
 *
 * root is prepended to every path: "" on the PS4, a temporary folder in the PC tests. */
#include <stddef.h>

#define GOLDHEN_DIR "/data/GoldHEN"
#define GOLDHEN_INI GOLDHEN_DIR "/plugins.ini"
#define GOLDHEN_PLUGIN GOLDHEN_DIR "/plugins/orbit_notify.prx" /* also the line in plugins.ini */

/* text level (no files): out gets the new plugins.ini; returns its length, -1 if cap is too small.
 * Adding a line that is already listed under [default] returns the text unchanged. */
int goldhen_ini_add(const char *in, size_t n, const char *line, char *out, size_t cap);
int goldhen_ini_remove(const char *in, size_t n, const char *line, char *out, size_t cap);
/* 1 when line is listed in the [default] section */
int goldhen_ini_listed(const char *in, size_t n, const char *line);

/* 1.5.1: the same for any section and with "key = value" lines: a line counts as ours when it
 * starts with key followed by the end, a blank or '='. section is e.g. "[default]" (case ignored). */
int goldhen_ini_listed_in(const char *in, size_t n, const char *section, const char *key);
int goldhen_ini_add_in(const char *in, size_t n, const char *section, const char *key, const char *line,
                       char *out, size_t cap);
int goldhen_ini_remove_key(const char *in, size_t n, const char *key, char *out, size_t cap);

/* 1.5.1: background notifications while ORBIT is closed: a GoldHEN payload (its own process).
 * The ELF goes to /data/payloads/ and one line into the [AutoRun] section of
 * /data/GoldHEN/payloads.ini (GoldHEN 2.4b18.10+, Settings > PayLoader > Enable AutoRun), so
 * GoldHEN starts it at every boot. Backup payloads.ini.orbit-backup before the first change. */
#define GOLDHEN_PAYLOADS_INI GOLDHEN_DIR "/payloads.ini"
#define GOLDHEN_PAYLOAD_DIR "/data/payloads"
#define GOLDHEN_PAYLOAD GOLDHEN_PAYLOAD_DIR "/orbit_notify.bin"
#define GOLDHEN_AUTORUN_LINE GOLDHEN_PAYLOAD " = 1"
/* the running payload renews PAYLOAD_ACTIVE (unix time) every few seconds - the in-game plugin
 * stays quiet then, so nothing is shown twice - and ends itself when PAYLOAD_STOP appears */
#define PAYLOAD_ACTIVE "/data/orbit/payload-active"
#define PAYLOAD_STOP "/data/orbit/payload-stop"
#define GOLDHEN_PAYLOADER_PORT 9090 /* GoldHEN's PayLoader (formerly BinLoader): starts it right away */
int goldhen_payload_install(const char *root, const char *elf_source);
int goldhen_payload_remove(const char *root);
int goldhen_payload_installed(const char *root);
/* 1 when PAYLOAD_ACTIVE was renewed in the last 30 s (the payload runs right now) */
int notify_payload_running(void);

/* files: 0 = done, 1 = nothing to do (remove only), -1 = failed (no GoldHEN folder, not writable) */
int goldhen_plugin_install(const char *root, const char *prx_source);
int goldhen_plugin_remove(const char *root);
int goldhen_plugin_installed(const char *root);
#endif

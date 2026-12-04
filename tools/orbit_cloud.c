/* orbit-cloud: an always-on ORBIT meeting point for a Linux server (VPS).
 *
 * It is the normal ORBIT app core (src/app.c) running headless: it hosts servers exactly like a
 * PS3 does, but never goes offline. Privacy Shield stays on, so the host accepts connections only
 * through the ORBIT relay (normally the relay running on the same machine); its invitation codes
 * are relay codes, which every console accepts with the shield on.
 *
 *   orbit-cloud DATADIR RELAY_HOST:PORT [NAME [PORT [PICTURE_KB]]]
 *
 * Control: drop a file DATADIR/cmd/<anything>.cmd with one command line; the answer appears as
 * DATADIR/cmd/<anything>.out (tools/orbit-cloud-ctl does this). Commands:
 *   status                           identity, relay state, servers (id, members, name)
 *   create NAME / create-full NAME   new server (2 channels / community template)
 *   create-for LANG full|simple NAME a player's 24/7 server: channel names in LANG; the first
 *                                    person who joins becomes its Admin (orbit_cloud_manager.py)
 *   invite GID                       20-character invitation code for that server
 *   members GID                      members with user number and roles
 *   roles GID                        role numbers and names of that server
 *   give-role GID USER ROLE          add role number ROLE to member USER
 *   take-role GID USER ROLE          remove it
 *   describe GID TEXT                set the server description
 *   welcome GID TEXT                 set the welcome text
 *   public GID on|off                open server: listed in Discover, joinable from there
 *   read GID                         last messages of the first text channel (with ids)
 *   delete GID MSGID                 delete a message of the first text channel
 *   kick GID USER                    remove a member (may join again with the code)
 *   orbit-cloud --probe DIR CODE TEXT [PICTURE]  test client: join with CODE (shield on), post TEXT
 *                                     (or PICTURE with TEXT as caption, fetched back and deleted)
 * Nothing here touches the internet except the configured relay. */
#include "ui.h"
#include "cJSON.h"
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static volatile sig_atomic_t stopped;
static void on_signal(int n) {
    (void)n;
    stopped = 1;
}
static OrbitApp app;
static UiState view;
static void snap(void) {
    view.revision = 0;
    app_snapshot(&app, &view);
}
static const UiGroup *own_group(int gid) {
    for (int i = 0; i < view.group_count; i++)
        if (view.groups[i].own && view.groups[i].id == gid && view.groups[i].kind == GK_SERVER)
            return &view.groups[i];
    return NULL;
}
static int wait_ms(int ms, int (*done)(void *), void *arg) {
    for (int t = 0; t < ms && !stopped; t += 100) {
        snap();
        if (done(arg))
            return 1;
        usleep(100000);
    }
    return 0;
}
static int invite_ready(void *arg) {
    (void)arg;
    return view.invite_state >= 2 && view.invite_code[0];
}
static int members_ready(void *arg) {
    return view.members_group == *(int *)arg && view.members_link == 0 && view.member_count > 0;
}
static char wanted_name[80];
static int server_named(void *arg) {
    (void)arg;
    for (int i = 0; i < view.group_count; i++)
        if (view.groups[i].own && view.groups[i].kind == GK_SERVER && !strcmp(view.groups[i].name, wanted_name))
            return 1;
    return 0;
}
static int member_roles(int gid, int user) {
    for (int i = 0; i < view.member_count; i++)
        if (view.members[i].user == user)
            return view.members[i].roles;
    (void)gid;
    return -1;
}

/* 1.5 claim: the first person who joins a server made with create-for becomes its Admin (the
 * invitation code went only to the console that asked for the server). Kept in DATADIR/claim. */
static int claim_gid = -1, claim_ticks;
static char claim_path[600];
static void save_claim(void) {
    if (claim_gid < 0) {
        unlink(claim_path);
        return;
    }
    FILE *f = fopen(claim_path, "w");
    if (f) {
        fprintf(f, "%d\n", claim_gid);
        fclose(f);
    }
}
static void claim_tick(void) {
    if (claim_gid < 0 || !own_group(claim_gid))
        return;
    app_want_members(&app, 0, claim_gid);
    int gid = claim_gid;
    if (!wait_ms(4000, members_ready, &gid))
        return;
    for (int i = 0; i < view.member_count; i++) {
        if (view.members[i].user <= 0 || view.members[i].owner)
            continue;
        int now = view.members[i].roles;
        cJSON *q = cJSON_CreateObject();
        cJSON_AddStringToObject(q, "op", "member_roles");
        cJSON_AddNumberToObject(q, "group", gid);
        cJSON_AddNumberToObject(q, "user", view.members[i].user);
        cJSON_AddNumberToObject(q, "roles", now | 1 << 1); /* role 1 = Admin */
        app_job(&app, 0, q);
        printf("claimed server %d by user %d\n", gid, view.members[i].user);
        fflush(stdout);
        claim_gid = -1;
        save_claim();
        return;
    }
}
static void run(const char *line, FILE *out) {
    char cmd[32] = "", rest[400] = "";
    if (sscanf(line, "%31s %399[^\n]", cmd, rest) < 1)
        return;
    snap();
    if (!strcmp(cmd, "status")) {
        fprintf(out, "name %s\norbit_id %s\nserver_id %s\nrelay %s (%s)\nstatus %s\n", view.username, view.oid,
                view.server_id, view.relay, view.relay_online ? "online" : "offline", view.status);
        for (int i = 0; i < view.group_count; i++) {
            const UiGroup *g = &view.groups[i];
            if (g->own && g->kind == GK_SERVER)
                fprintf(out, "server %d\tmembers %d\tonline %d\t%s\n", g->id, g->members, g->online, g->name);
        }
        return;
    }
    if (!strcmp(cmd, "create-for")) { /* 1.5: a player's 24/7 server (orbit_cloud_manager.py) */
        char lang[16] = "", kind[16] = "", name[200] = "";
        if (sscanf(rest, "%15s %15s %199[^\n]", lang, kind, name) != 3 || !name[0]) {
            fputs("ERROR usage: create-for LANG full|simple NAME\n", out);
            return;
        }
        int l = i18n_find_locale(lang);
        i18n_set(l >= 0 ? l : LANG_EN); /* channel names in the creator's language */
        snprintf(wanted_name, sizeof(wanted_name), "%s", name);
        int rc = app_create_server(&app, name, !strcmp(kind, "full"));
        int ok = !rc && wait_ms(10000, server_named, NULL);
        i18n_set(LANG_EN);
        if (!ok) {
            fprintf(out, "ERROR not created: %s\n", view.status);
            return;
        }
        for (int i = 0; i < view.group_count; i++)
            if (view.groups[i].own && view.groups[i].kind == GK_SERVER && !strcmp(view.groups[i].name, name)) {
                claim_gid = view.groups[i].id;
                save_claim();
                fprintf(out, "OK server %d %s\n", claim_gid, name);
                return;
            }
        fputs("ERROR not found after create\n", out);
        return;
    }
    if (!strcmp(cmd, "create") || !strcmp(cmd, "create-full")) {
        if (!rest[0]) {
            fputs("ERROR name missing\n", out);
            return;
        }
        snprintf(wanted_name, sizeof(wanted_name), "%s", rest);
        if (app_create_server(&app, rest, !strcmp(cmd, "create-full"))) {
            fputs("ERROR create refused (name?)\n", out);
            return;
        }
        if (!wait_ms(10000, server_named, NULL)) {
            fprintf(out, "ERROR not created: %s\n", view.status);
            return;
        }
        for (int i = 0; i < view.group_count; i++)
            if (view.groups[i].own && !strcmp(view.groups[i].name, rest))
                fprintf(out, "OK server %d %s\n", view.groups[i].id, rest);
        return;
    }
    int gid = -1;
    char tail[400] = "";
    sscanf(rest, "%d %399[^\n]", &gid, tail);
    const UiGroup *g = own_group(gid);
    if (!g) {
        fputs("ERROR unknown server number (see status)\n", out);
        return;
    }
    if (!strcmp(cmd, "invite")) {
        app_open(&app, 0, gid, -1);
        usleep(300000);
        if (app_invite(&app) || !wait_ms(20000, invite_ready, NULL)) {
            fprintf(out, "ERROR no invitation: %s\n", view.status);
            return;
        }
        uint32_t ip;
        int port;
        char code[9];
        int relay = !orbit_invite_decode(view.invite_code, &ip, &port, code) && (port & ORBIT_INVITE_RELAY);
        fprintf(out, "OK %s (%s)\n", view.invite_code, relay ? "relay code" : "direct code");
        return;
    }
    if (!strcmp(cmd, "roles")) {
        for (int i = 0; i < g->nrole; i++)
            fprintf(out, "role %d\tprio %d\t%s\n", g->role[i].i, g->role[i].prio, g->role[i].name);
        return;
    }
    if (!strcmp(cmd, "members") || !strcmp(cmd, "give-role") || !strcmp(cmd, "take-role")) {
        app_want_members(&app, 0, gid);
        if (!wait_ms(8000, members_ready, &gid)) {
            fputs("ERROR member list not loaded\n", out);
            return;
        }
        if (!strcmp(cmd, "members")) {
            for (int i = 0; i < view.member_count; i++)
                fprintf(out, "user %d\troles 0x%02x\towner %d\t%s (%s)\n", view.members[i].user, (unsigned)view.members[i].roles,
                        view.members[i].owner, view.members[i].name, view.members[i].oid);
            return;
        }
        int user = -1, role = -1;
        if (sscanf(tail, "%d %d", &user, &role) != 2 || role < 0 || role > 7) {
            fputs("ERROR usage: give-role GID USER ROLE\n", out);
            return;
        }
        int now = member_roles(gid, user);
        if (now < 0) {
            fputs("ERROR no such member\n", out);
            return;
        }
        int want = !strcmp(cmd, "give-role") ? (now | 1 << role) : (now & ~(1 << role));
        cJSON *q = cJSON_CreateObject();
        cJSON_AddStringToObject(q, "op", "member_roles");
        cJSON_AddNumberToObject(q, "group", gid);
        cJSON_AddNumberToObject(q, "user", user);
        cJSON_AddNumberToObject(q, "roles", want);
        app_job(&app, 0, q);
        sleep(2);
        snap();
        fprintf(out, "OK roles 0x%02x -> 0x%02x (%s)\n", now, want, view.status);
        return;
    }
    if (!strcmp(cmd, "read")) {
        int ch = -1;
        for (int i = 0; i < g->nch; i++)
            if (g->ch[i].type == 0) {
                ch = g->ch[i].id;
                break;
            }
        app_open(&app, 0, gid, ch);
        for (int t = 0; t < 50; t++) {
            usleep(100000);
            snap();
            if (!view.loading && view.message_count)
                break;
        }
        int from = view.message_count > 10 ? view.message_count - 10 : 0;
        for (int i = from; i < view.message_count; i++)
            fprintf(out, "msg %d\t%s: %s%s\n", view.messages[i].id, view.messages[i].name, view.messages[i].text,
                    view.messages[i].img[0] ? " [picture]" : "");
        fprintf(out, "OK %d messages in channel %d\n", view.message_count, ch);
        return;
    }
    if (!strcmp(cmd, "kick")) { /* remove a member (they can join again with the code) */
        int user = -1;
        if (sscanf(tail, "%d", &user) != 1 || user <= 0) {
            fputs("ERROR usage: kick GID USER (see members)\n", out);
            return;
        }
        cJSON *q = app_cmd("kick", gid);
        cJSON_AddNumberToObject(q, "user", user);
        app_job(&app, 0, q);
        sleep(2);
        snap();
        fprintf(out, "OK (%s)\n", view.status);
        return;
    }
    if (!strcmp(cmd, "delete")) { /* delete a message in the first text channel (ids: see read) */
        int id = -1, ch = -1;
        if (sscanf(tail, "%d", &id) != 1 || id < 0) {
            fputs("ERROR usage: delete GID MSGID (see read)\n", out);
            return;
        }
        for (int i = 0; i < g->nch; i++)
            if (g->ch[i].type == 0) {
                ch = g->ch[i].id;
                break;
            }
        app_open(&app, 0, gid, ch);
        usleep(500000);
        int r = app_delete_message(&app, id);
        sleep(2);
        snap();
        fprintf(out, "%s (%s)\n", r ? "ERROR" : "OK", view.status);
        return;
    }
    if (!strcmp(cmd, "describe") || !strcmp(cmd, "welcome") || !strcmp(cmd, "public")) {
        cJSON *q = cJSON_CreateObject();
        cJSON_AddStringToObject(q, "op", "server_update");
        cJSON_AddNumberToObject(q, "group", gid);
        if (!strcmp(cmd, "public"))
            cJSON_AddBoolToObject(q, "open", !strcmp(tail, "on"));
        else
            cJSON_AddStringToObject(q, !strcmp(cmd, "welcome") ? "welcome" : "desc", tail);
        app_job(&app, 0, q);
        sleep(2);
        snap();
        if (view.set.dir_publish) { /* announce the change to Discover now, not in 10 minutes */
            UiSettings s = view.set;
            s.dir_publish = 0;
            app_set_settings(&app, &s);
            s.dir_publish = 1;
            app_set_settings(&app, &s);
        }
        fprintf(out, "OK (%s)\n", view.status);
        return;
    }
    fputs("ERROR unknown command\n", out);
}

static void poll_commands(const char *dir) {
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n < 5 || strcmp(e->d_name + n - 4, ".cmd"))
            continue;
        char in[600], tmp[600], fin[600], line[512] = "";
        snprintf(in, sizeof(in), "%s/%s", dir, e->d_name);
        snprintf(tmp, sizeof(tmp), "%s/%.*s.tmp", dir, (int)(n - 4), e->d_name);
        snprintf(fin, sizeof(fin), "%s/%.*s.out", dir, (int)(n - 4), e->d_name);
        FILE *f = fopen(in, "r");
        if (f) {
            if (!fgets(line, sizeof(line), f))
                line[0] = 0;
            fclose(f);
        }
        unlink(in);
        FILE *o = fopen(tmp, "w");
        if (!o)
            continue;
        run(line, o);
        fclose(o);
        rename(tmp, fin);
    }
    closedir(d);
}

/* --probe DATADIR CODE TEXT: a throw-away client with the Privacy Shield on joins with CODE, writes
 * TEXT into the first text channel and leaves. Proves the whole path a console takes. */
static int joined_remote(void *arg) {
    (void)arg;
    for (int i = 0; i < view.group_count; i++)
        if (!view.groups[i].own && view.groups[i].state == LINK_ONLINE && view.groups[i].nch)
            return 1;
    return 0;
}
static int probe(const char *dir, const char *code, const char *text, const char *pic) {
    mkdir(dir, 0700);
    app_shield_default = 1;
    if (app_start(&app, dir, "127.0.0.1", "255.0.0.0", "127.0.0.1", "ORBIT Probe", ORBIT_PORT + 6))
        return 3;
    app_set_tunnel(&app, "");
    if (app_join(&app, code)) {
        snap();
        printf("FAIL join refused: %s\n", view.status);
        return 4;
    }
    if (!wait_ms(30000, joined_remote, NULL)) {
        printf("FAIL not joined: %s / %s\n", view.status, view.link_error);
        return 5;
    }
    const UiGroup *g = NULL;
    for (int i = 0; i < view.group_count; i++)
        if (!view.groups[i].own && view.groups[i].state == LINK_ONLINE)
            g = &view.groups[i];
    int ch = g->ch[0].id;
    for (int i = 0; i < g->nch; i++)
        if (g->ch[i].type == 0) {
            ch = g->ch[i].id;
            break;
        }
    printf("joined \"%s\" (host %s, %d members)\n", g->name, g->host, g->members);
    app_open(&app, g->link, g->id, ch);
    sleep(2);
    if (!pic) {
        int r = app_send(&app, text);
        sleep(3);
        snap();
        printf("%s send (%s)\n", r ? "FAIL" : "OK", view.status);
        app_stop(&app);
        return r ? 6 : 0;
    }
    /* 1.4 picture round trip: send, forget the local copy, fetch it back from the host, then
     * delete the test message and leave so nothing stays behind in the server */
    int link = g->link, rc = 0;
    if (app_import_file(&app, pic, link, IMPORT_CHAT)) {
        printf("FAIL picture not readable\n");
        rc = 7;
    }
    for (int t = 0; !rc && t < 200; t++) {
        snap();
        if (view.import_state == IMPORT_READY || view.import_state == IMPORT_FAILED)
            break;
        usleep(50000);
    }
    if (!rc && (view.import_state != IMPORT_READY || app_send_picture(&app, text))) {
        printf("FAIL picture not prepared/sent (%d)\n", view.import_state);
        rc = 8;
    }
    for (int t = 0; !rc && t < 600; t++) {
        snap();
        if (view.import_state == IMPORT_DONE || view.import_state == IMPORT_FAILED)
            break;
        usleep(50000);
    }
    char hash[33] = "";
    int id = -1;
    if (!rc && view.import_state != IMPORT_DONE) {
        printf("FAIL upload (%d, %s)\n", view.import_state, view.status);
        rc = 9;
    }
    for (int t = 0; !rc && t < 100 && id < 0; t++) {
        snap();
        for (int i = 0; i < view.message_count; i++)
            if (view.messages[i].mine && view.messages[i].img[0]) {
                snprintf(hash, sizeof(hash), "%s", view.messages[i].img);
                id = view.messages[i].id;
            }
        usleep(100000);
    }
    if (!rc && id < 0) {
        printf("FAIL picture message not in the channel\n");
        rc = 10;
    }
    if (!rc) {
        char path[600];
        snprintf(path, sizeof(path), "%s/pics/%s.img", dir, hash);
        unlink(path);
        OrbitImage im = {0};
        int got = 0;
        for (int t = 0; t < 300 && !got; t++) {
            if (!app_img_load(&app, hash, &im))
                got = 1;
            else
                app_img_request(&app, link, hash);
            usleep(100000);
        }
        if (got)
            printf("OK picture %s sent and fetched back from the host (%dx%d)\n", hash, im.w, im.h);
        else {
            printf("FAIL picture download\n");
            rc = 11;
        }
        image_free(&im);
        app_delete_message(&app, id);
        sleep(2);
    }
    app_import_cancel(&app);
    app_leave(&app);
    sleep(2);
    app_stop(&app);
    return rc;
}

int main(int argc, char **argv) {
    if ((argc == 5 || argc == 6) && !strcmp(argv[1], "--probe")) {
        i18n_set(LANG_EN);
        signal(SIGPIPE, SIG_IGN);
        return probe(argv[2], argv[3], argv[4], argc == 6 ? argv[5] : NULL);
    }
    if (argc < 3) {
        fprintf(stderr, "Usage: orbit-cloud DATADIR RELAY_HOST:PORT [NAME [PORT [PICTURE_KB]]]\n");
        return 2;
    }
    const char *dir = argv[1], *relay = argv[2], *name = argc > 3 ? argv[3] : "ORBIT Cloud";
    /* 1.5: several hosts on one machine (orbit_cloud_manager.py): own local port, picture limit */
    int port = argc > 4 ? atoi(argv[4]) : ORBIT_PORT;
    if (port < 1024 || port > 65535)
        port = ORBIT_PORT;
    if (argc > 5 && atol(argv[5]) > 0)
        orbit_img_quota_default = (size_t)atol(argv[5]) * 1024;
    orbit_always_on = 1; /* 1.5.1: friends keep their private chats here (store.c "dm_peer") */
    const char *langs = getenv("ORBIT_LANG_DIR"); /* ru, uk, pl, nb-NO channel names */
    if (langs && langs[0])
        i18n_load_dir(langs);
    char cmdir[512];
    snprintf(cmdir, sizeof(cmdir), "%s/cmd", dir);
    mkdir(dir, 0700);
    mkdir(cmdir, 0770);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);
    i18n_set(LANG_EN);
    app_shield_default = 1; /* only relay connections reach this host */
    if (app_start(&app, dir, "127.0.0.1", "255.0.0.0", "127.0.0.1", name, port)) {
        fprintf(stderr, "orbit-cloud: start failed\n");
        return 3;
    }
    app_set_shield(&app, 1);
    app_set_tunnel(&app, "");
    app_set_relay(&app, relay, 1);
    snap();
    if (!view.username[0] || strcmp(view.username, name))
        app_set_name(&app, name);
    if (!view.set.dir_publish) { /* list the open servers in Discover (needs DATADIR/directory.cfg) */
        UiSettings s = view.set;
        s.dir_publish = 1;
        app_set_settings(&app, &s);
    }
    snprintf(claim_path, sizeof(claim_path), "%s/claim", dir);
    FILE *cf = fopen(claim_path, "r");
    if (cf) {
        if (fscanf(cf, "%d", &claim_gid) != 1)
            claim_gid = -1;
        fclose(cf);
    }
    printf("orbit-cloud ready (relay %s, port %d, commands in %s)\n", relay, port, cmdir);
    fflush(stdout);
    int last_online = -1;
    while (!stopped) {
        poll_commands(cmdir);
        if (claim_gid >= 0 && ++claim_ticks % 6 == 0) /* about every 3 s */
            claim_tick();
        snap();
        if (view.relay_online != last_online) {
            last_online = view.relay_online;
            printf("relay %s\n", last_online ? "online" : "offline");
            fflush(stdout);
        }
        usleep(500000);
    }
    app_stop(&app);
    return 0;
}

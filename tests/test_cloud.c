/* 1.5 end-to-end: a console asks the cloud manager for a 24/7 server, joins it through the relay
 * with the Privacy Shield on and becomes its Admin. Run by tools/test_cloud.sh (local relay,
 * local tools/orbit_cloud_manager.py with build/orbit-cloud). */
#include "ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static UiState view;
static OrbitApp app;
static void snap(void) {
    view.revision = 0;
    app_snapshot(&app, &view);
}
static const UiGroup *joined(const char *name) {
    for (int i = 0; i < view.group_count; i++)
        if (!view.groups[i].own && view.groups[i].state == LINK_ONLINE && !strcmp(view.groups[i].name, name))
            return &view.groups[i];
    return NULL;
}
static int wait_state(int want, int ms) {
    for (int t = 0; t < ms; t += 100) {
        snap();
        if (view.cloud_state == want)
            return 1;
        usleep(100000);
    }
    return 0;
}
int main(int argc, char **argv) {
    assert(argc == 2 || argc == 3); /* manager URL, e.g. http://127.0.0.1:18471 [live] */
    i18n_set(LANG_DE);
    app_shield_default = 1;
    (void)!system("rm -rf /tmp/orbit-test-cloud && mkdir -p /tmp/orbit-test-cloud");
    assert(!app_start(&app, "/tmp/orbit-test-cloud", "127.0.0.1", "255.0.0.0", "", "Valkyr", 31533));
    app_set_tunnel(&app, "");
    app_set_name(&app, "Valkyr");
    app_set_cloud_url(&app, argv[1]);

    /* 1. a 24/7 server in German: created, joined, the player is Admin */
    assert(!app_create_cloud_server(&app, "Nachtschicht", 1));
    assert(wait_state(CLOUD_JOINED, 40000));
    const UiGroup *g = NULL;
    for (int t = 0; t < 300 && !g; t++) {
        snap();
        g = joined("Nachtschicht");
        usleep(100000);
    }
    assert(g);
    int ok_channels = 0;
    for (int i = 0; i < g->nch; i++)
        ok_channels += !strcmp(g->ch[i].name, "allgemein") || !strcmp(g->ch[i].name, "willkommen");
    printf("joined \"%s\" (host %s, %d channels)\n", g->name, g->host, g->nch);
    assert(g->nch >= 8 && ok_channels >= 1); /* community template, German names */
    int admin = 0;
    for (int t = 0; t < 200 && !admin; t++) { /* the host promotes the first person who joins */
        snap();
        g = joined("Nachtschicht");
        admin = g && (g->perms & P_MANAGE_SERVER);
        usleep(100000);
    }
    assert(admin);
    puts("PASS: 24/7 server: made on the cloud in the console's language, joined through the relay, the creator is Admin");

    if (argc == 3) { /* live check against the real ORBIT cloud: one server only, then leave */
        app_leave(&app);
        sleep(2);
        app_stop(&app);
        return 0;
    }
    /* 2. the per-day limit (the test manager allows 2 per address) */
    assert(!app_create_cloud_server(&app, "Zweiter", 0));
    assert(wait_state(CLOUD_JOINED, 40000));
    assert(!app_create_cloud_server(&app, "Dritter", 0));
    assert(wait_state(CLOUD_FAILED, 20000));
    printf("refused: %s\n", view.status);
    assert(strstr(view.status, "Morgen"));
    puts("PASS: per-day limit: the third server from one address is refused with a clear message");

    /* 3. bad names never reach the cloud */
    assert(app_create_cloud_server(&app, "", 1));
    puts("PASS: empty server name refused on the console");
    app_stop(&app);
    return 0;
}

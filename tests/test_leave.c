/* 1.5.1: leaving servers, the real-hardware case "one leave worked, the next one crashed".
 * Three apps on loopback: A is a console hosting "Games", C runs 24/7 (like the ORBIT Cloud) with
 * "Lounge" and "Chill". B joins all three, opens each one (history, member list, typing) and then
 * leaves them one after the other: a server on a host that keeps another of B's servers, the last
 * server on a console host (the link is removed), and the last server on the 24/7 host. Built with
 * AddressSanitizer/UBSan in `make test`, so a use-after-free or overflow stops the test. */
#include "i18n.h"
#include "ui.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static UiState view;
/* 1.5.1 crash trail: what the app reports as steps */
static pthread_mutex_t steps_lock = PTHREAD_MUTEX_INITIALIZER;
static int steps_leave, steps_reply, steps_removed;
static void on_step(const char *step) {
    pthread_mutex_lock(&steps_lock);
    steps_leave += !strncmp(step, "leave: ", 7);
    steps_reply += !strncmp(step, "reply leave: ", 13) || !strncmp(step, "reply delete: ", 14);
    steps_removed += strstr(step, " removed") != NULL;
    pthread_mutex_unlock(&steps_lock);
}
static const char *want_name;
static int wait_for(OrbitApp *a, int (*cond)(const UiState *), int ms) {
    for (int t = 0; t < ms; t += 100) {
        view.revision = 0;
        app_snapshot(a, &view);
        if (cond(&view))
            return 1;
        usleep(100000);
    }
    return 0;
}
static void fresh(const char *dir) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf %s && mkdir -p %s", dir, dir);
    assert(!system(cmd));
}
static const UiGroup *group_named(const UiState *s, const char *name) {
    for (int i = 0; i < s->group_count; i++)
        if (!strcmp(s->groups[i].name, name) && s->groups[i].kind == GK_SERVER)
            return &s->groups[i];
    return NULL;
}
static int not_busy(const UiState *s) {
    return !s->busy;
}
static int named_own(const UiState *s) {
    const UiGroup *g = group_named(s, want_name);
    return g && g->own && g->state == LINK_ONLINE;
}
static int named_online(const UiState *s) {
    const UiGroup *g = group_named(s, want_name);
    return g && g->state == LINK_ONLINE;
}
static int named_gone(const UiState *s) {
    return group_named(s, want_name) == NULL && !s->busy;
}
static int invite_ready(const UiState *s) {
    return strlen(s->invite_code) == 23;
}
static void make_server(OrbitApp *h, const char *name, char invite[ORBIT_INVITE_TEXT]) {
    assert(wait_for(h, not_busy, 8000));
    for (int i = 0; i < 40 && app_create_group(h, name); i++)
        usleep(100000);
    want_name = name;
    assert(wait_for(h, named_own, 8000));
    const UiGroup *g = group_named(&view, name);
    app_open(h, g->link, g->id, -1);
    assert(wait_for(h, not_busy, 4000));
    assert(!app_invite(h));
    assert(wait_for(h, invite_ready, 5000));
    snprintf(invite, ORBIT_INVITE_TEXT, "%s", view.invite_code);
}
static void join(OrbitApp *b, const char *invite, const char *name) {
    assert(wait_for(b, not_busy, 8000));
    assert(!app_join(b, invite));
    want_name = name;
    assert(wait_for(b, named_online, 20000));
}
/* open the server like the console does when it is chosen: text channel, member list, typing */
static void use(OrbitApp *b, const char *name) {
    want_name = name;
    assert(wait_for(b, named_online, 8000));
    const UiGroup *g = group_named(&view, name);
    int ch = -1;
    for (int i = 0; i < g->nch; i++)
        if (g->ch[i].type == CH_TEXT)
            ch = g->ch[i].id;
    app_open(b, g->link, g->id, ch);
    app_want_members(b, g->link, g->id);
    assert(wait_for(b, not_busy, 4000));
    assert(!app_send(b, "hallo"));
    app_typing(b, 1);
    usleep(1500000);
}
static void leave(OrbitApp *b, const char *name) {
    use(b, name);
    assert(wait_for(b, not_busy, 8000));
    assert(!app_leave(b));
    want_name = name;
    assert(wait_for(b, named_gone, 15000));
    usleep(2500000); /* the link of an empty host is removed by the manager meanwhile */
    view.revision = 0;
    app_snapshot(b, &view);
    /* 1.5.1: leaving yourself is not "you were removed from ..." */
    for (int i = 0; i < view.note_count; i++)
        assert(!(view.notes[i].type == N_MODERATION && strstr(view.notes[i].text, name)));
}
int main(void) {
    app_shield_default = 0; /* loopback test: direct connections */
    app_trace_hook = on_step;
    i18n_set(LANG_DE);
    const char *dc = "/tmp/orbit-lc", *da = "/tmp/orbit-la", *db = "/tmp/orbit-lb";
    fresh(dc);
    fresh(da);
    fresh(db);
    static OrbitApp C, A, B;
    orbit_always_on = 1;
    assert(!app_start(&C, dc, "127.0.0.1", "255.0.0.0", "", "ORBIT Cloud", 31541));
    orbit_always_on = 0;
    assert(!app_start(&A, da, "127.0.0.1", "255.0.0.0", "", "Alex", 31542));
    assert(!app_start(&B, db, "127.0.0.1", "255.0.0.0", "", "Mika", 31543));
    app_set_name(&C, "ORBIT Cloud");
    app_set_name(&A, "Alex");
    app_set_name(&B, "Mika");

    char games[ORBIT_INVITE_TEXT], lounge[ORBIT_INVITE_TEXT], chill[ORBIT_INVITE_TEXT];
    make_server(&A, "Games", games);
    make_server(&C, "Lounge", lounge);
    make_server(&C, "Chill", chill);
    join(&B, games, "Games");
    join(&B, lounge, "Lounge");
    join(&B, chill, "Chill");
    puts("PASS: one console joined a console's server and two servers on the 24/7 host");

    leave(&B, "Chill");
    want_name = "Lounge";
    assert(wait_for(&B, named_online, 8000));
    puts("PASS: leaving a server whose host keeps another of my servers (the other one stays)");

    leave(&B, "Games");
    want_name = "Lounge";
    assert(wait_for(&B, named_online, 8000));
    puts("PASS: leaving the last server on a console's host (its connection is closed)");

    leave(&B, "Lounge");
    assert(!group_named(&view, "Games") && !group_named(&view, "Chill"));
    puts("PASS: leaving the last server on the 24/7 host, nothing crashes, nothing comes back");

    /* the app still works afterwards: join again and write */
    join(&B, lounge, "Lounge");
    use(&B, "Lounge");
    puts("PASS: joining again after leaving works");

    /* the console's own server: "leave" deletes it (owner). Both consoles have it open, with the
     * member list and the typing indicator running, the member is in its chat */
    char own[ORBIT_INVITE_TEXT];
    make_server(&A, "Garage", own);
    join(&B, own, "Garage");
    use(&B, "Garage");
    use(&A, "Garage");
    assert(wait_for(&A, not_busy, 8000));
    assert(!app_leave(&A)); /* owner: deletes the server */
    want_name = "Garage";
    assert(wait_for(&A, named_gone, 15000));
    assert(wait_for(&B, named_gone, 15000));
    usleep(2500000);
    use(&B, "Lounge"); /* both still work */
    puts("PASS: deleting the console's own server while a member has it open");

    /* a server on another console whose host is switched off: left at once, told later */
    char off[ORBIT_INVITE_TEXT];
    make_server(&A, "Night", off);
    join(&B, off, "Night");
    use(&B, "Night");
    app_stop(&A);
    want_name = "Night";
    for (int t = 0; t < 150; t++) { /* until B sees the host offline */
        view.revision = 0;
        app_snapshot(&B, &view);
        const UiGroup *g = group_named(&view, "Night");
        if (g && g->state != LINK_ONLINE)
            break;
        usleep(100000);
    }
    const UiGroup *ng = group_named(&view, "Night");
    app_open(&B, ng->link, ng->id, -1);
    assert(wait_for(&B, not_busy, 8000));
    assert(!app_leave(&B));
    assert(wait_for(&B, named_gone, 3000));
    memset(&A, 0, sizeof(A));
    assert(!app_start(&A, da, "127.0.0.1", "255.0.0.0", "", "Alex", 31542));
    usleep(6000000); /* the delayed leave reaches the host */
    view.revision = 0;
    app_snapshot(&B, &view);
    assert(!group_named(&view, "Night"));
    puts("PASS: leaving a server whose host console is off, the host learns it when it is back");

    assert(steps_leave >= 5 && steps_reply >= 4 && steps_removed >= 2);
    printf("PASS: crash trail: %d leave steps, %d host replies, %d connections removed recorded\n",
           steps_leave, steps_reply, steps_removed);
    app_stop(&B);
    app_stop(&A);
    app_stop(&C);
    puts("PASS: clean shutdown");
    return 0;
}

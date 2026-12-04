/* 1.5.1 end-to-end: friends' private chat on the 24/7 host (ORBIT Cloud).
 * Three complete apps on loopback: C runs 24/7 (orbit_always_on, like orbit-cloud), A and B are
 * two consoles that are friends and members of C's server. Both apps ask C for their friends'
 * chat by themselves (dm_peer); C makes it once both asked; "message a friend" (X) then opens the
 * chat on C, messages arrive, and B's notification config lists C so the background payload can
 * report new messages while B's console has ORBIT closed. */
#include "notify_core.h"
#include "dmseal.h"
#include "i18n.h"
#include <pthread.h>
#include "ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static UiState view;
static const char *want_name, *want_text;
static int want_state, cloud_port;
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
static int has_code(const UiState *s) {
    return strlen(s->friend_code) == 23 && strlen(s->oid) == 14;
}
static const UiFriend *friend_named(const UiState *s, const char *name) {
    for (int i = 0; i < s->friend_count; i++)
        if (!strcmp(s->friends[i].name, name))
            return &s->friends[i];
    return NULL;
}
static int friend_state(const UiState *s) {
    const UiFriend *f = friend_named(s, want_name);
    return f && f->state == want_state;
}
static int friend_unlinked(const UiState *s) {
    const UiFriend *f = friend_named(s, want_name);
    return f && f->state == FR_FRIENDS && f->user < 0 && strlen(f->pub) == 64;
}
static int not_busy(const UiState *s) {
    return !s->busy;
}
static int has_group(const UiState *s) {
    return s->group_count > 0 && s->groups[0].own && s->groups[0].state == LINK_ONLINE;
}
static int invite_ready(const UiState *s) {
    return strlen(s->invite_code) == 23;
}
static const UiGroup *group_named(const UiState *s, const char *name, int kind) {
    for (int i = 0; i < s->group_count; i++)
        if (!strcmp(s->groups[i].name, name) && s->groups[i].kind == kind)
            return &s->groups[i];
    return NULL;
}
static int lounge_online(const UiState *s) {
    const UiGroup *g = group_named(s, "Lounge", GK_SERVER);
    return g && !g->own && g->state == LINK_ONLINE;
}
/* the friend's chat on the same link as the Lounge (the 24/7 host) */
static const UiGroup *cloud_dm(const UiState *s) {
    const UiGroup *l = group_named(s, "Lounge", GK_SERVER);
    if (!l)
        return NULL;
    for (int i = 0; i < s->group_count; i++)
        if (s->groups[i].kind == GK_DM && s->groups[i].link == l->link && s->groups[i].ndm == 1 &&
            !strcmp(s->groups[i].dm[0].name, want_name))
            return &s->groups[i];
    return NULL;
}
static int has_cloud_dm(const UiState *s) {
    return cloud_dm(s) != NULL;
}
static int cloud_dm_selected(const UiState *s) {
    const UiGroup *d = cloud_dm(s);
    return d && s->selected >= 0 && &s->groups[s->selected] == d && s->channel >= 0;
}
static int has_message(const UiState *s) {
    for (int i = 0; i < s->message_count; i++)
        if (!strcmp(s->messages[i].text, want_text) && !s->messages[i].pending)
            return 1;
    return 0;
}
static void fresh(const char *dir) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf %s && mkdir -p %s", dir, dir);
    assert(!system(cmd));
}
static int cfg_lists_cloud(const char *path) {
    static char cfg[8192];
    NotifyConfig nc;
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(cfg, 1, sizeof(cfg) - 1, f) : 0;
    if (f)
        fclose(f);
    if (!n || notify_parse(&nc, cfg, n))
        return 0;
    for (int i = 0; i < nc.hosts; i++)
        if (nc.host[i].port == cloud_port)
            return 1;
    return 0;
}
int main(void) {
    app_shield_default = 0; /* loopback test: direct connections */
    i18n_set(LANG_EN);
    const char *dc = "/tmp/orbit-cc", *da = "/tmp/orbit-ca", *db = "/tmp/orbit-cb";
    fresh(dc);
    fresh(da);
    fresh(db);
    static OrbitApp C, A, B;
    cloud_port = 31531;
    orbit_always_on = 1; /* C is the 24/7 host; copied into its store when it opens */
    assert(!app_start(&C, dc, "127.0.0.1", "255.0.0.0", "", "ORBIT Cloud", cloud_port));
    orbit_always_on = 0;
    assert(!app_start(&A, da, "127.0.0.1", "255.0.0.0", "", "Alex", 31532));
    assert(!app_start(&B, db, "127.0.0.1", "255.0.0.0", "", "Mika", 31533));
    app_set_name(&C, "ORBIT Cloud");
    app_set_name(&A, "Alex");
    app_set_name(&B, "Mika");

    /* A and B become friends */
    assert(wait_for(&A, has_code, 15000));
    char code_a[ORBIT_INVITE_TEXT];
    snprintf(code_a, sizeof(code_a), "%s", view.friend_code);
    assert(wait_for(&B, has_code, 15000));
    assert(!app_friend_add(&B, code_a));
    want_name = "Mika", want_state = FR_INCOMING;
    assert(wait_for(&A, friend_state, 20000));
    int idx = friend_named(&view, "Mika")->i;
    assert(wait_for(&A, not_busy, 5000));
    assert(!app_friend_op(&A, idx, "friend_respond", 1));
    want_name = "Alex", want_state = FR_FRIENDS;
    assert(wait_for(&B, friend_state, 25000));
    want_name = "Mika";
    assert(wait_for(&A, friend_state, 25000));
    puts("PASS: two consoles are friends");

    /* both join the Lounge on the 24/7 host */
    for (int i = 0; i < 40 && app_create_group(&C, "Lounge"); i++)
        usleep(100000);
    assert(wait_for(&C, has_group, 8000));
    assert(wait_for(&C, not_busy, 4000));
    assert(!app_invite(&C));
    assert(wait_for(&C, invite_ready, 5000));
    char invite[ORBIT_INVITE_TEXT];
    snprintf(invite, sizeof(invite), "%s", view.invite_code);
    assert(!app_join(&A, invite));
    assert(wait_for(&A, lounge_online, 20000));
    assert(wait_for(&B, not_busy, 5000));
    assert(!app_join(&B, invite));
    assert(wait_for(&B, lounge_online, 20000));
    puts("PASS: both consoles joined the Lounge on the 24/7 host");

    /* the apps asked for the friends' chat by themselves: it exists on the 24/7 host */
    want_name = "Mika";
    assert(wait_for(&A, has_cloud_dm, 30000));
    want_name = "Alex";
    assert(wait_for(&B, has_cloud_dm, 30000));
    puts("PASS: the friends' private chat was made on the 24/7 host once both apps had asked");

    /* X on the friend opens exactly that chat; a message arrives */
    view.revision = 0;
    app_snapshot(&A, &view);
    int b_idx = friend_named(&view, "Mika")->i;
    assert(wait_for(&A, not_busy, 5000));
    assert(!app_friend_message(&A, b_idx));
    want_name = "Mika";
    assert(wait_for(&A, cloud_dm_selected, 15000));
    want_text = "cloud chat works";
    assert(!app_send(&A, want_text));
    want_name = "Alex";
    assert(wait_for(&B, has_cloud_dm, 5000));
    const UiGroup *d = cloud_dm(&view);
    app_open(&B, d->link, d->id, -1);
    const int dm_gid = d->id; /* view changes below */
    assert(wait_for(&B, has_message, 20000));
    puts("PASS: \"message a friend\" opens the chat on the 24/7 host, the message arrives");

    /* 1.5.1 E2EE: the 24/7 host stores only ciphertext; both consoles read the text */
    assert(view.e2ee == 1);
    view.revision = 0;
    app_snapshot(&A, &view);
    assert(view.e2ee == 1);
    int sealed_on_host = 0;
    pthread_mutex_lock(&C.store->mutex);
    for (int i = 0; i < ORBIT_MESSAGES; i++) {
        const OrbitMessage *m = &C.store->data.message[i];
        assert(!m->id || !strstr(m->text, "cloud chat works"));
        if (m->id && m->group == dm_gid && dmseal_is(m->text))
            sealed_on_host++;
    }
    pthread_mutex_unlock(&C.store->mutex);
    assert(sealed_on_host >= 1);
    puts("PASS: E2EE: the 24/7 host has only the encrypted text, both friends read the message");

    /* a long text goes as several encrypted messages and arrives complete */
    static char longtext[700];
    for (int i = 0; i < 699; i++)
        longtext[i] = (char)('a' + i % 26);
    longtext[699] = 0;
    assert(!app_send(&A, longtext));
    want_text = longtext + 527; /* the second part */
    assert(wait_for(&B, has_message, 20000));
    char first_part[528];
    memcpy(first_part, longtext, 527);
    first_part[527] = 0;
    want_text = first_part;
    assert(wait_for(&B, has_message, 5000));
    puts("PASS: E2EE: a 699-character text arrives as two encrypted messages");

    /* the host changes a stored message: the friend sees "could not be decrypted", not the change */
    uint32_t victim = 0;
    pthread_mutex_lock(&C.store->mutex);
    for (int i = 0; i < ORBIT_MESSAGES; i++) {
        OrbitMessage *m = &C.store->data.message[i];
        if (m->id && m->group == dm_gid && dmseal_is(m->text) && m->id > victim)
            victim = m->id;
    }
    {
        OrbitMessage *m = &C.store->data.message[victim % ORBIT_MESSAGES];
        size_t n = strlen(m->text);
        m->text[n - 5] = m->text[n - 5] == 'A' ? 'B' : 'A';
        m->rev = ++C.store->data.rev;
    }
    pthread_mutex_unlock(&C.store->mutex);
    want_text = T(T_E2EE_BAD);
    assert(wait_for(&B, has_message, 20000));
    puts("PASS: E2EE: a message changed on the host is refused (\"could not be decrypted\")");

    /* background notification of an encrypted message: no ciphertext as preview */
    {
        NotifyConfig nc;
        memset(&nc, 0, sizeof(nc));
        nc.preview = 1;
        snprintf(nc.t_dm, sizeof(nc.t_dm), "ORBIT");
        snprintf(nc.t_from, sizeof(nc.t_from), "New message from %%u");
        NotifyEvent e;
        memset(&e, 0, sizeof(e));
        e.dm = 1;
        snprintf(e.sender, sizeof(e.sender), "Alex");
        snprintf(e.text, sizeof(e.text), "%s", DMSEAL_PREFIX "QUJDREVGR0g=");
        char out[512];
        notify_format(&nc, &e, 1, 1, 1, out, sizeof(out));
        assert(!strstr(out, "E2E1") && strstr(out, "New message from Alex"));
        snprintf(e.text, sizeof(e.text), "hello");
        notify_format(&nc, &e, 1, 1, 1, out, sizeof(out));
        assert(strstr(out, "Alex: hello"));
    }
    puts("PASS: E2EE: background notifications show no encrypted text as a preview");

    /* B's console restarts: the encrypted history is read again from the host and opened (the
     * history may arrive before the friend list, which holds the key: it waits for it) */
    app_stop(&B);
    memset(&B, 0, sizeof(B));
    assert(!app_start(&B, db, "127.0.0.1", "255.0.0.0", "", "Mika", 31533));
    want_name = "Alex";
    assert(wait_for(&B, has_cloud_dm, 30000));
    {
        const UiGroup *rd = cloud_dm(&view);
        app_open(&B, rd->link, rd->id, -1);
    }
    want_text = "cloud chat works";
    assert(wait_for(&B, has_message, 20000));
    assert(view.e2ee == 1);
    puts("PASS: E2EE: after a restart the encrypted history is opened again");

    /* B's background payload watches the 24/7 host */
    char path[256];
    snprintf(path, sizeof(path), "%s/notify.cfg", db);
    int listed = 0;
    for (int t = 0; t < 200 && !listed; t++) {
        listed = cfg_lists_cloud(path);
        if (!listed)
            usleep(100000);
    }
    assert(listed);
    puts("PASS: the notification config lists the 24/7 host (messages reach a closed console's payload)");

    /* the PS3 case from a real test: X on a friend whose console is OFF and who never signed in on
     * this console (user < 0, the link to their host is offline). 1.5.0 said "never connected";
     * 1.5.1 asks the 24/7 host, and the chat appears once the friend's app is back and asks too. */
    static OrbitApp D;
    const char *dd = "/tmp/orbit-cd";
    fresh(dd);
    assert(!app_start(&D, dd, "127.0.0.1", "255.0.0.0", "", "Sam", 31534));
    app_set_name(&D, "Sam");
    assert(wait_for(&D, has_code, 15000));
    char code_d[ORBIT_INVITE_TEXT];
    snprintf(code_d, sizeof(code_d), "%s", view.friend_code);
    assert(wait_for(&B, not_busy, 5000));
    assert(!app_friend_add(&B, code_d)); /* B signs in on D's host; D never signs in on B's */
    want_name = "Mika", want_state = FR_INCOMING;
    assert(wait_for(&D, friend_state, 20000));
    idx = friend_named(&view, "Mika")->i;
    assert(wait_for(&D, not_busy, 5000));
    assert(!app_friend_op(&D, idx, "friend_respond", 1));
    want_name = "Sam", want_state = FR_FRIENDS;
    assert(wait_for(&B, friend_state, 25000));
    app_stop(&D); /* D's console switched off before ever joining the Lounge */
    /* On loopback D's app did sign in on B's host while accepting. In the real PS3/PS4 test it
     * never had (the PS3 showed "never connected"): undo that link on B's host to get that state. */
    {
        char dpub[65] = "";
        view.revision = 0;
        app_snapshot(&B, &view);
        snprintf(dpub, sizeof(dpub), "%s", friend_named(&view, "Sam")->pub);
        pthread_mutex_lock(&B.store->mutex);
        for (int k = 0; k < ORBIT_FRIENDS; k++) {
            char h[65];
            orbit_hex(h, B.store->data.friend_[k].pub, 32);
            if (B.store->data.friend_[k].used && !strcmp(h, dpub))
                B.store->data.friend_[k].user = -1;
        }
        pthread_mutex_unlock(&B.store->mutex);
    }
    want_name = "Sam";
    assert(wait_for(&B, friend_unlinked, 10000));
    int d_idx = friend_named(&view, "Sam")->i;
    assert(wait_for(&B, not_busy, 5000));
    assert(!app_friend_message(&B, d_idx)); /* 1.5.0: -1 with "never connected" */
    int waited = 0;
    for (int t = 0; t < 100 && !waited; t++) {
        view.revision = 0;
        app_snapshot(&B, &view);
        waited = !strcmp(view.status, T(T_DM_PEER_WAIT));
        if (!waited)
            usleep(100000);
    }
    assert(waited);
    puts("PASS: X on a friend whose console is off asks the 24/7 host (no \"never connected\")");
    /* The 24/7 host keeps chat requests in memory only. Real case: the ORBIT Cloud was restarted
     * (update) after B had asked. Forget B's request the same way. */
    pthread_mutex_lock(&C.store->mutex);
    memset(C.store->dm_want, 0, sizeof(C.store->dm_want));
    memset(C.store->dm_want_pub, 0, sizeof(C.store->dm_want_pub));
    pthread_mutex_unlock(&C.store->mutex);
    /* the friend's console comes back and joins the Lounge: B's app asks again by itself (every
     * 30 s while waiting), the chat is made, and B's screen opens it because B pressed X before */
    memset(&D, 0, sizeof(D));
    assert(!app_start(&D, dd, "127.0.0.1", "255.0.0.0", "", "Sam", 31534));
    app_set_name(&D, "Sam");
    assert(wait_for(&D, not_busy, 8000));
    assert(!app_join(&D, invite));
    assert(wait_for(&D, lounge_online, 20000));
    want_name = "Sam";
    assert(wait_for(&B, has_cloud_dm, 45000));
    assert(wait_for(&B, cloud_dm_selected, 5000));
    want_name = "Mika";
    assert(wait_for(&D, has_cloud_dm, 30000));
    puts("PASS: the 24/7 host forgot the request (restart): asked again, made, opened on B's screen by itself");

    app_stop(&D);
    app_stop(&B);
    app_stop(&A);
    app_stop(&C);
    puts("PASS: clean shutdown");
    return 0;
}

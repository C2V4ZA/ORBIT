/* Renders Orbit 1.0 screens with fixture data to build/ui-*.ppm in several languages
 * (desktop rendering of the real PS3 renderer, not a PS3 measurement). */
#include "ui.h"
#include "transition.h"
#include "avatar.h"
#include "chatimg.h"
#include "suggest.h"
#include <math.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static uint32_t buf[1920 * 1080];
static void ppm(const char *file, int w, int h) {
    FILE *f = fopen(file, "wb");
    if (!f)
        exit(2);
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        unsigned char rgb[3] = {(unsigned char)(buf[i] >> 16), (unsigned char)(buf[i] >> 8), (unsigned char)buf[i]};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static UiGroup *server(UiState *s, const char *name, const char *host, int own, int color, int icon) {
    UiGroup *g = &s->groups[s->group_count++];
    memset(g, 0, sizeof(*g));
    g->link = own ? 0 : 2;
    g->id = s->group_count;
    g->own = own;
    g->state = LINK_ONLINE;
    g->kind = GK_SERVER;
    g->color = color;
    g->icon = icon;
    g->banner = 1;
    g->members = 14;
    g->online = 6;
    g->perms = own ? P_ALL : P_SEND | P_INVITE;
    g->myroles = own ? 1 : 8;
    snprintf(g->name, sizeof(g->name), "%s", name);
    snprintf(g->host, sizeof(g->host), "%s", host);
    snprintf(g->people, sizeof(g->people), "Alex, Lena, Mika, Jonas");
    const char *roles[4] = {"Owner", "Admin", "Moderator", "Member"};
    uint32_t rc[4] = {0xf4b445, 0xff6f6f, 0x39d98a, 0x9aa1ab};
    for (int i = 0; i < 4; i++) {
        g->role[i].i = i;
        g->role[i].prio = (int[]){100, 80, 50, 10}[i];
        g->role[i].color = rc[i];
        snprintf(g->role[i].name, 25, "%s", roles[i]);
    }
    g->nrole = 4;
    return g;
}
static void cat(UiGroup *g, const char *name) {
    UiCategory *c = &g->cat[g->ncat];
    c->i = g->ncat;
    c->pos = g->ncat;
    snprintf(c->name, sizeof(c->name), "%s", name);
    g->ncat++;
}
static UiChannel *chan(UiGroup *g, const char *name, int type, int category, int last) {
    UiChannel *h = &g->ch[g->nch];
    h->id = g->nch;
    h->pos = g->nch;
    h->type = type;
    h->cat = category;
    h->last = (uint32_t)last;
    snprintf(h->name, sizeof(h->name), "%s", name);
    g->nch++;
    return h;
}
static UiGroup *dm(UiState *s, const char *name, int status, int color, int avatar, int unread) {
    UiGroup *g = &s->groups[s->group_count++];
    memset(g, 0, sizeof(*g));
    g->link = 3 + s->group_count;
    g->id = s->group_count;
    g->state = LINK_ONLINE;
    g->kind = GK_DM;
    g->perms = P_SEND;
    g->unread = unread;
    g->ndm = 1;
    g->dm[0].status = status;
    g->dm[0].color = color;
    g->dm[0].avatar = avatar;
    snprintf(g->dm[0].name, 49, "%s", name);
    snprintf(g->dm[0].oid, 15, "Q84Q-355T-966L");
    snprintf(g->name, sizeof(g->name), "%s", name);
    chan(g, "dm", CH_TEXT, -1, 9);
    return g;
}
static void msg(UiState *s, const char *name, int mine, int ago, const char *text, int color) {
    UiMessage *m = &s->messages[s->message_count++];
    memset(m, 0, sizeof(*m));
    m->id = s->message_count;
    m->mine = mine;
    m->color = color;
    m->time = (uint32_t)(1794657600 - ago);
    snprintf(m->name, sizeof(m->name), "%s", name);
    snprintf(m->text, sizeof(m->text), "%s", text);
}
static void friend(UiState *s, const char *name, int state, int status, int color, int avatar, const char *custom) {
    UiFriend *f = &s->friends[s->friend_count];
    memset(f, 0, sizeof(*f));
    f->i = s->friend_count;
    f->state = state;
    f->status = status;
    f->online = status != ST_OFFLINE;
    f->color = color;
    f->avatar = avatar;
    f->user = 1;
    f->since = (uint32_t)1794657600 - 86400 * 20;
    f->created = (uint32_t)1794657600 - 86400 * 90;
    snprintf(f->name, sizeof(f->name), "%s", name);
    snprintf(f->fid, sizeof(f->fid), "Q84Q-355T-%04u", (unsigned)(1000 + s->friend_count) % 10000u);
    snprintf(f->custom, sizeof(f->custom), "%s", custom);
    snprintf(f->bio, sizeof(f->bio), "PS3 collector since 2007. Always up for a race.");
    snprintf(f->game, sizeof(f->game), "Gran Turismo 5");
    snprintf(f->mutual, sizeof(f->mutual), "ORBIT GAMING, Racing Crew");
    s->friend_count++;
}
static void note(UiState *s, int type, const char *text, int ago) {
    UiNote *n = &s->notes[s->note_count++];
    n->type = type;
    n->time = (uint32_t)(1794657600 - ago);
    n->group = -1;
    snprintf(n->text, sizeof(n->text), "%s", text);
}
/* an original, procedurally drawn stand-in "photo" for the profile-picture previews */
static void make_pic(char hash[33], uint32_t a, uint32_t b, float cx, float cy) {
    OrbitImage img = {300, 220, malloc(300 * 220 * 4)};
    for (int y = 0; y < 220; y++)
        for (int x = 0; x < 300; x++) {
            float t = (float)y / 219.0f, d = hypotf(x - cx, y - cy);
            uint32_t c = 0xFF000000u;
            for (int k = 0; k < 3; k++) {
                float va = (float)(a >> (16 - 8 * k) & 255), vb = (float)(b >> (16 - 8 * k) & 255);
                float v = va + (vb - va) * t;
                if (d < 70)
                    v = v * 0.35f + 230 * 0.65f - d;
                c |= (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v) << (16 - 8 * k);
            }
            img.px[y * 300 + x] = c;
        }
    uint8_t blob[AVATAR_BLOB_MAX];
    size_t n;
    if (!avatar_make(&img, blob, &n, hash))
        avatar_save("build/pics", hash, blob, n);
    image_free(&img);
}
/* 1.4: a made-up racing screenshot as a chat picture (nothing from a real game) */
static void make_shot(char hash[33]) {
    int W = 1280, H = 720;
    OrbitImage img = {W, H, malloc((size_t)W * H * 4)};
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float r, g, b;
            float hill = 430 + 40 * sinf(x / 140.0f) + 25 * sinf(x / 53.0f + 1.0f);
            if (y < hill) { /* evening sky with a sun */
                float t = (float)y / hill, d = hypotf(x - 900.0f, y - 300.0f);
                r = 255 - 120 * t, g = 120 + 60 * t, b = 90 + 140 * t;
                if (d < 90)
                    r = 255, g = 230 - d, b = 150 - d;
            } else { /* hills and a road towards the horizon */
                float t = (y - hill) / (H - hill);
                r = 40 + 30 * t, g = 90 + 60 * t, b = 60;
                float mid = 640 + (y - 470) * 0.15f, half = (y - 440) * 0.9f;
                if (half > 0 && fabsf(x - mid) < half) {
                    r = g = b = 70 + 20 * t;
                    if (fabsf(x - mid) < 6 && ((y / 18) & 1))
                        r = g = b = 235;
                }
            }
            img.px[(size_t)y * W + x] = 0xFF000000u | (uint32_t)(r < 0 ? 0 : r > 255 ? 255 : r) << 16 |
                                        (uint32_t)(g < 0 ? 0 : g > 255 ? 255 : g) << 8 | (uint32_t)(b < 0 ? 0 : b > 255 ? 255 : b);
        }
    uint8_t *blob;
    size_t n;
    if (chatimg_make(&img, &blob, &n, hash) == IMG_OK) {
        chatimg_save("build/pics", hash, blob, n);
        free(blob);
    }
    image_free(&img);
}
/* ORBIT_TRANSITIONS=1: frames of the screen transitions at native 1080p (as on the PS4) */
static uint32_t tr_a[1920 * 1080], tr_b[1920 * 1080], tr_buf_swap[1920 * 1080];
static void render1080(uint32_t *dst, UiState *s, UiLocal *l) {
    s->revision++;
    for (int i = 0; i < 40; i++) {
        ui_render(dst, 1920, 1080, s, l);
        if (!ui_pending())
            break;
    }
}
static void transition_frames(const char *name, int kind) {
    static const float ts[6] = {0.0f, 0.1f, 0.2f, 0.35f, 0.55f, 1.0f};
    TrPlan plan;
    tr_plan(&plan, kind, tr_a, tr_b, ui_backdrop(1920, 1080), 1920, 1080);
    for (int i = 0; i < 6; i++) {
        tr_compose(buf, tr_a, tr_b, &plan, ts[i], 4);
        char file[128];
        snprintf(file, sizeof(file), "build/trans-%s-%d.ppm", name, i);
        ppm(file, 1920, 1080);
    }
}
static void shot(const char *lang_tag, const char *name, UiState *s, UiLocal *l) {
    char file[128];
    s->revision++;
    ui_render(buf, 1280, 720, s, l);
    for (int i = 0; i < 40 && ui_pending(); i++) /* lazy icon decoding: one per frame, like on the PS3 */
        ui_render(buf, 1280, 720, s, l);
    if (getenv("ORBIT_SETTLE")) { /* let glides finish, as the clock runs on the console */
        l->now += 1000;
        ui_render(buf, 1280, 720, s, l);
    }
    snprintf(file, sizeof(file), "build/ui-%s-%s.ppm", lang_tag, name);
    ppm(file, 1280, 720);
    /* ORBIT_BENCH=1: desktop render timing per screen at 720p and 1080p (x86, NOT PS3 numbers) */
    if (getenv("ORBIT_BENCH") && !strcmp(lang_tag, "en")) {
        static const int res[2][2] = {{1280, 720}, {1920, 1080}};
        double ms[2];
        for (int r = 0; r < 2; r++) {
            ui_render(buf, res[r][0], res[r][1], s, l); /* warm caches for this size */
            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            for (int k = 0; k < 20; k++) {
                s->revision++;
                ui_render(buf, res[r][0], res[r][1], s, l);
            }
            clock_gettime(CLOCK_MONOTONIC, &t1);
            ms[r] = ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / 20;
        }
        printf("BENCH %-28s 720p %6.2f ms   1080p %6.2f ms\n", name, ms[0], ms[1]);
        ui_render(buf, 1280, 720, s, l);
        if (!strcmp(name, "0a-home-spotlight")) { /* the 720p -> 1080p present step */
            static uint32_t out[1920 * 1080];
            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            for (int k = 0; k < 20; k++)
                ui_upscale_3_2(buf, 1280, 720, out, 1920);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            printf("BENCH %-28s %6.2f ms\n", "upscale 720p->1080p",
                   ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / 20);
            /* exactness at the copied positions: dst(3i,3j) == src(2i,2j) */
            for (int j = 0; j < 720; j += 2)
                for (int i = 0; i < 1280; i += 2)
                    if (out[(j * 3 / 2) * 1920 + i * 3 / 2] != (buf[j * 1280 + i] & 0xffffffu) &&
                        out[(j * 3 / 2) * 1920 + i * 3 / 2] != buf[j * 1280 + i]) {
                        printf("UPSCALE MISMATCH at %d,%d\n", i, j);
                        exit(1);
                    }
            memcpy(buf, out, sizeof(out));
            ppm("build/ui-en-0a-home-upscaled-1080p.ppm", 1920, 1080);
            ui_render(buf, 1920, 1080, s, l);
            ppm("build/ui-en-0a-home-native-1080p.ppm", 1920, 1080);
            ui_render(buf, 1280, 720, s, l);
        }
    }
}
/* ORBIT_MOTION=1: a frame 60 ms into a glide (focus ring / list highlight), English only */
static void motion_mid(const char *tag, const char *name, UiState *s, UiLocal *l) {
    if (!getenv("ORBIT_MOTION") || strcmp(tag, "en"))
        return;
    char file[128];
    s->revision++;
    l->now += 1;
    ui_render(buf, 1280, 720, s, l); /* the change: glide starts */
    l->now += 60;
    ui_render(buf, 1280, 720, s, l);
    snprintf(file, sizeof(file), "build/motion-%s.ppm", name);
    ppm(file, 1280, 720);
}
static void set_row(UiState *s, UiLocal *l, int tab, int kind, int a, int b, int c) {
    UiRow rows[96];
    l->tab = tab;
    int n = ui_rows(s, tab, rows, 96);
    for (int i = 0; i < n; i++)
        if (rows[i].kind == kind && rows[i].a == a && rows[i].b == b && (kind != ROW_CHANNEL || rows[i].c == c)) {
            l->side = i;
            return;
        }
    l->side = 0;
}
int main(int argc, char **argv) {
    ui_set_blur(getenv("ORBIT_BLUR") != NULL);
    ui_set_motion(getenv("ORBIT_MOTION") != NULL);
    if (ui_init("assets/OrbitSans.ttf"))
        return 1;
    ui_set_timezone(60);
    if (argc > 1 && !strcmp(argv[1], "intro")) { /* the intro as a frame sequence, 25 fps */
        i18n_set(LANG_EN);
        for (int f = 0; f <= 100; f++) {
            ui_intro(buf, 1280, 720, f / 25.0f, ORBIT_VERSION);
            char file[64];
            snprintf(file, sizeof(file), "build/intro/f%03d.ppm", f);
            ppm(file, 1280, 720);
        }
        ui_close();
        return 0;
    }
    i18n_load_dir("lang"); /* 1.2: ru, uk, nb-NO and plural forms, as on the console */
    /* game covers: none in the repository (brief); put <TitleID>.cov files there to see them */
    ui_set_cover_dir("build/preview-covers");
    static const int shots[] = {LANG_DE, LANG_EN, LANG_FR, LANG_ES, LANG_IT, LANG_PT, LANG_RU, LANG_UK, LANG_NB, LANG_PL};
    char pic_me[33] = "", pic_mika[33] = "";
    mkdir("build/pics", 0700);
    make_pic(pic_me, 0x2b5cff, 0x9b4dff, 150, 110);
    make_pic(pic_mika, 0xff8a3d, 0x2bd4a0, 120, 90);
    char shot_pic[33] = "";
    make_shot(shot_pic);
    ui_set_pic_dir("build/pics");
    for (int si = 0; si < (int)(sizeof(shots) / sizeof(shots[0])); si++) {
        int lang = shots[si];
        if (i18n_unavailable(lang))
            continue;
        const char *tag = i18n_locale(lang)->id;
        i18n_set(lang);
        UiState *s = calloc(1, sizeof(*s));
        UiLocal *l = calloc(1, sizeof(*l));
        strcpy(s->username, "Alex");
        strcpy(s->oid, "PQ96-D2FM-5DBS");
        strcpy(s->friend_code, "EZB3C-R2AGP-9GGSD-DZDAQ");
        s->profile = 1;
        s->net = NET_INTERNET;
        s->me.color = 0;
        s->me.status = ST_ONLINE;
        strcpy(s->me.custom, "Ready for a race");
        strcpy(s->me.pic, pic_me);
        strcpy(s->me.bio, "Better nights start with friends.");
        strcpy(s->me.game, "Uncharted 2");
        s->me.created = (uint32_t)1794657600 - 86400 * 120;
        s->set.notify = 255;
        s->set.lang_auto = 1;
        strcpy(s->net_detail, T(T_NET_TUNNEL));
        strcpy(s->local_ip, "192.168.0.23");
        strcpy(s->tunnel, "bore.pub:28399");
        s->tunnel_online = 1;
        strcpy(s->server_id, "a12b34cd56ef7890");
        /* servers */
        UiGroup *g = server(s, "ORBIT GAMING", "Alex", 1, 0, 0);
        cat(g, "INFORMATION");
        cat(g, "COMMUNITY");
        cat(g, "VOICE CHANNELS");
        chan(g, "welcome", CH_TEXT, 0, 2);
        chan(g, "rules", CH_TEXT, 0, 1);
        chan(g, "announcements", CH_TEXT, 0, 3);
        UiChannel *gen = chan(g, "general", CH_TEXT, 1, 40);
        snprintf(gen->topic, sizeof(gen->topic), "Your PS3 crew. Your next great night.");
        chan(g, "ps3-games", CH_TEXT, 1, 12);
        chan(g, "screenshots", CH_TEXT, 1, 4);
        chan(g, "off-topic", CH_TEXT, 1, 7);
        UiChannel *v = chan(g, "General Voice", CH_VOICE, 2, 0);
        v->call = 2;
        chan(g, "Gaming Room", CH_VOICE, 2, 0);
        UiChannel *lounge = chan(g, "Private Lounge", CH_VOICE, 2, 0);
        lounge->view = 2;
        g->call = 2;
        g->ncall = 2;
        g->caller[0].ch = 7;
        g->caller[0].user = 1;
        snprintf(g->caller[0].name, 49, "Lena");
        g->caller[1].ch = 7;
        g->caller[1].user = 0;
        snprintf(g->caller[1].name, 49, "Alex");
        snprintf(g->desc, sizeof(g->desc), "Your place for game nights, trophy hunts and PS3 classics.");
        snprintf(g->welcome, sizeof(g->welcome), "Welcome! Read #rules, then say hello in #general.");
        UiGroup *g2 = server(s, "Racing Crew", "Jonas", 0, 3, 1);
        chan(g2, "general", CH_TEXT, -1, 5);
        chan(g2, "Voice Chat", CH_VOICE, -1, 0);
        g2->unread = 1;
        /* private chats */
        dm(s, "Lena", ST_ONLINE, 3, 0, 1);
        dm(s, "Mika", ST_AWAY, 4, 4, 0);
        dm(s, "Jonas", ST_OFFLINE, 1, 6, 0);
        s->unread_dm = 1;
        s->unread_server = 1;
        /* friends */
        friend(s, "Lena", FR_FRIENDS, ST_ONLINE, 3, 0, "Up for Gran Turismo");
        s->friends[s->friend_count - 1].plat = 2; /* 1.3 crossplay: Lena plays on a PS4 */
        friend(s, "Mika", FR_FRIENDS, ST_AWAY, 4, 4, "");
        s->friends[s->friend_count - 1].plat = 1;
        strcpy(s->friends[s->friend_count - 1].pic, pic_mika);
        friend(s, "Jonas", FR_FRIENDS, ST_OFFLINE, 1, 6, "");
        friend(s, "Sam", FR_INCOMING, ST_OFFLINE, 6, 2, "");
        s->requests = 1;
        note(s, N_FRIEND_REQUEST, "Sam sent you a friend request.", 300);
        note(s, N_DM, "Lena: Ready for a race tonight?", 120);
        note(s, N_MENTION, "Mika mentioned you: @Alex joining us tonight?", 60);
        /* chat in #general */
        s->selected = 0;
        s->channel = gen->id;
        msg(s, "Lena", 0, 3600, "Who's up for Gran Turismo 5 tonight?", 3);
        msg(s, "Mika", 0, 3000, "Count me in 🎮🔥 I'll bring the Racing Crew.", 4);
        UiMessage *m = &s->messages[1];
        m->react[0] = 3;
        m->react[1] = 1;
        msg(s, "Alex", 1, 1200, "I'm on at 8 - opening the voice channel.", 0);
        m = &s->messages[2];
        m->reply = 1;
        snprintf(m->rname, 49, "Lena");
        snprintf(m->rtext, 97, "Who's up for Gran Turismo 5 tonight?");
        m->flags = MF_EDITED;
        msg(s, "Alex", 1, 30, "See you in General Voice!", 0);
        s->messages[3].pending = 1;
        s->outbox_count = 1;
        /* voice call */
        s->call_state = CALL_ONLINE;
        s->call_count = 2;
        snprintf(s->call_name, sizeof(s->call_name), "ORBIT GAMING / General Voice");
        snprintf(s->call_people[0].name, 49, "Lena");
        s->call_people[0].speaking = 1;
        s->call_people[0].volume = 100;
        snprintf(s->call_people[1].name, 49, "Alex");
        s->call_people[1].self = 1;
        s->call_people[1].volume = 100;
        /* members of ORBIT GAMING */
        const char *mn[5] = {"Alex", "Lena", "Mika", "Jonas", "Sam"};
        int ms[5] = {ST_ONLINE, ST_ONLINE, ST_AWAY, ST_OFFLINE, ST_OFFLINE};
        int mr[5] = {1, 4, 8, 8, 8};
        for (int i = 0; i < 5; i++) {
            UiMember *x = &s->members[i];
            snprintf(x->name, 49, "%s", mn[i]);
            x->status = ms[i];
            x->roles = mr[i];
            x->color = i;
            x->owner = i == 0;
        }
        s->member_count = 5;
        s->members_group = g->id;
        s->members_link = g->link;

        /* ORBIT NEXT spotlight screens: example games (no real artwork - generated fallback tiles) */
        static OrbitGame games[7];
        const char *gt[7][2] = {{"BCES00141", "LittleBigPlanet"}, {"BLES01717", "Call of Duty: Black Ops II"},
                                {"BCES00569", "Gran Turismo 5"}, {"BCES00757", "Uncharted 2: Among Thieves"},
                                {"NPEB00001", "flOw"}, {"BLES00680", "Red Dead Redemption"},
                                {"BCES01175", "Uncharted 3: Drake's Deception"}};
        for (int i = 0; i < 7; i++) {
            memset(&games[i], 0, sizeof(games[i]));
            snprintf(games[i].id, sizeof(games[i].id), "%s", gt[i][0]);
            snprintf(games[i].title, sizeof(games[i].title), "%s", gt[i][1]);
            snprintf(games[i].cat, sizeof(games[i].cat), "HG");
            snprintf(games[i].icon, sizeof(games[i].icon), "build/preview-art/%s.png", gt[i][0]);
            games[i].mtime = (uint32_t)(1794657600 - i * 86400);
        }
        games[2].source = GAME_SRC_DISC;
        const char *bn[6] = {"ORBIT Official", "Racing Crew", "LittleBigPlanet Creators", "Black Ops II EU",
                             "Retro PS3 Night", "Trophy Hunters"};
        for (int i = 0; i < 6; i++) {
            UiBrowse *b = &s->browse[i];
            memset(b, 0, sizeof(*b));
            b->members = 40 - i * 5;
            b->color = i;
            b->icon = i % 3 ? 0 : 1;
            snprintf(b->name, sizeof(b->name), "%s", bn[i]);
            snprintf(b->host, sizeof(b->host), "%s", i ? "Jonas" : "ORBIT");
            snprintf(b->desc, sizeof(b->desc), "%s", "Game nights, voice chat and new friends for PS3 and PS4 players.");
            b->live = i != 3 && i != 5;
            b->online = b->live ? 9 - i : 0;
            b->member = i == 0;
            b->seen = (uint32_t)time(NULL) - (i == 5 ? 4 * 86400 : 600);
            b->plat = i == 1 || i == 4 ? 2 : 1; /* 1.3 crossplay: PS4-hosted communities too */
        }
        s->browse_count = 6;
        s->browse_state = 2;
        s->call_state = CALL_OFF;
        l->home_game = -1;
        ui_set_games(games + 2, 5, 0);
        set_row(s, l, TAB_HOME, ROW_ACTION, 0, 0, 0);
        shot(tag, "0a-home-spotlight", s, l);
        l->home_zone = HZ_STRIP;
        l->home_item = 1;
        motion_mid(tag, "home-ring", s, l);
        shot(tag, "0b-home-servers", s, l);
        l->home_zone = HZ_HERO;
        l->home_item = 0;
        int fc = s->friend_count;
        s->friend_count = 0;
        ui_set_games(NULL, 0, 0);
        shot(tag, "0c-home-new-user", s, l);
        s->friend_count = fc;
        ui_set_games(games, 7, 0);
        l->tab = TAB_DISCOVER;
        l->grid_focus = 1;
        shot(tag, "0d-discover", s, l);
        { /* 1.2: search + filter active */
            snprintf(s->dir_query, sizeof(s->dir_query), "race");
            s->dir_filter = DIR_F_LIVE;
            s->dir_total = s->browse_count;
            int keep = s->browse_count;
            s->browse_count = 2;
            l->grid_focus = 0;
            shot(tag, "0h-discover-search", s, l);
            s->browse_count = keep;
            s->dir_query[0] = 0;
            s->dir_filter = 0;
            l->grid_focus = 1;
        }
        s->browse_state = BROWSE_NO_CONNECTION;
        for (int i = 0; i < 6; i++)
            s->browse[i].live = 0;
        shot(tag, "0f-discover-saved-list", s, l);
        s->browse_count = 0;
        shot(tag, "0g-discover-no-connection", s, l);
        s->browse_count = 6;
        s->browse_state = BROWSE_DONE;
        l->tab = TAB_GAMES;
        l->grid_focus = 0;
        shot(tag, "0e-games", s, l);
        { /* 1.5.1: a PS4 title: square icon0.png (512x512) from appmeta, no box cover */
            OrbitGame p4[2] = {games[0], games[1]};
            snprintf(p4[0].id, sizeof(p4[0].id), "CUSA00001");
            snprintf(p4[0].title, sizeof(p4[0].title), "PS4 Test Game");
            snprintf(p4[0].cat, sizeof(p4[0].cat), "gd");
            snprintf(p4[0].icon, sizeof(p4[0].icon), "build/preview-art/ps4-square.png");
            ui_set_games(p4, 2, 0);
            shot(tag, "0i-games-ps4", s, l);
            ui_set_games(games, 7, 0);
        }
        ui_set_games(NULL, 0, 0);
        s->browse_count = 0;
        set_row(s, l, TAB_HOME, ROW_ACTION, 0, 0, 0);
        shot(tag, "1-home", s, l);
        s->call_state = CALL_ONLINE;
        set_row(s, l, TAB_SERVERS, ROW_CHANNEL, g->link, g->id, gen->id);
        shot(tag, "2-server-chat", s, l);
        s->typing_n = 2; /* 1.5.1: "... are typing" above the composer */
        snprintf(s->typing[0], sizeof(s->typing[0]), "Kim");
        snprintf(s->typing[1], sizeof(s->typing[1]), "ZORO");
        s->revision++;
        shot(tag, "2d-chat-typing", s, l);
        s->typing_n = 0;
        s->revision++;
        { /* 1.4: a screenshot in the chat, then full screen */
            UiState *pics = malloc(sizeof(*pics));
            *pics = *s;
            UiMessage *pm = &pics->messages[3];
            memset(pm, 0, sizeof(*pm));
            pm->id = 9;
            pm->color = 4;
            pm->time = 1794657600 - 20;
            snprintf(pm->name, sizeof(pm->name), "Mika");
            snprintf(pm->text, sizeof(pm->text), "%s", "New best lap on the coast track!");
            snprintf(pm->img, sizeof(pm->img), "%s", shot_pic);
            pics->call_state = CALL_OFF;
            pics->outbox_count = 0;
            shot(tag, "2b-chat-picture", pics, l);
            snprintf(l->img_view, sizeof(l->img_view), "%s", shot_pic);
            shot(tag, "2c-picture-full", pics, l);
            l->img_view[0] = 0;
            free(pics);
        }
        set_row(s, l, TAB_SERVERS, ROW_SERVER, g->link, g->id, 0);
        shot(tag, "3-server-overview", s, l);
        set_row(s, l, TAB_SERVERS, ROW_CHANNEL, g->link, g->id, 7);
        s->call_link = g->link, s->call_group = g->id, s->call_channel = 7;
        shot(tag, "4-voice-channel", s, l);
        set_row(s, l, TAB_FRIENDS, ROW_FRIEND, 0, 0, 0);
        shot(tag, "5-friend-profile", s, l);
        set_row(s, l, TAB_FRIENDS, ROW_ACTION, 2, 0, 0);
        motion_mid(tag, "side-highlight", s, l);
        shot(tag, "6-friend-code", s, l);
        set_row(s, l, TAB_MESSAGES, ROW_DM, s->groups[2].link, s->groups[2].id, 0);
        s->selected = 2;
        s->channel = 0;
        shot(tag, "7-messages", s, l);
        { /* 1.5.1: end-to-end encrypted friend chat: old messages, divider, one not encrypted */
            UiState *e = malloc(sizeof(*e));
            *e = *s;
            e->e2ee = 1;
            e->message_count = 0;
            e->call_state = CALL_OFF;
            e->outbox_count = 0;
            msg(e, "Lena", 0, 7200, "Hey, bist du heute Abend online?", 3);
            msg(e, "Alex", 1, 7100, "Klar, ab 20 Uhr!", 2);
            msg(e, "Lena", 0, 400, "Neue Version ist drauf :)", 3);
            msg(e, "Alex", 1, 300, "Bei mir auch, jetzt ist alles verschlüsselt.", 2);
            msg(e, "Lena", 0, 120, "Das hier kam von einer alten Version.", 3);
            e->messages[0].plain = e->messages[1].plain = e->messages[4].plain = 1;
            shot(tag, "7b-messages-e2ee", e, l);
            l->page = PAGE_NEWS; /* 1.5.1: What's new after an update */
            shot(tag, "0b-whats-new", e, l);
            l->page = PAGE_CHAT;
            /* 1.5.1: Friends -> X on a friend -> the private chat opens -> write */
            e->selected = -1;
            set_row(e, l, TAB_FRIENDS, ROW_FRIEND, 0, 0, 0);
            shot(tag, "20-friend-x", e, l);
            /* X: straight to Messages, the chat is still being made */
            e->fm_wait = 1;
            snprintf(e->fm_name, sizeof(e->fm_name), "%.48s", e->groups[2].name);
            set_row(e, l, TAB_MESSAGES, ROW_DM, e->groups[2].link, e->groups[2].id, 0);
            shot(tag, "20b-friend-x-wait", e, l);
            e->fm_wait = 0;
            e->selected = 2;
            e->channel = 0;
            set_row(e, l, TAB_MESSAGES, ROW_DM, e->groups[2].link, e->groups[2].id, 0);
            shot(tag, "21-friend-chat", e, l);
            l->kb_active = 1;
            l->kb_layout = i18n_keyboard(lang);
            l->kb_mode = 2;
            l->kb_max = 527;
            l->kb_row = 2;
            l->kb_col = 4;
            snprintf(l->kb_title, sizeof(l->kb_title), "%s", e->groups[2].name);
            snprintf(l->kb_text, sizeof(l->kb_text), "%s", "Bin in 5 Minuten online!");
            shot(tag, "22-friend-write", e, l);
            l->kb_active = 0;
            msg(e, "Alex", 1, 5, "Bin in 5 Minuten online!", 2);
            shot(tag, "23-friend-sent", e, l);
            free(e);
        }
        s->selected = 0;
        s->channel = gen->id;
        set_row(s, l, TAB_SERVERS, ROW_CHANNEL, g->link, g->id, gen->id);
        l->msg_mode = 1;
        l->msg_sel = 1;
        shot(tag, "8-message-mode", s, l);
        l->msg_mode = 0;
        /* list dialog: server settings */
        l->page = PAGE_LIST;
        snprintf(l->list_title, sizeof(l->list_title), "%s", T(T_M_SERVER_SETTINGS));
        const int keys[8] = {T_S_NAME, T_S_DESC, T_S_WELCOME, T_S_ICON, T_S_COLOR, T_S_PUBLIC, T_S_CHANNELS, T_S_ROLES};
        l->list_count = 8;
        for (int i = 0; i < 8; i++) {
            l->list[i].id = i;
            l->list[i].flags = i == 5 ? LI_CHECKED : 0;
            l->list[i].color = i == 4 ? 0x4f8cff : 0;
            snprintf(l->list[i].text, sizeof(l->list[i].text), "%s", T(keys[i]));
            snprintf(l->list[i].sub, sizeof(l->list[i].sub), "%s", i == 0 ? "ORBIT GAMING" : "");
        }
        l->list_focus = 6;
        shot(tag, "9-server-settings", s, l);
        if (getenv("ORBIT_TRANSITIONS") && !strcmp(tag, "en")) {
            render1080(tr_b, s, l); /* the dialog */
            l->page = PAGE_CHAT;
            render1080(tr_a, s, l); /* the server chat behind it */
            transition_frames("rise", TR_RISE);
            memcpy(tr_buf_swap, tr_a, sizeof(tr_a));
            memcpy(tr_a, tr_b, sizeof(tr_a));
            memcpy(tr_b, tr_buf_swap, sizeof(tr_a));
            transition_frames("drop", TR_DROP);
            set_row(s, l, TAB_HOME, ROW_ACTION, 0, 0, 0);
            render1080(tr_a, s, l);
            set_row(s, l, TAB_FRIENDS, ROW_FRIEND, 0, 0, 0);
            render1080(tr_b, s, l);
            transition_frames("slide", TR_SLIDE_LEFT);
            tr_shutdown();
            set_row(s, l, TAB_SERVERS, ROW_CHANNEL, g->link, g->id, gen->id);
            l->page = PAGE_LIST;
        }
        l->page = PAGE_CHAT;
        set_row(s, l, TAB_SETTINGS, ROW_SETTING, 1, 0, 0);
        shot(tag, "10-settings-language", s, l);
        set_row(s, l, TAB_SETTINGS, ROW_SETTING, 7, 0, 0);
        shot(tag, "10b-settings-about", s, l); /* About incl. the GameTDB credit */
        l->kb_active = 1;
        l->kb_layout = i18n_keyboard(lang);
        l->kb_mode = 2;
        l->kb_max = 768;
        l->kb_row = 2;
        l->kb_col = 9;
        snprintf(l->kb_title, sizeof(l->kb_title), "#general");
        snprintf(l->kb_text, sizeof(l->kb_text), "%s", lang == LANG_FR ? "Ça marche, à ce soir" : lang == LANG_ES ? "¡Mañana sí!" : lang == LANG_RU ? "До вечера!" : lang == LANG_UK ? "До вечора!" : lang == LANG_NB ? "Vi ses i kveld!" : "See you tonight!");
        shot(tag, "11-keyboard", s, l);
        l->kb_emoji = 1;
        l->kb_row = 0;
        l->kb_col = 4;
        shot(tag, "11b-keyboard-emoji", s, l);
        l->kb_emoji = 0;
        {
            static const char *partial[KB_COUNT] = {"Heute Abend zo", "See you to", "On joue ce so", "Nos vemos ma",
                                                    "Ci vediamo st", "Vamos jogar am", "Сегодня вечером иг", "Сьогодні ввечері гр",
                                                    "Vi ses i kv", "Do zobaczenia wiecz"};
            snprintf(l->kb_text, sizeof(l->kb_text), "%s", partial[i18n_keyboard(lang)]);
            l->kb_sugg_n = suggest_get(i18n_keyboard(lang), l->kb_text, l->kb_sugg);
            l->kb_row = -1;
            l->kb_col = 0;
            shot(tag, "11c-keyboard-suggest", s, l);
            l->kb_sugg_n = 0;
            l->kb_row = 1;
        }
        { /* 1.2: profile picture from the phone (QR code next to the list) */
            l->kb_active = 0;
            l->page = PAGE_LIST;
            snprintf(l->list_title, sizeof(l->list_title), "%s", T(T_PIC_PHONE));
            snprintf(l->qr, sizeof(l->qr), "http://192.168.178.31:8091/9f2c41d07ab35e6c18d2f04b7e95a3c1");
            TF(l->list_note, sizeof(l->list_note), T_PHONE_NOTE, "http://192.168.178.31:8091/…");
            l->list_count = 1;
            l->list[0].id = -1;
            l->list[0].flags = LI_DISABLED;
            l->list[0].color = 0;
            l->list[0].sub[0] = 0;
            snprintf(l->list[0].text, sizeof(l->list[0].text), "%s", T(T_PHONE_WAIT));
            l->list_focus = 0;
            l->list_top = 0;
            shot(tag, "12-phone-picture", s, l);
            l->qr[0] = 0;
            l->list_note[0] = 0;
            l->page = PAGE_CHAT;
        }
        { /* 1.2: Settings > About > Updates with a verified manifest (same items as list_build LK_UPDATE) */
            char t[200];
            l->page = PAGE_LIST;
            snprintf(l->list_title, sizeof(l->list_title), "%s", T(T_UPD_TITLE));
            l->list_count = 0;
#define PV_ITEM(ID, FLAGS, TEXT, SUB)                                                         \
    do {                                                                                     \
        __typeof__(l->list[0]) *it = &l->list[l->list_count++];                                        \
        memset(it, 0, sizeof(*it));                                                          \
        it->id = (ID);                                                                       \
        it->flags = (FLAGS);                                                                 \
        snprintf(it->text, sizeof(it->text), "%.*s", (int)sizeof(it->text) - 1, (TEXT));                                  \
        snprintf(it->sub, sizeof(it->sub), "%.*s", (int)sizeof(it->sub) - 1, (SUB) ? (const char *)(SUB) : "");        \
    } while (0)
            snprintf(t, sizeof(t), "ORBIT %s", ORBIT_VERSION);
            PV_ITEM(-1, LI_HEADER, t, NULL);
            PV_ITEM(1, 0, T(T_UPD_CHECK), NULL);
            TF(t, sizeof(t), T_UPD_AVAILABLE, "1.2.1");
            PV_ITEM(-1, LI_HEADER, t, NULL);
            TF(t, sizeof(t), T_UPD_DOWNLOAD, 9);
            PV_ITEM(2, 0, t, lang == LANG_DE ? "Schnellere Startseite · Fehlerbehebungen (Beispieltext)"
                                              : "Faster Home screen · bug fixes (example text)");
            PV_ITEM(4, LI_CHECKED, T(T_UPD_AUTO), T(T_UPD_AUTO_SUB));
#undef PV_ITEM
            snprintf(l->list_note, sizeof(l->list_note), "%s", T(T_UPD_NOTE));
            l->list_focus = 3;
            l->list_top = 0;
            shot(tag, "13-update-available", s, l);
            l->list_note[0] = 0;
            l->page = PAGE_CHAT;
            set_row(s, l, TAB_HOME, ROW_ACTION, 0, 0, 0);
            TF(s->status, sizeof(s->status), T_UPD_TOAST, "1.2.1");
            s->status_id = 900 + si;
            shot(tag, "13b-update-toast", s, l);
            s->status[0] = 0;
        }
        { /* 1.3: Settings > Privacy with Privacy Shield (same items as list_build LK_PRIVACY) */
            l->page = PAGE_LIST;
            snprintf(l->list_title, sizeof(l->list_title), "%s", T(T_SET_PRIVACY));
            l->list_count = 0;
#define PV_ITEM2(ID, FLAGS, TEXT, SUB)                                                        \
    do {                                                                                     \
        __typeof__(l->list[0]) *it = &l->list[l->list_count++];                              \
        memset(it, 0, sizeof(*it));                                                          \
        it->id = (ID);                                                                       \
        it->flags = (FLAGS);                                                                 \
        snprintf(it->text, sizeof(it->text), "%.*s", (int)sizeof(it->text) - 1, (TEXT));                                  \
        snprintf(it->sub, sizeof(it->sub), "%s", (SUB) ? (const char *)(SUB) : "");          \
    } while (0)
            PV_ITEM2(1, 0, T(T_PRIVACY_INVISIBLE), T(T_INVISIBLE_SUB));
            PV_ITEM2(2, 0, T(T_BLOCKED_PEOPLE), NULL);
            PV_ITEM2(5, LI_CHECKED, T(T_SHIELD), T(T_SHIELD_SUB));
            PV_ITEM2(3, LI_CHECKED, T(T_COVERS_ON), T(T_COVERS_ON_SUB));
            l->list_focus = 2;
            l->list_top = 0;
            shot(tag, "14-privacy-shield", s, l);
            /* 1.3: first-start question about official covers (main_ps3.c LK_COVER_ASK) */
            snprintf(l->list_title, sizeof(l->list_title), "%s", T(T_COVERS_ASK_TITLE));
            l->list_count = 0;
            PV_ITEM2(1, 0, T(T_COVERS_ASK_YES), T(T_COVERS_ASK_YES_SUB));
            PV_ITEM2(2, 0, T(T_COVERS_ASK_NO), T(T_COVERS_ASK_NO_SUB));
            snprintf(l->list_note, sizeof(l->list_note), "%s", T(T_COVERS_ASK_TEXT));
            l->list_focus = 0;
            shot(tag, "15-covers-question", s, l);
#undef PV_ITEM2
            l->list_note[0] = 0;
            l->page = PAGE_CHAT;
        }
        free(s);
        free(l);
        ui_set_theme(0); /* the other themes in the next language */
    }
    ui_close();
    return 0;
}

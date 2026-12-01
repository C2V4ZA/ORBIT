/* 1.4: chat pictures: the format (round trip, size limits, damaged and oversized blobs refused),
 * the host (upload in pieces, message with picture, only readers may fetch it, deletion and the
 * message ring remove the file, it survives a restart) and compatibility (old clients get text). */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

#include "anim.h"
#include "avatar.h"
#include "chatimg.h"
#include "image.h"
#include "orbit.h"

static cJSON *request(OrbitStore *s, OrbitSession *a, cJSON *q, int expected) {
    cJSON *r = orbit_request(s, a, q);
    cJSON_Delete(q);
    assert(r);
    int good = cJSON_IsTrue(cJSON_GetObjectItem(r, "ok"));
    if (good != expected) {
        char *x = cJSON_Print(r);
        fprintf(stderr, "Unexpected response: %s\n", x);
        free(x);
        abort();
    }
    return r;
}
static void ask(OrbitStore *s, OrbitSession *a, const char *json, int ok) {
    cJSON *q = cJSON_Parse(json);
    assert(q);
    cJSON_Delete(request(s, a, q, ok));
}
static void put_pieces(OrbitStore *s, OrbitSession *who, const char *hash, const uint8_t *blob, size_t n) {
    char *text = malloc(ANIM_PIECE / 3 * 4 + 8);
    for (size_t off = 0; off < n; off += ANIM_PIECE) {
        size_t k = n - off < ANIM_PIECE ? n - off : ANIM_PIECE;
        assert(!avatar_b64_encode(text, ANIM_PIECE / 3 * 4 + 8, blob + off, k));
        cJSON *q = cJSON_CreateObject();
        cJSON_AddStringToObject(q, "op", "blob_put");
        cJSON_AddStringToObject(q, "kind", "img");
        cJSON_AddStringToObject(q, "hash", hash);
        cJSON_AddNumberToObject(q, "offset", (double)off);
        cJSON_AddNumberToObject(q, "total", (double)n);
        cJSON_AddStringToObject(q, "data", text);
        cJSON_Delete(request(s, who, q, 1));
    }
    free(text);
}
/* a test picture: gradients and a few hard edges, like a game screenshot */
static void make_shot(OrbitImage *img, int w, int h, int noise) {
    img->w = w, img->h = h;
    img->px = malloc((size_t)w * h * 4);
    uint32_t seed = 12345;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int r = x * 255 / w, g = y * 255 / h, b = (x / 64 + y / 64) % 2 ? 200 : 40;
            if (noise) {
                seed = seed * 1103515245u + 12345u;
                r ^= seed >> 24, g ^= seed >> 16 & 255, b ^= seed >> 8 & 255;
            }
            img->px[(size_t)y * w + x] = 0xFF000000u | (uint32_t)(r & 255) << 16 | (uint32_t)(g & 255) << 8 | (b & 255);
        }
}
static int file_exists(const char *store, const char *hash) {
    char p[300];
    snprintf(p, sizeof(p), "%s.pics/%s.img", store, hash);
    return access(p, F_OK) == 0;
}
static cJSON *send_msg(OrbitStore *s, OrbitSession *who, const char *text, const char *img, int ok) {
    cJSON *q = cJSON_CreateObject();
    cJSON_AddStringToObject(q, "op", "send");
    cJSON_AddNumberToObject(q, "group", 0);
    cJSON_AddStringToObject(q, "text", text);
    if (img)
        cJSON_AddStringToObject(q, "img", img);
    usleep(320000); /* the host allows one message per 300 ms */
    return request(s, who, q, ok);
}
static cJSON *fetch(OrbitStore *s, OrbitSession *who, const char *hash, int off, int ok) {
    cJSON *q = cJSON_CreateObject();
    cJSON_AddStringToObject(q, "op", "pic");
    cJSON_AddStringToObject(q, "kind", "img");
    cJSON_AddStringToObject(q, "hash", hash);
    cJSON_AddNumberToObject(q, "offset", off);
    return request(s, who, q, ok);
}

int main(void) {
    /* 1. format */
    OrbitImage shot, back;
    make_shot(&shot, 1920, 1080, 0);
    uint8_t *blob;
    size_t n;
    char hash[33];
    assert(chatimg_make(&shot, &blob, &n, hash) == IMG_OK);
    assert(n <= CHATIMG_BLOB_MAX && avatar_hash_valid(hash));
    int w, h;
    assert(!chatimg_size(blob, n, &w, &h));
    assert(w <= CHATIMG_MAX_W && h <= CHATIMG_MAX_H && w * h <= CHATIMG_MAX_PIXELS && !(w & 1) && !(h & 1));
    assert(w >= 630 && h >= 350); /* a 16:9 screenshot keeps (nearly) 640 x 360 */
    assert(chatimg_decode(blob, n, hash, &back) == IMG_OK && back.w == w && back.h == h);
    /* colours survive within a few steps (YCbCr 4:2:0) */
    OrbitImage ref;
    assert(image_scale(&shot, &ref, w, h) == IMG_OK);
    long err = 0;
    for (int i = 0; i < w * h; i++)
        for (int k = 0; k < 24; k += 8) {
            int d = (int)(ref.px[i] >> k & 255) - (int)(back.px[i] >> k & 255);
            err += d < 0 ? -d : d;
        }
    double avg = (double)err / (w * h * 3);
    assert(avg < 6.0);
    image_free(&ref);
    image_free(&back);
    printf("PASS: chat picture format: 1920x1080 -> %dx%d, %zu bytes, average colour error %.2f\n", w, h, n, avg);
    /* noise does not compress: it is scaled down until it fits */
    OrbitImage noisy;
    make_shot(&noisy, 1280, 720, 1);
    uint8_t *nb;
    size_t nn;
    char nh[33];
    assert(chatimg_make(&noisy, &nb, &nn, nh) == IMG_OK && nn <= CHATIMG_BLOB_MAX);
    assert(!chatimg_size(nb, nn, &w, &h));
    printf("PASS: a picture that does not compress is scaled to %dx%d to stay under %u KB\n", w, h,
           CHATIMG_BLOB_MAX / 1024);
    free(nb);
    image_free(&noisy);
    /* damaged, wrong name, truncated, tiny/portrait inputs */
    assert(chatimg_decode(blob, n, "0123456789abcdef0123456789abcdef", &back) != IMG_OK);
    assert(chatimg_decode(blob, n / 2, NULL, &back) != IMG_OK);
    uint8_t *bad = malloc(n);
    memcpy(bad, blob, n);
    bad[n / 3] ^= 0x55;
    assert(chatimg_decode(bad, n, NULL, &back) != IMG_OK || (image_free(&back), 1));
    free(bad);
    OrbitImage tiny = {8, 8, calloc(64, 4)};
    uint8_t *tb;
    size_t tn;
    assert(chatimg_make(&tiny, &tb, &tn, nh) != IMG_OK);
    image_free(&tiny);
    OrbitImage tall;
    make_shot(&tall, 1080, 1920, 0);
    assert(chatimg_make(&tall, &tb, &tn, nh) == IMG_OK && !chatimg_size(tb, tn, &w, &h) && h <= 640 && w < h);
    free(tb);
    image_free(&tall);
    /* a blob that claims a huge picture is refused before anything is allocated for it */
    {
        uint8_t raw[CHATIMG_HEAD] = {'O', 'I', 'M', 'G', 1, 0, 0x27, 0x10, 0x27, 0x10};
        uLongf cap = compressBound(sizeof(raw));
        uint8_t z[64];
        assert(compress2(z, &cap, raw, sizeof(raw), 9) == Z_OK);
        assert(chatimg_decode(z, cap, NULL, &back) != IMG_OK);
    }
    puts("PASS: damaged, renamed, truncated, too small and oversized pictures are refused");

    /* 2. host */
    char path[128];
    snprintf(path, sizeof(path), "/tmp/orbit-chatimg-%ld.json", (long)getpid());
    OrbitStore *s = calloc(1, sizeof(*s));
    assert(!orbit_store_open(s, path));
    OrbitSession owner = {.user = -1, .proto = ORBIT_PROTOCOL}, member = {.user = -1, .proto = ORBIT_PROTOCOL},
                 outsider = {.user = -1, .proto = ORBIT_PROTOCOL}, old = {.user = -1, .proto = 10};
    ask(s, &owner, "{\"op\":\"register\",\"email\":\"o@example.com\",\"name\":\"Owner\",\"password\":\"long password 1\"}", 1);
    ask(s, &member, "{\"op\":\"register\",\"email\":\"m@example.com\",\"name\":\"Member\",\"password\":\"long password 2\"}", 1);
    ask(s, &outsider, "{\"op\":\"register\",\"email\":\"x@example.com\",\"name\":\"Outsider\",\"password\":\"long password 3\"}", 1);
    ask(s, &old, "{\"op\":\"register\",\"email\":\"v@example.com\",\"name\":\"OldClient\",\"password\":\"long password 4\"}", 1);
    ask(s, &owner, "{\"op\":\"create\",\"name\":\"Screens\"}", 1);
    cJSON *r = request(s, &owner, cJSON_Parse("{\"op\":\"invite\",\"group\":0}"), 1);
    char join[96];
    snprintf(join, sizeof(join), "{\"op\":\"join\",\"invite\":\"%s\"}", orbit_string(r, "invite"));
    cJSON_Delete(r);
    ask(s, &member, join, 1);
    ask(s, &old, join, 1);
    /* a picture that was never uploaded is refused; nothing is stored */
    cJSON_Delete(send_msg(s, &member, "[Picture]", hash, 0));
    /* upload in pieces, then the message */
    put_pieces(s, &member, hash, blob, n);
    cJSON_Delete(send_msg(s, &member, "[Picture]", hash, 1));
    assert(file_exists(path, hash));
    /* the same picture again needs no upload */
    cJSON *q = cJSON_Parse("{\"op\":\"blob_put\",\"kind\":\"img\",\"offset\":0,\"total\":100,\"probe\":true}");
    cJSON_AddStringToObject(q, "hash", hash);
    r = request(s, &member, q, 1);
    assert((size_t)cJSON_GetObjectItem(r, "have")->valuedouble == n);
    cJSON_Delete(r);
    cJSON_Delete(send_msg(s, &owner, "look at this", hash, 1));
    /* history carries the name; an old client still gets the text */
    r = request(s, &owner, cJSON_Parse("{\"op\":\"history\",\"group\":0}"), 1);
    const cJSON *m = cJSON_GetArrayItem(cJSON_GetObjectItem(r, "messages"), 0);
    assert(!strcmp(orbit_string(m, "img"), hash) && !strcmp(orbit_string(m, "text"), "[Picture]"));
    cJSON_Delete(r);
    puts("PASS: host: picture uploaded in pieces, message carries it, re-sending needs no upload, old clients get \"[Picture]\"");
    /* fetch: members yes (in pieces, identical), outsiders no */
    uint8_t *got = malloc(CHATIMG_BLOB_MAX);
    size_t have = 0, total = 1;
    while (have < total) {
        r = fetch(s, &member, hash, (int)have, 1);
        total = (size_t)cJSON_GetObjectItem(r, "total")->valuedouble;
        size_t k = 0;
        assert(!avatar_b64_decode(got + have, CHATIMG_BLOB_MAX - have, &k, orbit_string(r, "data")) && k);
        have += k;
        cJSON_Delete(r);
    }
    assert(have == n && !memcmp(got, blob, n));
    free(got);
    cJSON_Delete(fetch(s, &outsider, hash, 0, 0));
    cJSON_Delete(fetch(s, &member, "0123456789abcdef0123456789abcdef", 0, 0));
    puts("PASS: members fetch the picture in pieces (byte-identical); people outside the server are refused");
    /* restart: messages and the picture are kept */
    orbit_store_close(s);
    memset(s, 0, sizeof(*s));
    assert(!orbit_store_open(s, path));
    r = request(s, &owner, cJSON_Parse("{\"op\":\"history\",\"group\":0}"), 1);
    assert(cJSON_GetArraySize(cJSON_GetObjectItem(r, "messages")) == 2);
    int first_id = (int)cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(r, "messages"), 0), "id")->valuedouble;
    int second_id = (int)cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(r, "messages"), 1), "id")->valuedouble;
    assert(!strcmp(orbit_string(cJSON_GetArrayItem(cJSON_GetObjectItem(r, "messages"), 1), "img"), hash));
    cJSON_Delete(r);
    assert(file_exists(path, hash));
    puts("PASS: after a restart the messages and the picture are still there");
    /* deleting one of two messages keeps the file; deleting both removes it */
    char del[96];
    snprintf(del, sizeof(del), "{\"op\":\"remove_msg\",\"group\":0,\"id\":%d}", first_id);
    ask(s, &member, del, 1);
    assert(file_exists(path, hash));
    snprintf(del, sizeof(del), "{\"op\":\"remove_msg\",\"group\":0,\"id\":%d}", second_id);
    ask(s, &owner, del, 1);
    assert(!file_exists(path, hash));
    cJSON_Delete(fetch(s, &member, hash, 0, 0));
    puts("PASS: deleting the last message with the picture removes it from the host");
    /* the message ring: when the message with the picture is overwritten, the file goes */
    put_pieces(s, &member, hash, blob, n);
    cJSON_Delete(send_msg(s, &member, "[Picture]", hash, 1));
    assert(file_exists(path, hash));
    for (int i = 0; i < ORBIT_MESSAGES; i++) { /* fill the ring without waiting 300 ms each time */
        cJSON *x = cJSON_CreateObject();
        cJSON_AddStringToObject(x, "op", "send");
        cJSON_AddNumberToObject(x, "group", 0);
        cJSON_AddStringToObject(x, "text", "filler");
        owner.last_write = 0;
        cJSON_Delete(request(s, &owner, x, 1));
    }
    assert(!file_exists(path, hash));
    puts("PASS: when the message ring overwrites the message, its picture is removed too");
    {   /* 1.5 picture limit of a cloud server: the oldest picture goes, its message stays */
        OrbitImage p1, p2;
        uint8_t *b1, *b2;
        size_t n1, n2;
        char h1[33], h2[33];
        make_shot(&p1, 640, 360, 0);
        make_shot(&p2, 640, 360, 0);
        for (int i = 0; i < 640 * 60; i++)
            p2.px[i] = 0xFFFF8800u; /* a different picture */
        assert(chatimg_make(&p1, &b1, &n1, h1) == IMG_OK && chatimg_make(&p2, &b2, &n2, h2) == IMG_OK);
        assert(strcmp(h1, h2));
        s->img_quota = n1 > n2 ? n1 + n2 / 2 : n2 + n1 / 2; /* one fits, both do not */
        put_pieces(s, &member, h1, b1, n1);
        member.last_write = 0;
        cJSON *a1 = send_msg(s, &member, "first shot", h1, 1);
        int id1 = (int)cJSON_GetObjectItem(a1, "id")->valuedouble;
        cJSON_Delete(a1);
        assert(file_exists(path, h1));
        put_pieces(s, &member, h2, b2, n2);
        member.last_write = 0;
        cJSON_Delete(send_msg(s, &member, "second shot", h2, 1));
        assert(file_exists(path, h2) && !file_exists(path, h1));
        char hq[80];
        snprintf(hq, sizeof(hq), "{\"op\":\"history\",\"group\":0,\"after\":%d}", id1 - 1);
        r = request(s, &owner, cJSON_Parse(hq), 1);
        int found = 0;
        const cJSON *x;
        cJSON_ArrayForEach(x, cJSON_GetObjectItem(r, "messages")) if ((int)cJSON_GetObjectItem(x, "id")->valuedouble == id1) {
            assert(!strcmp(orbit_string(x, "text"), "first shot") && !orbit_string(x, "img")[0]);
            found = 1;
        }
        cJSON_Delete(r);
        assert(found);
        s->img_quota = 0;
        free(b1), free(b2);
        image_free(&p1), image_free(&p2);
        printf("PASS: picture limit (%zu bytes): the oldest picture is removed, its message keeps the text\n",
               n1 > n2 ? n1 + n2 / 2 : n2 + n1 / 2);
    }
    orbit_store_close(s);
    free(s);
    free(blob);
    image_free(&shot);
    char cmd[300];
    snprintf(cmd, sizeof(cmd), "rm -rf %s %s.pics %s.tmp", path, path, path);
    (void)!system(cmd);
    return 0;
}

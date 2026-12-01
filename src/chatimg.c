/* ORBIT 1.4: pictures in chat, see include/chatimg.h */
#include "chatimg.h"
#include "avatar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <zlib.h>

static uint8_t clamp8(int v) {
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}
static size_t raw_size(int w, int h) {
    return (size_t)CHATIMG_HEAD + (size_t)w * h + 2 * (size_t)(w / 2) * (h / 2);
}
/* scaled picture -> raw planes (already delta-filtered) */
static uint8_t *encode_raw(const OrbitImage *s, size_t *rn) {
    int w = s->w, h = s->h, cw = w / 2, ch = h / 2;
    size_t n = raw_size(w, h);
    uint8_t *r = malloc(n);
    if (!r)
        return NULL;
    memcpy(r, "OIMG", 4);
    r[4] = 1;
    r[5] = 0;
    r[6] = (uint8_t)(w >> 8), r[7] = (uint8_t)w, r[8] = (uint8_t)(h >> 8), r[9] = (uint8_t)h;
    uint8_t *Y = r + CHATIMG_HEAD, *U = Y + (size_t)w * h, *V = U + (size_t)cw * ch;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t p = s->px[(size_t)y * w + x];
            int R = p >> 16 & 255, G = p >> 8 & 255, B = p & 255;
            Y[(size_t)y * w + x] = clamp8((77 * R + 150 * G + 29 * B + 128) >> 8);
        }
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++) {
            int R = 0, G = 0, B = 0;
            for (int k = 0; k < 4; k++) {
                uint32_t p = s->px[(size_t)(2 * y + (k >> 1)) * w + 2 * x + (k & 1)];
                R += p >> 16 & 255, G += p >> 8 & 255, B += p & 255;
            }
            R = (R + 2) / 4, G = (G + 2) / 4, B = (B + 2) / 4;
            U[(size_t)y * cw + x] = clamp8(((-43 * R - 85 * G + 128 * B + 128) >> 8) + 128);
            V[(size_t)y * cw + x] = clamp8(((128 * R - 107 * G - 21 * B + 128) >> 8) + 128);
        }
    /* left-neighbour differences, right to left so every row stays reversible */
    uint8_t *planes[3] = {Y, U, V};
    int pw[3] = {w, cw, cw}, ph[3] = {h, ch, ch};
    for (int k = 0; k < 3; k++)
        for (int y = 0; y < ph[k]; y++) {
            uint8_t *row = planes[k] + (size_t)y * pw[k];
            for (int x = pw[k] - 1; x > 0; x--)
                row[x] = (uint8_t)(row[x] - row[x - 1]);
        }
    *rn = n;
    return r;
}
int chatimg_make(const OrbitImage *img, uint8_t **blob, size_t *n, char hash[33]) {
    *blob = NULL;
    *n = 0;
    if (!img || !img->px || img->w < 16 || img->h < 16)
        return IMG_E_ARG;
    double f = 1.0;
    if (img->w * f > CHATIMG_MAX_W)
        f = (double)CHATIMG_MAX_W / img->w;
    if (img->h * f > CHATIMG_MAX_H)
        f = (double)CHATIMG_MAX_H / img->h;
    if ((double)img->w * img->h * f * f > CHATIMG_MAX_PIXELS) {
        double g = 1.0;
        while ((double)img->w * img->h * f * f * g * g > CHATIMG_MAX_PIXELS)
            g *= 0.99;
        f *= g;
    }
    for (int round = 0; round < 12; round++, f *= 0.8) {
        int w = (int)(img->w * f) & ~1, h = (int)(img->h * f) & ~1;
        if (w < 16 || h < 16)
            return IMG_E_LIMIT;
        OrbitImage s;
        memset(&s, 0, sizeof(s));
        int rc = image_scale(img, &s, w, h);
        if (rc != IMG_OK)
            return rc;
        size_t rn = 0;
        uint8_t *raw = encode_raw(&s, &rn);
        image_free(&s);
        if (!raw)
            return IMG_E_MEMORY;
        uLongf cap = compressBound((uLong)rn);
        uint8_t *z = malloc(cap);
        if (!z || compress2(z, &cap, raw, (uLong)rn, 9) != Z_OK) {
            free(z);
            free(raw);
            return IMG_E_MEMORY;
        }
        free(raw);
        if (cap <= CHATIMG_BLOB_MAX) {
            *blob = z;
            *n = cap;
            avatar_hash(z, cap, hash);
            return IMG_OK;
        }
        free(z);
    }
    return IMG_E_LIMIT;
}
static int read_head(const uint8_t *blob, size_t n, uint8_t head[CHATIMG_HEAD], z_stream *z) {
    memset(z, 0, sizeof(*z));
    if (!blob || n < 8 || n > CHATIMG_BLOB_MAX || inflateInit(z) != Z_OK)
        return -1;
    z->next_in = (Bytef *)blob;
    z->avail_in = (uInt)n;
    z->next_out = head;
    z->avail_out = CHATIMG_HEAD;
    int rc = inflate(z, Z_SYNC_FLUSH);
    int w = head[6] << 8 | head[7], h = head[8] << 8 | head[9];
    if ((rc != Z_OK && rc != Z_STREAM_END) || z->avail_out || memcmp(head, "OIMG", 4) || head[4] != 1 ||
        w < 16 || h < 16 || w > CHATIMG_MAX_W || h > CHATIMG_MAX_H || (w & 1) || (h & 1) ||
        w * h > CHATIMG_MAX_PIXELS) {
        inflateEnd(z);
        return -1;
    }
    return rc == Z_STREAM_END ? 1 : 0;
}
int chatimg_size(const uint8_t *blob, size_t n, int *w, int *h) {
    uint8_t head[CHATIMG_HEAD];
    z_stream z;
    if (read_head(blob, n, head, &z) < 0)
        return -1;
    inflateEnd(&z);
    *w = head[6] << 8 | head[7];
    *h = head[8] << 8 | head[9];
    return 0;
}
int chatimg_decode(const uint8_t *blob, size_t n, const char *hash, OrbitImage *out) {
    memset(out, 0, sizeof(*out));
    if (hash) {
        char h[33];
        if (!blob || !n || n > CHATIMG_BLOB_MAX)
            return IMG_E_ARG;
        avatar_hash(blob, n, h);
        if (strcmp(h, hash))
            return IMG_E_DATA;
    }
    uint8_t head[CHATIMG_HEAD];
    z_stream z;
    int ended = read_head(blob, n, head, &z);
    if (ended < 0)
        return IMG_E_FORMAT;
    int w = head[6] << 8 | head[7], h = head[8] << 8 | head[9], cw = w / 2, ch = h / 2;
    size_t rest = raw_size(w, h) - CHATIMG_HEAD;
    uint8_t *body = malloc(rest + 1);
    if (!body || ended) {
        free(body);
        inflateEnd(&z);
        return body ? IMG_E_DATA : IMG_E_MEMORY;
    }
    z.next_out = body;
    z.avail_out = (uInt)(rest + 1); /* one extra byte: more data than announced is an error */
    int rc = inflate(&z, Z_FINISH);
    size_t got = rest + 1 - z.avail_out;
    int left = z.avail_in;
    inflateEnd(&z);
    if (rc != Z_STREAM_END || got != rest || left) {
        free(body);
        return IMG_E_DATA;
    }
    uint8_t *Y = body, *U = Y + (size_t)w * h, *V = U + (size_t)cw * ch;
    uint8_t *planes[3] = {Y, U, V};
    int pw[3] = {w, cw, cw}, ph[3] = {h, ch, ch};
    for (int k = 0; k < 3; k++)
        for (int y = 0; y < ph[k]; y++) {
            uint8_t *row = planes[k] + (size_t)y * pw[k];
            for (int x = 1; x < pw[k]; x++)
                row[x] = (uint8_t)(row[x] + row[x - 1]);
        }
    out->px = malloc((size_t)w * h * 4);
    if (!out->px) {
        free(body);
        return IMG_E_MEMORY;
    }
    out->w = w, out->h = h;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int L = Y[(size_t)y * w + x], cb = U[(size_t)(y / 2) * cw + x / 2] - 128,
                cr = V[(size_t)(y / 2) * cw + x / 2] - 128;
            int R = L + ((359 * cr + 128) >> 8), G = L - ((88 * cb + 183 * cr + 128) >> 8),
                B = L + ((454 * cb + 128) >> 8);
            out->px[(size_t)y * w + x] = 0xFF000000u | (uint32_t)clamp8(R) << 16 | (uint32_t)clamp8(G) << 8 | clamp8(B);
        }
    free(body);
    return IMG_OK;
}
static void path_of(char *out, size_t cap, const char *dir, const char *hash) {
    snprintf(out, cap, "%s/%s.img", dir, hash);
}
int chatimg_save(const char *dir, const char *hash, const uint8_t *blob, size_t n) {
    if (!avatar_hash_valid(hash) || !n || n > CHATIMG_BLOB_MAX)
        return -1;
    char path[600], tmp[610];
    mkdir(dir, 0700);
    path_of(path, sizeof(path), dir, hash);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return -1;
    int ok = fwrite(blob, 1, n, f) == n;
    if (fclose(f) || !ok) {
        remove(tmp);
        return -1;
    }
    remove(path); /* the PS3 never replaces an existing file with rename() */
    return rename(tmp, path) ? -1 : 0;
}
int chatimg_load(const char *dir, const char *hash, uint8_t **blob, size_t *n) {
    *blob = NULL;
    if (!avatar_hash_valid(hash))
        return -1;
    char path[600];
    path_of(path, sizeof(path), dir, hash);
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    uint8_t *b = malloc(CHATIMG_BLOB_MAX + 1);
    size_t got = b ? fread(b, 1, CHATIMG_BLOB_MAX + 1, f) : 0;
    fclose(f);
    char h[33];
    if (!got || got > CHATIMG_BLOB_MAX) {
        free(b);
        return -1;
    }
    avatar_hash(b, got, h);
    if (strcmp(h, hash)) { /* damaged file */
        free(b);
        return -1;
    }
    *blob = b;
    *n = got;
    return 0;
}
int chatimg_exists(const char *dir, const char *hash) {
    if (!avatar_hash_valid(hash))
        return 0;
    char path[600];
    path_of(path, sizeof(path), dir, hash);
    FILE *f = fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

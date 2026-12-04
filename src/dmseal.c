/* 1.5.1: end-to-end encryption of 1:1 private chats (include/dmseal.h, docs/next/E2EE.md) */
#include "dmseal.h"

#include <string.h>

#include "../vendor/monocypher.h"

static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int b64_encode(char *out, size_t cap, const uint8_t *in, size_t n) {
    if ((n + 2) / 3 * 4 + 1 > cap)
        return -1;
    size_t o = 0;
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16 | (i + 1 < n ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
        out[o++] = b64[v >> 18 & 63];
        out[o++] = b64[v >> 12 & 63];
        out[o++] = i + 1 < n ? b64[v >> 6 & 63] : '=';
        out[o++] = i + 2 < n ? b64[v & 63] : '=';
    }
    out[o] = 0;
    return 0;
}
static int b64_value(char c) {
    const char *p = c ? strchr(b64, c) : NULL;
    return p ? (int)(p - b64) : -1;
}
/* strict: length a multiple of 4, padding only at the end */
static int b64_decode(uint8_t *out, size_t cap, size_t *n, const char *in) {
    size_t len = strlen(in), o = 0;
    if (!len || len % 4)
        return -1;
    for (size_t i = 0; i < len; i += 4) {
        int pad = 0;
        uint32_t v = 0;
        for (int k = 0; k < 4; k++) {
            char c = in[i + k];
            if (c == '=' && i + 4 == len && k >= 2 && (k == 3 || in[i + 3] == '=')) {
                pad++;
                v <<= 6;
                continue;
            }
            int d = b64_value(c);
            if (d < 0 || pad)
                return -1;
            v = v << 6 | (uint32_t)d;
        }
        for (int k = 0; k < 3 - pad; k++) {
            if (o >= cap)
                return -1;
            out[o++] = (uint8_t)(v >> (16 - 8 * k));
        }
    }
    *n = o;
    return 0;
}

int dmseal_key(uint8_t key[32], const uint8_t own_secret[64], const uint8_t own_pub[32],
               const uint8_t friend_pub[32]) {
    uint8_t h[64], xs[32], xp[32], shared[32];
    crypto_blake2b(h, 64, own_secret, 32); /* own_secret = seed || public key (Monocypher) */
    memcpy(xs, h, 32);
    crypto_eddsa_to_x25519(xp, friend_pub);
    crypto_x25519(shared, xs, xp);
    uint8_t zero[32] = {0};
    int bad = crypto_verify32(shared, zero) == 0;
    /* both sides hash the two Orbit IDs in the same order */
    const uint8_t *lo = memcmp(own_pub, friend_pub, 32) < 0 ? own_pub : friend_pub;
    const uint8_t *hi = lo == own_pub ? friend_pub : own_pub;
    uint8_t info[14 + 64];
    memcpy(info, "ORBIT-DM-E2EE1", 14);
    memcpy(info + 14, lo, 32);
    memcpy(info + 46, hi, 32);
    crypto_blake2b_keyed(key, 32, shared, 32, info, sizeof(info));
    crypto_wipe(h, sizeof(h));
    crypto_wipe(xs, sizeof(xs));
    crypto_wipe(shared, sizeof(shared));
    if (bad)
        crypto_wipe(key, 32);
    return bad ? -1 : 0;
}

int dmseal_is(const char *text) {
    return text && !strncmp(text, DMSEAL_PREFIX, DMSEAL_PREFIX_LEN);
}

static void make_ad(uint8_t ad[13 + 32], const uint8_t author_pub[32]) {
    memcpy(ad, "ORBIT-DM-MSG1", 13);
    memcpy(ad + 13, author_pub, 32);
}

int dmseal_seal(char *out, size_t cap, const uint8_t key[32], const uint8_t author_pub[32], const char *text,
                const uint8_t nonce[24]) {
    size_t n = text ? strlen(text) : 0;
    if (!n || n > DMSEAL_MAX_TEXT || cap < DMSEAL_PREFIX_LEN + 1)
        return -1;
    uint8_t raw[24 + 16 + DMSEAL_MAX_TEXT], ad[45];
    make_ad(ad, author_pub);
    memcpy(raw, nonce, 24);
    crypto_aead_lock(raw + 40, raw + 24, key, nonce, ad, sizeof(ad), (const uint8_t *)text, n);
    memcpy(out, DMSEAL_PREFIX, DMSEAL_PREFIX_LEN);
    int rc = b64_encode(out + DMSEAL_PREFIX_LEN, cap - DMSEAL_PREFIX_LEN, raw, 40 + n);
    crypto_wipe(raw, sizeof(raw));
    if (rc || strlen(out) > DMSEAL_WIRE_MAX) {
        out[0] = 0;
        return -1;
    }
    return 0;
}

int dmseal_open(char *out, size_t cap, const uint8_t key[32], const uint8_t author_pub[32], const char *wire) {
    if (cap)
        out[0] = 0;
    if (!dmseal_is(wire))
        return -1;
    uint8_t raw[24 + 16 + DMSEAL_MAX_TEXT + 3], ad[45];
    size_t n = 0;
    if (strlen(wire) > DMSEAL_WIRE_MAX || b64_decode(raw, sizeof(raw), &n, wire + DMSEAL_PREFIX_LEN) || n <= 40 ||
        n - 40 > DMSEAL_MAX_TEXT || n - 40 >= cap)
        return -2;
    make_ad(ad, author_pub);
    if (crypto_aead_unlock((uint8_t *)out, raw + 24, key, raw, ad, sizeof(ad), raw + 40, n - 40)) {
        crypto_wipe(out, n - 40);
        out[0] = 0;
        return -2;
    }
    out[n - 40] = 0;
    if (memchr(out, 0, n - 40)) { /* a text never holds a zero byte */
        crypto_wipe(out, n - 40);
        out[0] = 0;
        return -2;
    }
    return 0;
}

size_t dmseal_split(const char *text, size_t max) {
    size_t n = strlen(text);
    if (n <= max)
        return n;
    n = max;
    while (n && ((unsigned char)text[n] & 0xC0) == 0x80) /* never inside a UTF-8 character */
        n--;
    return n;
}

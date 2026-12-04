/* 1.5.1: end-to-end encryption of 1:1 private chats (include/dmseal.h) */
#include "dmseal.h"
#include "../vendor/monocypher.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void identity(uint8_t secret[64], uint8_t pub[32], uint8_t fill) {
    uint8_t seed[32];
    memset(seed, fill, sizeof(seed));
    crypto_eddsa_key_pair(secret, pub, seed);
}
static int all_b64(const char *s) {
    for (; *s; s++)
        if (!strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=", *s))
            return 0;
    return 1;
}

int main(void) {
    uint8_t sa[64], pa[32], sb[64], pb[32], sc[64], pc[32];
    identity(sa, pa, 1);
    identity(sb, pb, 2);
    identity(sc, pc, 3);

    /* both friends get the same key; a third person gets another one */
    uint8_t kab[32], kba[32], kac[32], kcb[32];
    assert(!dmseal_key(kab, sa, pa, pb));
    assert(!dmseal_key(kba, sb, pb, pa));
    assert(!memcmp(kab, kba, 32));
    assert(!dmseal_key(kac, sa, pa, pc));
    assert(!dmseal_key(kcb, sc, pc, pb));
    assert(memcmp(kab, kac, 32) && memcmp(kab, kcb, 32));
    /* a low-order public key (all zeros converts to a point that gives a zero secret) is refused */
    uint8_t zero_pub[32] = {0}, kz[32];
    assert(dmseal_key(kz, sa, pa, zero_pub) == -1);
    puts("PASS: both friends compute the same chat key, other pairs and bad keys do not");

    /* round trip; the host sees only base64 after the lock prefix, no plaintext */
    uint8_t nonce[24];
    memset(nonce, 7, sizeof(nonce));
    const char *text = "Treffen wir uns heute um 20 Uhr? Grüße 👋";
    char wire[DMSEAL_WIRE_MAX + 1], back[DMSEAL_MAX_TEXT + 1];
    assert(!dmseal_seal(wire, sizeof(wire), kab, pa, text, nonce));
    assert(dmseal_is(wire) && all_b64(wire + DMSEAL_PREFIX_LEN));
    assert(!strstr(wire, "Treffen") && !strstr(wire, "20 Uhr"));
    assert(!dmseal_open(back, sizeof(back), kba, pa, wire) && !strcmp(back, text));
    puts("PASS: a message is sealed and opened by the friend; the wire text holds no plaintext");

    /* the author is authenticated: the host cannot pass A's message off as B's */
    assert(dmseal_open(back, sizeof(back), kba, pb, wire) == -2 && !back[0]);
    /* a third person (or a host with another key) cannot open it */
    assert(dmseal_open(back, sizeof(back), kac, pa, wire) == -2);
    /* every single changed character is detected (and never crashes) */
    size_t wl = strlen(wire);
    for (size_t i = DMSEAL_PREFIX_LEN; i < wl; i++) {
        char t[sizeof(wire)];
        memcpy(t, wire, wl + 1);
        t[i] = t[i] == 'A' ? 'B' : 'A';
        assert(dmseal_open(back, sizeof(back), kba, pa, t) == -2);
    }
    /* cut short, padding games, garbage */
    for (size_t cut = DMSEAL_PREFIX_LEN; cut < wl; cut++) {
        char t[sizeof(wire)];
        memcpy(t, wire, cut);
        t[cut] = 0;
        assert(dmseal_open(back, sizeof(back), kba, pa, t) == -2);
    }
    assert(dmseal_open(back, sizeof(back), kba, pa, DMSEAL_PREFIX "====") == -2);
    assert(dmseal_open(back, sizeof(back), kba, pa, DMSEAL_PREFIX "A=AA") == -2);
    assert(dmseal_open(back, sizeof(back), kba, pa, DMSEAL_PREFIX "not base64!") == -2);
    assert(dmseal_open(back, sizeof(back), kba, pa, "hello") == -1 && !dmseal_is("hello"));
    assert(dmseal_open(back, sizeof(back), kba, pa, "E2E1:AAAA") == -1);
    /* a too small output buffer is refused, not overrun */
    char small[8];
    assert(dmseal_open(small, sizeof(small), kba, pa, wire) == -2);
    puts("PASS: wrong author, wrong key, every changed character, cut-off and garbage are refused");

    /* the same text twice gives two different wire texts (fresh nonce) */
    char wire2[sizeof(wire)];
    nonce[0] ^= 1;
    assert(!dmseal_seal(wire2, sizeof(wire2), kab, pa, text, nonce) && strcmp(wire, wire2));

    /* the longest text fits the host's 768-byte message limit; longer is refused */
    char longest[DMSEAL_MAX_TEXT + 2];
    memset(longest, 'x', DMSEAL_MAX_TEXT);
    longest[DMSEAL_MAX_TEXT] = 0;
    assert(!dmseal_seal(wire, sizeof(wire), kab, pb, longest, nonce) && strlen(wire) <= 768);
    assert(!dmseal_open(back, sizeof(back), kab, pb, wire) && !strcmp(back, longest));
    longest[DMSEAL_MAX_TEXT] = 'x';
    longest[DMSEAL_MAX_TEXT + 1] = 0;
    assert(dmseal_seal(wire, sizeof(wire), kab, pb, longest, nonce) == -1);
    assert(dmseal_seal(wire, sizeof(wire), kab, pb, "", nonce) == -1);
    assert(dmseal_seal(wire, 20, kab, pb, "hello", nonce) == -1);
    puts("PASS: the longest sealed text fits 768 bytes on the host, longer or empty is refused");

    /* splitting a long text never cuts a UTF-8 character */
    char ue[600];
    size_t at = 0;
    while (at + 2 < sizeof(ue) - 1) {
        ue[at++] = (char)0xC3;
        ue[at++] = (char)0xBC; /* ü */
    }
    ue[at] = 0;
    size_t first = dmseal_split(ue, DMSEAL_MAX_TEXT);
    assert(first <= DMSEAL_MAX_TEXT && first % 2 == 0 && first >= DMSEAL_MAX_TEXT - 3);
    assert(dmseal_split("kurz", DMSEAL_MAX_TEXT) == 4);
    puts("PASS: long texts are split at character boundaries");
    return 0;
}

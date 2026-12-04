/* 1.5.1: end-to-end encryption of 1:1 private chats between friends (docs/next/E2EE.md).
 *
 * Both consoles derive the same chat key from their own Orbit ID key and the friend's public
 * Orbit ID (the one in the friend list, which came from the friend code). The host that stores
 * the chat (a console or the ORBIT Cloud) only ever sees ciphertext.
 *
 *   x25519 secret   first 32 bytes of BLAKE2b-512(Ed25519 seed)   (Monocypher's documented way)
 *   x25519 public   crypto_eddsa_to_x25519(Orbit ID)
 *   chat key        BLAKE2b-256 keyed with X25519(own, friend) over
 *                   "ORBIT-DM-E2EE1" || smaller Orbit ID || larger Orbit ID
 *   message         XChaCha20-Poly1305 with a random 24-byte nonce,
 *                   additional data "ORBIT-DM-MSG1" || the author's Orbit ID
 *   on the wire     "\xF0\x9F\x94\x92E2E1:" (lock emoji, so older ORBIT versions show a lock)
 *                   + base64(nonce || tag || ciphertext)
 *
 * Properties: the host cannot read or change a message, and cannot pass one person's message off
 * as the other's (the author is authenticated). Not provided (stated in the app and the docs): no
 * forward secrecy (someone who later steals a console's key can read that chat's stored
 * history), the host still sees who writes when and how long a message is, and it could show an
 * old message a second time. Pure functions, no allocation, randomness from the caller. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define DMSEAL_PREFIX "\xF0\x9F\x94\x92" "E2E1:"
#define DMSEAL_PREFIX_LEN 9
/* longest text one sealed message carries: the host keeps at most 768 bytes per message */
#define DMSEAL_MAX_TEXT 527
#define DMSEAL_WIRE_MAX 768

/* 0 = ok; -1 = unusable keys (the shared secret would be all zeros) */
int dmseal_key(uint8_t key[32], const uint8_t own_secret[64], const uint8_t own_pub[32],
               const uint8_t friend_pub[32]);
/* 1 when text looks like a sealed message (prefix only, nothing is checked) */
int dmseal_is(const char *text);
/* out gets the wire text; 0 = ok, -1 = text empty/too long or out too small */
int dmseal_seal(char *out, size_t cap, const uint8_t key[32], const uint8_t author_pub[32], const char *text,
                const uint8_t nonce[24]);
/* out gets the text; 0 = ok, -1 = not a sealed message, -2 = damaged, changed or wrong author/key */
int dmseal_open(char *out, size_t cap, const uint8_t key[32], const uint8_t author_pub[32], const char *wire);
/* bytes of text (UTF-8 boundary, <= max) that fit in the first message when text is split */
size_t dmseal_split(const char *text, size_t max);

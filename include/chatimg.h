/* ORBIT 1.4: pictures in chat (screenshots, photos).
 *
 * The file the user picks (USB, PS3/PS4 photo folder, phone page) is never sent. The console
 * decodes it with the strict readers (image.h), scales it to fit CHATIMG_MAX_W x CHATIMG_MAX_H
 * and at most CHATIMG_MAX_PIXELS, and stores this ORBIT picture (no metadata, no location, no
 * file name, nothing but pixels):
 *
 *   zlib( "OIMG" | version 1 | 0 | w u16 | h u16 | Y plane w*h | Cb (w/2)*(h/2) | Cr (w/2)*(h/2) )
 *
 * Every plane row is stored as differences to the left neighbour (better compression). w and h
 * are even, 16..CHATIMG_MAX_W/H. The blob is named by its BLAKE2b-128 hash (avatar.h) and is at
 * most CHATIMG_BLOB_MAX bytes; a bigger result is scaled down further until it fits. Decoding
 * inflates into a buffer of exactly the announced size (no bombs) and checks the name. */
#ifndef ORBIT_CHATIMG_H
#define ORBIT_CHATIMG_H
#include "image.h"
#include <stddef.h>
#include <stdint.h>
#define CHATIMG_MAX_W 640
#define CHATIMG_MAX_H 640
#define CHATIMG_MAX_PIXELS (640 * 360)
#define CHATIMG_BLOB_MAX (384u * 1024u) /* = ANIM_BLOB_MAX: same upload path and limits */
#define CHATIMG_HEAD 10
/* any decoded picture -> blob (malloc'd) + name. Returns IMG_OK or IMG_E_*. */
int chatimg_make(const OrbitImage *img, uint8_t **blob, size_t *n, char hash[33]);
/* blob -> ARGB picture (out->px allocated); hash may be NULL to skip the name check */
int chatimg_decode(const uint8_t *blob, size_t n, const char *hash, OrbitImage *out);
/* only the size, without decoding the pixels (layout before the picture is loaded) */
int chatimg_size(const uint8_t *blob, size_t n, int *w, int *h);
/* files: <dir>/<hash>.img */
int chatimg_save(const char *dir, const char *hash, const uint8_t *blob, size_t n);
int chatimg_load(const char *dir, const char *hash, uint8_t **blob, size_t *n);
int chatimg_exists(const char *dir, const char *hash);
#endif

#include "i18n.h"
#include "monocypher.h"
#include "orbit.h"
#include "voice.h"
#include "presence.h"
#include "watch.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#ifdef ORBIT_PS4
#include <sys/ioctl.h>
#ifndef FIONBIO
#define FIONBIO 0x8004667eUL /* FreeBSD _IOW('f', 126, int) */
#endif
#endif
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __PPU__
#include <net/net.h>
#include <net/netdb.h>
#define CLOSE(fd) netClose((fd) & ~SOCKET_FD_MASK)
#else
#include <netdb.h>
#include <poll.h>
#include <sys/select.h>
#include <sys/socket.h>
#define CLOSE close
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#ifdef ORBIT_PS4
/* Hardware diagnostics (ps4-log.txt): steps and error codes only. Addresses are masked, except
 * the public ORBIT server. At most 300 lines per start. */
void ps4_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static int netlog_lines;
#define NETLOG(...)                                                                                \
    do {                                                                                           \
        if (netlog_lines < 300) {                                                                  \
            netlog_lines++;                                                                        \
            ps4_log(__VA_ARGS__);                                                                  \
        }                                                                                          \
    } while (0)
static const char *netlog_addr(uint32_t ipv4, char out[24]) {
    int lan = (ipv4 >> 24) == 10 || (ipv4 >> 20) == 0xac1 || (ipv4 >> 16) == 0xc0a8;
    if (ipv4 == 0x5158170Au) /* 81.88.23.210 */
        snprintf(out, 24, "orbit-server");
    else if ((ipv4 >> 24) == 127)
        snprintf(out, 24, "127.x.x.x");
    else
        snprintf(out, 24, lan ? "home-x.x.x.x" : "internet-x.x.x.x");
    return out;
}
#else
#define NETLOG(...) ((void)0)
#endif
#define PEERS 32
#define VOICE_QUEUE 24
struct OrbitLink {
    int fd;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    uint64_t deadline;
    uint8_t pre[4]; /* bytes already read to tell a watch connection from TLS (server side) */
    int pre_n, pre_at;
};
typedef struct {
    struct OrbitServer *server;
    pthread_t thread;
    int state, fd, local; /* local: our own app (server key), i.e. the owner of this PS3 */
    int voice, vgroup, vch, vuser, vmuted, qhead, qcount;
    pthread_mutex_t qlock;
    uint8_t queue[VOICE_QUEUE][VOICE_PACKET];
} Peer;
typedef struct {
    char tag[17], code[9];
    uint8_t psk[32];
} PskCache;
struct OrbitServer {
    OrbitStore *store;
    uint8_t key[32];
    int fd, udp, stop, udp_running;
    int shield, shield_refused; /* Privacy Shield: loopback (own tunnel/relay splice) only */
    pthread_t acceptor, discovery;
    pthread_mutex_t lock;
    Peer peers[PEERS];
    PskCache cache[ORBIT_GROUPS];
    int watches;                     /* open watch connections */
    uint32_t watch_gen[ORBIT_USERS]; /* newest watch per person; older ones end themselves */
};
#define LEGACY_IDENTITY "orbit-ps3-v1"
static int random_bytes(void *ctx, unsigned char *out, size_t n) {
    (void)ctx;
    return orbit_random(out, n);
}
/* Nonblocking on/off for a socket. The PS4 refuses fcntl(F_SETFL) on sockets for applications
 * (EACCES, seen on hardware in 1.5.0), so it uses the kernel's socket option SO_NBIO (0x1200,
 * the value libSceNet's sceNetSetsockopt passes on) and FIONBIO as a second try. */
int orbit_socket_nonblock(int fd, int on) {
#ifdef __PPU__
    return setsockopt(fd, SOL_SOCKET, SO_NBIO, &on, sizeof(on));
#else
#ifdef ORBIT_PS4
    static int logged;
    int v = on ? 1 : 0;
    if (!setsockopt(fd, SOL_SOCKET, 0x1200, &v, sizeof(v))) {
        if (!logged++)
            NETLOG("nonblock: SO_NBIO works");
        return 0;
    }
    int e1 = errno;
    v = on ? 1 : 0;
    if (!ioctl(fd, FIONBIO, &v)) {
        if (!logged++)
            NETLOG("nonblock: SO_NBIO errno=%d, FIONBIO works", e1);
        return 0;
    }
    int e2 = errno;
#endif
    int f = fcntl(fd, F_GETFL, 0);
    int rc = f < 0 ? -1 : fcntl(fd, F_SETFL, on ? f | O_NONBLOCK : f & ~O_NONBLOCK);
#ifdef ORBIT_PS4
    if (rc)
        NETLOG("nonblock: all failed (SO_NBIO %d, FIONBIO %d, fcntl %d)", e1, e2, errno);
#endif
    return rc;
#endif
}
static int ready(int fd, int writing, unsigned ms) {
    struct pollfd p = {fd, writing ? POLLOUT : POLLIN, 0};
    return poll(&p, 1, (int)ms) > 0 && (p.revents & (writing ? POLLOUT : POLLIN));
}
static int bio_send(void *ctx, const unsigned char *buf, size_t n) {
    OrbitLink *l = ctx;
    if (orbit_millis() > l->deadline || !ready(l->fd, 1, 3000))
        return MBEDTLS_ERR_SSL_TIMEOUT;
    int k = (int)send(l->fd, buf, n, MSG_NOSIGNAL);
    return k > 0 ? k : MBEDTLS_ERR_NET_SEND_FAILED;
}
static int bio_recv(void *ctx, unsigned char *buf, size_t n) {
    OrbitLink *l = ctx;
    if (l->pre_at < l->pre_n) {
        size_t k = 0;
        while (k < n && l->pre_at < l->pre_n)
            buf[k++] = l->pre[l->pre_at++];
        return (int)k;
    }
    if (orbit_millis() > l->deadline || !ready(l->fd, 0, 3000))
        return MBEDTLS_ERR_SSL_TIMEOUT;
    int k = (int)recv(l->fd, buf, n, 0);
    return k >= 0 ? k : MBEDTLS_ERR_NET_RECV_FAILED;
}
/* Server side: the client names either the legacy server key or a group invitation tag. */
static int psk_lookup(void *ctx, mbedtls_ssl_context *ssl, const unsigned char *id, size_t n) {
    Peer *peer = ctx;
    OrbitServer *s = peer->server;
    if (n == strlen(LEGACY_IDENTITY) && !memcmp(id, LEGACY_IDENTITY, n)) {
        peer->local = 1;
        return mbedtls_ssl_set_hs_psk(ssl, s->key, 32);
    }
    if (n != 19 || memcmp(id, "g7:", 3))
        return -1;
    char tag[17], code[9];
    memcpy(tag, id + 3, 16);
    tag[16] = 0;
    if (orbit_store_code_for_tag(s->store, tag, code))
        return -1;
    uint8_t psk[32];
    int cached = 0;
    pthread_mutex_lock(&s->lock);
    for (int i = 0; i < ORBIT_GROUPS; i++)
        if (!strcmp(s->cache[i].tag, tag) && !strcmp(s->cache[i].code, code)) {
            memcpy(psk, s->cache[i].psk, 32);
            cached = 1;
        }
    pthread_mutex_unlock(&s->lock);
    if (!cached) {
        if (orbit_group_psk(psk, code))
            return -1;
        pthread_mutex_lock(&s->lock);
        int slot = 0;
        for (int i = 0; i < ORBIT_GROUPS; i++)
            if (!s->cache[i].tag[0] || !strcmp(s->cache[i].tag, tag)) {
                slot = i;
                break;
            }
        memcpy(s->cache[slot].tag, tag, 17);
        memcpy(s->cache[slot].code, code, 9);
        memcpy(s->cache[slot].psk, psk, 32);
        pthread_mutex_unlock(&s->lock);
    }
    int rc = mbedtls_ssl_set_hs_psk(ssl, psk, 32);
    crypto_wipe(psk, 32);
    crypto_wipe(code, sizeof(code));
    return rc;
}
static OrbitLink *wrap_any(int fd, const uint8_t key[32], const char *identity, Peer *srv,
                           const uint8_t *pre, int pre_n) {
    int server = srv != NULL;
    OrbitLink *l = calloc(1, sizeof(*l));
    if (!l) {
        CLOSE(fd);
        return NULL;
    }
    l->fd = fd;
    for (int i = 0; i < pre_n && i < 4; i++)
        l->pre[l->pre_n++] = pre[i];
    mbedtls_ssl_init(&l->ssl);
    mbedtls_ssl_config_init(&l->conf);
    /* 1.3: ECDHE-PSK first = forward secrecy (a fresh X25519 key per connection: a group code
     * that leaks later does not open recorded traffic). Plain PSK stays as the second choice so
     * older ORBIT versions still connect; orbit_link_forward_secret() tells which one was used. */
    static const int suites[] = {MBEDTLS_TLS_ECDHE_PSK_WITH_CHACHA20_POLY1305_SHA256,
                                 MBEDTLS_TLS_PSK_WITH_AES_128_GCM_SHA256, 0};
    static const int legacy[] = {MBEDTLS_TLS_PSK_WITH_AES_128_GCM_SHA256, 0};
    static const mbedtls_ecp_group_id curves[] = {MBEDTLS_ECP_DP_CURVE25519, MBEDTLS_ECP_DP_SECP256R1,
                                                  MBEDTLS_ECP_DP_NONE};
    if (mbedtls_ssl_config_defaults(&l->conf,
                                    server ? MBEDTLS_SSL_IS_SERVER : MBEDTLS_SSL_IS_CLIENT,
                                    MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT))
        goto fail;
    mbedtls_ssl_conf_rng(&l->conf, random_bytes, NULL);
    mbedtls_ssl_conf_min_version(&l->conf, MBEDTLS_SSL_MAJOR_VERSION_3,
                                 MBEDTLS_SSL_MINOR_VERSION_3);
    mbedtls_ssl_conf_max_version(&l->conf, MBEDTLS_SSL_MAJOR_VERSION_3,
                                 MBEDTLS_SSL_MINOR_VERSION_3);
    mbedtls_ssl_conf_ciphersuites(&l->conf, !server && orbit_tls_legacy ? legacy : suites);
    mbedtls_ssl_conf_curves(&l->conf, curves);
    if (server)
        mbedtls_ssl_conf_psk_cb(&l->conf, psk_lookup, srv);
    else if (mbedtls_ssl_conf_psk(&l->conf, key, 32, (const unsigned char *)identity,
                                  strlen(identity)))
        goto fail;
    if (mbedtls_ssl_setup(&l->ssl, &l->conf))
        goto fail;
    mbedtls_ssl_set_bio(&l->ssl, l, bio_send, bio_recv, NULL);
    l->deadline = orbit_millis() + 7000;
    if (mbedtls_ssl_handshake(&l->ssl))
        goto fail;
    return l;
fail:
    orbit_disconnect(l);
    return NULL;
}
int orbit_tls_legacy;
int orbit_link_forward_secret(OrbitLink *l) {
    return l && mbedtls_ssl_get_ciphersuite_id(mbedtls_ssl_get_ciphersuite(&l->ssl)) ==
                    MBEDTLS_TLS_ECDHE_PSK_WITH_CHACHA20_POLY1305_SHA256;
}
void orbit_disconnect(OrbitLink *l) {
    if (!l)
        return;
    shutdown(l->fd, SHUT_RDWR);
    CLOSE(l->fd);
    mbedtls_ssl_free(&l->ssl);
    mbedtls_ssl_config_free(&l->conf);
    crypto_wipe(l, sizeof(*l));
    free(l);
}
static int transfer(OrbitLink *l, unsigned char *buf, size_t n, int write) {
    while (n) {
        int k = write ? mbedtls_ssl_write(&l->ssl, buf, n) : mbedtls_ssl_read(&l->ssl, buf, n);
        if (k <= 0)
            return -1;
        buf += k;
        n -= (size_t)k;
    }
    return 0;
}
static int send_json(OrbitLink *l, const cJSON *j) {
    char *s = cJSON_PrintUnformatted(j);
    if (!s)
        return -1;
    size_t n = strlen(s);
    unsigned char h[4] = {(unsigned char)(n >> 24), (unsigned char)(n >> 16),
                          (unsigned char)(n >> 8), (unsigned char)n};
    int bad =
        n < 2 || n > ORBIT_FRAME || transfer(l, h, 4, 1) || transfer(l, (unsigned char *)s, n, 1);
    crypto_wipe(s, n);
    free(s);
    return bad ? -1 : 0;
}
static cJSON *recv_json(OrbitLink *l) {
    unsigned char h[4];
    if (transfer(l, h, 4, 0))
        return NULL;
    size_t n = ((uint32_t)h[0] << 24) | ((uint32_t)h[1] << 16) | ((uint32_t)h[2] << 8) | h[3];
    if (n < 2 || n > ORBIT_FRAME)
        return NULL;
    char *s = malloc(n + 1);
    if (!s)
        return NULL;
    s[n] = 0;
    cJSON *j = NULL;
    if (!transfer(l, (unsigned char *)s, n, 0) && !memchr(s, 0, n))
        j = cJSON_ParseWithOpts(s, NULL, 1);
    crypto_wipe(s, n);
    free(s);
    return j;
}
cJSON *orbit_exchange(OrbitLink *l, const cJSON *req) {
    if (!l)
        return NULL;
    l->deadline = orbit_millis() + 7000;
    if (send_json(l, req))
        return NULL;
    return recv_json(l);
}
OrbitLink *orbit_connect(const char *ip, int port, const uint8_t key[32]) {
    return orbit_connect_detailed(ip, port, key, NULL, 0);
}
static OrbitLink *connect_as(const char *ip, int port, const uint8_t key[32], const char *identity,
                             char *reason, size_t capacity);
OrbitLink *orbit_connect_detailed(const char *ip, int port, const uint8_t key[32], char *reason,
                                  size_t capacity) {
    return connect_as(ip, port, key, LEGACY_IDENTITY, reason, capacity);
}
OrbitLink *orbit_connect_group(const char *ip, int port, const char *code, char *reason,
                               size_t capacity) {
    char norm[33], identity[20] = "g7:";
    uint8_t psk[32];
    if (orbit_group_code(norm, code) || strlen(norm) != 8 || orbit_group_psk(psk, norm)) {
        if (reason && capacity)
            snprintf(reason, capacity, "%s", T(T_INVITE_INVALID));
        return NULL;
    }
    orbit_group_tag(identity + 3, norm);
    OrbitLink *l = connect_as(ip, port, psk, identity, reason, capacity);
    crypto_wipe(psk, 32);
    return l;
}
int orbit_tcp_connect(const char *ip, int port, char *reason, size_t capacity) {
#define WHY(message)                                                                               \
    do {                                                                                           \
        if (reason && capacity)                                                                    \
            snprintf(reason, capacity, "%s", message);                                             \
    } while (0)
    WHY(T(T_NET_OPEN_FAILED));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1) {
        static pthread_mutex_t dns_lock = PTHREAD_MUTEX_INITIALIZER;
        char checked[ORBIT_HOST];
        int ignored_port;
        if (orbit_parse_endpoint(ip, checked, &ignored_port) || strchr(ip, ':'))
            return -1;
        pthread_mutex_lock(&dns_lock);
        struct hostent *entry = gethostbyname(ip);
        int valid =
            entry && entry->h_addrtype == AF_INET && entry->h_length == 4 && entry->h_addr_list[0];
        if (valid)
            memcpy(&addr.sin_addr, entry->h_addr_list[0], 4);
        pthread_mutex_unlock(&dns_lock);
        if (!valid) {
            NETLOG("connect: name lookup failed");
            WHY(T(T_NET_DNS));
            return -1;
        }
    }
    uint32_t ipv4 = ntohl(addr.sin_addr.s_addr);
    int private_ip = (ipv4 >> 24) == 10 || (ipv4 >> 20) == 0xac1 || (ipv4 >> 16) == 0xc0a8 ||
                     (ipv4 >> 24) == 127;
    WHY(private_ip ? T(T_NET_UNREACH_HOME)
                   : T(T_NET_UNREACH));
#if defined(__PPU__) || defined(ORBIT_PS4)
    addr.sin_len = sizeof(addr);
#endif
#ifdef ORBIT_PS4
    char shown[24];
    static int consts_logged;
    if (!consts_logged) {
        consts_logged = 1;
        NETLOG("net consts: EINPROGRESS=%d EWOULDBLOCK=%d EAGAIN=%d O_NONBLOCK=%#x", EINPROGRESS,
               EWOULDBLOCK, EAGAIN, O_NONBLOCK);
    }
    NETLOG("connect %s port %d: start", netlog_addr(ipv4, shown), port);
#endif
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        NETLOG("  socket failed fd=%d errno=%d", fd, errno);
        return -1;
    }
    /* Explicit nonblocking connect bounds shutdown even when the host is offline. */
    if (orbit_socket_nonblock(fd, 1)) {
        NETLOG("  nonblocking mode failed errno=%d", errno);
        CLOSE(fd);
        return -1;
    }
    int rc = connect(fd, (struct sockaddr *)&addr, sizeof(addr));
    int connect_errno = rc ? errno : 0;
    NETLOG("  socket fd=%d, connect rc=%d errno=%d", fd, rc, connect_errno);
    if (rc && connect_errno != EINPROGRESS && connect_errno != EWOULDBLOCK) {
        CLOSE(fd);
        return -1;
    }
    if (rc) {
        int error = 0;
        socklen_t len = sizeof(error);
        int is_ready = ready(fd, 1, 3000);
        int got = is_ready ? getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &len) : -1;
        NETLOG("  wait: ready=%d getsockopt=%d so_error=%d errno=%d", is_ready, got, error, errno);
        if (!is_ready || got || error) {
            CLOSE(fd);
            return -1;
        }
    }
    if (orbit_socket_nonblock(fd, 0)) {
        NETLOG("  blocking mode failed errno=%d", errno);
        CLOSE(fd);
        return -1;
    }
    struct timeval tv = {3, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    NETLOG("  connected");
    WHY("");
#undef WHY
    return fd;
}
static OrbitLink *wrap_reason(int fd, const uint8_t key[32], const char *identity, char *reason,
                              size_t capacity) {
    OrbitLink *link = wrap_any(fd, key, identity, NULL, NULL, 0);
    if (!link && reason && capacity)
        snprintf(reason, capacity, "%s",
                 T(T_NET_CODE_STALE));
    return link;
}
static OrbitLink *connect_as(const char *ip, int port, const uint8_t key[32], const char *identity,
                             char *reason, size_t capacity) {
    int fd = orbit_tcp_connect(ip, port, reason, capacity);
    return fd < 0 ? NULL : wrap_reason(fd, key, identity, reason, capacity);
}
OrbitLink *orbit_wrap_group(int fd, const char *code, char *reason, size_t capacity) {
    char norm[33], identity[20] = "g7:";
    uint8_t psk[32];
    if (orbit_group_code(norm, code) || strlen(norm) != 8 || orbit_group_psk(psk, norm)) {
        CLOSE(fd);
        return NULL;
    }
    orbit_group_tag(identity + 3, norm);
    OrbitLink *l = wrap_reason(fd, psk, identity, reason, capacity);
    crypto_wipe(psk, 32);
    return l;
}
uint32_t orbit_resolve(const char *host) {
    struct in_addr a;
    if (inet_pton(AF_INET, host, &a) == 1)
        return ntohl(a.s_addr);
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    uint32_t ip = 0;
    pthread_mutex_lock(&lock);
    struct hostent *e = gethostbyname(host);
    if (e && e->h_addrtype == AF_INET && e->h_length == 4 && e->h_addr_list[0]) {
        memcpy(&a, e->h_addr_list[0], 4);
        ip = ntohl(a.s_addr);
    }
    pthread_mutex_unlock(&lock);
    return ip;
}
void orbit_socket_close(int fd) {
    if (fd >= 0)
        CLOSE(fd);
}
/* Binary frames for voice: 4-byte length header like JSON frames, payload up to 1 KiB. */
int orbit_frame_send(OrbitLink *l, const uint8_t *buf, size_t n) {
    if (!l || !n || n > 1024)
        return -1;
    l->deadline = orbit_millis() + 3000;
    unsigned char h[4] = {0, 0, (unsigned char)(n >> 8), (unsigned char)n};
    return transfer(l, h, 4, 1) || transfer(l, (unsigned char *)buf, n, 1) ? -1 : 0;
}
int orbit_frame_recv(OrbitLink *l, uint8_t *buf, size_t cap, unsigned wait_ms) {
    if (!l)
        return -1;
    if (!mbedtls_ssl_get_bytes_avail(&l->ssl) && !ready(l->fd, 0, wait_ms))
        return 0;
    l->deadline = orbit_millis() + 3000;
    unsigned char h[4];
    if (transfer(l, h, 4, 0))
        return -1;
    size_t n = (size_t)h[2] << 8 | h[3];
    if (h[0] || h[1] || !n || n > cap)
        return -1;
    return transfer(l, buf, n, 0) ? -1 : (int)n;
}
/* Voice relay: every packet from one call member is queued for all other members of the call.
 * Each connection is written only by its own thread (TLS contexts are not shared). */
static void voice_relay(Peer *p, OrbitLink *l) {
    OrbitServer *s = p->server;
    uint8_t buf[VOICE_PACKET + 8], out[VOICE_PACKET];
    uint64_t last_rx = orbit_millis(), next_check = 0;
    for (;;) {
        pthread_mutex_lock(&s->lock);
        int stop = s->stop;
        pthread_mutex_unlock(&s->lock);
        if (stop)
            return;
        for (;;) {
            int have = 0;
            pthread_mutex_lock(&p->qlock);
            if (p->qcount) {
                memcpy(out, p->queue[p->qhead], VOICE_PACKET);
                p->qhead = (p->qhead + 1) % VOICE_QUEUE;
                p->qcount--;
                have = 1;
            }
            pthread_mutex_unlock(&p->qlock);
            if (!have)
                break;
            if (orbit_frame_send(l, out, VOICE_PACKET))
                return;
        }
        int n = orbit_frame_recv(l, buf, sizeof(buf), 8);
        if (n < 0)
            return;
        if (!n) {
            if (orbit_millis() - last_rx > 10000)
                return; /* client vanished */
            continue;
        }
        last_rx = orbit_millis();
        if (orbit_millis() >= next_check) {
            /* moderators may mute or remove people while they talk */
            int muted = 0;
            next_check = orbit_millis() + 1000;
            if (orbit_voice_allowed(s->store, p->vgroup, p->vch, p->vuser, &muted) < 0)
                return;
            p->vmuted = muted;
        }
        if (n != VOICE_PACKET || buf[0] != VF_AUDIO || p->vmuted)
            continue;
        buf[1] = (uint8_t)p->vuser;
        pthread_mutex_lock(&s->lock);
        for (int i = 0; i < PEERS; i++) {
            Peer *q = &s->peers[i];
            if (q == p || q->state != 1 || !q->voice || q->vgroup != p->vgroup || q->vch != p->vch)
                continue;
            pthread_mutex_lock(&q->qlock);
            if (q->qcount == VOICE_QUEUE) {
                q->qhead = (q->qhead + 1) % VOICE_QUEUE;
                q->qcount--;
            }
            memcpy(q->queue[(q->qhead + q->qcount++) % VOICE_QUEUE], buf, VOICE_PACKET);
            pthread_mutex_unlock(&q->qlock);
        }
        pthread_mutex_unlock(&s->lock);
    }
}
static int voice_enter(OrbitServer *s, Peer *p, const OrbitSession *session, const cJSON *req) {
    cJSON *g = cJSON_GetObjectItemCaseSensitive(req, "group"),
          *c = cJSON_GetObjectItemCaseSensitive(req, "channel");
    int gid = cJSON_IsNumber(g) ? g->valueint : -1, uid = session->user, muted = 0;
    int ch = orbit_voice_allowed(s->store, gid, cJSON_IsNumber(c) ? c->valueint : -1, uid, &muted);
    int ok = ch >= 0;
    if (ok) {
        pthread_mutex_lock(&s->store->mutex);
        s->store->call[gid] |= UINT32_C(1) << uid;
        pthread_mutex_unlock(&s->store->mutex);
    }
    if (ok) {
        pthread_mutex_lock(&s->lock);
        pthread_mutex_lock(&p->qlock);
        p->qhead = p->qcount = 0;
        pthread_mutex_unlock(&p->qlock);
        p->voice = 1;
        p->vgroup = gid;
        p->vch = ch;
        p->vuser = uid;
        p->vmuted = muted;
        pthread_mutex_unlock(&s->lock);
    }
    return ok;
}
static void voice_leave(OrbitServer *s, Peer *p) {
    pthread_mutex_lock(&s->lock);
    int gid = p->vgroup, uid = p->vuser, others = 0;
    p->voice = 0;
    for (int i = 0; i < PEERS; i++)
        if (&s->peers[i] != p && s->peers[i].state == 1 && s->peers[i].voice &&
            s->peers[i].vgroup == gid && s->peers[i].vuser == uid)
            others = 1;
    pthread_mutex_unlock(&s->lock);
    if (!others) {
        pthread_mutex_lock(&s->store->mutex);
        s->store->call[gid] &= ~(UINT32_C(1) << uid);
        pthread_mutex_unlock(&s->store->mutex);
    }
}
/* ---------- 1.1 background notifications: watch connections (see watch.h) ---------- */
static int read_exact(int fd, uint8_t *buf, size_t n, unsigned ms) {
    uint64_t end = orbit_millis() + ms;
    size_t got = 0;
    while (got < n) {
        uint64_t now = orbit_millis();
        if (now >= end || !ready(fd, 0, (unsigned)(end - now)))
            return -1;
        int k = (int)recv(fd, buf + got, n - got, 0);
        if (k <= 0)
            return -1;
        got += (size_t)k;
    }
    return 0;
}
static int write_all(int fd, const uint8_t *buf, size_t n) {
    size_t done = 0;
    while (done < n) {
        if (!ready(fd, 1, 5000))
            return -1;
        int k = (int)send(fd, buf + done, n - done, MSG_NOSIGNAL);
        if (k <= 0)
            return -1;
        done += (size_t)k;
    }
    return 0;
}
static void watch_serve(OrbitServer *s, int fd, const uint8_t first[4]) {
    uint8_t hello[WATCH_HELLO], id[8], nonce_p[24], nonce_h[24], secret[32];
    uint8_t plain[WATCH_FRAME], wire[WATCH_FRAME + 18];
    WatchKeys k;
    memcpy(hello, first, 4);
    if (read_exact(fd, hello + 4, WATCH_HELLO - 4, 7000) || watch_hello_parse(hello, id, nonce_p))
        return;
    int uid = orbit_watch_user(s->store, id, secret);
    if (uid < 0 || uid >= ORBIT_USERS) {
        crypto_wipe(secret, 32);
        return;
    }
    pthread_mutex_lock(&s->lock);
    int full = s->watches >= WATCH_MAX;
    if (!full)
        s->watches++;
    pthread_mutex_unlock(&s->lock);
    if (full || orbit_random(nonce_h, 24) || write_all(fd, nonce_h, 24)) {
        crypto_wipe(secret, 32);
        if (!full) {
            pthread_mutex_lock(&s->lock);
            s->watches--;
            pthread_mutex_unlock(&s->lock);
        }
        return;
    }
    watch_derive(&k, secret, nonce_p, nonce_h, 1);
    crypto_wipe(secret, 32);
    /* the plugin proves the secret before anything is sent */
    if (read_exact(fd, wire, 18, 10000) || watch_frame_length(wire) != 2 ||
        read_exact(fd, wire + 18, 2, 10000) || watch_open(&k, plain, wire, wire + 18, 2) ||
        plain[0] != 'A' || (plain[1] != '1' && plain[1] != '2')) {
        watch_wipe(&k);
        pthread_mutex_lock(&s->lock);
        s->watches--;
        pthread_mutex_unlock(&s->lock);
        return;
    }
    if (plain[1] == '2') { /* 1.2: one presence report; the notification watch stays untouched */
        PresenceGame g;
        int len = -1;
        if (!read_exact(fd, wire, 18, 10000) && (len = watch_frame_length(wire)) >= 1 && len <= 96 &&
            !read_exact(fd, wire + 18, (size_t)len, 10000) && !watch_open(&k, plain, wire, wire + 18, (size_t)len) &&
            !presence_frame_parse(plain, (size_t)len, &g)) {
            orbit_presence_set(s->store, uid, g.playing, g.id, g.name);
            plain[0] = 'K';
            write_all(fd, wire, watch_seal(&k, wire, plain, 1));
        }
        watch_wipe(&k);
        pthread_mutex_lock(&s->lock);
        s->watches--;
        pthread_mutex_unlock(&s->lock);
        return;
    }
    pthread_mutex_lock(&s->lock);
    uint32_t mine = ++s->watch_gen[uid]; /* this one is now the person's watch */
    pthread_mutex_unlock(&s->lock);
    uint32_t since = orbit_watch_start(s->store);
    uint64_t ping = orbit_millis() + WATCH_PING_MS, heard = orbit_millis();
    for (;;) {
        pthread_mutex_lock(&s->lock);
        int stop = s->stop || s->watch_gen[uid] != mine;
        pthread_mutex_unlock(&s->lock);
        if (stop || orbit_millis() - heard > WATCH_IDLE_MS)
            break; /* server stops, a newer watch of this person, or the plugin went silent */
        int len, bad = 0;
        while ((len = orbit_watch_next(s->store, uid, id, &since, plain, sizeof(plain))) > 0)
            if (write_all(fd, wire, watch_seal(&k, wire, plain, (size_t)len))) {
                bad = 1;
                break;
            }
        if (bad || len < 0)
            break; /* gone, or the person renewed the secret */
        if (orbit_millis() >= ping) {
            plain[0] = 'P';
            if (write_all(fd, wire, watch_seal(&k, wire, plain, 1)))
                break;
            ping = orbit_millis() + WATCH_PING_MS;
        }
        /* waits up to 1 s; the plugin's keep-alives only count as a sign of life */
        if (ready(fd, 0, 1000)) {
            if (recv(fd, wire, sizeof(wire), 0) <= 0)
                break;
            heard = orbit_millis();
        }
    }
    watch_wipe(&k);
    pthread_mutex_lock(&s->lock);
    s->watches--;
    pthread_mutex_unlock(&s->lock);
}
static void *peer_main(void *arg) {
    Peer *p = arg;
    OrbitServer *s = p->server;
    int fd = p->fd;
    p->local = 0;
    /* the first bytes decide: "OWCH" = a background-notification plugin, otherwise TLS */
    uint8_t first[4];
    OrbitLink *l = NULL;
    if (!read_exact(fd, first, 4, 7000)) {
        if (!memcmp(first, "OWCH", 4)) {
            watch_serve(s, fd, first);
            CLOSE(fd);
        } else
            l = wrap_any(fd, s->key, NULL, p, first, 4);
    } else
        CLOSE(fd);
    OrbitSession session = {-1, 9, p->local, 0, 0};
    if (l) {
        for (;;) {
            pthread_mutex_lock(&s->lock);
            int stop = s->stop;
            pthread_mutex_unlock(&s->lock);
            if (stop)
                break;
            l->deadline = orbit_millis() + 7000;
            cJSON *req = recv_json(l);
            if (!req)
                break;
            if (!strcmp(orbit_string(req, "op"), "voice")) {
                int ok = voice_enter(s, p, &session, req);
                cJSON_Delete(req);
                cJSON *reply = ok ? cJSON_CreateObject()
                                  : orbit_fail(E_VOICE_NO_ACCESS);
                if (ok)
                    cJSON_AddBoolToObject(reply, "ok", 1);
                int bad = send_json(l, reply);
                cJSON_Delete(reply);
                if (ok) {
                    if (!bad)
                        voice_relay(p, l);
                    voice_leave(s, p);
                    break;
                }
                if (bad)
                    break;
                continue;
            }
            cJSON *reply = orbit_request(s->store, &session,
                                         req); /* passwords remain only until request disposal */
            cJSON *pass = cJSON_GetObjectItemCaseSensitive(req, "password");
            if (cJSON_IsString(pass))
                crypto_wipe(pass->valuestring, strlen(pass->valuestring));
            cJSON *token = cJSON_GetObjectItem(req, "token");
            if (cJSON_IsString(token))
                crypto_wipe(token->valuestring, strlen(token->valuestring));
            cJSON_Delete(req);
            int bad = !reply || send_json(l, reply);
            token = cJSON_GetObjectItem(reply, "token");
            if (cJSON_IsString(token))
                crypto_wipe(token->valuestring, strlen(token->valuestring));
            cJSON_Delete(reply);
            if (bad)
                break;
        }
        orbit_disconnect(l);
    }
    orbit_session_end(s->store, &session);
    pthread_mutex_lock(&s->lock);
    p->fd = -1;
    p->state = 2;
    pthread_mutex_unlock(&s->lock);
    return NULL;
}
static void *accept_main(void *arg) {
    OrbitServer *s = arg;
    for (;;) {
        pthread_mutex_lock(&s->lock);
        int stop = s->stop;
        pthread_mutex_unlock(&s->lock);
        if (stop)
            break;
        for (int i = 0; i < PEERS; i++) {
            pthread_mutex_lock(&s->lock);
            int done = s->peers[i].state == 2;
            pthread_mutex_unlock(&s->lock);
            if (done) {
                pthread_join(s->peers[i].thread, NULL);
                pthread_mutex_lock(&s->lock);
                s->peers[i].state = 0;
                pthread_mutex_unlock(&s->lock);
            }
        }
        if (!ready(s->fd, 0, 250))
            continue;
        struct sockaddr_in from;
        socklen_t flen = sizeof(from);
        memset(&from, 0, sizeof(from));
        int fd = accept(s->fd, (struct sockaddr *)&from, &flen);
        if (fd < 0)
            continue;
        pthread_mutex_lock(&s->lock);
        if (s->shield && (from.sin_family != AF_INET || (ntohl(from.sin_addr.s_addr) >> 24) != 127)) {
            s->shield_refused++; /* someone dialled this console's own IP directly */
            pthread_mutex_unlock(&s->lock);
            CLOSE(fd);
            continue;
        }
        int slot = -1;
        for (int i = 0; i < PEERS; i++)
            if (s->peers[i].state == 0) {
                slot = i;
                break;
            }
        if (slot >= 0) {
            Peer *p = &s->peers[slot];
            p->server = s;
            p->fd = fd;
            p->state = 1;
            if (pthread_create(&p->thread, NULL, peer_main, p)) {
                p->state = 0;
                CLOSE(fd);
            }
        } else
            CLOSE(fd);
        pthread_mutex_unlock(&s->lock);
    }
    return NULL;
}
/* LAN discovery: "ORBIT7?<tag>" broadcast, answered with "ORBIT7!<tag>" by the host that has it. */
static void *discovery_main(void *arg) {
    OrbitServer *s = arg;
    for (;;) {
        pthread_mutex_lock(&s->lock);
        int stop = s->stop;
        pthread_mutex_unlock(&s->lock);
        if (stop)
            break;
        if (!ready(s->udp, 0, 250))
            continue;
        char buf[64], code[9];
        struct sockaddr_in from;
        socklen_t len = sizeof(from);
        int n = (int)recvfrom(s->udp, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&from, &len);
        if (n != 23 || memcmp(buf, "ORBIT7?", 7))
            continue;
        pthread_mutex_lock(&s->lock);
        int quiet = s->shield; /* an answer would tell the asker this console's LAN address */
        pthread_mutex_unlock(&s->lock);
        if (quiet)
            continue;
        buf[n] = 0;
        if (orbit_store_code_for_tag(s->store, buf + 7, code))
            continue;
        crypto_wipe(code, sizeof(code));
        buf[6] = '!';
        sendto(s->udp, buf, 23, 0, (struct sockaddr *)&from, len);
    }
    return NULL;
}
static int udp_socket(int port, int broadcast) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0)
        return -1;
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (broadcast)
        setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
#if defined(__PPU__) || defined(ORBIT_PS4)
    addr.sin_len = sizeof(addr);
#endif
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr))) {
        CLOSE(fd);
        return -1;
    }
    return fd;
}
/* 1.4.1: the console's own LAN address when the system does not report it (seen on a PS4 whose
 * network-control library gave nothing): a UDP socket "connected" to an internet address gets
 * the outgoing interface address from the system. No packet is sent. */
int orbit_route_ip(const char *probe_ip, char ip[16]) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0)
        return -1;
    struct sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(53);
#if defined(__PPU__) || defined(ORBIT_PS4)
    to.sin_len = sizeof(to);
#endif
    int rc = -1;
    if (inet_pton(AF_INET, probe_ip, &to.sin_addr) == 1 && !connect(fd, (struct sockaddr *)&to, sizeof(to))) {
        struct sockaddr_in me;
        socklen_t len = sizeof(me);
        memset(&me, 0, sizeof(me));
        if (!getsockname(fd, (struct sockaddr *)&me, &len) && me.sin_addr.s_addr &&
            (ntohl(me.sin_addr.s_addr) >> 24) != 127 && inet_ntop(AF_INET, &me.sin_addr, ip, 16))
            rc = 0;
    }
    CLOSE(fd);
    return rc;
}
int orbit_discover(const char tag[17], int port, const char *broadcast, char ip[16],
                   unsigned timeout_ms) {
    int fd = udp_socket(0, 1);
    if (fd < 0)
        return -1;
    char query[24];
    snprintf(query, sizeof(query), "ORBIT7?%s", tag);
    const char *targets[] = {"255.255.255.255", broadcast, "127.0.0.1"};
    int found = -1;
    uint64_t end = orbit_millis() + timeout_ms, next = 0;
    while (found && orbit_millis() < end) {
        if (orbit_millis() >= next) {
            for (int i = 0; i < 3; i++) {
                struct sockaddr_in to;
                memset(&to, 0, sizeof(to));
                to.sin_family = AF_INET;
                to.sin_port = htons((uint16_t)port);
#if defined(__PPU__) || defined(ORBIT_PS4)
                to.sin_len = sizeof(to);
#endif
                if (targets[i] && targets[i][0] &&
                    inet_pton(AF_INET, targets[i], &to.sin_addr) == 1)
                    sendto(fd, query, 23, 0, (struct sockaddr *)&to, sizeof(to));
            }
            next = orbit_millis() + 300;
        }
        if (!ready(fd, 0, 100))
            continue;
        char buf[64];
        struct sockaddr_in from;
        socklen_t len = sizeof(from);
        int n = (int)recvfrom(fd, buf, sizeof(buf), 0, (struct sockaddr *)&from, &len);
        if (n == 23 && !memcmp(buf, "ORBIT7!", 7) && !memcmp(buf + 7, tag, 16)) {
            uint32_t a = ntohl(from.sin_addr.s_addr);
            snprintf(ip, 16, "%u.%u.%u.%u", a >> 24, (a >> 16) & 255, (a >> 8) & 255, a & 255);
            found = 0;
        }
    }
    CLOSE(fd);
    return found;
}
OrbitServer *orbit_server_start(OrbitStore *store, const uint8_t key[32], int port) {
    OrbitServer *s = calloc(1, sizeof(*s));
    if (!s)
        return NULL;
    s->store = store;
    memcpy(s->key, key, 32);
    pthread_mutex_init(&s->lock, NULL);
    for (int i = 0; i < PEERS; i++)
        pthread_mutex_init(&s->peers[i].qlock, NULL);
    s->fd = socket(AF_INET, SOCK_STREAM, 0);
    if (s->fd < 0)
        goto fail;
    int yes = 1;
    setsockopt(s->fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
#if defined(__PPU__) || defined(ORBIT_PS4)
    addr.sin_len = sizeof(addr);
#endif
    if (bind(s->fd, (struct sockaddr *)&addr, sizeof(addr)) || listen(s->fd, PEERS) ||
        pthread_create(&s->acceptor, NULL, accept_main, s))
        goto fail;
    /* Discovery is optional: without it the invitation address is still used. */
    s->udp = udp_socket(port, 1);
    if (s->udp >= 0 && !pthread_create(&s->discovery, NULL, discovery_main, s))
        s->udp_running = 1;
    else if (s->udp >= 0) {
        CLOSE(s->udp);
        s->udp = -1;
    }
    return s;
fail:
    if (s->fd >= 0)
        CLOSE(s->fd);
    pthread_mutex_destroy(&s->lock);
    crypto_wipe(s, sizeof(*s));
    free(s);
    return NULL;
}
void orbit_server_set_shield(OrbitServer *s, int on) {
    if (!s)
        return;
    pthread_mutex_lock(&s->lock);
    s->shield = on != 0;
    pthread_mutex_unlock(&s->lock);
}
int orbit_server_shield_refused(OrbitServer *s) {
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    int n = s->shield_refused;
    pthread_mutex_unlock(&s->lock);
    return n;
}
int orbit_shield_allows(uint32_t ip, int port, const uint32_t *tunnels, int n) {
    if (port & ORBIT_INVITE_RELAY)
        return 1;
    if (!ip || !port)
        return 0;
    for (int i = 0; i < n; i++)
        if (tunnels[i] && tunnels[i] == ip)
            return 1;
    return 0;
}
void orbit_server_stop(OrbitServer *s) {
    if (!s)
        return;
    pthread_mutex_lock(&s->lock);
    s->stop = 1;
    pthread_mutex_unlock(&s->lock);
    pthread_join(s->acceptor, NULL);
    CLOSE(s->fd);
    if (s->udp_running) {
        pthread_join(s->discovery, NULL);
        CLOSE(s->udp);
    }
    for (int i = 0; i < PEERS; i++) {
        pthread_mutex_lock(&s->lock);
        int live = s->peers[i].state !=
                   0; /* Closing here would race descriptor reuse; timeout wakes each worker. */
        pthread_mutex_unlock(&s->lock);
        if (live)
            pthread_join(s->peers[i].thread, NULL);
    }
    pthread_mutex_destroy(&s->lock);
    for (int i = 0; i < PEERS; i++)
        pthread_mutex_destroy(&s->peers[i].qlock);
    crypto_wipe(s, sizeof(*s));
    free(s);
}

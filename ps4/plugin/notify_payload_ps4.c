/* ORBIT 1.5.1 background notifications while ORBIT is closed: a GoldHEN payload (orbit_notify.bin).
 *
 * The in-game plugin (notify_plugin_ps4.c) only runs inside games, and the app only while it is
 * open. This payload is its own program: GoldHEN's PayLoader starts it (AutoRun at every boot via
 * [AutoRun] in /data/GoldHEN/payloads.ini, GoldHEN 2.4b18.10+, or right away when the app hands it
 * to the PayLoader on port 9090 after installing). It runs the same message logic as the plugin
 * (notify_core.c) and:
 *   - stays quiet while the ORBIT app is open (the app shows its own notifications),
 *   - renews /data/orbit/payload-active so the in-game plugin stays quiet (no double messages),
 *   - ends itself when /data/orbit/payload-stop appears (the app's "Remove"),
 *   - runs only once: a second start while one is alive ends at once.
 *
 * Test 2 (1.5.1) showed on hardware that a payload started this way gets NO import resolution:
 * any call into libkernel/libc through the import table crashes before the first line of the log.
 * So this file has no imports at all: files, sockets, time and sleep are FreeBSD system calls
 * (syscall instruction), and only the notification and thread functions are looked up at run time
 * through the kernel's own dynamic-library calls (dynlib_load_prx 594, dynlib_dlsym 591) - the
 * approach the open-source OneFamily payload (MIT) uses on GoldHEN. The build checks that the ELF
 * has no undefined symbols. NOT tested on a console yet: every step goes to
 * /data/orbit/payload-log.txt. */
#include "notify_core.h"
#include <orbis/libkernel.h> /* only for the OrbisNotificationRequest layout and pthread types */
#include <stdint.h>

#define LOG_PATH "/data/orbit/payload-log.txt"
#define ACTIVE_FILE "/data/orbit/payload-active" /* = PAYLOAD_ACTIVE in goldhen_plugins.h */
#define STOP_FILE "/data/orbit/payload-stop"     /* = PAYLOAD_STOP */
#define START_DELAY_MS 3000
#define RENEW_MS 5000

/* ---------- FreeBSD system calls (PS4 kernel) ---------- */
enum {
    SYS_read = 3, SYS_write = 4, SYS_open = 5, SYS_close = 6, SYS_unlink = 10, SYS_getpid = 20,
    SYS_recvfrom = 29, SYS_socket = 97, SYS_connect = 98, SYS_setsockopt = 105,
    SYS_gettimeofday = 116, SYS_getsockopt = 118, SYS_sendto = 133, SYS_mkdir = 136,
    SYS_poll = 209, SYS_clock_gettime = 232, SYS_nanosleep = 240, SYS_socketex = 113,
    SYS_dynlib_dlsym = 591, SYS_dynlib_load_prx = 594, SYS_thr_exit = 431, SYS_thr_new = 455, SYS_chmod = 15
};
/* result >= 0, or -errno */
static long sc(long n, long a1, long a2, long a3, long a4, long a5, long a6) {
    register long r10 __asm__("r10") = a4;
    register long r8 __asm__("r8") = a5;
    register long r9 __asm__("r9") = a6;
    long rdi = a1, rsi = a2, rdx = a3;
    unsigned char cf;
    __asm__ volatile("syscall\n\tsetc %1"
                     : "+a"(n), "=r"(cf), "+D"(rdi), "+S"(rsi), "+d"(rdx), "+r"(r10), "+r"(r8), "+r"(r9)
                     :
                     : "rcx", "r11", "memory", "cc");
    return cf ? -n : n;
}
#define SC0(n) sc(n, 0, 0, 0, 0, 0, 0)
#define SC1(n, a) sc(n, (long)(a), 0, 0, 0, 0, 0)
#define SC2(n, a, b) sc(n, (long)(a), (long)(b), 0, 0, 0, 0)
#define SC3(n, a, b, c) sc(n, (long)(a), (long)(b), (long)(c), 0, 0, 0)
#define SC4(n, a, b, c, d) sc(n, (long)(a), (long)(b), (long)(c), (long)(d), 0, 0)
#define SC6(n, a, b, c, d, e, f) sc(n, (long)(a), (long)(b), (long)(c), (long)(d), (long)(e), (long)(f))

/* ---------- the few C library functions the compiler or the core may need ---------- */
void *memcpy(void *d, const void *s, size_t n) {
    unsigned char *a = d;
    const unsigned char *b = s;
    while (n--)
        *a++ = *b++;
    return d;
}
void *memmove(void *d, const void *s, size_t n) {
    unsigned char *a = d;
    const unsigned char *b = s;
    if (a < b)
        while (n--)
            *a++ = *b++;
    else
        while (n--)
            a[n] = b[n];
    return d;
}
void *memset(void *d, int c, size_t n) {
    unsigned char *a = d;
    while (n--)
        *a++ = (unsigned char)c;
    return d;
}
int memcmp(const void *x, const void *y, size_t n) {
    const unsigned char *a = x, *b = y;
    for (; n; n--, a++, b++)
        if (*a != *b)
            return *a - *b;
    return 0;
}
size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}
int strcmp(const char *a, const char *b) {
    while (*a && *a == *b)
        a++, b++;
    return (unsigned char)*a - (unsigned char)*b;
}

/* ---------- small helpers ---------- */
static volatile int stop_flag;
static int log_lines;
static void put(char *out, size_t cap, size_t *at, const char *s) {
    while (*s && *at + 1 < cap)
        out[(*at)++] = *s++;
    out[*at] = 0;
}
static void put_num(char *out, size_t cap, size_t *at, unsigned long v) {
    char num[24];
    int k = 0;
    do
        num[k++] = (char)('0' + v % 10);
    while ((v /= 10) && k < (int)sizeof(num));
    while (k && *at + 1 < cap)
        out[(*at)++] = num[--k];
    out[*at] = 0;
}
#define O_RDONLY_ 0x0000
#define O_WRONLY_ 0x0001
#define O_APPEND_ 0x0008
#define O_CREAT_ 0x0200
#define O_TRUNC_ 0x0400
static void append_log(const char *text, unsigned long value) {
    if (log_lines >= 400)
        return;
    log_lines++;
    char line[160];
    size_t at = 0;
    put(line, sizeof(line), &at, "orbit_payload: ");
    put(line, sizeof(line), &at, text);
    put(line, sizeof(line), &at, " ");
    put_num(line, sizeof(line), &at, value);
    put(line, sizeof(line), &at, "\n");
    long fd = SC3(SYS_open, LOG_PATH, O_WRONLY_ | O_APPEND_ | O_CREAT_, 0666);
    if (fd >= 0) {
        SC3(SYS_write, fd, line, at);
        SC1(SYS_close, fd);
    }
}

/* ---------- functions looked up at run time ---------- */
typedef int32_t (*notify_fn)(int32_t, OrbisNotificationRequest *, size_t, int32_t);
typedef int (*attr_init_fn)(OrbisPthreadAttr *);
typedef int (*attr_stack_fn)(OrbisPthreadAttr *, size_t);
typedef int (*create_fn)(OrbisPthread *, const OrbisPthreadAttr *, void *(*)(void *), void *, const char *);
typedef int (*join_fn)(OrbisPthread, void **);
static notify_fn k_notify;
static attr_init_fn k_attr_init, k_attr_destroy_raw;
static attr_stack_fn k_attr_stack;
static create_fn k_create;
static join_fn k_join;
static void *lookup(int handle, const char *name) {
    void *addr = 0;
    long rc = SC3(SYS_dynlib_dlsym, handle, name, &addr);
    return rc == 0 ? addr : 0;
}
static int resolve(void) {
    static const char *const libs[] = {"libkernel.sprx", "/system/common/lib/libkernel.sprx", "libkernel_sys.sprx",
                                       "/system/common/lib/libkernel_sys.sprx", "libkernel_web.sprx"};
    for (unsigned i = 0; i < sizeof(libs) / sizeof(libs[0]) && !(k_notify && k_create); i++) {
        int handle = -1;
        long rc = SC4(SYS_dynlib_load_prx, libs[i], 0, &handle, 0);
        append_log("load libkernel try/rc", (unsigned long)i * 1000 + (unsigned long)(rc < 0 ? -rc : rc));
        if (rc || handle < 0)
            continue;
        if (!k_notify)
            k_notify = (notify_fn)lookup(handle, "sceKernelSendNotificationRequest");
        if (!k_create) {
            k_create = (create_fn)lookup(handle, "scePthreadCreate");
            k_join = (join_fn)lookup(handle, "scePthreadJoin");
            k_attr_init = (attr_init_fn)lookup(handle, "scePthreadAttrInit");
            k_attr_destroy_raw = (attr_init_fn)lookup(handle, "scePthreadAttrDestroy");
            k_attr_stack = (attr_stack_fn)lookup(handle, "scePthreadAttrSetstacksize");
        }
    }
    append_log("resolved notify/threads", (unsigned long)(k_notify != 0) * 10 + (k_create != 0));
    return k_notify ? 0 : -1;
}

/* ---------- platform for notify_core ---------- */
struct ts_ {
    long sec, nsec;
};
static uint64_t p_millis(void) {
    struct ts_ t = {0, 0};
    SC2(SYS_clock_gettime, 4 /* CLOCK_MONOTONIC */, &t);
    return (uint64_t)t.sec * 1000u + (uint64_t)t.nsec / 1000000u;
}
static uint32_t p_unix_time(void) {
    struct {
        long sec, usec;
    } tv = {0, 0};
    return SC2(SYS_gettimeofday, &tv, 0) ? 0 : (uint32_t)tv.sec;
}
static void nap(unsigned ms) {
    struct ts_ t = {(long)(ms / 1000), (long)(ms % 1000) * 1000000L};
    SC2(SYS_nanosleep, &t, 0);
}
static void p_sleep(unsigned ms) {
    while (ms && !stop_flag) { /* in slices: a stop request must not wait long */
        unsigned slice = ms < 100 ? ms : 100;
        nap(slice);
        ms -= slice;
    }
}
struct pollfd_ {
    int fd;
    short events, revents;
};
#define POLLIN_ 0x0001
#define POLLOUT_ 0x0004
#define SOL_SOCKET_ 0xffff
#define SO_ERROR_ 0x1007
#define SO_NOSIGPIPE_ 0x0800
#define SO_NBIO_ 0x1200
static int p_connect(uint32_t ip, int port) {
    long fd = SC3(SYS_socket, 2 /* AF_INET */, 1 /* SOCK_STREAM */, 0);
    if (fd < 0) { /* the PS4's own socket call (libkernel's socket() uses it) */
        static int told;
        if (!told++)
            append_log("socket errno, trying socketex", (unsigned long)-fd);
        fd = SC4(SYS_socketex, "orbit", 2, 1, 0);
    }
    if (fd < 0) {
        append_log("socket failed errno", (unsigned long)-fd);
        return -1;
    }
    int one = 1, off = 0;
    SC6(SYS_setsockopt, fd, SOL_SOCKET_, SO_NOSIGPIPE_, &one, sizeof(one), 0);
    struct {
        uint8_t len, family;
        uint16_t port;
        uint32_t addr;
        uint8_t zero[8];
    } a;
    memset(&a, 0, sizeof(a));
    a.len = sizeof(a);
    a.family = 2;
    a.port = (uint16_t)((port & 0xff) << 8 | (port >> 8 & 0xff));
    a.addr = (uint32_t)((ip & 0xff) << 24 | (ip >> 8 & 0xff) << 16 | (ip >> 16 & 0xff) << 8 | ip >> 24);
    int nbio = SC6(SYS_setsockopt, fd, SOL_SOCKET_, SO_NBIO_, &one, sizeof(one), 0) == 0;
    long rc = SC3(SYS_connect, fd, &a, sizeof(a));
    if (rc) {
        struct pollfd_ w = {(int)fd, POLLOUT_, 0};
        int err = 0;
        unsigned len = sizeof(err);
        if (!nbio || SC3(SYS_poll, &w, 1, 10000) != 1 ||
            SC6(SYS_getsockopt, fd, SOL_SOCKET_, SO_ERROR_, &err, &len, 0) || err) {
            SC1(SYS_close, fd);
            return -1;
        }
    }
    if (nbio) /* blocking again; recv waits through poll() */
        SC6(SYS_setsockopt, fd, SOL_SOCKET_, SO_NBIO_, &off, sizeof(off), 0);
    return (int)fd;
}
static int p_send(int fd, const void *buf, size_t n) {
    const uint8_t *p = buf;
    while (n) {
        long k = SC6(SYS_sendto, fd, p, n, 0, 0, 0);
        if (k <= 0)
            return -1;
        p += k;
        n -= (size_t)k;
    }
    return 0;
}
static int p_recv(int fd, void *buf, size_t n, unsigned ms) {
    struct pollfd_ r = {fd, POLLIN_, 0};
    long ready = SC3(SYS_poll, &r, 1, (long)ms);
    if (ready == 0)
        return 0;
    if (ready < 0)
        return -1;
    long k = SC6(SYS_recvfrom, fd, buf, n, 0, 0, 0);
    return k > 0 ? (int)k : -1;
}
static void p_close(int fd) { SC1(SYS_close, fd); }
static void p_notify(const char *text) {
    static OrbisNotificationRequest req; /* 3 KB: not on the worker stack; one at a time */
    static volatile int busy;
    while (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE))
        nap(10);
    memset(&req, 0, sizeof(req));
    req.type = NotificationRequest;
    req.targetId = -1;
    req.useIconImageUri = 1;
    size_t n = strlen(text);
    if (n > sizeof(req.message) - 1)
        n = sizeof(req.message) - 1;
    memcpy(req.message, text, n);
    static const char icon[] = "cxml://psnotification/tex_icon_system";
    memcpy(req.iconUri, icon, sizeof(icon));
    int rc = k_notify ? k_notify(0, &req, sizeof(req), 0) : -1;
    __atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
    append_log("notification rc", (unsigned long)(uint32_t)rc);
}
static int p_read(const char *path, char *buf, size_t cap) {
    long fd = SC3(SYS_open, path, O_RDONLY_, 0);
    if (!strcmp(path, NOTIFY_CONFIG)) { /* Test 8: "waiting, reason 1" on hardware - why? */
        static long state = 1; /* 1 = not tried yet, 0 = opened, < 0 = -errno */
        long now = fd < 0 ? fd : 0;
        if (now != state) {
            state = now;
            if (fd < 0)
                append_log("notify.cfg open errno", (unsigned long)-fd);
            else
                append_log("notify.cfg opened", 0);
        }
    }
    if (fd < 0)
        return -1;
    size_t got = 0;
    while (got < cap) {
        long k = SC3(SYS_read, fd, buf + got, cap - got);
        if (k <= 0)
            break;
        got += (size_t)k;
    }
    SC1(SYS_close, fd);
    return (int)got;
}
static void p_entropy(uint8_t out[24]) { /* nonce material, need not be secret (notify_core.h) */
    static uint32_t counter;
    uint64_t t = p_millis();
    uint32_t pid = (uint32_t)SC0(SYS_getpid), c = __atomic_add_fetch(&counter, 1, __ATOMIC_RELAXED);
    for (int i = 0; i < 24; i++)
        out[i] = (uint8_t)((t >> (i % 8 * 8)) ^ (pid >> (i % 4 * 8)) ^ (c >> (i % 4 * 8)) ^ (i * 151u));
}
/* filled in at run time (no pointer table in the data: nothing for a loader to relocate) */
static NotifyPlatform platform;
static void platform_init(void) {
    platform.connect = p_connect;
    platform.send = p_send;
    platform.recv = p_recv;
    platform.close = p_close;
    platform.millis = p_millis;
    platform.unix_time = p_unix_time;
    platform.sleep_ms = p_sleep;
    platform.notify = p_notify;
    platform.read_file = p_read;
    platform.entropy = p_entropy;
    platform.log = append_log;
    platform.stop = &stop_flag;
}

/* ---------- markers ---------- */
static int marker_fresh(void) {
    char buf[24];
    int n = p_read(ACTIVE_FILE, buf, sizeof(buf) - 1);
    unsigned long t = 0;
    for (int i = 0; i < n && buf[i] >= '0' && buf[i] <= '9'; i++)
        t = t * 10 + (unsigned long)(buf[i] - '0');
    uint32_t now = p_unix_time();
    return t && (now >= t ? now - t < 30 : t - now < 30);
}
static void marker_write(void) {
    char text[24];
    size_t at = 0;
    put_num(text, sizeof(text), &at, p_unix_time());
    long fd = SC3(SYS_open, ACTIVE_FILE, O_WRONLY_ | O_CREAT_ | O_TRUNC_, 0666);
    if (fd >= 0) {
        SC3(SYS_write, fd, text, at);
        SC1(SYS_close, fd);
        static int opened; /* the app runs as another user and reads it */
        if (!opened)
            opened = 1, SC2(SYS_chmod, ACTIVE_FILE, 0666);
    }
}
static int file_exists(const char *path) {
    long fd = SC3(SYS_open, path, O_RDONLY_, 0);
    if (fd < 0)
        return 0;
    SC1(SYS_close, fd);
    return 1;
}

/* ---------- workers ---------- */
static void *worker(void *arg) {
    int index = (int)(intptr_t)arg;
    p_sleep(START_DELAY_MS + (unsigned)index * 500);
    if (!stop_flag)
        notify_worker(&platform, index);
    return 0;
}

/* Test 6 on hardware: the log ended right after the first notification - scePthread* from a
 * GoldHEN payload never came back. Threads are now plain FreeBSD kernel threads (thr_new) on our
 * own stacks; the code they run uses no TLS (freestanding, no stack protector, no errno). */
#define WORKER_STACK (128 * 1024)
static unsigned char worker_stacks[NOTIFY_HOSTS][WORKER_STACK] __attribute__((aligned(64)));
static volatile int workers_done;
struct thr_param_ {
    void (*start_func)(void *);
    void *arg;
    char *stack_base;
    size_t stack_size;
    char *tls_base;
    size_t tls_size;
    long *child_tid, *parent_tid;
    int flags;
    void *rtp;
    void *spare[3];
};
static void thread_entry(void *arg) {
    worker(arg);
    __atomic_add_fetch(&workers_done, 1, __ATOMIC_RELEASE);
    for (;;)
        SC1(SYS_thr_exit, 0);
}
static int start_thread(int index) {
    static long tids[NOTIFY_HOSTS];
    struct thr_param_ prm;
    memset(&prm, 0, sizeof(prm));
    prm.start_func = thread_entry;
    prm.arg = (void *)(intptr_t)index;
    prm.stack_base = (char *)worker_stacks[index];
    prm.stack_size = WORKER_STACK;
    prm.child_tid = &tids[index];
    prm.parent_tid = &tids[index];
    long rc = SC2(SYS_thr_new, &prm, sizeof(prm));
    append_log("thr_new slot/rc", (unsigned long)index * 1000 + (unsigned long)(rc < 0 ? -rc : rc));
    return rc == 0 ? 0 : -1;
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;
    platform_init();
    SC2(SYS_mkdir, "/data/orbit", 0777);
    append_log("payload start, pid", (unsigned long)SC0(SYS_getpid));
    if (marker_fresh()) {
        /* another copy runs (AutoRun at boot, then "Background installer" sent a newer one):
         * ask it to end and take over, so an update works without a restart */
        append_log("other copy running, asking it to stop", 0);
        long s = SC3(SYS_open, STOP_FILE, O_WRONLY_ | O_CREAT_ | O_TRUNC_, 0666);
        if (s >= 0)
            SC1(SYS_close, s);
        int waited = 0;
        while (file_exists(ACTIVE_FILE) && marker_fresh() && waited < 450)
            nap(100), waited++;
        if (file_exists(ACTIVE_FILE) && marker_fresh()) {
            append_log("other copy did not stop, exit", 0);
            SC1(SYS_unlink, STOP_FILE);
            return 0;
        }
        append_log("took over after ms", (unsigned long)waited * 100);
    }
    SC1(SYS_unlink, STOP_FILE); /* an old stop request must not end a fresh start */
    marker_write();
    resolve();
    p_notify("ORBIT: background notifications on");
    int count = 0;
    for (int i = 0; i < NOTIFY_HOSTS; i++) {
        if (start_thread(i))
            break;
        count++;
    }
    append_log("workers", (unsigned long)count);
    unsigned rounds = 0;
    while (!stop_flag) {
        if (++rounds % 120 == 0) /* 1.5.1: every 10 minutes, to see in a test log how long it ran */
            append_log("still running, minutes", rounds / 12);
        if (!count) /* no threads available: serve the first host in this thread */
            notify_worker(&platform, 0);
        else
            p_sleep(RENEW_MS);
        if (file_exists(STOP_FILE)) {
            append_log("stop requested", 0);
            stop_flag = 1;
            break;
        }
        marker_write();
    }
    for (int waited = 0; __atomic_load_n(&workers_done, __ATOMIC_ACQUIRE) < count && waited < 300; waited++)
        nap(100); /* workers see stop_flag within their receive timeout */
    SC1(SYS_unlink, STOP_FILE);
    SC1(SYS_unlink, ACTIVE_FILE);
    append_log("payload end", 0);
    return 0;
}

/* entry point: GoldHEN calls it like a function; align the stack, run main, return */
__asm__(".text\n"
        ".global _start\n"
        "_start:\n"
        "  pushq %rbp\n"
        "  movq %rsp, %rbp\n"
        "  andq $-16, %rsp\n"
        "  xorl %edi, %edi\n"
        "  xorl %esi, %esi\n"
        "  callq main\n"
        "  movq %rbp, %rsp\n"
        "  popq %rbp\n"
        "  retq\n");

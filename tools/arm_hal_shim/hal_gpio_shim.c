/*
 * LD_PRELOAD shim for RCD 330 on QEMU:
 * 1. Emulates /sys/class/gpio entries in /tmp/gpio_emu so libHAL.so GPIO calls
 *    succeed without EBUSY from kernel-claimed CS pins.
 * 2. Bridges SPI IPCL transfers to rcd330-vip MMIO (0x021fc000).
 *    The SRQ worker receives SIGIO for outbound frames, pending RX and ACKs.
 * 3. With QEMU_ALPS_UART=1 (set by /sbin/init) /dev/ttymxc4 is the real
 *    i.MX6 UART5 (SDMA-driven) wired to the QEMU rcd330-alps-bt chardev, and
 *    writes to the emulated gpio176 (C210 BT_RST) value are mirrored to the
 *    rcd330-vip MMIO BT_RST register (+0x28). Otherwise /dev/ttymxc4 is a
 *    legacy pipe stub and BT_VER from /pss1/stdplus.ini is reported to
 *    opt/pwr_agent via VMF(0x0B, 0x04) [0x04, hi, lo].
 * 4. Emulates /dev/mtd5 backed by /pss2/mtd5.bin (12 MiB, 0xFF-erased) with
 *    MEMGETBADBLOCK and MEMERASE ioctls across concurrent fds, and optionally
 *    redirects non-mutating /dev/mtd0 opens (O_RDONLY/O_RDWR) to read-only
 *    /pss2/mtd0.bin when present.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <unistd.h>

static pthread_mutex_t g_shim_lock = PTHREAD_MUTEX_INITIALIZER;

static int g_v850srq_fd = -1;
static int g_v850srq_is_real = 0;
static int g_spidev_fd = -1;
static int g_bt_rst_fd = -1;  /* emulated /sys/class/gpio/gpio176/value */
static pthread_t g_srq_thread;
static int g_srq_thread_created = 0;
static int g_srq_thread_started = 0;
static int g_bt_ver_thread_started = 0;
static volatile uint32_t *g_vip_mmio = NULL;
static uint8_t g_rx_stash[1024];
static uint16_t g_rx_stash_len = 0;
static uint8_t g_tx_hdr[2];
static uint16_t g_tx_expect = 0;
static int g_expect_ack = 0;
static int g_need_ack_sigio = 0;
static int g_tx_pending = 0;
static int g_tx_msg_id = -1;

#define MTD5_SIZE 0x00C00000u
#define MTD5_MAX_FDS 16
static pthread_mutex_t g_mtd5_init_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_mtd5_fds[MTD5_MAX_FDS] = {
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1
};

static int track_mtd5_fd(int fd) {
    if (fd < 0) return -1;
    int slot = -1;
    pthread_mutex_lock(&g_shim_lock);
    for (size_t i = 0; i < MTD5_MAX_FDS; i++) {
        if (g_mtd5_fds[i] == fd) {
            slot = (int)i;
            break;
        }
        if (g_mtd5_fds[i] < 0 && slot < 0) {
            slot = (int)i;
        }
    }
    if (slot >= 0) {
        g_mtd5_fds[slot] = fd;
    }
    pthread_mutex_unlock(&g_shim_lock);
    return (slot >= 0) ? 0 : -1;
}

static void untrack_mtd5_fd(int fd) {
    if (fd < 0) return;
    pthread_mutex_lock(&g_shim_lock);
    for (size_t i = 0; i < MTD5_MAX_FDS; i++) {
        if (g_mtd5_fds[i] == fd) {
            g_mtd5_fds[i] = -1;
        }
    }
    pthread_mutex_unlock(&g_shim_lock);
}

static int is_mtd5_fd(int fd) {
    if (fd < 0) return 0;
    int found = 0;
    pthread_mutex_lock(&g_shim_lock);
    for (size_t i = 0; i < MTD5_MAX_FDS; i++) {
        if (g_mtd5_fds[i] == fd) {
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&g_shim_lock);
    return found;
}

static int mtd5_fill_ff(int fd, uint64_t offset, uint64_t length) {
    /* Inlining must not charge every open() a 4 KiB stack frame.
     * The stock PSS VMF thread requests only 0x1000 bytes (0x9854). */
    static const uint8_t ff_buf[4096] = { [0 ... 4095] = 0xff };
    uint64_t done = 0;
    while (done < length) {
        uint64_t rem = length - done;
        size_t chunk = (rem > sizeof(ff_buf)) ? sizeof(ff_buf) : (size_t)rem;
        size_t chunk_done = 0;
        while (chunk_done < chunk) {
            ssize_t w = pwrite(fd, ff_buf + chunk_done, chunk - chunk_done,
                               (off_t)(offset + done + chunk_done));
            if (w < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return -1;
            }
            if (w == 0) {
                errno = EIO;
                return -1;
            }
            chunk_done += (size_t)w;
        }
        done += chunk;
    }
    return 0;
}

int shmget(key_t key, size_t size, int shmflg) {
    static int (*real_shmget)(key_t, size_t, int) = NULL;
    if (!real_shmget) real_shmget = dlsym(RTLD_NEXT, "shmget");
    int r = real_shmget(key, size, shmflg);
    if (r < 0 && errno == ENOENT && !(shmflg & IPC_CREAT)) {
        r = real_shmget(key, size, shmflg | IPC_CREAT);
    }
    return r;
}

int msgget(key_t key, int msgflg) {
    static int (*real_msgget)(key_t, int) = NULL;
    if (!real_msgget) real_msgget = dlsym(RTLD_NEXT, "msgget");
    int r = real_msgget(key, msgflg);
    if (r < 0 && errno == EEXIST && (msgflg & IPC_EXCL)) {
        r = real_msgget(key, msgflg & ~IPC_EXCL);
    }
    /* Do not prematurely create Android Auto SysV queues (100/300) while AAP_Application polls for aap_service */
    if (r < 0 && errno == ENOENT && !(msgflg & IPC_CREAT) &&
        key != 100 && key != 300) {
        r = real_msgget(key, msgflg | IPC_CREAT | 0666);
    }
    if (r >= 0 && msgflg == 0xfad && __atomic_load_n(&g_tx_msg_id, __ATOMIC_ACQUIRE) < 0) {
        /* First msgget(..., 0xfad) in libHAL spi_ipcl_init is tx_msg_id */
        __atomic_store_n(&g_tx_msg_id, r, __ATOMIC_RELEASE);
    }
    return r;
}

int msgsnd(int msqid, const void *msgp, size_t msgsz, int msgflg) {
    static int (*real_msgsnd)(int, const void *, size_t, int) = NULL;
    if (!real_msgsnd) real_msgsnd = dlsym(RTLD_NEXT, "msgsnd");
    int r = real_msgsnd(msqid, msgp, msgsz, msgflg);
    if (r == 0 && msgsz == 0x404) {
        /* libHAL spi_ipcl_write enqueues 0x404-byte IPCL TX frames onto tx_msg_id */
        if (__atomic_load_n(&g_tx_msg_id, __ATOMIC_ACQUIRE) < 0) {
            __atomic_store_n(&g_tx_msg_id, msqid, __ATOMIC_RELEASE);
        }
        if (msqid == __atomic_load_n(&g_tx_msg_id, __ATOMIC_ACQUIRE)) {
            __atomic_store_n(&g_tx_pending, 1, __ATOMIC_RELEASE);
            if (__atomic_load_n(&g_srq_thread_started, __ATOMIC_ACQUIRE)) {
                pthread_kill(g_srq_thread, SIGIO);
            }
        }
    }
    return r;
}

static const char *map_gpio_path(const char *path, char *buf, size_t sz) {
    if (path && strncmp(path, "/sys/class/gpio/", 16) == 0) {
        const char *rest = path + 16;
        mkdir("/tmp/gpio_emu", 0777);
        /* Flatten slashes so /sys/class/gpio/gpio83/value -> /tmp/gpio_emu/gpio83_value */
        char flat[96];
        size_t j = 0;
        for (size_t i = 0; rest[i] && j < sizeof(flat) - 1; i++) {
            flat[j++] = (rest[i] == '/') ? '_' : rest[i];
        }
        flat[j] = '\0';
        snprintf(buf, sz, "/tmp/gpio_emu/%s", flat);
        return buf;
    }
    return path;
}

struct qemu_spi_ioc_transfer {
    uint64_t tx_buf;
    uint64_t rx_buf;
    uint32_t len;
    uint32_t speed_hz;
    uint16_t delay_usecs;
    uint8_t bits_per_word;
    uint8_t cs_change;
    uint32_t pad;
};

static volatile uint32_t *get_vip_mmio(int (*real_open)(const char *, int, ...)) {
    volatile uint32_t *cur = __atomic_load_n(&g_vip_mmio, __ATOMIC_ACQUIRE);
    if (cur) return cur;
    int mfd_to_close = -1;
    pthread_mutex_lock(&g_shim_lock);
    cur = __atomic_load_n(&g_vip_mmio, __ATOMIC_ACQUIRE);
    if (!cur) {
        int mfd = real_open("/dev/mem", O_RDWR | O_SYNC);
        if (mfd >= 0) {
            void *p = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, mfd, 0x021fc000);
            mfd_to_close = mfd;
            if (p != MAP_FAILED) {
                cur = (volatile uint32_t *)p;
                __atomic_store_n(&g_vip_mmio, cur, __ATOMIC_RELEASE);
            }
        }
    }
    pthread_mutex_unlock(&g_shim_lock);
    if (mfd_to_close >= 0) {
        close(mfd_to_close);
    }
    return cur;
}

static void *v850srq_sigio_thread(void *arg) {
    int (*real_open)(const char *, int, ...) = (int (*)(const char *, int, ...))arg;
    volatile uint32_t *mmio = get_vip_mmio(real_open);
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGIO);
    pthread_sigmask(SIG_UNBLOCK, &signals, NULL);
    for (;;) {
        usleep(5000);
        int fire = 0;

        /* 1. Single-shot ACK completion (libHAL DAT_0001936c: 1 -> 0) */
        if (__atomic_exchange_n(&g_need_ack_sigio, 0, __ATOMIC_ACQ_REL) > 0) {
            fire = 1;
        }
        /* 2. Pending VIP -> SoC RX frame in rcd330-vip queue */
        if (!fire && mmio && (mmio[0x18 / 4] & 1u)) {
            fire = 1;
        }
        /* 3. Pending outbound SoC -> VIP TX frame in libHAL tx_msg_id */
        if (!fire && __atomic_exchange_n(&g_tx_pending, 0, __ATOMIC_ACQ_REL)) {
            fire = 1;
        }
        if (!fire) {
            int qid = __atomic_load_n(&g_tx_msg_id, __ATOMIC_ACQUIRE);
            if (qid >= 0) {
                struct msqid_ds ds;
                if (msgctl(qid, IPC_STAT, &ds) == 0 && ds.msg_qnum > 0) {
                    fire = 1;
                }
            }
        }
        if (fire) {
            raise(SIGIO);
        }
    }
    return NULL;
}

/* 16-byte 32-bit ARM Linux struct input_event */
struct arm_input_event {
    uint32_t tv_sec;
    uint32_t tv_usec;
    uint16_t type;
    uint16_t code;
    int32_t value;
};

static int g_event0_wfd = -1;
static int g_event0_thread_started = 0;

static void *event0_poll_thread(void *arg) {
    int (*real_open)(const char *, int, ...) = (int (*)(const char *, int, ...))arg;
    volatile uint32_t *mmio = get_vip_mmio(real_open);
    if (!mmio) return NULL;
    for (;;) {
        uint32_t st = mmio[0x18 / 4];
        if (st & 2u) {
            uint32_t ev = mmio[0x20 / 4];
            while (ev & 0x80000000u) {
                struct arm_input_event ie;
                memset(&ie, 0, sizeof(ie));
                ie.type = 1; /* EV_KEY */
                ie.code = (uint16_t)((ev >> 8) & 0xffffu);
                ie.value = (int32_t)(ev & 0xffu);
                int wfd = __atomic_load_n(&g_event0_wfd, __ATOMIC_ACQUIRE);
                if (wfd >= 0) {
                    ssize_t w = write(wfd, &ie, sizeof(ie));
                    (void)w;
                }
                ev = mmio[0x20 / 4];
            }
        }
        usleep(5000);
    }
    return NULL;
}

static uint16_t read_bt_ver_from_ini(void) {
    FILE *fp = fopen("/pss1/stdplus.ini", "r");
    if (!fp) fp = fopen("/opt/stdplus.ini", "r");
    uint16_t ver_vip = 0;
    uint16_t ver_fallback = 0;
    if (fp) {
        char line[256];
        int in_vip = 0;
        while (fgets(line, sizeof(line), fp)) {
            char *s = line;
            while (*s == ' ' || *s == '\t') s++;
            size_t len = strlen(s);
            while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' ||
                               s[len - 1] == ' ' || s[len - 1] == '\t')) {
                s[--len] = '\0';
            }
            if (len == 0 || *s == '#' || *s == ';') {
                continue;
            }
            if (*s == '[') {
                in_vip = (strcmp(s, "[VIP]") == 0);
                continue;
            }
            if (strncmp(s, "BT_VER", 6) == 0) {
                char *p = s + 6;
                while (*p == ' ' || *p == '\t') p++;
                if (*p == '=') {
                    p++;
                    while (*p == ' ' || *p == '\t') p++;
                    char *endptr = NULL;
                    unsigned long parsed = strtoul(p, &endptr, 16);
                    if (endptr != p && parsed > 0 && parsed <= 0xFFFFul) {
                        if (in_vip) {
                            ver_vip = (uint16_t)parsed;
                        } else if (ver_fallback == 0) {
                            ver_fallback = (uint16_t)parsed;
                        }
                    }
                }
            }
        }
        fclose(fp);
    }
    return ver_vip ? ver_vip : (ver_fallback ? ver_fallback : 0xC210u);
}

static void *bt_version_announce_thread(void *arg) {
    (void)arg;
    typedef int (*fn_conn_t)(const char *, int, int, int, int);
    typedef int (*fn_send_t)(int, const void *);
    typedef int (*fn_disc_t)(int);
    fn_conn_t fn_conn = (fn_conn_t)dlsym(RTLD_DEFAULT, "nw_vmf_connect");
    fn_send_t fn_send = (fn_send_t)dlsym(RTLD_DEFAULT, "nw_vmf_send_basic");
    fn_disc_t fn_disc = (fn_disc_t)dlsym(RTLD_DEFAULT, "nw_vmf_disconnect");
    if (!fn_conn || !fn_send) {
        return NULL;
    }

    uint16_t bt_ver = read_bt_ver_from_ini();
    uint8_t msg[64];
    memset(msg, 0, sizeof(msg));
    msg[0] = 0x02;
    msg[0x14] = 0x0b; /* POWER_AGENT_IN */
    msg[0x15] = 0x04; /* Sub 4, case 4: BT version */
    msg[0x18] = 3;
    msg[0x19] = 0;
    msg[0x1a] = 0x04;
    msg[0x1b] = (uint8_t)((bt_ver >> 8) & 0xffu);
    msg[0x1c] = (uint8_t)(bt_ver & 0xffu);

    /* Wait briefly for opt/pwr_agent and opt/hmi to subscribe, then announce BT_VER */
    for (int attempt = 0; attempt < 5; attempt++) {
        sleep(2);
        int fd = fn_conn("bt_ver_emu", 0, 0, 0x1e, 0x280);
        if (fd >= 1) {
            fn_send(fd, msg);
            if (fn_disc) fn_disc(fd);
            /* Re-announce once more after HMI finishes subscribing to 0x0c:0x0a */
            if (attempt >= 1) {
                break;
            }
        }
    }
    return NULL;
}

static int alps_uart_passthrough_enabled(void) {
    const char *v = getenv("QEMU_ALPS_UART");
    return v && strcmp(v, "1") == 0;
}

static int open_virtual_bt_uart(void) {
    int pfd[2];
    if (pipe(pfd) != 0) return -1;
    pthread_mutex_lock(&g_shim_lock);
    if (!g_bt_ver_thread_started) {
        g_bt_ver_thread_started = 1;
        pthread_t th;
        if (pthread_create(&th, NULL, bt_version_announce_thread, NULL) == 0) {
            pthread_detach(th);
        }
    }
    pthread_mutex_unlock(&g_shim_lock);
    /* Keep write-end open so read() blocks cleanly instead of spinning on EOF */
    (void)pfd[1];
    return pfd[0];
}

static int open_virtual_event0(int (*real_open)(const char *, int, ...)) {
    int pfd[2];
    if (pipe(pfd) != 0) return -1;
    pthread_mutex_lock(&g_shim_lock);
    int old_wfd = __atomic_exchange_n(&g_event0_wfd, pfd[1], __ATOMIC_ACQ_REL);
    if (!g_event0_thread_started) {
        g_event0_thread_started = 1;
        pthread_t th;
        if (pthread_create(&th, NULL, event0_poll_thread, (void *)real_open) == 0) {
            pthread_detach(th);
        }
    }
    pthread_mutex_unlock(&g_shim_lock);
    if (old_wfd >= 0) {
        close(old_wfd);
    }
    fprintf(stderr, "hal_shim: virtual /dev/event0 pipe -> fd=%d\n", pfd[0]);
    return pfd[0];
}

static int open_v850srq(int (*real_open)(const char *, int, ...), int flags) {
    int fd = real_open("/dev/v850srq", flags);
    if (fd >= 0) {
        g_v850srq_fd = fd;
        g_v850srq_is_real = 1;
        return fd;
    }
    int pfd[2];
    if (pipe(pfd) == 0) {
        g_v850srq_fd = pfd[0];
        g_v850srq_is_real = 0;
        return pfd[0];
    }
    return -1;
}

int ioctl(int fd, unsigned long req, ...) {
    static int (*real_ioctl)(int, unsigned long, ...) = NULL;
    static int (*real_open)(const char *, int, ...) = NULL;
    if (!real_ioctl) real_ioctl = dlsym(RTLD_NEXT, "ioctl");
    if (!real_open) real_open = dlsym(RTLD_NEXT, "open");
    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);

    if (is_mtd5_fd(fd)) {
        if (req == 0x40084d0bUL) { /* MEMGETBADBLOCK */
            if (!arg) {
                errno = EFAULT;
                return -1;
            }
            int64_t off = 0;
            memcpy(&off, arg, sizeof(off));
            if (off < 0 || (uint64_t)off >= (uint64_t)MTD5_SIZE) {
                errno = EINVAL;
                return -1;
            }
            return 0;
        }
        if (req == 0x40084d02UL) { /* MEMERASE */
            if (!arg) {
                errno = EFAULT;
                return -1;
            }
            struct {
                uint32_t start;
                uint32_t length;
            } ei;
            memcpy(&ei, arg, sizeof(ei));
            if (ei.start > MTD5_SIZE || ei.length > MTD5_SIZE - ei.start) {
                errno = EINVAL;
                return -1;
            }
            return mtd5_fill_ff(fd, ei.start, ei.length);
        }
    }

    /* Intercept SPI_IOC_MESSAGE(N) on spidev */
    if (fd >= 0 && fd == g_spidev_fd && ((req & 0xff00ffffUL) == 0x40006b00UL) && arg) {
        volatile uint32_t *mmio = get_vip_mmio(real_open);
        if (mmio) {
            struct qemu_spi_ioc_transfer *tr = (struct qemu_spi_ioc_transfer *)arg;
            const uint8_t *tx = (const uint8_t *)(uintptr_t)tr->tx_buf;
            uint8_t *rx = (uint8_t *)(uintptr_t)tr->rx_buf;

            if (tr->len == 2) {
                g_tx_hdr[0] = tx ? tx[0] : 0;
                g_tx_hdr[1] = tx ? tx[1] : 0;
                g_tx_expect = ((uint16_t)g_tx_hdr[0] << 8) | g_tx_hdr[1];
                g_expect_ack = (g_tx_expect == 0x0005 || g_tx_expect == 0x0500);
                if (rx) {
                    rx[0] = 0;
                    rx[1] = 0;
                    if (g_expect_ack) {
                        rx[0] = 0x00;
                        rx[1] = 0x05;
                        g_rx_stash_len = 0;
                    } else {
                        uint32_t n = mmio[0x10 / 4];
                        if (n >= 2 && n <= sizeof(g_rx_stash)) {
                            for (uint32_t i = 0; i < n; i++) {
                                g_rx_stash[i] = (uint8_t)mmio[0x14 / 4];
                            }
                            g_rx_stash_len = (uint16_t)n;
                            rx[0] = g_rx_stash[0];
                            rx[1] = g_rx_stash[1];
                        } else {
                            g_rx_stash_len = 0;
                        }
                        if (g_tx_expect == 0 && g_rx_stash_len == 0) {
                            /* Empty newframe in libHAL (0x13854:141) still transitions DAT_0001936c -> 1 */
                            __atomic_store_n(&g_need_ack_sigio, 1, __ATOMIC_RELEASE);
                        }
                    }
                }
            } else {
                if (g_expect_ack) {
                    /* Completing ACK transitions libHAL DAT_0001936c: 1 -> 0 */
                    g_expect_ack = 0;
                    __atomic_store_n(&g_need_ack_sigio, 0, __ATOMIC_RELEASE);
                    if (rx && tr->len > 0) {
                        memset(rx, 0, tr->len);
                        if (tr->len >= 3) {
                            rx[0] = 0x01; rx[1] = 0x23; rx[2] = 0x48;
                        }
                    }
                } else {
                    if (tx && g_tx_expect >= 6 && g_tx_expect <= (uint32_t)tr->len + 2) {
                        mmio[0x00 / 4] = 0;
                        mmio[0x04 / 4] = g_tx_hdr[0];
                        mmio[0x04 / 4] = g_tx_hdr[1];
                        for (uint32_t i = 0; i < g_tx_expect - 2; i++) {
                            mmio[0x04 / 4] = tx[i];
                        }
                        mmio[0x08 / 4] = 1;
                    } else if (tx && tr->len >= 6) {
                        uint16_t flen = ((uint16_t)tx[0] << 8) | tx[1];
                        if (flen >= 6 && flen <= tr->len) {
                            mmio[0x00 / 4] = 0;
                            for (uint16_t i = 0; i < flen; i++) {
                                mmio[0x04 / 4] = tx[i];
                            }
                            mmio[0x08 / 4] = 1;
                        }
                    }
                    if (rx && tr->len > 0) {
                        memset(rx, 0, tr->len);
                        if (g_rx_stash_len > 2) {
                            uint16_t rem = g_rx_stash_len - 2;
                            uint16_t cp = (tr->len < rem) ? (uint16_t)tr->len : rem;
                            memcpy(rx, &g_rx_stash[2], cp);
                            g_rx_stash_len = 0;
                        }
                    }
                    /* Exactly 1 ACK SIGIO returns libHAL DAT_0001936c from 1 -> 0 */
                    __atomic_store_n(&g_need_ack_sigio, 1, __ATOMIC_RELEASE);
                }
                g_tx_expect = 0;
            }
            return (int)tr->len;
        }
    }
    return real_ioctl(fd, req, arg);
}

int fcntl(int fd, int cmd, ...) {
    static int (*real_fcntl)(int, int, ...) = NULL;
    if (!real_fcntl) real_fcntl = dlsym(RTLD_NEXT, "fcntl");
    va_list ap;
    va_start(ap, cmd);
    unsigned long arg = va_arg(ap, unsigned long);
    va_end(ap);
    if (fd >= 0 && fd == g_v850srq_fd && cmd == F_SETFL && (arg & O_ASYNC)) {
        static int (*real_open)(const char *, int, ...) = NULL;
        if (!real_open) real_open = dlsym(RTLD_NEXT, "open");
        get_vip_mmio(real_open);
        int started_now = 0;
        pthread_mutex_lock(&g_shim_lock);
        if (!g_srq_thread_created) {
            if (pthread_create(&g_srq_thread, NULL, v850srq_sigio_thread, (void *)real_open) == 0) {
                pthread_detach(g_srq_thread);
                g_srq_thread_created = 1;
                started_now = 1;
            }
        }
        pthread_mutex_unlock(&g_shim_lock);
        if (started_now) {
            __atomic_store_n(&g_srq_thread_started, 1, __ATOMIC_RELEASE);
        }
        /* libHAL's SIGIO handler takes locks and closes GPIO files. A
         * process-wide interrupt can reenter close() under g_shim_lock.
         * Let only the SRQ worker run it when MMIO polling is available. */
        if (g_v850srq_is_real) {
            if (__atomic_load_n(&g_srq_thread_started, __ATOMIC_ACQUIRE) &&
                __atomic_load_n(&g_vip_mmio, __ATOMIC_ACQUIRE)) {
                arg &= ~O_ASYNC;
            }
            return real_fcntl(fd, cmd, arg);
        }
        return 0;
    }
    if (fd >= 0 && fd == g_v850srq_fd && !g_v850srq_is_real) {
        return 0;
    }
    return real_fcntl(fd, cmd, arg);
}

int close(int fd) {
    static int (*real_close)(int) = NULL;
    if (!real_close) real_close = dlsym(RTLD_NEXT, "close");
    if (fd >= 0) {
        if (fd == g_v850srq_fd) {
            g_v850srq_fd = -1;
            g_v850srq_is_real = 0;
        }
        if (fd == g_spidev_fd) {
            g_spidev_fd = -1;
        }
        if (fd == g_bt_rst_fd) {
            g_bt_rst_fd = -1;
        }
        untrack_mtd5_fd(fd);
    }
    return real_close(fd);
}

static int open_gpio_emu(int (*real_open_fn)(const char *, int, ...), const char *mapped_path) {
    int fd = real_open_fn(mapped_path, O_RDWR | O_CREAT, 0666);
    if (fd >= 0 && strstr(mapped_path, "gpio176_value") && alps_uart_passthrough_enabled()) {
        /* opt/bt bt_hw_init (0x51a38) drives the C210 reset line through here */
        g_bt_rst_fd = fd;
        get_vip_mmio(real_open_fn);
    }
    if (fd >= 0 && strstr(mapped_path, "gpio44_value")) {
        volatile uint32_t *mmio = get_vip_mmio(real_open_fn);
        const char *val = (!mmio || (mmio[0x18 / 4] & 4u)) ? "1\n" : "0\n";
        struct stat st;
        if (fstat(fd, &st) == 0 && st.st_size > 2) {
            if (ftruncate(fd, 2) < 0) {
                /* ignore */
            }
        }
        if (lseek(fd, 0, SEEK_SET) == 0) {
            ssize_t w = write(fd, val, 2);
            (void)w;
            lseek(fd, 0, SEEK_SET);
        }
    }
    return fd;
}

ssize_t write(int fd, const void *buf, size_t count) {
    static ssize_t (*real_write)(int, const void *, size_t) = NULL;
    if (!real_write) real_write = dlsym(RTLD_NEXT, "write");
    if (fd >= 0 && fd == g_bt_rst_fd && count >= 1 && buf) {
        volatile uint32_t *mmio = __atomic_load_n(&g_vip_mmio, __ATOMIC_ACQUIRE);
        if (mmio) {
            mmio[0x28 / 4] = (((const char *)buf)[0] == '0') ? 0u : 1u;
        }
    }
    return real_write(fd, buf, count);
}

static int open_virtual_mtd5(int (*real_open_fn)(const char *, int, ...), int flags) {
    pthread_mutex_lock(&g_mtd5_init_lock);
    (void)mkdir("/pss2", 0755);
    int fd = real_open_fn("/pss2/mtd5.bin", O_RDWR | O_CREAT | (flags & O_CLOEXEC), 0666);
    if (fd < 0) {
        int saved = errno;
        pthread_mutex_unlock(&g_mtd5_init_lock);
        errno = saved;
        return -1;
    }
    struct stat st;
    if (fstat(fd, &st) != 0) {
        int saved = errno;
        pthread_mutex_unlock(&g_mtd5_init_lock);
        close(fd);
        errno = saved;
        return -1;
    }
    if (st.st_size < 0) {
        pthread_mutex_unlock(&g_mtd5_init_lock);
        close(fd);
        errno = EINVAL;
        return -1;
    }
    if (st.st_size < (off_t)MTD5_SIZE) {
        uint64_t cur_sz = (uint64_t)st.st_size;
        if (mtd5_fill_ff(fd, cur_sz, (uint64_t)MTD5_SIZE - cur_sz) != 0) {
            int saved = errno;
            pthread_mutex_unlock(&g_mtd5_init_lock);
            close(fd);
            errno = saved;
            return -1;
        }
    }
    pthread_mutex_unlock(&g_mtd5_init_lock);

    if (lseek(fd, 0, SEEK_SET) < 0) {
        int saved = errno;
        close(fd);
        errno = saved;
        return -1;
    }
    if (track_mtd5_fd(fd) != 0) {
        close(fd);
        errno = EMFILE;
        return -1;
    }
    return fd;
}

static int open_optional_mtd0(int (*real_open_fn)(const char *, int, ...),
                              const char *pathname, int flags, int has_mode, int mode) {
    int fd = real_open_fn("/pss2/mtd0.bin", O_RDONLY | (flags & O_CLOEXEC));
    if (fd < 0) {
        if (errno == ENOENT) {
            return has_mode ? real_open_fn(pathname, flags, mode) : real_open_fn(pathname, flags);
        }
        return -1;
    }
    if ((flags & O_ACCMODE) == O_WRONLY || (flags & (O_TRUNC | O_APPEND)) != 0) {
        close(fd);
        errno = EROFS;
        return -1;
    }
    return fd;
}

static int shim_open_impl(int (*real_open_fn)(const char *, int, ...),
                          const char *pathname, int flags, int has_mode, int mode) {
    char buf[128];
    const char *p = map_gpio_path(pathname, buf, sizeof(buf));
    if (p != pathname) {
        return open_gpio_emu(real_open_fn, p);
    }
    if (pathname) {
        if (strcmp(pathname, "/dev/event0") == 0) {
            return open_virtual_event0(real_open_fn);
        }
        if (strcmp(pathname, "/dev/v850srq") == 0) {
            return open_v850srq(real_open_fn, flags);
        }
        if (strcmp(pathname, "/dev/ttymxc4") == 0 && !alps_uart_passthrough_enabled()) {
            return open_virtual_bt_uart();
        }
        if (strcmp(pathname, "/dev/mtd5") == 0) {
            return open_virtual_mtd5(real_open_fn, flags);
        }
        if (strcmp(pathname, "/dev/mtd0") == 0) {
            return open_optional_mtd0(real_open_fn, pathname, flags, has_mode, mode);
        }
        if (strcmp(pathname, "/proc/sys/net/unix/max_dgram_qlen") == 0 &&
            (flags & O_ACCMODE) != O_RDONLY) {
            return real_open_fn("/dev/null", O_WRONLY | (flags & O_CLOEXEC));
        }
    }
    int fd = has_mode ? real_open_fn(pathname, flags, mode) : real_open_fn(pathname, flags);
    if (pathname &&
        (strcmp(pathname, "/dev/spidev0.0") == 0 || strcmp(pathname, "/dev/spidev1.0") == 0) &&
        fd >= 0) {
        fprintf(stderr, "hal_shim: opened %s -> fd=%d\n", pathname, fd);
        g_spidev_fd = fd;
    }
    return fd;
}

int open(const char *pathname, int flags, ...) {
    static int (*real_open)(const char *, int, ...) = NULL;
    if (!real_open) real_open = dlsym(RTLD_NEXT, "open");
    int has_mode = (flags & O_CREAT) != 0;
    int mode = 0;
    if (has_mode) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, int);
        va_end(ap);
    }
    return shim_open_impl(real_open, pathname, flags, has_mode, mode);
}

int open64(const char *pathname, int flags, ...) {
    static int (*real_open64)(const char *, int, ...) = NULL;
    if (!real_open64) real_open64 = dlsym(RTLD_NEXT, "open64");
    int has_mode = (flags & O_CREAT) != 0;
    int mode = 0;
    if (has_mode) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, int);
        va_end(ap);
    }
    return shim_open_impl(real_open64, pathname, flags, has_mode, mode);
}

FILE *fopen(const char *pathname, const char *mode) {
    static FILE *(*real_fopen)(const char *, const char *) = NULL;
    if (!real_fopen) real_fopen = dlsym(RTLD_NEXT, "fopen");
    if (pathname && mode &&
        strcmp(pathname, "/proc/sys/net/unix/max_dgram_qlen") == 0 &&
        (strchr(mode, 'w') != NULL || strchr(mode, 'a') != NULL || strchr(mode, '+') != NULL)) {
        return real_fopen("/dev/null", mode);
    }
    return real_fopen(pathname, mode);
}

FILE *fopen64(const char *pathname, const char *mode) {
    static FILE *(*real_fopen64)(const char *, const char *) = NULL;
    if (!real_fopen64) real_fopen64 = dlsym(RTLD_NEXT, "fopen64");
    if (pathname && mode &&
        strcmp(pathname, "/proc/sys/net/unix/max_dgram_qlen") == 0 &&
        (strchr(mode, 'w') != NULL || strchr(mode, 'a') != NULL || strchr(mode, '+') != NULL)) {
        return real_fopen64("/dev/null", mode);
    }
    return real_fopen64(pathname, mode);
}

int access(const char *pathname, int mode) {
    static int (*real_access)(const char *, int) = NULL;
    if (!real_access) real_access = dlsym(RTLD_NEXT, "access");
    if (strncmp(pathname, "/sys/class/gpio/", 16) == 0) {
        return 0;
    }
    return real_access(pathname, mode);
}

/* On slower TCG hosts, stock daemons (pss/media/audio_proc/bt/hmi) can take
 * longer than pwr_agent's 1-2 s WS_IDLE group transition timer (0xeb88,
 * event_mask=2) to subscribe to VMF and report wakeState=1, causing pwr_agent
 * to fire WS_RUNNING before the daemon has subscribed. Extending the one-shot
 * group timer has zero cost on fast hosts because pwr_agent cancels it as soon
 * as all clients in the group reply. */
int os_timer_start_one_shot_milliseconds(uint32_t timer, uint32_t ms, uint32_t event_mask) {
    static int (*real_fn)(uint32_t, uint32_t, uint32_t) = NULL;
    static int is_pwr_agent = -1;
    if (!real_fn) {
        real_fn = dlsym(RTLD_NEXT, "os_timer_start_one_shot_milliseconds");
    }
    if (is_pwr_agent < 0) {
        char comm[32] = {0};
        FILE *f = fopen("/proc/self/comm", "r");
        if (f) {
            if (fgets(comm, sizeof(comm), f)) {
                size_t n = strlen(comm);
                while (n > 0 && (comm[n - 1] == '\n' || comm[n - 1] == '\r')) {
                    comm[--n] = '\0';
                }
            }
            fclose(f);
        }
        is_pwr_agent = (strcmp(comm, "pwr_agent") == 0) ? 1 : 0;
    }
    if (is_pwr_agent == 1 && event_mask == 2 && ms > 0 && ms < 10000) {
        ms *= 5;
    }
    return real_fn ? real_fn(timer, ms, event_mask) : 0;
}

static pthread_once_t g_log_tags_once = PTHREAD_ONCE_INIT;
static const char *g_log_tags = NULL;

static void init_log_tags(void) {
    g_log_tags = getenv("QEMU_LOG_TAGS");
}

static int log_matches_filter(const char *tag, const char *fmt) {
    pthread_once(&g_log_tags_once, init_log_tags);
    if (!fmt) return 0;
    if (!g_log_tags || !g_log_tags[0]) {
        return strstr(fmt, "==== HMI ====") != NULL &&
               !strstr(fmt, "BTsubsystemNotify") &&
               !strstr(fmt, "PA_OUT_DEV_STS") &&
               !strstr(fmt, "PA_OUT_VRM_INTO") &&
               !strstr(fmt, "PA_OUT_WAKE_UP_REASON") &&
               !strstr(fmt, "PA_OUT_MODE_CHG");
    }
    if (strcmp(g_log_tags, "*") == 0) return 1;
    const char *p = g_log_tags;
    while (*p) {
        const char *comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        if (len > 0 && len < 64) {
            char tok[64];
            memcpy(tok, p, len);
            tok[len] = '\0';
            if ((tag && strstr(tag, tok)) || strstr(fmt, tok)) {
                return 1;
            }
        }
        if (!comma) break;
        p = comma + 1;
    }
    return 0;
}

void log_simple(const char *tag, const char *fmt,
                unsigned long a1, unsigned long a2, unsigned long a3, unsigned long a4,
                unsigned long a5, unsigned long a6, unsigned long a7, unsigned long a8,
                unsigned long a9, unsigned long a10) {
    static void (*real_log)(const char *, const char *,
                            unsigned long, unsigned long, unsigned long, unsigned long,
                            unsigned long, unsigned long, unsigned long, unsigned long,
                            unsigned long, unsigned long) = NULL;
    void (*fn)(const char *, const char *,
               unsigned long, unsigned long, unsigned long, unsigned long,
               unsigned long, unsigned long, unsigned long, unsigned long,
               unsigned long, unsigned long) =
        __atomic_load_n(&real_log, __ATOMIC_ACQUIRE);
    if (!fn) {
        fn = dlsym(RTLD_NEXT, "log_simple");
        if (fn) {
            __atomic_store_n(&real_log, fn, __ATOMIC_RELEASE);
        }
    }
    if (log_matches_filter(tag, fmt)) {
        flockfile(stderr);
        fprintf(stderr, fmt, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
        fputc('\n', stderr);
        funlockfile(stderr);
    }
    if (fn) fn(tag, fmt, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
}

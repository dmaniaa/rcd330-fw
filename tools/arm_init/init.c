#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef INIT_HOST_TEST
#include <linux/fb.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/sysmacros.h>
#include <termios.h>
#endif

static int parse_sysfs_dev_numbers(const char *buf,
                                   unsigned int *maj_out,
                                   unsigned int *min_out) {
    if (!buf || !maj_out || !min_out) {
        return -1;
    }
    if (buf[0] < '0' || buf[0] > '9') {
        return -1;
    }

    char *end1 = NULL;
    errno = 0;
    unsigned long maj = strtoul(buf, &end1, 10);
    if (errno != 0 || end1 == buf || *end1 != ':' || maj > 0xffffu) {
        return -1;
    }

    const char *min_start = end1 + 1;
    if (min_start[0] < '0' || min_start[0] > '9') {
        return -1;
    }

    char *end2 = NULL;
    errno = 0;
    unsigned long min = strtoul(min_start, &end2, 10);
    if (errno != 0 || end2 == min_start || min > 0xfffffu) {
        return -1;
    }

    while (*end2 == ' ' || *end2 == '\t' || *end2 == '\r' || *end2 == '\n') {
        end2++;
    }
    if (*end2 != '\0') {
        return -1;
    }

    *maj_out = (unsigned int)maj;
    *min_out = (unsigned int)min;
    return 0;
}

static int read_sysfs_dev_file(const char *dev_path,
                               unsigned int *maj_out,
                               unsigned int *min_out) {
    FILE *f = fopen(dev_path, "r");
    if (!f) {
        return -1;
    }
    char buf[64];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    if (n == 0) {
        return -1;
    }
    buf[n] = '\0';
    return parse_sysfs_dev_numbers(buf, maj_out, min_out);
}

/*
 * Locate the block device attached to uSDHC2 (sdhci-esdhc-imx.1) via:
 *   <sysfs_root>/devices/platform/sdhci-esdhc-imx.1/mmc_host/<host>/<card>/block/mmcblk* /dev
 * Returns 1 if found (populating dev_name_out, maj_out, min_out), 0 otherwise.
 */
static int find_usdhc2_block_dev(const char *sysfs_root,
                                 char *dev_name_out,
                                 size_t dev_name_sz,
                                 unsigned int *maj_out,
                                 unsigned int *min_out) {
    char host_root[512];
    int n = snprintf(host_root, sizeof(host_root),
                     "%s/devices/platform/sdhci-esdhc-imx.1/mmc_host",
                     sysfs_root);
    if (n < 0 || (size_t)n >= sizeof(host_root)) {
        return 0;
    }

    DIR *hosts = opendir(host_root);
    if (!hosts) {
        return 0;
    }

    int found = 0;
    struct dirent *he;
    while (!found && (he = readdir(hosts)) != NULL) {
        if (he->d_name[0] == '.') {
            continue;
        }

        char host_dir[512];
        n = snprintf(host_dir, sizeof(host_dir), "%s/%s", host_root, he->d_name);
        if (n < 0 || (size_t)n >= sizeof(host_dir)) {
            continue;
        }

        DIR *cards = opendir(host_dir);
        if (!cards) {
            continue;
        }

        struct dirent *ce;
        while (!found && (ce = readdir(cards)) != NULL) {
            if (ce->d_name[0] == '.' || strncmp(ce->d_name, "mmc", 3) != 0) {
                continue;
            }

            char block_dir[512];
            n = snprintf(block_dir, sizeof(block_dir), "%s/%s/block",
                         host_dir, ce->d_name);
            if (n < 0 || (size_t)n >= sizeof(block_dir)) {
                continue;
            }

            DIR *blocks = opendir(block_dir);
            if (!blocks) {
                continue;
            }

            struct dirent *be;
            while (!found && (be = readdir(blocks)) != NULL) {
                if (strncmp(be->d_name, "mmcblk", 6) != 0) {
                    continue;
                }
                if (strlen(be->d_name) >= dev_name_sz) {
                    continue;
                }

                char dev_file[512];
                n = snprintf(dev_file, sizeof(dev_file), "%s/%s/dev",
                             block_dir, be->d_name);
                if (n < 0 || (size_t)n >= sizeof(dev_file)) {
                    continue;
                }

                unsigned int maj = 0;
                unsigned int min = 0;
                if (read_sysfs_dev_file(dev_file, &maj, &min) == 0) {
                    snprintf(dev_name_out, dev_name_sz, "%s", be->d_name);
                    *maj_out = maj;
                    *min_out = min;
                    found = 1;
                }
            }
            closedir(blocks);
        }
        closedir(cards);
    }

    closedir(hosts);
    return found;
}

static int read_trimmed_sysfs_attr(const char *path, char *out, size_t out_sz) {
    if (!path || !out || out_sz == 0) {
        return -1;
    }
    FILE *f = fopen(path, "r");
    if (!f) {
        return -1;
    }
    size_t n = fread(out, 1, out_sz - 1, f);
    fclose(f);
    out[n] = '\0';
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '\t' ||
                     out[n - 1] == '\r' || out[n - 1] == '\n')) {
        out[--n] = '\0';
    }
    return n > 0 ? 0 : -1;
}

static int is_cmdline_ws(char c) {
    return c == '\0' || c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static int cmdline_has_flag(const char *cmdline_path, const char *flag) {
    if (!cmdline_path || !flag || flag[0] == '\0') {
        return 0;
    }
    FILE *f = fopen(cmdline_path, "r");
    if (!f) {
        return 0;
    }
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';

    size_t flag_len = strlen(flag);
    const char *p = buf;
    while (*p != '\0') {
        while (*p != '\0' && is_cmdline_ws(*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        const char *tok = p;
        while (*p != '\0' && !is_cmdline_ws(*p)) {
            p++;
        }
        size_t tok_len = (size_t)(p - tok);
        if (tok_len == flag_len && memcmp(tok, flag, flag_len) == 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * Locate the USB SCSI block device tagged vendor=RCD330, product=PSS_STORAGE via:
 *   <sysfs_root>/block/sd* /device/{vendor,model} + dev
 * Returns 1 if found (populating dev_name_out, maj_out, min_out), 0 otherwise.
 */
static int find_pss_scsi_block_dev(const char *sysfs_root,
                                    char *dev_name_out,
                                    size_t dev_name_sz,
                                    unsigned int *maj_out,
                                    unsigned int *min_out) {
    char block_root[512];
    int n = snprintf(block_root, sizeof(block_root), "%s/block", sysfs_root);
    if (n < 0 || (size_t)n >= sizeof(block_root)) {
        return 0;
    }

    DIR *blocks = opendir(block_root);
    if (!blocks) {
        return 0;
    }

    int found = 0;
    struct dirent *be;
    while (!found && (be = readdir(blocks)) != NULL) {
        if (strncmp(be->d_name, "sd", 2) != 0) {
            continue;
        }
        if (strlen(be->d_name) >= dev_name_sz) {
            continue;
        }

        char vendor_path[512];
        char model_path[512];
        char dev_file[512];
        n = snprintf(vendor_path, sizeof(vendor_path), "%s/%s/device/vendor",
                     block_root, be->d_name);
        if (n < 0 || (size_t)n >= sizeof(vendor_path)) {
            continue;
        }
        n = snprintf(model_path, sizeof(model_path), "%s/%s/device/model",
                     block_root, be->d_name);
        if (n < 0 || (size_t)n >= sizeof(model_path)) {
            continue;
        }
        n = snprintf(dev_file, sizeof(dev_file), "%s/%s/dev",
                     block_root, be->d_name);
        if (n < 0 || (size_t)n >= sizeof(dev_file)) {
            continue;
        }

        char vendor[64];
        char model[64];
        if (read_trimmed_sysfs_attr(vendor_path, vendor, sizeof(vendor)) != 0 ||
            read_trimmed_sysfs_attr(model_path, model, sizeof(model)) != 0) {
            continue;
        }
        if (strcmp(vendor, "RCD330") != 0 || strcmp(model, "PSS_STORAGE") != 0) {
            continue;
        }

        unsigned int maj = 0;
        unsigned int min = 0;
        if (read_sysfs_dev_file(dev_file, &maj, &min) == 0) {
            snprintf(dev_name_out, dev_name_sz, "%s", be->d_name);
            *maj_out = maj;
            *min_out = min;
            found = 1;
        }
    }

    closedir(blocks);
    return found;
}

#define BOOTLOGO_WIDTH        800u
#define BOOTLOGO_HEIGHT       480u
#define BOOTLOGO_PIXEL_BYTES  (BOOTLOGO_WIDTH * BOOTLOGO_HEIGHT * 4u)
#define BOOTLOGO_BLOB_SIZE    (BOOTLOGO_PIXEL_BYTES + 4u)
#define BOOTLOGO_BACKUP_OFF   0x300000u

static int mtd5_logo_checksum_valid(const uint8_t *buf, size_t len) {
    if (!buf || len != BOOTLOGO_BLOB_SIZE) {
        return 0;
    }
    uint32_t acc = 0;
    for (size_t off = 0; off < BOOTLOGO_PIXEL_BYTES; off += 4) {
        uint32_t word = (uint32_t)buf[off] |
                        ((uint32_t)buf[off + 1] << 8) |
                        ((uint32_t)buf[off + 2] << 16) |
                        ((uint32_t)buf[off + 3] << 24);
        acc ^= word;
    }
    uint32_t stored = (uint32_t)buf[BOOTLOGO_PIXEL_BYTES] |
                      ((uint32_t)buf[BOOTLOGO_PIXEL_BYTES + 1] << 8) |
                      ((uint32_t)buf[BOOTLOGO_PIXEL_BYTES + 2] << 16) |
                      ((uint32_t)buf[BOOTLOGO_PIXEL_BYTES + 3] << 24);
    return acc == stored;
}

#ifndef INIT_HOST_TEST
static int run_cp_rf(const char *src, const char *dst) {
    pid_t pid = fork();
    if (pid == 0) {
        char *argv[] = { "/bin/cp", "-rf", (char *)src, (char *)dst, NULL };
        execv("/bin/cp", argv);
        _exit(127);
    }
    if (pid < 0) {
        return -1;
    }
    int st = 0;
    if (waitpid(pid, &st, 0) < 0) {
        return -1;
    }
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
}

static void setup_persistent_pss(void) {
    int use_scsi = cmdline_has_flag("/proc/cmdline", "rcd330.pss=1");
    int have_usdhc2 =
        (access("/sys/devices/platform/sdhci-esdhc-imx.1/mmc_host", F_OK) == 0);
    if (!use_scsi && !have_usdhc2) {
        return;
    }

    char dev_name[64];
    unsigned int maj = 0;
    unsigned int min = 0;
    int found = 0;
    int max_attempts = use_scsi ? 120 : 20;
    for (int attempt = 0; attempt < max_attempts; attempt++) {
        if (use_scsi &&
            find_pss_scsi_block_dev("/sys", dev_name, sizeof(dev_name), &maj, &min)) {
            found = 1;
            break;
        }
        if (have_usdhc2 &&
            find_usdhc2_block_dev("/sys", dev_name, sizeof(dev_name), &maj, &min)) {
            found = 1;
            break;
        }
        if (attempt + 1 < max_attempts) {
            usleep(50000);
        }
    }
    if (!found) {
        if (use_scsi) {
            printf("init: warning: rcd330.pss=1 set but PSS_STORAGE block device not found\n");
        }
        return;
    }

    char dev_path[96];
    snprintf(dev_path, sizeof(dev_path), "/dev/%s", dev_name);
    struct stat st;
    if (stat(dev_path, &st) != 0 || !S_ISBLK(st.st_mode) ||
        st.st_rdev != makedev(maj, min)) {
        unlink(dev_path);
        mknod(dev_path, S_IFBLK | 0660, makedev(maj, min));
    }

    mkdir("/mnt", 0755);
    mkdir("/mnt/rwfs", 0755);
    if (mount(dev_path, "/mnt/rwfs", "vfat", MS_SYNCHRONOUS, "quiet,utf8,shortname=mixed") != 0 &&
        mount(dev_path, "/mnt/rwfs", "vfat", MS_SYNCHRONOUS, "quiet,shortname=mixed") != 0 &&
        mount(dev_path, "/mnt/rwfs", "ext2", MS_SYNCHRONOUS, NULL) != 0 &&
        mount(dev_path, "/mnt/rwfs", "ext4", MS_SYNCHRONOUS, NULL) != 0) {
        printf("init: persistent /pss device %s (%u:%u) mount on /mnt/rwfs failed: %s\n",
               dev_path, maj, min, strerror(errno));
        return;
    }

    mkdir("/mnt/rwfs/pss1", 0755);
    mkdir("/mnt/rwfs/pss2", 0755);
    if (access("/mnt/rwfs/pss1/stdplus.ini", F_OK) != 0) {
        printf("init: seeding persistent /pss1 and /pss2 from initramfs onto %s...\n",
               dev_path);
        if (run_cp_rf("/pss1/.", "/mnt/rwfs/pss1/") != 0) {
            printf("init: warning: seeding /mnt/rwfs/pss1 failed\n");
        }
        if (run_cp_rf("/pss2/.", "/mnt/rwfs/pss2/") != 0) {
            printf("init: warning: seeding /mnt/rwfs/pss2 failed\n");
        }
    } else if (access("/mnt/rwfs/pss2/mtd5.bin", F_OK) != 0 &&
               access("/pss2/mtd5.bin", F_OK) == 0) {
        (void)run_cp_rf("/pss2/mtd5.bin", "/mnt/rwfs/pss2/mtd5.bin");
    }
    mkdir("/mnt/rwfs/pss2/app_data", 0755);
    sync();

    mkdir("/pss1", 0755);
    mkdir("/pss2", 0755);
    if (mount("/mnt/rwfs/pss1", "/pss1", NULL, MS_BIND, NULL) != 0) {
        printf("init: bind mount /mnt/rwfs/pss1 -> /pss1 failed: %s\n",
               strerror(errno));
        umount("/mnt/rwfs");
        return;
    }
    if (mount("/mnt/rwfs/pss2", "/pss2", NULL, MS_BIND, NULL) != 0) {
        printf("init: bind mount /mnt/rwfs/pss2 -> /pss2 failed: %s\n",
               strerror(errno));
        umount("/pss1");
        umount("/mnt/rwfs");
        return;
    }
    printf("init: persistent /pss1 + /pss2 backed by %s (%u:%u)\n",
           dev_path, maj, min);
}

static int g_uart2_sig_pipe[2] = { -1, -1 };

static void uart2_sigchld_handler(int sig) {
    (void)sig;
    int saved = errno;
    if (g_uart2_sig_pipe[1] >= 0) {
        char b = 1;
        ssize_t r = write(g_uart2_sig_pipe[1], &b, 1);
        (void)r;
    }
    errno = saved;
}

static int write_all_fd(int fd, const char *buf, size_t len) {
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, buf + off, len - off);
        if (w < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        off += (size_t)w;
    }
    return 0;
}

static void start_uart2_cmd_daemon(void) {
    pid_t sup = fork();
    if (sup != 0) {
        return;
    }

    signal(SIGPIPE, SIG_IGN);
    if (pipe(g_uart2_sig_pipe) == 0) {
        fcntl(g_uart2_sig_pipe[0], F_SETFL, O_NONBLOCK);
        fcntl(g_uart2_sig_pipe[1], F_SETFL, O_NONBLOCK);
    }
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = uart2_sigchld_handler;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGCHLD, &sa, NULL);

    int open_failures = 0;
    while (1) {
        int cfd = open("/dev/ttymxc1", O_RDWR | O_NOCTTY);
        if (cfd < 0) {
            if (++open_failures >= 10) {
                _exit(0);
            }
            sleep(1);
            continue;
        }
        open_failures = 0;

        struct termios tio;
        if (tcgetattr(cfd, &tio) == 0) {
            cfsetispeed(&tio, B115200);
            cfsetospeed(&tio, B115200);
            tio.c_cflag |= (CLOCAL | CREAD);
            tio.c_lflag &= ~(ECHO | ECHOE | ECHOK | ECHONL | ICANON | ISIG);
            tio.c_iflag &= ~(ICRNL | IXON | IXOFF);
            tio.c_oflag &= ~ONLCR;
            tio.c_cc[VMIN] = 1;
            tio.c_cc[VTIME] = 0;
            tcsetattr(cfd, TCSANOW, &tio);
            tcflush(cfd, TCIFLUSH);
        }

        int pfd[2];
        if (pipe(pfd) != 0) {
            close(cfd);
            usleep(200000);
            continue;
        }

        if (g_uart2_sig_pipe[0] >= 0) {
            char drain[32];
            while (read(g_uart2_sig_pipe[0], drain, sizeof(drain)) > 0) {}
        }

        pid_t sh = fork();
        if (sh == 0) {
            signal(SIGPIPE, SIG_DFL);
            signal(SIGCHLD, SIG_DFL);
            if (g_uart2_sig_pipe[0] >= 0) close(g_uart2_sig_pipe[0]);
            if (g_uart2_sig_pipe[1] >= 0) close(g_uart2_sig_pipe[1]);
            /* Feed stdin from a pipe so busybox ash sees isatty(0)==0 (no lineedit/echo/prompt). */
            dup2(pfd[0], 0);
            dup2(cfd, 1);
            dup2(cfd, 2);
            close(pfd[0]);
            close(pfd[1]);
            if (cfd > 2) {
                close(cfd);
            }
            setenv("PS1", "", 1);
            setenv("PS2", "", 1);
            setenv("LD_LIBRARY_PATH",
                   "/usr/local/qte4.7.4/lib:/opt/lib:/opt/lib/bt:/opt/lib/media:"
                   "/opt/lib/screenshot/libpng:/opt/lib/screenshot/libz:"
                   "/opt/lib/mirrorlink:/usr/local/lib:/usr/lib",
                   0);
            char *argv[] = { "/bin/sh", NULL };
            execv("/bin/sh", argv);
            _exit(127);
        }
        close(pfd[0]);
        if (sh > 0) {
            /* Source /etc/profile (QTDIR, QWS_*, --profile-env) before accepting host commands. */
            static const char init_profile[] = "[ -r /etc/profile ] && . /etc/profile >/dev/null 2>&1\n";
            (void)write_all_fd(pfd[1], init_profile, sizeof(init_profile) - 1);

            struct pollfd pfds[2];
            pfds[0].fd = cfd;
            pfds[0].events = POLLIN;
            pfds[1].fd = g_uart2_sig_pipe[0];
            pfds[1].events = POLLIN;
            nfds_t nfds = (g_uart2_sig_pipe[0] >= 0) ? 2 : 1;

            char buf[512];
            int child_dead = 0;
            while (!child_dead) {
                int pr = poll(pfds, nfds, -1);
                if (pr < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    break;
                }
                if (nfds == 2 && (pfds[1].revents & POLLIN)) {
                    char drain[32];
                    while (read(g_uart2_sig_pipe[0], drain, sizeof(drain)) > 0) {}
                    int st = 0;
                    if (waitpid(sh, &st, WNOHANG) == sh) {
                        child_dead = 1;
                        sh = -1;
                        break;
                    }
                }
                if (pfds[0].revents & (POLLIN | POLLHUP | POLLERR)) {
                    ssize_t n = read(cfd, buf, sizeof(buf));
                    if (n < 0) {
                        if (errno == EINTR) {
                            continue;
                        }
                        break;
                    }
                    if (n == 0) {
                        break;
                    }
                    if (write_all_fd(pfd[1], buf, (size_t)n) != 0) {
                        break;
                    }
                }
            }
            close(pfd[1]);
            if (sh > 0) {
                int st = 0;
                waitpid(sh, &st, 0);
            }
        } else {
            close(pfd[1]);
        }
        close(cfd);
        usleep(200000);
    }
}

static int read_mtd5_logo_slot(int fd, off_t offset, uint8_t *buf) {
    if (lseek(fd, offset, SEEK_SET) != offset) {
        return 0;
    }
    size_t got = 0;
    while (got < BOOTLOGO_BLOB_SIZE) {
        ssize_t n = read(fd, buf + got, BOOTLOGO_BLOB_SIZE - got);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return 0;
        }
        if (n == 0) {
            return 0;
        }
        got += (size_t)n;
    }
    return mtd5_logo_checksum_valid(buf, BOOTLOGO_BLOB_SIZE);
}

/*
 * Replicate U-Boot's mtd5 splash logo handoff to /dev/fb0: read the raw
 * 800x480 BGRA+XOR image from /pss2/mtd5.bin (slot 0 @ 0x0, fallback slot 1
 * @ 0x300000) and blit it onto /dev/fb0 before rcS / opt/hmi start.
 * opt/hmi's logo_black_avoid_handle() keeps /dev/fb0 intact until its first
 * eglSwapBuffers().
 */
static void display_boot_logo(void) {
    int mtd_fd = open("/pss2/mtd5.bin", O_RDONLY);
    if (mtd_fd < 0) {
        return;
    }
    uint8_t *blob = (uint8_t *)malloc(BOOTLOGO_BLOB_SIZE);
    if (!blob) {
        close(mtd_fd);
        return;
    }
    int slot = -1;
    if (read_mtd5_logo_slot(mtd_fd, 0, blob)) {
        slot = 0;
    } else if (read_mtd5_logo_slot(mtd_fd, (off_t)BOOTLOGO_BACKUP_OFF, blob)) {
        slot = 1;
    }
    close(mtd_fd);
    if (slot < 0) {
        free(blob);
        return;
    }

    int fb_fd = open("/dev/fb0", O_RDWR);
    if (fb_fd < 0) {
        free(blob);
        return;
    }
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) != 0 ||
        ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) != 0 ||
        finfo.smem_len == 0 || finfo.line_length == 0) {
        close(fb_fd);
        free(blob);
        return;
    }
    (void)ioctl(fb_fd, FBIOBLANK, FB_BLANK_UNBLANK);

    uint8_t *fb_mmap = (uint8_t *)mmap(NULL, finfo.smem_len, PROT_READ | PROT_WRITE,
                                       MAP_SHARED, fb_fd, 0);
    if (fb_mmap == MAP_FAILED) {
        close(fb_fd);
        free(blob);
        return;
    }

    uint32_t copy_w = vinfo.xres < BOOTLOGO_WIDTH ? vinfo.xres : BOOTLOGO_WIDTH;
    uint32_t copy_h = vinfo.yres < BOOTLOGO_HEIGHT ? vinfo.yres : BOOTLOGO_HEIGHT;
    int bgra_fb = (vinfo.red.offset > vinfo.blue.offset) ? 1 : 0;

    if (vinfo.bits_per_pixel == 32) {
        for (uint32_t y = 0; y < copy_h; y++) {
            size_t row_off = (size_t)y * finfo.line_length;
            if (row_off + (size_t)copy_w * 4u > finfo.smem_len) {
                break;
            }
            const uint8_t *src = blob + (size_t)y * BOOTLOGO_WIDTH * 4u;
            uint8_t *dst = fb_mmap + row_off;
            if (bgra_fb) {
                for (uint32_t x = 0; x < copy_w; x++) {
                    dst[x * 4u + 0] = src[x * 4u + 0];
                    dst[x * 4u + 1] = src[x * 4u + 1];
                    dst[x * 4u + 2] = src[x * 4u + 2];
                    dst[x * 4u + 3] = 0xffu;
                }
            } else {
                for (uint32_t x = 0; x < copy_w; x++) {
                    dst[x * 4u + 0] = src[x * 4u + 2];
                    dst[x * 4u + 1] = src[x * 4u + 1];
                    dst[x * 4u + 2] = src[x * 4u + 0];
                    dst[x * 4u + 3] = 0xffu;
                }
            }
        }
    } else if (vinfo.bits_per_pixel == 16) {
        for (uint32_t y = 0; y < copy_h; y++) {
            size_t row_off = (size_t)y * finfo.line_length;
            if (row_off + (size_t)copy_w * 2u > finfo.smem_len) {
                break;
            }
            const uint8_t *src = blob + (size_t)y * BOOTLOGO_WIDTH * 4u;
            uint16_t *dst = (uint16_t *)(fb_mmap + row_off);
            for (uint32_t x = 0; x < copy_w; x++) {
                uint16_t b = src[x * 4u + 0] >> 3;
                uint16_t g = src[x * 4u + 1] >> 2;
                uint16_t r = src[x * 4u + 2] >> 3;
                dst[x] = (uint16_t)((r << 11) | (g << 5) | b);
            }
        }
    }

    munmap(fb_mmap, finfo.smem_len);
    close(fb_fd);
    free(blob);
    printf("init: displayed boot logo from /pss2/mtd5.bin (slot %d, %ux%u %ubpp)\n",
           slot, (unsigned)vinfo.xres, (unsigned)vinfo.yres, (unsigned)vinfo.bits_per_pixel);
    fflush(stdout);
}

static void write_sysctl(const char *path, const char *val) {
    int fd = open(path, O_WRONLY);
    if (fd >= 0) {
        ssize_t r = write(fd, val, strlen(val));
        (void)r;
        close(fd);
    }
}

int main(void) {
    mount("proc", "/proc", "proc", 0, NULL);
    mount("sysfs", "/sys", "sysfs", 0, NULL);
    mount("mdev", "/dev", "tmpfs", 0, "mode=0755");
    mount("tmpfs", "/tmp", "tmpfs", 0, NULL);
    mount("usbfs", "/proc/bus/usb", "usbfs", 0, NULL);

    /* Linux 3.0 defaults AF_UNIX max_dgram_qlen to 10 (and VMF overwrites it to
     * 200 unless guarded by hal_gpio_shim) and wmem_default to ~106 KiB (until
     * net_windows.sh runs late in boot, after vmf/vgw/hmi already opened their
     * sockets). Because Linux AF_UNIX SOCK_DGRAM accounts queued datagrams
     * against the sender's sk_sndbuf, raise both rmem and wmem before starting
     * rcS so MQB BAP boot bursts and /dev/mtd5 bootlogo writes never overflow
     * VMF sockets with EAGAIN. */
    write_sysctl("/proc/sys/net/unix/max_dgram_qlen", "4096\n");
    write_sysctl("/proc/sys/net/core/rmem_default", "4194304\n");
    write_sysctl("/proc/sys/net/core/rmem_max", "8388608\n");
    write_sysctl("/proc/sys/net/core/wmem_default", "4194304\n");
    write_sysctl("/proc/sys/net/core/wmem_max", "8388608\n");

    mkdir("/dev/pts", 0755);
    mkdir("/dev/input", 0755);
    mkdir("/dev/shm", 0777);
    mkdir("/var", 0755);
    mkdir("/var/run", 0755);
    mkdir("/tmp/var", 0755);
    mkdir("/tmp/var/run", 0755);

    mknod("/dev/console", S_IFCHR | 0600, makedev(5, 1));
    mknod("/dev/null", S_IFCHR | 0666, makedev(1, 3));
    mknod("/dev/zero", S_IFCHR | 0666, makedev(1, 5));
    mknod("/dev/mem", S_IFCHR | 0666, makedev(1, 1));
    mknod("/dev/tty", S_IFCHR | 0666, makedev(5, 0));
    mknod("/dev/ttymxc1", S_IFCHR | 0666, makedev(207, 17));
    mknod("/dev/fb0", S_IFCHR | 0666, makedev(29, 0));
    mknod("/dev/fb1", S_IFCHR | 0666, makedev(29, 1));
    mknod("/dev/i2c-0", S_IFCHR | 0666, makedev(89, 0));
    mknod("/dev/i2c-1", S_IFCHR | 0666, makedev(89, 1));
    mknod("/dev/i2c-2", S_IFCHR | 0666, makedev(89, 2));
    mknod("/dev/i2c-3", S_IFCHR | 0666, makedev(89, 3));
    mknod("/dev/spidev0.0", S_IFCHR | 0666, makedev(153, 0));
    mknod("/dev/spidev1.0", S_IFCHR | 0666, makedev(153, 0));
    mknod("/dev/tuner_knob", S_IFCHR | 0666, makedev(265, 0));
    mknod("/dev/v850srq", S_IFCHR | 0666, makedev(200, 0));
    mknod("/dev/event0", S_IFCHR | 0666, makedev(13, 64));
    mknod("/dev/event1", S_IFCHR | 0666, makedev(13, 65));
    mknod("/dev/input/event0", S_IFCHR | 0666, makedev(13, 64));
    mknod("/dev/input/event1", S_IFCHR | 0666, makedev(13, 65));
    mknod("/dev/mmcblk0", S_IFBLK | 0660, makedev(179, 0));
    mknod("/dev/mmcblk1", S_IFBLK | 0660, makedev(179, 8));

    int fd = open("/dev/console", O_RDWR);
    if (fd >= 0) {
        dup2(fd, 0);
        dup2(fd, 1);
        dup2(fd, 2);
        if (fd > 2) close(fd);
    }

    setup_persistent_pss();
    display_boot_logo();

    /* Include /opt and . in PATH so unmodified start_carplay.sh ("source sourceme.sh") resolves */
    setenv("PATH", "/opt:/usr/sbin:/usr/bin:/sbin:/bin:.", 1);
    setenv("LD_PRELOAD", "/opt/lib/libhal_gpio_shim.so", 1);
    setenv("QEMU_ALPS_UART", "1", 0);

    start_uart2_cmd_daemon();

    printf("\n=== RCD 330 /sbin/init starting (/etc/rc.d/rcS) ===\n");
    fflush(stdout);

    pid_t pid = fork();
    if (pid == 0) {
        char *argv[] = { "/bin/sh", "/etc/rc.d/rcS", NULL };
        execv("/bin/sh", argv);
        _exit(127);
    }

    /* Wait for /etc/rc.d/rcS then spawn interactive shell loop */
    if (pid > 0) {
        int st = 0;
        waitpid(pid, &st, 0);
    }

    while (1) {
        pid_t sh = fork();
        if (sh == 0) {
            char *argv[] = { "/bin/sh", "-i", NULL };
            execv("/bin/sh", argv);
            _exit(127);
        }
        if (sh > 0) {
            int st = 0;
            waitpid(sh, &st, 0);
        } else {
            sleep(1);
        }
    }
    return 0;
}
#endif

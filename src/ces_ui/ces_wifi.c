/**
 * @file ces_wifi.c
 * @brief Wi-Fi scan/connect by running nmcli on worker threads; the LVGL loop polls for results.
 *
 * The app runs as user "tuya". NetworkManager's stock polkit policy only
 * authorizes scan/connect from active seat sessions, and the app may be
 * launched over ssh (inactive session), so the Pi carries
 * /etc/polkit-1/rules.d/50-ces-demo.rules which lets user "tuya" run all
 * org.freedesktop.NetworkManager actions without elevation. No sudo
 * password is involved at runtime.
 */

#include "ces_wifi.h"

#ifndef LVGL_PC_SIMULATOR

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#include "tal_api.h"
#include "tuya_log.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define WIFI_NMCLI       "/usr/bin/nmcli"
#define WIFI_OUT_MAX     16384
#define WIFI_SCAN_MS     20000
#define WIFI_CONNECT_MS  60000

#define CONN_IDLE  0
#define CONN_RUN    1
#define CONN_OK     2
#define CONN_FAIL   3

/***********************************************************
***********************variable define**********************
***********************************************************/
static pthread_mutex_t s_mu = PTHREAD_MUTEX_INITIALIZER;

static CES_WIFI_AP_T s_aps[CES_WIFI_MAX_AP];
static int           s_ap_count;
static int           s_scan_gen;
static bool          s_scan_busy;

static int  s_conn_gen;
static int  s_conn_state;
static char s_conn_ssid[CES_WIFI_SSID_MAX];

static char s_current[CES_WIFI_SSID_MAX];

/***********************************************************
***********************function define**********************
***********************************************************/
/* Runs argv through a pipe pair; password data (if any) goes via stdin, never argv.
 * Returns the exit code, -1 on spawn/exec failure, -2 on timeout. */
static int run_cmd(char *const argv[], const char *stdin_data, char *out, size_t outsz, uint32_t timeout_ms)
{
    int      out_pipe[2];
    int      in_pipe[2] = { -1, -1 };
    pid_t    pid;
    uint32_t deadline;
    size_t   used = 0;
    bool     timed_out = false;
    int      status = 0;

    if (outsz == 0) {
        return -1;
    }
    out[0] = '\0';
    if (pipe(out_pipe) != 0) {
        return -1;
    }
    if ((stdin_data != NULL) && (pipe(in_pipe) != 0)) {
        close(out_pipe[0]);
        close(out_pipe[1]);
        return -1;
    }

    pid = fork();
    if (pid < 0) {
        close(out_pipe[0]);
        close(out_pipe[1]);
        if (in_pipe[0] >= 0) {
            close(in_pipe[0]);
            close(in_pipe[1]);
        }
        return -1;
    }
    if (pid == 0) {
        dup2(out_pipe[1], STDOUT_FILENO);
        dup2(out_pipe[1], STDERR_FILENO);
        if (in_pipe[0] >= 0) {
            dup2(in_pipe[0], STDIN_FILENO);
        } else {
            int devnull = open("/dev/null", O_RDONLY);

            if (devnull >= 0) {
                dup2(devnull, STDIN_FILENO);
                close(devnull);
            }
        }
        close(out_pipe[0]);
        close(out_pipe[1]);
        if (in_pipe[0] >= 0) {
            close(in_pipe[0]);
            close(in_pipe[1]);
        }
        execv(argv[0], argv);
        _exit(127);
    }

    close(out_pipe[1]);
    if (in_pipe[0] >= 0) {
        const char *p    = stdin_data;
        size_t      left = strlen(stdin_data);

        close(in_pipe[0]);
        while (left > 0) {
            ssize_t n = write(in_pipe[1], p, left);

            if (n > 0) {
                p += n;
                left -= (size_t)n;
            } else if ((n < 0) && (errno == EINTR)) {
                continue;
            } else {
                break;
            }
        }
        close(in_pipe[1]);
    }

    deadline = tal_system_get_millisecond() + timeout_ms;
    for (;;) {
        struct pollfd pfd = { .fd = out_pipe[0], .events = POLLIN };
        char          scratch[512];
        size_t        room = (used < outsz - 1) ? (outsz - 1 - used) : sizeof(scratch);
        char         *dst  = (used < outsz - 1) ? (out + used) : scratch;
        ssize_t       n;
        int           pr;

        if (tal_system_get_millisecond() >= deadline) {
            timed_out = true;
            break;
        }
        pr = poll(&pfd, 1, 100);
        if (pr <= 0) {
            if ((pr < 0) && (errno != EINTR)) {
                break;
            }
            continue;
        }
        n = read(out_pipe[0], dst, room);
        if (n > 0) {
            if (dst != scratch) {
                used += (size_t)n;
            }
        } else if (n == 0) {
            break;
        } else if (errno != EINTR) {
            break;
        }
    }
    out[used] = '\0';
    close(out_pipe[0]);

    if (timed_out) {
        kill(pid, SIGKILL);
        waitpid(pid, &status, 0);
        return -2;
    }

    for (;;) {
        pid_t r = waitpid(pid, &status, WNOHANG);

        if (r == pid) {
            break;
        }
        if (r < 0) {
            return -1;
        }
        if (tal_system_get_millisecond() >= deadline) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            return -2;
        }
        usleep(20000);
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    return -1;
}

/* nmcli -t escapes ':' and '\' with a backslash. */
static int split_terse(const char *line, char fields[][CES_WIFI_SSID_MAX], int maxf)
{
    int nf = 0;

    if (line[0] == '\0') {
        return 0;
    }
    nf           = 1;
    fields[0][0] = '\0';
    while (*line != '\0') {
        char   c  = *line++;
        size_t si = strlen(fields[nf - 1]);

        if ((c == '\\') && (*line != '\0')) {
            c = *line++;
        } else if ((c == ':') && (nf < maxf)) {
            nf++;
            fields[nf - 1][0] = '\0';
            continue;
        }
        if (si < CES_WIFI_SSID_MAX - 1) {
            fields[nf - 1][si]     = c;
            fields[nf - 1][si + 1] = '\0';
        }
    }
    return nf;
}

static void ap_insert(CES_WIFI_AP_T *dst, int *count, const CES_WIFI_AP_T *ap)
{
    int pos;
    int i;

    for (i = 0; i < *count; i++) {
        if (strcmp(dst[i].ssid, ap->ssid) == 0) {
            if (ap->signal > dst[i].signal) {
                dst[i] = *ap;
            }
            dst[i].active = dst[i].active || ap->active;
            return;
        }
    }
    if (*count >= CES_WIFI_MAX_AP) {
        return;
    }
    /* Sorted by signal, strongest first. */
    pos = *count;
    while ((pos > 0) && (dst[pos - 1].signal < ap->signal)) {
        pos--;
    }
    memmove(&dst[pos + 1], &dst[pos], (size_t)(*count - pos) * sizeof(dst[0]));
    dst[pos] = *ap;
    (*count)++;
}

static int parse_scan(const char *out, CES_WIFI_AP_T *aps, int max)
{
    const char *p = out;
    int         count = 0;

    while (*p != '\0') {
        char        fields[4][CES_WIFI_SSID_MAX];
        const char *eol = strchr(p, '\n');
        size_t      len = (eol != NULL) ? (size_t)(eol - p) : strlen(p);
        char        line[sizeof(fields[0]) * 4];
        int         nf;

        if (len >= sizeof(line)) {
            len = sizeof(line) - 1;
        }
        memcpy(line, p, len);
        line[len] = '\0';
        p         = (eol != NULL) ? eol + 1 : p + strlen(p);

        nf = split_terse(line, fields, 4);
        if ((nf < 4) || (fields[1][0] == '\0')) {
            continue;
        }
        {
            CES_WIFI_AP_T ap;

            memset(&ap, 0, sizeof(ap));
            snprintf(ap.ssid, sizeof(ap.ssid), "%s", fields[1]);
            ap.signal = (int16_t)atoi(fields[2]);
            ap.active = (strchr(fields[0], '*') != NULL);
            snprintf(ap.sec, sizeof(ap.sec), "%s", fields[3]);
            ap.secure = (ap.sec[0] != '\0') && (strcmp(ap.sec, "--") != 0);
            if (count < max) {
                ap_insert(aps, &count, &ap);
            }
        }
    }
    return count;
}

/* Marks APs that already have a saved NetworkManager profile (password kept by NM). */
static void mark_known(CES_WIFI_AP_T *aps, int count)
{
    char *argv[] = { WIFI_NMCLI, "-t", "-f", "NAME,TYPE", "connection", "show", NULL };
    static char out[WIFI_OUT_MAX];
    const char *p;

    if ((count <= 0) || (run_cmd(argv, NULL, out, sizeof(out), 8000) < 0)) {
        return;
    }
    p = out;
    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t      len = (eol != NULL) ? (size_t)(eol - p) : strlen(p);
        char        line[CES_WIFI_SSID_MAX * 2];
        char        fields[2][CES_WIFI_SSID_MAX];
        int         i;

        if (len >= sizeof(line)) {
            len = sizeof(line) - 1;
        }
        memcpy(line, p, len);
        line[len] = '\0';
        p         = (eol != NULL) ? eol + 1 : p + strlen(p);

        if ((split_terse(line, fields, 2) < 2) || (strcmp(fields[1], "802-11-wireless") != 0)) {
            continue;
        }
        for (i = 0; i < count; i++) {
            if (strcmp(aps[i].ssid, fields[0]) == 0) {
                aps[i].known = true;
            }
        }
    }
}

static void *scan_worker(void *arg)
{
    char *argv[] = { WIFI_NMCLI, "-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "dev",
                     "wifi",      "list", "--rescan", "yes", NULL };
    static char    out[WIFI_OUT_MAX];
    CES_WIFI_AP_T  aps[CES_WIFI_MAX_AP];
    int            count;
    int            rc;

    (void)arg;
    rc = run_cmd(argv, NULL, out, sizeof(out), WIFI_SCAN_MS);
    if (rc < 0) {
        PR_WARN("wifi: scan command failed (%d)", rc);
    }

    count = parse_scan(out, aps, CES_WIFI_MAX_AP);
    mark_known(aps, count);

    pthread_mutex_lock(&s_mu);
    if (count > 0) {
        memcpy(s_aps, aps, (size_t)count * sizeof(s_aps[0]));
    }
    s_ap_count  = count;
    s_scan_gen++;
    s_scan_busy = false;
    pthread_mutex_unlock(&s_mu);

    PR_NOTICE("wifi: scan done, %d networks", count);
    return NULL;
}

static void *seed_worker(void *arg)
{
    char *argv[] = { WIFI_NMCLI, "-t", "-f", "IN-USE,SSID", "dev", "wifi", NULL };
    char  out[4096];

    (void)arg;
    if (run_cmd(argv, NULL, out, sizeof(out), 8000) >= 0) {
        const char *p = out;

        while (*p != '\0') {
            const char *eol = strchr(p, '\n');
            size_t      len = (eol != NULL) ? (size_t)(eol - p) : strlen(p);
            char        line[96];

            if (len >= sizeof(line)) {
                len = sizeof(line) - 1;
            }
            memcpy(line, p, len);
            line[len] = '\0';
            p         = (eol != NULL) ? eol + 1 : p + strlen(p);

            if (line[0] == '*') {
                char fields[2][CES_WIFI_SSID_MAX];

                if ((split_terse(line, fields, 2) >= 2) && (fields[1][0] != '\0')) {
                    pthread_mutex_lock(&s_mu);
                    snprintf(s_current, sizeof(s_current), "%s", fields[1]);
                    pthread_mutex_unlock(&s_mu);
                }
                break;
            }
        }
    }
    return NULL;
}

typedef struct {
    char  ssid[CES_WIFI_SSID_MAX];
    char *password;
    bool  saved;
} CONNECT_ARG_T;

static void *connect_worker(void *arg)
{
    CONNECT_ARG_T *ca = (CONNECT_ARG_T *)arg;
    char          *argv_ask[]   = { WIFI_NMCLI, "--ask", "device", "wifi", "connect", ca->ssid, NULL };
    char          *argv_saved[] = { WIFI_NMCLI, "device", "wifi", "connect", ca->ssid, NULL };
    char           stdin_buf[CES_WIFI_SSID_MAX + 2];
    static char    out[WIFI_OUT_MAX];
    int            rc;

    if (ca->saved) {
        /* nmcli reuses the saved profile, including its stored PSK. */
        rc = run_cmd(argv_saved, NULL, out, sizeof(out), WIFI_CONNECT_MS);
    } else if ((ca->password != NULL) && (ca->password[0] != '\0')) {
        snprintf(stdin_buf, sizeof(stdin_buf), "%s\n", ca->password);
        rc = run_cmd(argv_ask, stdin_buf, out, sizeof(out), WIFI_CONNECT_MS);
    } else {
        rc = run_cmd(argv_ask, NULL, out, sizeof(out), WIFI_CONNECT_MS);
    }

    pthread_mutex_lock(&s_mu);
    if (rc == 0) {
        s_conn_state = CONN_OK;
        snprintf(s_conn_ssid, sizeof(s_conn_ssid), "%s", ca->ssid);
        snprintf(s_current, sizeof(s_current), "%s", ca->ssid);
        PR_NOTICE("wifi: connected to %s", ca->ssid);
    } else {
        s_conn_state = CONN_FAIL;
        PR_WARN("wifi: connect %s failed (%d): %.120s", ca->ssid, rc, out);
    }
    s_conn_gen++;
    pthread_mutex_unlock(&s_mu);

    if (ca->password != NULL) {
        memset(ca->password, 0, strlen(ca->password));
        free(ca->password);
    }
    free(ca);
    return NULL;
}

/***********************************************************
********************public function*************************
***********************************************************/
void ces_wifi_init(void)
{
    pthread_t th;

    if (access(WIFI_NMCLI, X_OK) != 0) {
        PR_WARN("wifi: %s not available", WIFI_NMCLI);
        return;
    }
    /* A pipe write to an nmcli that already exited must not kill the process. */
    signal(SIGPIPE, SIG_IGN);
    if (pthread_create(&th, NULL, seed_worker, NULL) == 0) {
        pthread_detach(th);
    }
}

void ces_wifi_scan(void)
{
    pthread_t th;

    pthread_mutex_lock(&s_mu);
    if (s_scan_busy) {
        pthread_mutex_unlock(&s_mu);
        return;
    }
    s_scan_busy = true;
    pthread_mutex_unlock(&s_mu);

    if (pthread_create(&th, NULL, scan_worker, NULL) != 0) {
        pthread_mutex_lock(&s_mu);
        s_scan_busy = false;
        pthread_mutex_unlock(&s_mu);
        return;
    }
    pthread_detach(th);
}

int ces_wifi_scan_gen(void)
{
    int gen;

    pthread_mutex_lock(&s_mu);
    gen = s_scan_gen;
    pthread_mutex_unlock(&s_mu);
    return gen;
}

bool ces_wifi_scan_busy(void)
{
    bool busy;

    pthread_mutex_lock(&s_mu);
    busy = s_scan_busy;
    pthread_mutex_unlock(&s_mu);
    return busy;
}

int ces_wifi_get_aps(CES_WIFI_AP_T *out, int max)
{
    int n;

    pthread_mutex_lock(&s_mu);
    n = (s_ap_count < max) ? s_ap_count : max;
    if ((out != NULL) && (n > 0)) {
        memcpy(out, s_aps, (size_t)n * sizeof(out[0]));
    }
    pthread_mutex_unlock(&s_mu);
    return (out != NULL) ? n : s_ap_count;
}

static bool wifi_connect_start(const char *ssid, const char *password, bool saved)
{
    CONNECT_ARG_T *ca;
    pthread_t      th;

    if ((ssid == NULL) || (ssid[0] == '\0')) {
        return false;
    }
    ca = calloc(1, sizeof(*ca));
    if (ca == NULL) {
        return false;
    }
    snprintf(ca->ssid, sizeof(ca->ssid), "%s", ssid);
    ca->saved = saved;
    if (!saved && (password != NULL) && (password[0] != '\0')) {
        ca->password = strdup(password);
        if (ca->password == NULL) {
            free(ca);
            return false;
        }
    }

    pthread_mutex_lock(&s_mu);
    if (s_conn_state == CONN_RUN) {
        pthread_mutex_unlock(&s_mu);
        if (ca->password != NULL) {
            memset(ca->password, 0, strlen(ca->password));
            free(ca->password);
        }
        free(ca);
        return false;
    }
    s_conn_state = CONN_RUN;
    pthread_mutex_unlock(&s_mu);

    if (pthread_create(&th, NULL, connect_worker, ca) != 0) {
        pthread_mutex_lock(&s_mu);
        s_conn_state = CONN_FAIL;
        s_conn_gen++;
        pthread_mutex_unlock(&s_mu);
        if (ca->password != NULL) {
            memset(ca->password, 0, strlen(ca->password));
            free(ca->password);
        }
        free(ca);
        return false;
    }
    pthread_detach(th);
    return true;
}

bool ces_wifi_connect(const char *ssid, const char *password)
{
    return wifi_connect_start(ssid, password, false);
}

bool ces_wifi_connect_known(const char *ssid)
{
    return wifi_connect_start(ssid, NULL, true);
}

int ces_wifi_conn_gen(void)
{
    int gen;

    pthread_mutex_lock(&s_mu);
    gen = s_conn_gen;
    pthread_mutex_unlock(&s_mu);
    return gen;
}

int ces_wifi_conn_status(void)
{
    int st;

    pthread_mutex_lock(&s_mu);
    st = s_conn_state;
    pthread_mutex_unlock(&s_mu);
    return st;
}

const char *ces_wifi_conn_ssid(void)
{
    static char buf[CES_WIFI_SSID_MAX];

    pthread_mutex_lock(&s_mu);
    snprintf(buf, sizeof(buf), "%s", s_conn_ssid);
    pthread_mutex_unlock(&s_mu);
    return buf;
}

const char *ces_wifi_current_ssid(void)
{
    static char buf[CES_WIFI_SSID_MAX];

    pthread_mutex_lock(&s_mu);
    snprintf(buf, sizeof(buf), "%s", s_current);
    pthread_mutex_unlock(&s_mu);
    return buf;
}

#else /* LVGL_PC_SIMULATOR */

void ces_wifi_init(void)
{
}

void ces_wifi_scan(void)
{
}

int ces_wifi_scan_gen(void)
{
    return 0;
}

bool ces_wifi_scan_busy(void)
{
    return false;
}

int ces_wifi_get_aps(CES_WIFI_AP_T *out, int max)
{
    (void)out;
    (void)max;
    return 0;
}

bool ces_wifi_connect(const char *ssid, const char *password)
{
    (void)ssid;
    (void)password;
    return false;
}

bool ces_wifi_connect_known(const char *ssid)
{
    (void)ssid;
    return false;
}

int ces_wifi_conn_gen(void)
{
    return 0;
}

int ces_wifi_conn_status(void)
{
    return 0;
}

const char *ces_wifi_conn_ssid(void)
{
    return "";
}

const char *ces_wifi_current_ssid(void)
{
    return "";
}

#endif /* LVGL_PC_SIMULATOR */

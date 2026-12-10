#define _DEFAULT_SOURCE
#define _FILE_OFFSET_BITS 64

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define FTP_DEFAULT_PORT 21
#define SOCKET_TIMEOUT_SEC 30
#define MAX_STR 512
#define MAX_LINE 1024
#define MAX_REPLY 4096
#define DATA_BUF_SIZE 65536

typedef struct {
    char user[MAX_STR];
    char password[MAX_STR];
    char host[MAX_STR];
    int port;
    char url_path[MAX_STR];
    char filename[MAX_STR];
} ftp_url_t;

static int has_control_chars(const char *s) {
    for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
        if (*p == '\r' || *p == '\n') {
            return 1;
        }
    }
    return 0;
}

static double monotonic_seconds(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0.0;
    }
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

/**
 * Parse an FTP URL following RFC 1738:
 *   ftp://[<user>:<password>@]<host>[:<port>]/<url-path>
 */
static int parse_url(const char *url, ftp_url_t *out) {
    const char *prefix = "ftp://";
    size_t prefix_len = strlen(prefix);

    memset(out, 0, sizeof(*out));
    out->port = FTP_DEFAULT_PORT;

    if (has_control_chars(url)) {
        fprintf(stderr, "[ERROR][URL Parse] URL contains forbidden CR/LF characters\n");
        return -1;
    }

    if (strncasecmp(url, prefix, prefix_len) != 0) {
        fprintf(stderr, "[ERROR][URL Parse] URL must start with '%s'\n", prefix);
        return -1;
    }

    const char *cur = url + prefix_len;
    const char *slash = strchr(cur, '/');
    if (slash == NULL || slash == cur) {
        fprintf(stderr, "[ERROR][URL Parse] Missing host or url-path\n");
        return -1;
    }

    /* Find the LAST '@' before the first '/' so passwords containing '@' work */
    const char *at = NULL;
    for (const char *p = cur; p < slash; ++p) {
        if (*p == '@') {
            at = p;
        }
    }

    if (at != NULL) {
        size_t auth_len = (size_t)(at - cur);
        if (auth_len == 0 || auth_len >= MAX_STR) {
            fprintf(stderr, "[ERROR][URL Parse] Invalid credentials section\n");
            return -1;
        }
        char auth[MAX_STR];
        memcpy(auth, cur, auth_len);
        auth[auth_len] = '\0';

        char *colon = strchr(auth, ':');
        if (colon != NULL) {
            *colon = '\0';
            if (auth[0] == '\0') {
                fprintf(stderr, "[ERROR][URL Parse] Empty username\n");
                return -1;
            }
            snprintf(out->user, sizeof(out->user), "%s", auth);
            snprintf(out->password, sizeof(out->password), "%s", colon + 1);
        } else {
            snprintf(out->user, sizeof(out->user), "%s", auth);
            out->password[0] = '\0';
        }
        cur = at + 1;
    } else {
        snprintf(out->user, sizeof(out->user), "anonymous");
        snprintf(out->password, sizeof(out->password), "anonymous@");
    }

    /* Parse <host>[:<port>] */
    size_t hostport_len = (size_t)(slash - cur);
    if (hostport_len == 0 || hostport_len >= sizeof(out->host)) {
        fprintf(stderr, "[ERROR][URL Parse] Invalid or empty host\n");
        return -1;
    }
    char hostport[MAX_STR];
    memcpy(hostport, cur, hostport_len);
    hostport[hostport_len] = '\0';

    char *port_colon = strrchr(hostport, ':');
    if (port_colon != NULL) {
        *port_colon = '\0';
        const char *port_str = port_colon + 1;
        if (*port_str == '\0') {
            fprintf(stderr, "[ERROR][URL Parse] Empty port number\n");
            return -1;
        }
        char *endptr = NULL;
        errno = 0;
        long parsed_port = strtol(port_str, &endptr, 10);
        if (errno != 0 || *endptr != '\0' || parsed_port < 1 || parsed_port > 65535) {
            fprintf(stderr, "[ERROR][URL Parse] Invalid port number '%s'\n", port_str);
            return -1;
        }
        out->port = (int)parsed_port;
    }

    if (hostport[0] == '\0') {
        fprintf(stderr, "[ERROR][URL Parse] Empty host\n");
        return -1;
    }
    snprintf(out->host, sizeof(out->host), "%s", hostport);

    const char *path_start = slash + 1;
    if (*path_start == '\0') {
        fprintf(stderr, "[ERROR][URL Parse] Empty url-path\n");
        return -1;
    }
    if (strlen(path_start) >= sizeof(out->url_path)) {
        fprintf(stderr, "[ERROR][URL Parse] url-path too long\n");
        return -1;
    }
    snprintf(out->url_path, sizeof(out->url_path), "%s", path_start);

    const char *last_slash = strrchr(out->url_path, '/');
    const char *base = (last_slash != NULL) ? (last_slash + 1) : out->url_path;
    if (*base == '\0' || strcmp(base, ".") == 0 || strcmp(base, "..") == 0) {
        fprintf(stderr, "[ERROR][URL Parse] url-path must point to a valid file\n");
        return -1;
    }
    if (strlen(base) >= sizeof(out->filename)) {
        fprintf(stderr, "[ERROR][URL Parse] Filename too long\n");
        return -1;
    }
    snprintf(out->filename, sizeof(out->filename), "%s", base);

    return 0;
}

/**
 * Resolve hostname to IPv4 dotted-decimal string using gethostbyname().
 */
static int resolve_host(const char *host, char *ip_out, size_t ip_len) {
    struct hostent *h = gethostbyname(host);
    if (h == NULL || h->h_addr_list[0] == NULL) {
        herror("[ERROR][DNS Resolution] gethostbyname()");
        return -1;
    }

    const char *ip = inet_ntoa(*((struct in_addr *)h->h_addr_list[0]));
    if (ip == NULL || strlen(ip) >= ip_len) {
        fprintf(stderr, "[ERROR][DNS Resolution] Failed to format IP address\n");
        return -1;
    }
    snprintf(ip_out, ip_len, "%s", ip);
    return 0;
}

/**
 * Open a TCP connection to the given IPv4 address and port with I/O timeouts.
 */
static int connect_tcp(const char *ip, int port) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("[ERROR][TCP Connect] socket()");
        return -1;
    }

    struct timeval tv;
    tv.tv_sec = SOCKET_TIMEOUT_SEC;
    tv.tv_usec = 0;
    if (setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0 ||
        setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) < 0) {
        perror("[ERROR][TCP Connect] setsockopt()");
        close(sockfd);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1) {
        fprintf(stderr, "[ERROR][TCP Connect] Invalid IPv4 address '%s'\n", ip);
        close(sockfd);
        return -1;
    }

    if (connect(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("[ERROR][TCP Connect] connect()");
        close(sockfd);
        return -1;
    }

    return sockfd;
}

/**
 * Read a complete single-line or multi-line FTP reply (RFC 959).
 * Reads byte-by-byte so no bytes from subsequent replies are over-consumed.
 * Preserves the terminating line in last_line even if a multi-line reply overflows buf.
 */
static int read_ftp_reply(int sockfd, char *buf, size_t buf_size,
                          char *last_line, size_t last_line_size, int *code_out) {
    size_t total = 0;
    char line[MAX_LINE];
    int first_code = -1;

    if (buf_size == 0 || last_line_size == 0) {
        return -1;
    }
    buf[0] = '\0';
    last_line[0] = '\0';
    *code_out = 0;

    while (1) {
        size_t line_len = 0;
        while (1) {
            char c;
            ssize_t n = read(sockfd, &c, 1);
            if (n < 0) {
                if (errno == EINTR) {
                    continue;
                }
                perror("[ERROR][FTP Reply] read()");
                return -1;
            }
            if (n == 0) {
                fprintf(stderr, "[ERROR][FTP Reply] Connection closed unexpectedly\n");
                return -1;
            }
            if (line_len < sizeof(line) - 1) {
                line[line_len++] = c;
            }
            if (c == '\n') {
                break;
            }
        }
        line[line_len] = '\0';

        if (total + line_len < buf_size) {
            memcpy(buf + total, line, line_len);
            total += line_len;
            buf[total] = '\0';
        }

        if (line_len >= 3 &&
            isdigit((unsigned char)line[0]) &&
            isdigit((unsigned char)line[1]) &&
            isdigit((unsigned char)line[2])) {
            int code = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
            if (first_code == -1) {
                first_code = code;
            }
            char sep = (line_len >= 4) ? line[3] : '\0';
            if ((sep == ' ' || sep == '\r' || sep == '\n') && code == first_code) {
                snprintf(last_line, last_line_size, "%s", line);
                *code_out = code;
                printf("< %s", buf);
                if (total > 0 && buf[total - 1] != '\n') {
                    printf("\n");
                }
                return 0;
            }
        }
    }
}

/**
 * Send an FTP command string to the control socket, handling partial writes.
 */
static int send_ftp_cmd(int sockfd, const char *cmd) {
    size_t len = strlen(cmd);
    size_t sent = 0;

    if (strncmp(cmd, "PASS ", 5) == 0) {
        printf("> PASS ****\r\n");
    } else {
        printf("> %s", cmd);
    }

    while (sent < len) {
        ssize_t n = write(sockfd, cmd + sent, len - sent);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("[ERROR][FTP Send] write()");
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

/**
 * Parse IPv4 address and port from a 227 Passive Mode reply:
 *   227 Entering Passive Mode (h1,h2,h3,h4,p1,p2).
 */
static int parse_pasv_response(const char *reply_line, const char *fallback_ip,
                               char *ip_out, size_t ip_len, int *port_out) {
    const char *open_paren = strrchr(reply_line, '(');
    if (open_paren == NULL) {
        fprintf(stderr, "[ERROR][PASV] Missing '(' in 227 response\n");
        return -1;
    }

    int h1, h2, h3, h4, p1, p2;
    if (sscanf(open_paren + 1, "%d,%d,%d,%d,%d,%d", &h1, &h2, &h3, &h4, &p1, &p2) != 6) {
        fprintf(stderr, "[ERROR][PASV] Failed to parse IP/port tuple\n");
        return -1;
    }

    if (h1 < 0 || h1 > 255 || h2 < 0 || h2 > 255 ||
        h3 < 0 || h3 > 255 || h4 < 0 || h4 > 255 ||
        p1 < 0 || p1 > 255 || p2 < 0 || p2 > 255) {
        fprintf(stderr, "[ERROR][PASV] Out-of-range values in 227 response\n");
        return -1;
    }

    int port = p1 * 256 + p2;
    if (port < 1 || port > 65535) {
        fprintf(stderr, "[ERROR][PASV] Invalid passive port %d\n", port);
        return -1;
    }

    if (h1 == 0 && h2 == 0 && h3 == 0 && h4 == 0) {
        snprintf(ip_out, ip_len, "%s", fallback_ip);
    } else {
        snprintf(ip_out, ip_len, "%d.%d.%d.%d", h1, h2, h3, h4);
    }
    *port_out = port;
    return 0;
}

/**
 * Best-effort extraction of expected file size from a 150 reply such as:
 *   150 Opening BINARY mode data connection for README (1197 bytes).
 */
static uint64_t parse_expected_size(const char *reply_line) {
    const char *p = strrchr(reply_line, '(');
    if (p == NULL) {
        return 0;
    }
    unsigned long long sz = 0;
    char unit[16] = {0};
    if (sscanf(p + 1, "%llu %15s", &sz, unit) == 2 &&
        strncasecmp(unit, "byte", 4) == 0) {
        return (uint64_t)sz;
    }
    return 0;
}

/**
 * Issue PASV, parse the server's data endpoint, and open the data TCP socket.
 */
static int enter_passive_and_connect(int ctrl_fd, const char *server_ip, int *data_fd_out) {
    char reply[MAX_REPLY];
    char last_line[MAX_LINE];
    char data_ip[64];
    int code = 0;
    int data_port = 0;

    if (send_ftp_cmd(ctrl_fd, "PASV\r\n") < 0) {
        fprintf(stderr, "[ERROR][Passive Mode] Failed to send PASV\n");
        return -1;
    }
    if (read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0 ||
        code != 227) {
        fprintf(stderr, "[ERROR][Passive Mode] Expected 227, got %d\n", code);
        return -1;
    }
    if (parse_pasv_response(last_line, server_ip, data_ip, sizeof(data_ip), &data_port) < 0) {
        return -1;
    }

    printf("[INFO] Connecting data socket to %s:%d\n", data_ip, data_port);
    int data_fd = connect_tcp(data_ip, data_port);
    if (data_fd < 0) {
        fprintf(stderr, "[ERROR][Data Connection] Failed to connect to %s:%d\n", data_ip, data_port);
        return -1;
    }

    *data_fd_out = data_fd;
    return 0;
}

/**
 * Read all bytes from data_fd and write them to a temporary file in the current
 * working directory (returned in tmp_path_out). Removes the temporary file on
 * any error, preserving any pre-existing destination file.
 */
static int download_file(int data_fd, const char *display_name, uint64_t expected_size,
                         char *tmp_path_out, size_t tmp_path_size,
                         uint64_t *bytes_out, double *elapsed_out) {
    if (tmp_path_size < 32) {
        return -1;
    }
    snprintf(tmp_path_out, tmp_path_size, ".download_tmp_XXXXXX");
    int tmp_fd = mkstemp(tmp_path_out);
    if (tmp_fd < 0) {
        perror("[ERROR][File Save] mkstemp()");
        return -1;
    }
    (void)fchmod(tmp_fd, 0644);

    FILE *fp = fdopen(tmp_fd, "wb");
    if (fp == NULL) {
        perror("[ERROR][File Save] fdopen()");
        close(tmp_fd);
        unlink(tmp_path_out);
        return -1;
    }

    unsigned char buf[DATA_BUF_SIZE];
    uint64_t total = 0;
    double t_start = monotonic_seconds();
    double t_last_print = t_start;
    int printed_progress = 0;

    while (1) {
        ssize_t n = read(data_fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("[ERROR][Data Transfer] read()");
            fclose(fp);
            unlink(tmp_path_out);
            return -1;
        }
        if (n == 0) {
            break;
        }
        if (fwrite(buf, 1, (size_t)n, fp) != (size_t)n) {
            perror("[ERROR][File Save] fwrite()");
            fclose(fp);
            unlink(tmp_path_out);
            return -1;
        }
        total += (uint64_t)n;

        double now = monotonic_seconds();
        if (now - t_last_print >= 0.25) {
            if (expected_size > 0) {
                double pct = (100.0 * (double)total) / (double)expected_size;
                fprintf(stderr, "\r[INFO] Downloading '%s': %.2f / %.2f MB (%.1f%%)",
                        display_name, (double)total / (1024.0 * 1024.0),
                        (double)expected_size / (1024.0 * 1024.0), pct);
            } else {
                fprintf(stderr, "\r[INFO] Downloading '%s': %.2f MB",
                        display_name, (double)total / (1024.0 * 1024.0));
            }
            fflush(stderr);
            printed_progress = 1;
            t_last_print = now;
        }
    }

    if (printed_progress) {
        fprintf(stderr, "\n");
    }

    if (fclose(fp) != 0) {
        perror("[ERROR][File Save] fclose()");
        unlink(tmp_path_out);
        return -1;
    }

    if (expected_size > 0 && total != expected_size) {
        fprintf(stderr,
                "[ERROR][Data Transfer] Size mismatch for '%s': received %" PRIu64
                " bytes, expected %" PRIu64 " bytes\n",
                display_name, total, expected_size);
        unlink(tmp_path_out);
        return -1;
    }

    *bytes_out = total;
    *elapsed_out = monotonic_seconds() - t_start;
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s ftp://[<user>:<password>@]<host>[:<port>]/<url-path>\n", argv[0]);
        return EXIT_FAILURE;
    }

    signal(SIGPIPE, SIG_IGN);

    ftp_url_t url;
    if (parse_url(argv[1], &url) < 0) {
        return EXIT_FAILURE;
    }

    char server_ip[64];
    if (resolve_host(url.host, server_ip, sizeof(server_ip)) < 0) {
        return EXIT_FAILURE;
    }
    printf("[INFO] Resolved %s -> %s (port %d)\n", url.host, server_ip, url.port);

    int ctrl_fd = connect_tcp(server_ip, url.port);
    if (ctrl_fd < 0) {
        fprintf(stderr, "[ERROR][Control Connection] Could not connect to %s:%d\n", server_ip, url.port);
        return EXIT_FAILURE;
    }

    char reply[MAX_REPLY];
    char last_line[MAX_LINE];
    char cmd[MAX_STR + 32];
    int code = 0;

    /* 1. Read server greeting */
    if (read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0 ||
        code != 220) {
        fprintf(stderr, "[ERROR][Greeting] Expected 220, got %d\n", code);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    /* 2. Authenticate */
    int n = snprintf(cmd, sizeof(cmd), "USER %s\r\n", url.user);
    if (n < 0 || (size_t)n >= sizeof(cmd) ||
        send_ftp_cmd(ctrl_fd, cmd) < 0 ||
        read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0 ||
        (code != 331 && code != 230)) {
        fprintf(stderr, "[ERROR][Login USER] Failed with code %d\n", code);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    if (code == 331) {
        n = snprintf(cmd, sizeof(cmd), "PASS %s\r\n", url.password);
        if (n < 0 || (size_t)n >= sizeof(cmd) ||
            send_ftp_cmd(ctrl_fd, cmd) < 0 ||
            read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0 ||
            code != 230) {
            fprintf(stderr, "[ERROR][Login PASS] Authentication failed with code %d\n", code);
            close(ctrl_fd);
            return EXIT_FAILURE;
        }
    }

    /* 3. Set binary transfer mode */
    if (send_ftp_cmd(ctrl_fd, "TYPE I\r\n") < 0 ||
        read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0 ||
        code != 200) {
        fprintf(stderr, "[ERROR][TYPE I] Failed to set binary mode (code %d)\n", code);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    /* 4. Enter passive mode and connect data socket */
    int data_fd = -1;
    if (enter_passive_and_connect(ctrl_fd, server_ip, &data_fd) < 0) {
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    /* 5. Request file (with leading '/' fallback for ProFTPD absolute paths) */
    n = snprintf(cmd, sizeof(cmd), "RETR %s\r\n", url.url_path);
    if (n < 0 || (size_t)n >= sizeof(cmd) ||
        send_ftp_cmd(ctrl_fd, cmd) < 0 ||
        read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0) {
        fprintf(stderr, "[ERROR][RETR] Failed to send/read RETR\n");
        close(data_fd);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    if (code == 550 && url.url_path[0] != '/') {
        close(data_fd);
        data_fd = -1;
        printf("[INFO] Retrying RETR with leading '/'...\n");
        if (enter_passive_and_connect(ctrl_fd, server_ip, &data_fd) < 0) {
            close(ctrl_fd);
            return EXIT_FAILURE;
        }
        n = snprintf(cmd, sizeof(cmd), "RETR /%s\r\n", url.url_path);
        if (n < 0 || (size_t)n >= sizeof(cmd) ||
            send_ftp_cmd(ctrl_fd, cmd) < 0 ||
            read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0) {
            fprintf(stderr, "[ERROR][RETR] Failed on retry\n");
            close(data_fd);
            close(ctrl_fd);
            return EXIT_FAILURE;
        }
    }

    if (code != 125 && code != 150) {
        fprintf(stderr, "[ERROR][RETR] Expected 125/150, server returned code %d\n", code);
        close(data_fd);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    uint64_t expected_size = parse_expected_size(last_line);

    /* 6. Receive file over data socket into a temporary file */
    char tmp_path[64];
    uint64_t bytes_downloaded = 0;
    double elapsed = 0.0;
    if (download_file(data_fd, url.filename, expected_size, tmp_path, sizeof(tmp_path),
                      &bytes_downloaded, &elapsed) < 0) {
        close(data_fd);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }
    close(data_fd);

    /* 7. Confirm transfer completion before committing file to final path */
    if (read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &code) < 0 ||
        (code != 226 && code != 250)) {
        fprintf(stderr, "[ERROR][Transfer Complete] Expected 226/250, got %d\n", code);
        unlink(tmp_path);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    if (rename(tmp_path, url.filename) != 0) {
        perror("[ERROR][File Save] rename()");
        unlink(tmp_path);
        close(ctrl_fd);
        return EXIT_FAILURE;
    }

    /* 8. Quit cleanly */
    if (send_ftp_cmd(ctrl_fd, "QUIT\r\n") == 0) {
        int quit_code = 0;
        read_ftp_reply(ctrl_fd, reply, sizeof(reply), last_line, sizeof(last_line), &quit_code);
    }
    close(ctrl_fd);

    if (elapsed > 0.0) {
        double kbps = ((double)bytes_downloaded / 1024.0) / elapsed;
        printf("[SUCCESS] Downloaded '%s' (%" PRIu64 " bytes in %.3f s, %.1f KB/s)\n",
               url.filename, bytes_downloaded, elapsed, kbps);
    } else {
        printf("[SUCCESS] Downloaded '%s' (%" PRIu64 " bytes)\n", url.filename, bytes_downloaded);
    }
    return EXIT_SUCCESS;
}

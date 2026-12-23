#include "http.h"
#include "net.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>

ssize_t http_read_header(int fd, char *buf, size_t size) {
    size_t used = 0;
    while (used < size - 1) {
        ssize_t n = recv(fd, buf + used, size - 1 - used, 0);
        if (n == -1 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return -1;
        }
        used += n;
        buf[used] = '\0';
        if (strstr(buf, "\r\n\r\n") != NULL) {
            return used;
        }
    }
    return -1;
}

int http_parse_request(const char *buf, http_request_t *req) {
    char url[8192];
    char version[9];
    if (sscanf(buf, "%4s %8191s %8s", req->method, url, version) != 3) return -1;
    if (strncmp(version, "HTTP/", 5) != 0) return -1;

    char hostport[262];
    char path[8192];
    int n = sscanf(url, "http://%261[^/?]%8191s", hostport, path);
    if (n < 1) {
        return -1;
    }
    if (n == 1) {
        strcpy(req->path, "/");
    }
    if (n == 2) {
        if (path[0] == '/') {
            strcpy(req->path, path);
        } else if (path[0] == '?') {
            strcpy(req->path, "/");
            strcat(req->path, path);
        } else {
            return -1;
        }
    }

    char *colon = strchr(hostport, ':');
    if (colon == NULL) {
        strcpy(req->port, "80");
    } else {
        *colon = '\0';
        if (strlen(colon + 1) >= sizeof(req->port) || strlen(colon + 1) == 0) {
            return -1;
        }
        strcpy(req->port, colon + 1);
    }

    if (strlen(hostport) >= sizeof(req->host) || strlen(hostport) == 0) {
        return -1;
    }
    strcpy(req->host, hostport);
    return 0;
}

static int skip_header(const char *line) {
    return strncasecmp(line, "Host:", 5) == 0 ||
        strncasecmp(line, "Connection:", 11) == 0 ||
        strncasecmp(line, "Keep-Alive:", 11) == 0 ||
        strncasecmp(line, "Proxy-Connection:", 17) == 0;
}

int http_build_request(const char *in, const http_request_t *req, char *out, size_t size) {
    size_t used = snprintf(out, size, "%s %s HTTP/1.0\r\n"
        "Host: %s:%s\r\n"
        "Connection: close\r\n", req->method, req->path, req->host, req->port);
    if (used >= size) {
        return -1;
    }

    const char *line = strstr(in, "\r\n");
    if (line == NULL) {
        return -1;
    }
    line += 2;

    while (strncmp(line, "\r\n", 2) != 0) {
        const char *end = strstr(line, "\r\n");
        size_t len = end + 2 - line;
        if (!skip_header(line)) {
            if (used + len >= size) return -1;
            memcpy(out + used, line, len);
            used += len;
        }
        line += len;
    }

    if (used + 2 >= size) return -1;
    memcpy(out + used, "\r\n", 2);
    used += 2;
    return used;
}

void http_send_error(int fd, int code, const char *reason) {
    char buf[256];
    int len = snprintf(buf, sizeof(buf),
        "HTTP/1.0 %d %s\r\n"
        "Content-Type: text/plain\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%d %s\n", code, reason, code, reason);
    net_send_all(fd, buf, len);
}
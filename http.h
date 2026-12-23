//
// Created by derevco on 22.12.2026.
//

#ifndef PROXY_HTTP_H
#define PROXY_HTTP_H

#include <sys/types.h>

#define HTTP_MAX_HEADER 16384

typedef struct {
    char method[5];
    char host[256];
    char port[6];
    char path[8192];
} http_request_t;

ssize_t http_read_header(int fd, char *buf, size_t size);
int http_parse_request(const char *buf, http_request_t *req);
int http_build_request(const char *in, const http_request_t *req, char *out, size_t size);
void http_send_error(int fd, int code, const char *reason);

#endif //PROXY_HTTP_H
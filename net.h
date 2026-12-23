//
// Created by derevco on 22.12.2026.
//

#ifndef PROXY_NET_H
#define PROXY_NET_H

#include <stddef.h>

int net_listen(int port);
int net_set_timeout(int fd, int seconds);
int net_connect(const char *host, const char *port);
int net_send_all(int fd, const char *buf, size_t len);

#endif //PROXY_NET_H
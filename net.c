#include "net.h"

#include <errno.h>
#include <sys/socket.h>
#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

int net_listen(int port) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd == -1) {
        perror("socket");
        return -1;
    }
    int opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR,
        &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(sockfd);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (bind (sockfd, (struct sockaddr *) &addr, sizeof(addr)) == -1) {
        perror("bind");
        close(sockfd);
        return -1;
    }

    if (listen(sockfd, SOMAXCONN)==-1) {
        perror("listen");
        close(sockfd);
        return -1;
    }
    return sockfd;
}

int net_set_timeout(int fd, int seconds) {
    struct timeval tv;
    memset(&tv, 0, sizeof(struct timeval));
    tv.tv_sec = seconds;
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO,
        &tv, sizeof(tv)) == -1) {
        perror("setsockopt");
        return -1;
        }
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO,
    &tv, sizeof(tv)) == -1) {
        perror("setsockopt");
        return -1;
    }
    return 0;
}

int net_connect(const char *host, const char *port) {
    struct addrinfo hints;
    struct addrinfo *list;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    int res = getaddrinfo(host, port, &hints, &list);
    if (res) {
        printf("getaddrinfo: %s\n", gai_strerror(res));
        return -1;
    }
    struct addrinfo *p;

    int sockfd = -1;
    for (p = list; p != NULL; p = p->ai_next){
        sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sockfd == -1) continue;
        net_set_timeout(sockfd,300);
        if (connect(sockfd, p->ai_addr, p->ai_addrlen) == 0) {
            break;
        }
        close(sockfd);
        sockfd = -1;
    }
    freeaddrinfo(list);
    return sockfd;
}

int net_send_all(int fd, const char *buf, size_t len) {
    while (len > 0) {
        ssize_t n = send(fd, buf, len, MSG_NOSIGNAL);
        if (n == -1) {
            if (errno == EINTR) continue;
            perror("send");
            return -1;
        }
        buf += n;
        len-=n;
    }
    return 0;
}

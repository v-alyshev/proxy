#include "http.h"
#include "net.h"

#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static sem_t slots;

static ssize_t relay(int server_sock, int client_sock) {
    char buf[8192];
    ssize_t total = 0;
    while (1) {
        ssize_t n = recv(server_sock, buf, sizeof(buf), 0);
        if (n == -1 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            break;
        }
        if (net_send_all(client_sock, buf, n) == -1) {
            break;
        }
        total += n;
    }
    return total;
}

static void handle_client(int client_fd) {
    char in[HTTP_MAX_HEADER];
    char out[HTTP_MAX_HEADER];

    http_request_t req;
    net_set_timeout(client_fd, 30);
    if (http_read_header(client_fd, in, sizeof(in)) == -1) {
        http_send_error(client_fd, 400, "Bad Request");
        return;
    }
    if (strncmp(in, "GET ", 4)!=0 && strncmp(in,"HEAD ", 5)!=0) {
        http_send_error(client_fd, 501, "Not implemened");
        return;
    }
    if (http_parse_request(in, &req) ==-1) {
        http_send_error(client_fd, 400, "Bad Request");
        return;
    }
    int len = http_build_request(in, &req, out, sizeof(out));
    if (len == -1) {
        http_send_error(client_fd, 400, "Bad Request");
        return;
    }
    int server_fd = net_connect(req.host, req.port);
    if (server_fd == -1) {
        http_send_error(client_fd, 502, "Bad Gateaway");
        return;
    }
    if (net_send_all(server_fd, out, len) == 0) {
        if (relay(server_fd, client_fd) == 0) {
            http_send_error(client_fd, 504, "Gateway Timeout");
        }
    }
    close(server_fd);
}

static void *client_thread(void *arg) {
    int client_fd = *(int*)arg;
    free(arg);
    handle_client(client_fd);
    close(client_fd);
    sem_post(&slots);
    return NULL;
}

int main(int argc, char *argv[]) {
    int port = 80;
    int max = 100;
    if (argc > 1) {
        port = atoi(argv[1]);
    }
    if (argc > 2) {
        max = atoi(argv[2]);
    }
    if (port < 1 || port > 65535 || max < 1) {
        printf("usage: %s [port] [max_connections]\n", argv[0]);
        return 1;
    }

    if (sem_init(&slots, 0, max) == -1) {
        perror("sem_init");
        return 1;
    }

    int listen_fd = net_listen(port);
    if (listen_fd == -1) {
        return 1;
    }

    pthread_t tid;
    pthread_attr_t attr;
    int err = pthread_attr_init(&attr);
    if (err) {
        printf("pthread_attr_init: %s\n", strerror(err));
        return 1;
    }
    err = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    if (err) {
        printf("pthread_attr_setdetachstate: %s\n", strerror(err));
        return 1;
    }

    while (1) {
        if (sem_wait(&slots) == -1) {
            continue;
        }

        int client_fd = accept(listen_fd, NULL, NULL);
        if (client_fd == -1) {
            perror("accept");
            sem_post(&slots);
            continue;
        }

        int *arg = malloc(sizeof(int));
        if (arg == NULL) {
            perror("malloc");
            close(client_fd);
            sem_post(&slots);
            continue;
        }
        *arg = client_fd;

        err = pthread_create(&tid, &attr, client_thread, arg);
        if (err) {
            printf("pthread_create: %s\n", strerror(err));
            free(arg);
            close(client_fd);
            sem_post(&slots);
        }
    }
}
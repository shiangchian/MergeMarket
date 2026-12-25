#define _GNU_SOURCE
#include "market.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

static const char *root;
static int port_used;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void send_all(int fd, const char *p, size_t n) {
    while (n) {
        ssize_t k = write(fd, p, n);
        if (k <= 0) return;
        p += k;
        n -= k;
    }
}
static void respond(int fd, int code, const char *type, const char *body, size_t n) {
    char head[400];
    int k = snprintf(head, sizeof head,
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
        code, code == 200 ? "OK" : "Error", type, n);
    send_all(fd, head, k);
    send_all(fd, body, n);
}
static const char *type_of(const char *path) {
    const char *e = strrchr(path, '.');
    if (!e) return "application/octet-stream";
    if (!strcmp(e, ".html")) return "text/html; charset=utf-8";
    if (!strcmp(e, ".css")) return "text/css; charset=utf-8";
    if (!strcmp(e, ".js")) return "text/javascript; charset=utf-8";
    if (!strcmp(e, ".json") || !strcmp(e, ".webmanifest")) return "application/json";
    if (!strcmp(e, ".wasm")) return "application/wasm";
    if (!strcmp(e, ".woff2")) return "font/woff2";
    if (!strcmp(e, ".png")) return "image/png";
    if (!strcmp(e, ".svg")) return "image/svg+xml";
    return "application/octet-stream";
}

static void *client(void *arg) {
    int fd = (int)(intptr_t)arg;
    char req[8192], method[8] = "", target[4096] = "", host[64];
    size_t n = 0;
    while (n < sizeof req - 1) {
        ssize_t k = read(fd, req + n, sizeof req - 1 - n);
        if (k <= 0) break;
        n += k;
        req[n] = 0;
        if (strstr(req, "\r\n\r\n")) break;
    }
    req[n] = 0;
    if (sscanf(req, "%7s %4095s", method, target) != 2) { close(fd); return 0; }
    const char *h = strcasestr(req, "\r\nHost:");
    snprintf(host, sizeof host, "localhost:%d", port_used);
    int local = 0;
    if (h) {
        h += 7;
        while (*h == ' ') h++;
        local = !strncmp(h, host, strlen(host));
        snprintf(host, sizeof host, "127.0.0.1:%d", port_used);
        local |= !strncmp(h, host, strlen(host));
    }
    if (!local) respond(fd, 403, "text/plain", "Forbidden", 9);
    else if (!strncmp(target, "/api/", 5)) {
        if (strcmp(method, "POST") || !strcasestr(req, "\r\nX-Market:")) respond(fd, 403, "text/plain", "Forbidden", 9);
        else {
            char *q = strchr(target, '?');
            if (q) *q++ = 0;
            pthread_mutex_lock(&lock);
            const char *body = api(target + 5, q, 0);
            char *copy = strdup(body);
            pthread_mutex_unlock(&lock);
            respond(fd, 200, "application/json", copy, strlen(copy));
            free(copy);
        }
    } else {
        char path[5000], *q = strchr(target, '?');
        if (q) *q = 0;
        snprintf(path, sizeof path, "%s%s", root, !strcmp(target, "/") ? "/index.html" : target);
        FILE *f = strstr(target, "..") ? 0 : fopen(path, "rb");
        if (!f) respond(fd, 404, "text/plain", "Not found", 9);
        else {
            fseek(f, 0, SEEK_END);
            long size = ftell(f);
            rewind(f);
            char *data = malloc(size + 1);
            size = (long)fread(data, 1, size, f);
            fclose(f);
            respond(fd, 200, type_of(path), data, size);
            free(data);
        }
    }
    close(fd);
    return 0;
}

int serve(const char *web, int port, int open_browser) {
    int s = socket(AF_INET, SOCK_STREAM, 0), yes = 1;
    signal(SIGPIPE, SIG_IGN);
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    struct sockaddr_in a = { 0 };
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int tries = 0;
    for (; tries < 20; tries++) {
        a.sin_port = htons(port + tries);
        if (!bind(s, (struct sockaddr *)&a, sizeof a)) break;
    }
    if (tries == 20 || listen(s, 64)) { fprintf(stderr, "No free port was found near %d\n", port); return 1; }
    port_used = port + tries;
    root = web;
    printf("\n  Merge Market is running at  http://localhost:%d\n  Press Ctrl+C to stop.\n\n", port_used);
    fflush(stdout);
    if (open_browser) {
        char cmd[100];
#ifdef __APPLE__
        snprintf(cmd, sizeof cmd, "open http://localhost:%d", port_used);
#else
        snprintf(cmd, sizeof cmd, "xdg-open http://localhost:%d >/dev/null 2>&1 &", port_used);
#endif
        if (system(cmd)) printf("  Open the address above in your browser.\n");
    }
    for (;;) {
        int fd = accept(s, 0, 0);
        if (fd < 0) continue;
        pthread_t t;
        if (pthread_create(&t, 0, client, (void *)(intptr_t)fd)) { close(fd); continue; }
        pthread_detach(t);
    }
}

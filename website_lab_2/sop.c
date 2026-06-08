#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef TEMP_FAILURE_RETRY
#define TEMP_FAILURE_RETRY(expression) \
    (__extension__({ \
        long int __result; \
        do \
            __result = (long int)(expression); \
        while (__result == -1L && errno == EINTR); \
        __result; \
    }))
#endif

#define ERR(source) (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

#define MIN_PLAYERS 2
#define MAX_PLAYERS 5
#define MIN_CARDS 5
#define MAX_CARDS 10

#define MSG_SIZE 16

// build a 16-byte zero-padded message carrying one int and write it to fd.
// returns -1 on broken pipe (EPIPE), 0 on success.
int send_msg(int fd, int value) {
    char buf[MSG_SIZE];
    memset(buf, 0, MSG_SIZE);
    *((int *)buf) = value;
    ssize_t c = TEMP_FAILURE_RETRY(write(fd, buf, MSG_SIZE));
    if (c < 0) {
        if (errno == EPIPE)
            return -1;
        ERR("write");
    }
    return 0;
}

// read a 16-byte message into *value. returns 1 on success, 0 on EOF.
int recv_msg(int fd, int *value) {
    char buf[MSG_SIZE];
    ssize_t c = TEMP_FAILURE_RETRY(read(fd, buf, MSG_SIZE));
    if (c < 0)
        ERR("read");
    if (0 == c)
        return 0;
    *value = *((int *)buf);
    return 1;
}

int sethandler(void (*f)(int), int sigNo) {
    struct sigaction act;
    memset(&act, 0, sizeof(struct sigaction));
    act.sa_handler = f;
    if (-1 == sigaction(sigNo, &act, NULL))
        return -1;
    return 0;
}

void sigchld_handler(int sig) {
    pid_t pid;
    for (;;) {
        pid = waitpid(0, NULL, WNOHANG);
        if (0 == pid)
            return;
        if (0 >= pid) {
            if (ECHILD == errno)
                return;
            ERR("waitpid:");
        }
    }
}

void usage(char *name) {
    fprintf(stderr, "USAGE: %s N M\n", name);
    fprintf(stderr, "%d<=N<=%d - number of players\n", MIN_PLAYERS, MAX_PLAYERS);
    fprintf(stderr, "%d<=M<=%d - number of cards\n", MIN_CARDS, MAX_CARDS);
    exit(EXIT_FAILURE);
}

// s2p[2*i] read / s2p[2*i+1] write : server -> player i
// p2s[2*i] read / p2s[2*i+1] write : player i -> server
// pipes for players >idx are not created yet, so only close inherited ones (<idx).
// player keeps: read of own s2p (rfd), write of own p2s (wfd). closes everything else.
void player_work(int n, int *s2p, int *p2s, int idx, int m) {
    (void)n;
    srand(getpid() ^ time(NULL));
    int rfd = s2p[2 * idx];
    int wfd = p2s[2 * idx + 1];
    for (int i = 0; i < idx; i++) {
        // sibling pipes inherited from earlier forks - close all four ends
        if (TEMP_FAILURE_RETRY(close(s2p[2 * i])) < 0)
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(s2p[2 * i + 1])) < 0)
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(p2s[2 * i])) < 0)
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(p2s[2 * i + 1])) < 0)
            ERR("close");
    }
    // own pipes: keep rfd and wfd, drop the two unused ends
    if (TEMP_FAILURE_RETRY(close(s2p[2 * idx + 1])) < 0)
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(p2s[2 * idx])) < 0)
        ERR("close");

    // send a single random nonnegative integer <= M to the server
    int value = rand() % (m + 1);
    send_msg(wfd, value);  // ignore broken pipe, we exit anyway

    if (TEMP_FAILURE_RETRY(close(rfd)) < 0)
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(wfd)) < 0)
        ERR("close");
}

void create_players(int n, int m, int *s2p, int *p2s) {
    for (int i = 0; i < n; i++) {
        if (pipe(s2p + 2 * i))
            ERR("pipe");
        if (pipe(p2s + 2 * i))
            ERR("pipe");
        switch (fork()) {
            case 0:
                player_work(n, s2p, p2s, i, m);
                free(s2p);
                free(p2s);
                exit(EXIT_SUCCESS);
            case -1:
                ERR("fork");
        }
    }
}

// server keeps: write of every s2p (sfd[i]), read of every p2s (rfd[i]).
void server_work(int n, int m, int *s2p, int *p2s) {
    (void)m;
    for (int i = 0; i < n; i++) {
        if (TEMP_FAILURE_RETRY(close(s2p[2 * i])) < 0)
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(p2s[2 * i + 1])) < 0)
            ERR("close");
    }
    // collect one number from each player (1-based index in output)
    for (int i = 0; i < n; i++) {
        int value;
        if (recv_msg(p2s[2 * i], &value))
            printf("Got number %d from player %d\n", value, i + 1);
    }
    // close server ends
    for (int i = 0; i < n; i++) {
        if (TEMP_FAILURE_RETRY(close(s2p[2 * i + 1])) < 0)
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(p2s[2 * i])) < 0)
            ERR("close");
    }
}

int main(int argc, char **argv) {
    if (3 != argc)
        usage(argv[0]);
    int n = atoi(argv[1]);
    int m = atoi(argv[2]);
    if (n < MIN_PLAYERS || n > MAX_PLAYERS)
        usage(argv[0]);
    if (m < MIN_CARDS || m > MAX_CARDS)
        usage(argv[0]);

    srand(getpid());
    if (sethandler(SIG_IGN, SIGPIPE))
        ERR("Setting SIGPIPE handler");
    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("Setting SIGCHLD handler");

    int *s2p = malloc(sizeof(int) * 2 * n);
    int *p2s = malloc(sizeof(int) * 2 * n);
    if (NULL == s2p || NULL == p2s)
        ERR("malloc");

    create_players(n, m, s2p, p2s);
    server_work(n, m, s2p, p2s);

    free(s2p);
    free(p2s);
    // reap remaining children (sigchld handler may grab some too)
    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");
    return EXIT_SUCCESS;
}

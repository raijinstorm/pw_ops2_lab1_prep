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

// message types (stored as first int in the 16-byte frame)
#define MSG_NEW_ROUND 1
#define MSG_CARD 2
#define MSG_POINTS 3

#define FAIL_PROMILLE 50  // 5% = 50/1000 chance of player failure per round

// build a 16-byte zero-padded message carrying (type,value) and write it to fd.
// returns -1 on broken pipe (EPIPE), 0 on success.
int send_msg(int fd, int type, int value) {
    char buf[MSG_SIZE];
    memset(buf, 0, MSG_SIZE);
    ((int *)buf)[0] = type;
    ((int *)buf)[1] = value;
    ssize_t c = TEMP_FAILURE_RETRY(write(fd, buf, MSG_SIZE));
    if (c < 0) {
        if (errno == EPIPE)
            return -1;
        ERR("write");
    }
    return 0;
}

// read a 16-byte message into *type,*value. returns 1 on success, 0 on EOF.
int recv_msg(int fd, int *type, int *value) {
    char buf[MSG_SIZE];
    ssize_t c = TEMP_FAILURE_RETRY(read(fd, buf, MSG_SIZE));
    if (c < 0)
        ERR("read");
    if (0 == c)
        return 0;
    *type = ((int *)buf)[0];
    *value = ((int *)buf)[1];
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

    // deck of M cards, each usable once
    char *used = calloc(m, sizeof(char));
    if (NULL == used)
        ERR("calloc");
    int left = m;

    // round loop: wait for new_round, play one random unused card
    int type, value;
    while (recv_msg(rfd, &type, &value) == 1) {
        if (type != MSG_NEW_ROUND || left == 0)
            continue;
        // 5% chance of premature failure once the round started
        if (rand() % 1000 < FAIL_PROMILLE) {
            free(used);
            if (TEMP_FAILURE_RETRY(close(rfd)) < 0)
                ERR("close");
            if (TEMP_FAILURE_RETRY(close(wfd)) < 0)
                ERR("close");
            exit(EXIT_SUCCESS);
        }
        int k = rand() % left;  // k-th remaining card
        int card = 0;
        for (int i = 0; i < m; i++) {
            if (!used[i] && k-- == 0) {
                used[i] = 1;
                card = i + 1;  // cards numbered 1..M
                break;
            }
        }
        left--;
        if (send_msg(wfd, MSG_CARD, card) < 0)
            break;  // server gone
    }

    free(used);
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

// drop a player: announce, close both server ends, mark inactive.
void drop_player(int idx, int *active, int *s2p, int *p2s) {
    if (!active[idx])
        return;
    printf("Lost connection with player %d, continuing without it\n", idx + 1);
    active[idx] = 0;
    if (TEMP_FAILURE_RETRY(close(s2p[2 * idx + 1])) < 0)
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(p2s[2 * idx])) < 0)
        ERR("close");
}

// server keeps: write of every s2p (s2p[2*i+1]), read of every p2s (p2s[2*i]).
void server_work(int n, int m, int *s2p, int *p2s) {
    for (int i = 0; i < n; i++) {
        if (TEMP_FAILURE_RETRY(close(s2p[2 * i])) < 0)
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(p2s[2 * i + 1])) < 0)
            ERR("close");
    }

    int *active = malloc(sizeof(int) * n);
    int *points = malloc(sizeof(int) * n);
    int *card = malloc(sizeof(int) * n);
    if (NULL == active || NULL == points || NULL == card)
        ERR("malloc");
    for (int i = 0; i < n; i++) {
        active[i] = 1;
        points[i] = 0;
    }

    for (int r = 0; r < m; r++) {
        printf("NEW ROUND\n");
        // announce new round to every still-connected player
        for (int i = 0; i < n; i++) {
            if (!active[i])
                continue;
            if (send_msg(s2p[2 * i + 1], MSG_NEW_ROUND, 0) < 0)
                drop_player(i, active, s2p, p2s);
        }
        // collect a card from every still-connected player
        int best = -1;
        for (int i = 0; i < n; i++) {
            card[i] = -1;
            if (!active[i])
                continue;
            int type, value;
            if (recv_msg(p2s[2 * i], &type, &value) != 1 || type != MSG_CARD) {
                drop_player(i, active, s2p, p2s);
                continue;
            }
            card[i] = value;
            printf("Player %d played card %d\n", i + 1, value);
            if (value > best)
                best = value;
        }
        // count winners (highest card)
        int winners = 0;
        for (int i = 0; i < n; i++)
            if (active[i] && card[i] == best)
                winners++;
        int share = winners > 0 ? n / winners : 0;
        // send each player its points for the round (0 on loss)
        for (int i = 0; i < n; i++) {
            if (!active[i])
                continue;
            int gained = (card[i] == best) ? share : 0;
            if (send_msg(s2p[2 * i + 1], MSG_POINTS, gained) < 0) {
                drop_player(i, active, s2p, p2s);
                continue;
            }
            points[i] += gained;
        }
    }

    // results table
    printf("=== RESULTS ===\n");
    for (int i = 0; i < n; i++)
        printf("Player %d: %d points\n", i + 1, points[i]);

    // close remaining server ends so active players see EOF and terminate
    for (int i = 0; i < n; i++) {
        if (!active[i])
            continue;
        if (TEMP_FAILURE_RETRY(close(s2p[2 * i + 1])) < 0)
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(p2s[2 * i])) < 0)
            ERR("close");
    }
    free(active);
    free(points);
    free(card);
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

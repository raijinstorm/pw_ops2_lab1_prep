#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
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

#define MIN_MONEY 100
#define MAX_NUMBER 36          // roulette numbers in [0,36]
#define PAYOUT 35              // 35:1 payout

// fixed-size bet message, tagged with sender pid; fits in PIPE_BUF so a
// single write from any player to the shared pipe is atomic
typedef struct bet_msg {
    pid_t pid;
    int amount;
    int number;
} bet_msg;

void usage(char *name) {
    fprintf(stderr, "USAGE: %s N M\n", name);
    fprintf(stderr, "N >= 1 - number of players\n");
    fprintf(stderr, "M >= %d - starting money\n", MIN_MONEY);
    exit(EXIT_FAILURE);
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

// one player process: announce, then send a single bet to the dealer (stage 2)
void player_work(int money, int bet_w, int res_r) {
    srand(getpid() ^ time(NULL));
    printf("%d: I have %d and I'm going to play roulette.\n", getpid(), money);

    bet_msg msg;
    msg.pid = getpid();
    msg.amount = 1 + rand() % money;              // stake within balance, >= 1
    msg.number = rand() % (MAX_NUMBER + 1);        // pick a number in [0,36]
    if (TEMP_FAILURE_RETRY(write(bet_w, &msg, sizeof(msg))) < 0)
        ERR("player write bet");

    if (TEMP_FAILURE_RETRY(close(bet_w)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(res_r)))
        ERR("close");
}

// fork N players; bet[1] is the shared players->dealer write end,
// res[i] are the per-player dealer->player pipes
void create_players(int n, int money, int *res_w, int bet_r, int bet_w) {
    int tmpfd[2];
    int max = n;
    while (n) {
        if (pipe(tmpfd))
            ERR("pipe");
        switch (fork()) {
            case 0:
                // child closes the dealer's read end of the shared pipe
                if (TEMP_FAILURE_RETRY(close(bet_r)))
                    ERR("close");
                // and every other player's result write end
                while (n < max)
                    if (TEMP_FAILURE_RETRY(close(res_w[n++])))
                        ERR("close");
                free(res_w);
                if (TEMP_FAILURE_RETRY(close(tmpfd[1])))  // own result write end
                    ERR("close");
                player_work(money, bet_w, tmpfd[0]);
                exit(EXIT_SUCCESS);
            case -1:
                ERR("Fork:");
        }
        if (TEMP_FAILURE_RETRY(close(tmpfd[0])))  // dealer keeps only write end
            ERR("close");
        res_w[--n] = tmpfd[1];
    }
}

void dealer_work(int n, int *res_w, int bet_r) {
    srand(getpid() ^ time(NULL));
    (void)res_w;
    // collect one bet from each player, print it, then draw the lucky number
    bet_msg msg;
    ssize_t count;
    for (int i = 0; i < n; i++) {
        count = TEMP_FAILURE_RETRY(read(bet_r, &msg, sizeof(msg)));
        if (count < 0)
            ERR("dealer read bet");
        if (count == 0)  // a player left before betting
            break;
        if (count != sizeof(msg))
            ERR("dealer short read");
        printf("Dealer: %d placed %d on %d\n", msg.pid, msg.amount, msg.number);
    }
    int lucky = rand() % (MAX_NUMBER + 1);
    printf("Dealer: %d is the lucky number.\n", lucky);
}

int main(int argc, char **argv) {
    int n, money, bet[2], *res_w;
    if (3 != argc)
        usage(argv[0]);
    n = atoi(argv[1]);
    money = atoi(argv[2]);
    if (n < 1 || money < MIN_MONEY)
        usage(argv[0]);

    if (sethandler(SIG_IGN, SIGPIPE))
        ERR("Setting SIGPIPE handler");
    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("Setting SIGCHLD handler");

    if (pipe(bet))  // shared players->dealer pipe
        ERR("pipe");
    if (NULL == (res_w = (int *)malloc(sizeof(int) * n)))
        ERR("malloc");

    create_players(n, money, res_w, bet[0], bet[1]);

    if (TEMP_FAILURE_RETRY(close(bet[1])))  // dealer does not write to shared pipe
        ERR("close");

    dealer_work(n, res_w, bet[0]);

    for (int i = 0; i < n; i++)
        if (TEMP_FAILURE_RETRY(close(res_w[i])))
            ERR("close");
    if (TEMP_FAILURE_RETRY(close(bet[0])))
        ERR("close");
    free(res_w);

    while (wait(NULL) > 0)
        ;
    return EXIT_SUCCESS;
}

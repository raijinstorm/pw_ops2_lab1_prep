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
#define CASHOUT_PERCENT 10     // 10% chance per round to leave early
#define LEAVE 0                // amount==0 marks a "leaving" message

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

// tell the dealer we are leaving, then release our descriptors and exit
void player_leave(int bet_w, int res_r) {
    bet_msg msg = {getpid(), LEAVE, 0};
    if (TEMP_FAILURE_RETRY(write(bet_w, &msg, sizeof(msg))) < 0 && errno != EPIPE)
        ERR("player write leave");
    if (TEMP_FAILURE_RETRY(close(bet_w)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(res_r)))
        ERR("close");
    exit(EXIT_SUCCESS);
}

// one player process: play rounds until broke or it decides to cash out
void player_work(int money, int bet_w, int res_r) {
    srand(getpid() ^ time(NULL));
    printf("%d: I have %d and I'm going to play roulette.\n", getpid(), money);

    int balance = money;
    for (;;) {
        if (balance < 1) {
            printf("%d: I'm broke\n", getpid());
            player_leave(bet_w, res_r);
        }
        if (rand() % 100 < CASHOUT_PERCENT) {  // walk away with the winnings
            printf("%d: I saved %d\n", getpid(), balance);
            player_leave(bet_w, res_r);
        }

        bet_msg msg;
        msg.pid = getpid();
        msg.amount = 1 + rand() % balance;             // stake within balance, >= 1
        msg.number = rand() % (MAX_NUMBER + 1);         // pick a number in [0,36]
        balance -= msg.amount;                          // stake is on the table
        if (TEMP_FAILURE_RETRY(write(bet_w, &msg, sizeof(msg))) < 0) {
            if (errno == EPIPE)  // dealer gone
                break;
            ERR("player write bet");
        }

        int lucky;
        ssize_t count = TEMP_FAILURE_RETRY(read(res_r, &lucky, sizeof(lucky)));
        if (count < 0)
            ERR("player read result");
        if (count == 0)  // dealer closed our pipe
            break;
        if (msg.number == lucky) {
            int winnings = msg.amount * PAYOUT;
            balance += msg.amount + winnings;           // get stake back plus payout
            printf("%d: I won %d.\n", getpid(), winnings);
        }
    }
    if (TEMP_FAILURE_RETRY(close(bet_w)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(res_r)))
        ERR("close");
}

// fork N players; bet[1] is the shared players->dealer write end,
// res_w[i] is the per-player dealer->player pipe, pids[i] its owner
void create_players(int n, int money, int *res_w, pid_t *pids, int bet_r, int bet_w) {
    int tmpfd[2];
    int max = n;
    pid_t pid;
    while (n) {
        if (pipe(tmpfd))
            ERR("pipe");
        if ((pid = fork()) < 0)
            ERR("Fork:");
        if (0 == pid) {
            // child closes the dealer's read end of the shared pipe
            if (TEMP_FAILURE_RETRY(close(bet_r)))
                ERR("close");
            // and every other player's result write end
            while (n < max)
                if (TEMP_FAILURE_RETRY(close(res_w[n++])))
                    ERR("close");
            free(res_w);
            free(pids);
            if (TEMP_FAILURE_RETRY(close(tmpfd[1])))  // own result write end
                ERR("close");
            player_work(money, bet_w, tmpfd[0]);
            exit(EXIT_SUCCESS);
        }
        if (TEMP_FAILURE_RETRY(close(tmpfd[0])))  // dealer keeps only write end
            ERR("close");
        res_w[--n] = tmpfd[1];
        pids[n] = pid;
    }
}

// find the slot of a player by pid, or -1 if not tracked
int find_player(pid_t *pids, int n, pid_t pid) {
    for (int i = 0; i < n; i++)
        if (pids[i] == pid)
            return i;
    return -1;
}

// drop a player: close and invalidate its result pipe
void drop_player(int *res_w, int i) {
    if (res_w[i] != -1) {
        if (TEMP_FAILURE_RETRY(close(res_w[i])))
            ERR("close");
        res_w[i] = -1;
    }
}

void dealer_work(int n, int *res_w, pid_t *pids, int bet_r) {
    srand(getpid() ^ time(NULL));
    int *placed;  // 1 if player i made a real bet this round
    if (NULL == (placed = (int *)malloc(sizeof(int) * n)))
        ERR("malloc");
    int active = n;
    while (active > 0) {
        // collect one message from every still-active player this round
        memset(placed, 0, sizeof(int) * n);
        int got = 0;
        int eof = 0;
        while (got < active) {
            bet_msg msg;
            ssize_t count = TEMP_FAILURE_RETRY(read(bet_r, &msg, sizeof(msg)));
            if (count < 0)
                ERR("dealer read bet");
            if (count == 0) {  // every writer is gone
                eof = 1;
                break;
            }
            if (count != sizeof(msg))
                ERR("dealer short read");
            int i = find_player(pids, n, msg.pid);
            if (i < 0 || res_w[i] == -1)  // already dropped, ignore
                continue;
            got++;
            if (msg.amount == LEAVE) {  // player walked away
                drop_player(res_w, i);
                active--;
                continue;
            }
            printf("Dealer: %d placed %d on %d\n", msg.pid, msg.amount, msg.number);
            placed[i] = 1;
        }
        if (eof) {  // all writers vanished, drop everyone and stop
            for (int i = 0; i < n; i++)
                if (res_w[i] != -1) {
                    drop_player(res_w, i);
                    active--;
                }
            break;
        }

        int lucky = rand() % (MAX_NUMBER + 1);
        printf("Dealer: %d is the lucky number.\n", lucky);

        // hand the result to each player that placed a bet this round
        for (int i = 0; i < n; i++) {
            if (!placed[i] || res_w[i] == -1)
                continue;
            if (TEMP_FAILURE_RETRY(write(res_w[i], &lucky, sizeof(lucky))) < 0) {
                if (errno == EPIPE) {  // player already gone
                    drop_player(res_w, i);
                    active--;
                    continue;
                }
                ERR("dealer write result");
            }
        }
    }
    free(placed);
    printf("Dealer: Casino always wins\n");
}

int main(int argc, char **argv) {
    int n, money, bet[2], *res_w;
    pid_t *pids;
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
    if (NULL == (pids = (pid_t *)malloc(sizeof(pid_t) * n)))
        ERR("malloc");

    create_players(n, money, res_w, pids, bet[0], bet[1]);

    if (TEMP_FAILURE_RETRY(close(bet[1])))  // dealer does not write to shared pipe
        ERR("close");

    dealer_work(n, res_w, pids, bet[0]);

    // dealer_work already closed every result pipe as players left
    if (TEMP_FAILURE_RETRY(close(bet[0])))
        ERR("close");
    free(res_w);
    free(pids);

    while (wait(NULL) > 0)
        ;
    return EXIT_SUCCESS;
}

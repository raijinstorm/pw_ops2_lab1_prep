// =============================================================================
// TEMPLATE: SIMPLE PIPE  (one parent <-> one child, two unnamed pipes)
// -----------------------------------------------------------------------------
// The smallest useful building block: a single child and a single parent talking
// over anonymous pipes with fixed-size binary struct messages.
//
//        parent --c2p[?]--> nothing... we use TWO pipes for full duplex:
//        parent --down--> child   (parent writes, child reads)
//        parent <--up---- child   (child writes, parent reads)
//
//   Anonymous pipes only survive fork(), so this is strictly parent<->child
//   (or descendants). For unrelated processes use a FIFO -> see simple_fifo.c.
//
// What this template already handles:
//   * one down-pipe + one up-pipe, all four ends managed
//   * SIGPIPE ignored, EPIPE on write / EOF on read handled
//   * fixed-size struct messages (change the struct, transport stays the same)
//
// What YOU fill in:
//   * msg_t fields, child_work(), parent_work()
// =============================================================================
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
#define TEMP_FAILURE_RETRY(expression)             \
    (__extension__({                               \
        long int __result;                         \
        do                                         \
            __result = (long int)(expression);     \
        while (__result == -1L && errno == EINTR); \
        __result;                                  \
    }))
#endif

#define ERR(source) (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

// ------------------------- common helpers (shared across templates) ----------
void msleep(int ms)
{
    struct timespec tt;
    tt.tv_sec = ms / 1000;
    tt.tv_nsec = (ms % 1000) * 1000000L;
    while (nanosleep(&tt, &tt) == -1)
        ;
}

int rand_range(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

int sethandler(void (*f)(int), int sigNo)
{
    struct sigaction act;
    memset(&act, 0, sizeof(struct sigaction));
    act.sa_handler = f;
    if (-1 == sigaction(sigNo, &act, NULL))
        return -1;
    return 0;
}

void sigchld_handler(int sig)
{
    (void)sig;
    for (;;)
    {
        pid_t pid = waitpid(0, NULL, WNOHANG);
        if (0 == pid)
            return;
        if (0 >= pid)
        {
            if (ECHILD == errno)
                return;
            ERR("waitpid");
        }
    }
}

// ------------------------- message format (EDIT PER TASK) --------------------
typedef struct
{
    int type;   // message kind / tag
    int value;  // payload; extend as needed
} msg_t;

// returns 0 on success, -1 if the reader is gone (EPIPE).
int send_msg(int fd, const msg_t* m)
{
    ssize_t c = TEMP_FAILURE_RETRY(write(fd, m, sizeof(*m)));
    if (c < 0)
    {
        if (errno == EPIPE)
            return -1;
        ERR("write");
    }
    return 0;
}

// returns 1 on success, 0 on EOF.
int recv_msg(int fd, msg_t* m)
{
    ssize_t c = TEMP_FAILURE_RETRY(read(fd, m, sizeof(*m)));
    if (c < 0)
        ERR("read");
    if (c == 0)
        return 0;
    if (c != (ssize_t)sizeof(*m))
        ERR("read: short message");
    return 1;
}

// ------------------------- child --------------------------------------------
// rfd: read end of down-pipe (parent -> child)
// wfd: write end of up-pipe  (child  -> parent)
void child_work(int rfd, int wfd)
{
    srand(getpid() ^ time(NULL));

    msg_t in;
    while (recv_msg(rfd, &in) == 1)
    {
        // ---- TODO: react to parent's message ----
        msg_t out = {.type = in.type, .value = in.value};
        if (send_msg(wfd, &out) < 0)
            break;  // parent gone
    }

    if (TEMP_FAILURE_RETRY(close(rfd)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(wfd)))
        ERR("close");
}

void parent_work(int rfd, int wfd)
{
    // rfd: read end of up-pipe (child -> parent)
    // wfd: write end of down-pipe (parent -> child)

    // ---- TODO: real protocol. Skeleton: one request, one reply. ----
    msg_t q = {.type = 0, .value = 0};
    if (send_msg(wfd, &q) == 0)
    {
        msg_t a;
        if (recv_msg(rfd, &a) == 1)
        {
            // ... use a.type / a.value ...
        }
    }

    // closing the down-pipe write end signals EOF to the child
    if (TEMP_FAILURE_RETRY(close(wfd)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(rfd)))
        ERR("close");
}

int main(void)
{
    if (sethandler(SIG_IGN, SIGPIPE))
        ERR("sethandler SIGPIPE");
    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("sethandler SIGCHLD");
    srand(getpid());

    int down[2];  // parent -> child
    int up[2];    // child  -> parent
    if (pipe(down) || pipe(up))
        ERR("pipe");

    switch (fork())
    {
        case -1:
            ERR("fork");
        case 0:
            // child keeps down-read + up-write
            if (TEMP_FAILURE_RETRY(close(down[1])) || TEMP_FAILURE_RETRY(close(up[0])))
                ERR("close");
            child_work(down[0], up[1]);
            exit(EXIT_SUCCESS);
    }

    // parent keeps down-write + up-read
    if (TEMP_FAILURE_RETRY(close(down[0])) || TEMP_FAILURE_RETRY(close(up[1])))
        ERR("close");
    parent_work(up[0], down[1]);

    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");
    return EXIT_SUCCESS;
}

// =============================================================================
// TEMPLATE: 2N PIPES  (two private pipes per child -> strict request/response)
// -----------------------------------------------------------------------------
// Topology:
//        parent --down[i]--> child i        (parent writes, child reads)
//        parent <--up[i]---- child i        (child writes, parent reads)
//
//   Two pipes per child => N children need 2*N pipes. Each child talks ONLY to
//   the parent over its own private channel, so messages do NOT need a sender id
//   (the parent already knows which fd it read from). This is the pattern for a
//   round-based "ask every child, collect every answer" game (card game, etc).
//
// What this template already handles (the boring, reusable part):
//   * allocating 2*N pipes in a flat malloc'd array (down[2*i],down[2*i+1] ...)
//   * closing every unused descriptor in both parent and children
//   * SIGPIPE ignored + EPIPE / EOF detection on every read & write
//   * binary fixed-size struct messages via send_msg / recv_msg
//   * reaping children (SIGCHLD handler + final wait loop)
//
// What YOU fill in (the business logic):
//   * the fields of msg_t
//   * child_work()  : how a child reacts to a message
//   * server_work() : the round / scoring logic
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
// Fixed-size struct sent as raw bytes. Because both ends are the same binary,
// you can add/remove fields freely; send_msg/recv_msg use sizeof(msg_t) so you
// never touch the transport code when the payload changes.
typedef struct
{
    int type;   // message kind / tag (define your own constants)
    int value;  // payload; widen this struct as the task needs
} msg_t;

// write one whole message. returns 0 on success, -1 if the peer is gone (EPIPE).
int send_msg(int fd, const msg_t* m)
{
    ssize_t c = TEMP_FAILURE_RETRY(write(fd, m, sizeof(*m)));
    if (c < 0)
    {
        if (errno == EPIPE)
            return -1;  // reader closed its end -> let caller drop this peer
        ERR("write");
    }
    return 0;
}

// read one whole message. returns 1 on success, 0 on EOF (peer closed).
int recv_msg(int fd, msg_t* m)
{
    ssize_t c = TEMP_FAILURE_RETRY(read(fd, m, sizeof(*m)));
    if (c < 0)
        ERR("read");
    if (c == 0)
        return 0;  // EOF: all writers on this pipe are gone
    if (c != (ssize_t)sizeof(*m))
        ERR("read: short message");  // partial frame -> protocol broken
    return 1;
}

// ------------------------- child --------------------------------------------
// rfd: read end of this child's down-pipe   (parent -> child)
// wfd: write end of this child's up-pipe     (child  -> parent)
void child_work(int idx, int rfd, int wfd)
{
    (void)idx;
    srand(getpid() ^ time(NULL));

    msg_t in;
    while (recv_msg(rfd, &in) == 1)
    {
        // ---- TODO: react to the message from the parent ----
        // example echo: bounce a reply back up to the parent.
        msg_t out = {.type = in.type, .value = in.value};
        if (send_msg(wfd, &out) < 0)
            break;  // parent vanished -> stop
    }

    if (TEMP_FAILURE_RETRY(close(rfd)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(wfd)))
        ERR("close");
}

// fork n children, wiring two pipes each.
//   down[2*i]=read  down[2*i+1]=write   (parent -> child i)
//   up[2*i]=read    up[2*i+1]=write     (child i -> parent)
// child keeps down read + up write; parent keeps down write + up read.
void create_children(int n, int* down, int* up)
{
    for (int i = 0; i < n; i++)
    {
        if (pipe(down + 2 * i))
            ERR("pipe");
        if (pipe(up + 2 * i))
            ERR("pipe");
        switch (fork())
        {
            case -1:
                ERR("fork");
            case 0:
                // close the sibling ends the parent still holds (0..i-1).
                // the parent already closed down[2*j] (read) and up[2*j+1]
                // (write) right after forking sibling j, so they are NOT open
                // here -- closing them again would be EBADF. Only the
                // parent-retained ends were inherited open by us.
                for (int j = 0; j < i; j++)
                {
                    if (TEMP_FAILURE_RETRY(close(down[2 * j + 1])))  // parent's write to sibling
                        ERR("close");
                    if (TEMP_FAILURE_RETRY(close(up[2 * j])))  // parent's read from sibling
                        ERR("close");
                }
                // own pipes: keep down-read + up-write, drop the other two ends
                if (TEMP_FAILURE_RETRY(close(down[2 * i + 1])))
                    ERR("close");
                if (TEMP_FAILURE_RETRY(close(up[2 * i])))
                    ERR("close");
                child_work(i, down[2 * i], up[2 * i + 1]);
                free(down);
                free(up);
                exit(EXIT_SUCCESS);
        }
        // parent keeps down-write + up-read for child i
        if (TEMP_FAILURE_RETRY(close(down[2 * i])))
            ERR("close");
        if (TEMP_FAILURE_RETRY(close(up[2 * i + 1])))
            ERR("close");
    }
}

// drop a dead/unresponsive child: close both server-side ends, mark inactive.
void drop_child(int idx, int* active, int* down, int* up)
{
    if (!active[idx])
        return;
    active[idx] = 0;
    if (TEMP_FAILURE_RETRY(close(down[2 * idx + 1])))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(up[2 * idx])))
        ERR("close");
}

void server_work(int n, int* down, int* up)
{
    int* active = malloc(n * sizeof(int));
    if (!active)
        ERR("malloc");
    for (int i = 0; i < n; i++)
        active[i] = 1;

    // ---- TODO: replace this single broadcast/collect round with real logic ----
    // 1. broadcast a request to every active child
    for (int i = 0; i < n; i++)
    {
        if (!active[i])
            continue;
        msg_t q = {.type = 0, .value = 0};
        if (send_msg(down[2 * i + 1], &q) < 0)
            drop_child(i, active, down, up);  // child gone -> stop tracking it
    }
    // 2. collect one reply from every still-active child
    for (int i = 0; i < n; i++)
    {
        if (!active[i])
            continue;
        msg_t a;
        if (recv_msg(up[2 * i], &a) != 1)
        {
            drop_child(i, active, down, up);
            continue;
        }
        // ... use a.type / a.value ...
    }

    // closing the down-pipes lets the children see EOF and terminate
    for (int i = 0; i < n; i++)
        drop_child(i, active, down, up);
    free(active);
}

void usage(char* name)
{
    fprintf(stderr, "USAGE: %s N\n", name);
    fprintf(stderr, "N - number of children\n");
    exit(EXIT_FAILURE);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        usage(argv[0]);
    int n = atoi(argv[1]);
    if (n < 1)
        usage(argv[0]);

    srand(getpid());
    if (sethandler(SIG_IGN, SIGPIPE))
        ERR("sethandler SIGPIPE");
    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("sethandler SIGCHLD");

    int* down = malloc(2 * n * sizeof(int));
    int* up = malloc(2 * n * sizeof(int));
    if (!down || !up)
        ERR("malloc");

    create_children(n, down, up);
    server_work(n, down, up);

    free(down);
    free(up);

    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");
    return EXIT_SUCCESS;
}

// =============================================================================
// TEMPLATE: N+1 PIPES  (private down per child + ONE shared up pipe)
// -----------------------------------------------------------------------------
// Topology (the "hybrid" / most useful lab pattern):
//        parent --down[i]--> child i           (private, targeted)
//        child 0 ┐
//        child 1 ┼-- shared up pipe --> parent  (one pipe, many writers)
//        child 2 ┘
//
//   N private pipes (one per child, parent -> child) + 1 shared pipe that every
//   child writes to and the parent reads. Total N+1 pipes.
//
//   KEY RULE for the shared up-pipe:
//     * many writers, one reader => each message MUST fit in PIPE_BUF so a single
//       write() is atomic, and MUST carry the sender's id (pid) because the
//       parent cannot tell who wrote otherwise.
//
// What this template already handles:
//   * N down-pipes + 1 shared up-pipe, all closed correctly in every process
//   * SIGPIPE ignored, EPIPE on write / EOF on read handled everywhere
//   * binary fixed-size struct messages tagged with the sender pid
//   * SIGCHLD reaping + final wait loop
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
// On the SHARED up-pipe the sender must be identifiable -> keep a `sender` field.
// sizeof(msg_t) must stay <= PIPE_BUF (4096 on Linux) for atomic writes.
typedef struct
{
    pid_t sender;  // who sent it (REQUIRED on the shared up-pipe)
    int type;      // message kind / tag
    int value;     // payload; extend as needed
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
// rfd: read end of this child's private down-pipe (parent -> child)
// wfd: write end of the SHARED up-pipe            (child  -> parent)
void child_work(int idx, int rfd, int wfd)
{
    (void)idx;
    srand(getpid() ^ time(NULL));

    msg_t in;
    while (recv_msg(rfd, &in) == 1)
    {
        // ---- TODO: react to the parent's private message ----
        // always stamp the shared-pipe message with our pid so the parent
        // knows who is talking.
        msg_t out = {.sender = getpid(), .type = in.type, .value = in.value};
        if (send_msg(wfd, &out) < 0)
            break;  // parent gone
    }

    if (TEMP_FAILURE_RETRY(close(rfd)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(wfd)))
        ERR("close");
}

// fork n children. `down[i]` ends up holding the parent's write end to child i.
// up[0]=read end (parent keeps), up[1]=write end (every child keeps a copy).
void create_children(int n, int* down, int up_w)
{
    int tmp[2];
    for (int i = 0; i < n; i++)
    {
        if (pipe(tmp))
            ERR("pipe");
        switch (fork())
        {
            case -1:
                ERR("fork");
            case 0:
                // close write ends of every sibling down-pipe made so far
                for (int j = 0; j < i; j++)
                    if (TEMP_FAILURE_RETRY(close(down[j])))
                        ERR("close");
                // we don't write to our own down-pipe -> drop its write end
                if (TEMP_FAILURE_RETRY(close(tmp[1])))
                    ERR("close");
                free(down);
                child_work(i, tmp[0], up_w);  // tmp[0]=our down-read, up_w=shared up-write
                if (TEMP_FAILURE_RETRY(close(tmp[0])))
                    ERR("close");
                exit(EXIT_SUCCESS);
        }
        // parent keeps the write end to child i, drops the read end
        if (TEMP_FAILURE_RETRY(close(tmp[0])))
            ERR("close");
        down[i] = tmp[1];
    }
}

void parent_work(int n, int* down, int up_r)
{
    // ---- TODO: real protocol. Skeleton below: ping each child once, then
    //            drain replies off the shared pipe until everyone is gone. ----

    // 1. send a private message down to each child
    for (int i = 0; i < n; i++)
    {
        msg_t q = {.sender = getpid(), .type = 0, .value = i};
        if (send_msg(down[i], &q) < 0)
        {
            // this child already exited; close its down-pipe
            if (TEMP_FAILURE_RETRY(close(down[i])))
                ERR("close");
            down[i] = -1;
        }
    }

    // 2. read replies off the shared pipe. EOF (recv_msg==0) means every child
    //    has closed its up-write end -> all children are done.
    msg_t in;
    while (recv_msg(up_r, &in) == 1)
    {
        // ... dispatch on in.sender / in.type / in.value ...
        // to reply privately: find the slot for in.sender and write to down[slot].
        break;  // TODO: remove; loop until EOF in a real program
    }

    // tell any remaining children to stop by closing their down-pipes
    for (int i = 0; i < n; i++)
        if (down[i] != -1 && TEMP_FAILURE_RETRY(close(down[i])))
            ERR("close");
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

    int up[2];  // shared children -> parent pipe
    if (pipe(up))
        ERR("pipe");

    int* down = malloc(n * sizeof(int));  // parent's write end to each child
    if (!down)
        ERR("malloc");

    create_children(n, down, up[1]);

    // parent never writes to the shared pipe -> close its write end so that the
    // read end reports EOF once (and only once) every child has exited.
    if (TEMP_FAILURE_RETRY(close(up[1])))
        ERR("close");

    parent_work(n, down, up[0]);

    if (TEMP_FAILURE_RETRY(close(up[0])))
        ERR("close");
    free(down);

    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");
    return EXIT_SUCCESS;
}

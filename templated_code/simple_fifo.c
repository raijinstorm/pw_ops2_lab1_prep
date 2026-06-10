// =============================================================================
// TEMPLATE: SIMPLE FIFO  (named pipe, struct messages)
// -----------------------------------------------------------------------------
// A FIFO (named pipe) is a pipe with a path in the filesystem, so UNRELATED
// processes can connect to it (no shared fork needed). Direction is fixed at
// open() time: one side opens O_WRONLY, the other O_RDONLY.
//
//        writer ---open(O_WRONLY)---> FIFO ---open(O_RDONLY)---> reader
//
// This template shows ONE process that is both creator+reader of the FIFO, plus
// a forked child writer, but the writer could equally be `cat > /tmp/fifo` or a
// totally separate program. Messages are fixed-size binary structs.
//
// Gotchas this template handles:
//   * open(O_RDONLY) BLOCKS until a writer appears (and vice-versa). To never
//     block and to keep the reader alive across writers, open O_RDWR (see note).
//   * mkfifo EEXIST is not fatal; we unlink first to start clean.
//   * SIGPIPE ignored, EPIPE on write / EOF on read handled.
//   * the FIFO is unlinked on exit.
//
// What YOU fill in:
//   * msg_t fields, reader_work(), writer_work()
// =============================================================================
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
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

#define FIFO_NAME "/tmp/simple_fifo"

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
// Many writers can share one FIFO, so keep a sender id if you need to tell them
// apart, and keep sizeof(msg_t) <= PIPE_BUF for atomic writes.
typedef struct
{
    pid_t sender;  // who sent it (useful when many writers share the FIFO)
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

// returns 1 on success, 0 on EOF (all writers gone, FIFO empty).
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

// ------------------------- reader (FIFO owner) ------------------------------
void reader_work(int fd)
{
    msg_t in;
    // NOTE: with the FIFO opened O_RDONLY this loop ends (recv_msg==0) as soon as
    // the LAST writer closes. If you want the reader to outlive bursts of writers
    // (e.g. a server that keeps listening), open the FIFO O_RDWR instead so there
    // is always one writer (itself) and read() never returns 0.
    while (recv_msg(fd, &in) == 1)
    {
        // ---- TODO: handle the incoming message ----
        // ... dispatch on in.sender / in.type / in.value ...
    }
}

// ------------------------- writer (could be a separate program) -------------
void writer_work(void)
{
    srand(getpid() ^ time(NULL));
    int fd = TEMP_FAILURE_RETRY(open(FIFO_NAME, O_WRONLY));  // blocks until reader present
    if (fd < 0)
        ERR("open fifo write");

    // ---- TODO: produce real messages ----
    msg_t m = {.sender = getpid(), .type = 0, .value = 0};
    if (send_msg(fd, &m) < 0)
    { /* reader vanished */
    }

    if (TEMP_FAILURE_RETRY(close(fd)))
        ERR("close");
}

int main(void)
{
    if (sethandler(SIG_IGN, SIGPIPE))
        ERR("sethandler SIGPIPE");
    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("sethandler SIGCHLD");
    srand(getpid());

    // create a fresh FIFO
    unlink(FIFO_NAME);
    if (mkfifo(FIFO_NAME, 0600) < 0 && errno != EEXIST)
        ERR("mkfifo");

    // demo: fork a writer; in a real split this would be a separate process
    switch (fork())
    {
        case -1:
            ERR("fork");
        case 0:
            writer_work();
            exit(EXIT_SUCCESS);
    }

    // reader opens O_RDONLY (blocks until the writer opens O_WRONLY).
    // Swap to O_RDWR if you want a server that never sees EOF between writers.
    int fd = TEMP_FAILURE_RETRY(open(FIFO_NAME, O_RDONLY));
    if (fd < 0)
        ERR("open fifo read");
    reader_work(fd);
    if (TEMP_FAILURE_RETRY(close(fd)))
        ERR("close");

    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");

    unlink(FIFO_NAME);
    return EXIT_SUCCESS;
}

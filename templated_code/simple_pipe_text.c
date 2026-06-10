// =============================================================================
// TEMPLATE: SIMPLE PIPE, TEXT MESSAGES  (line-delimited, parsed)
// -----------------------------------------------------------------------------
// Same parent<->child anonymous-pipe wiring as simple_pipe.c, but the payload is
// arbitrary TEXT (a line) instead of a fixed struct. Use this when messages are
// human-readable commands like "SPAWN 3 4" or "MOVE up" whose length you don't
// know ahead of time (only a sane upper bound MAX_MSG_SIZE).
//
// Framing choice: ONE MESSAGE PER LINE ('\n' terminated).
//   * writer: format text + '\n' into a buffer, write it in a single write().
//   * reader: wrap the fd in a FILE* and use getline() -> it splits on '\n' for
//     you and grows its buffer as needed. Then parse with sscanf().
//
//   Caveat: newline-framing is only safe with a SINGLE writer per pipe. With
//   multiple writers on one shared pipe, lines can interleave -> use fixed-size
//   binary frames (see n+1_pipe.c) or length-prefixed chunks instead.
//
// What YOU fill in:
//   * the message text format + parsing in handle_line()
//   * child_work() / parent_work() logic
// =============================================================================
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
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

#define MAX_MSG_SIZE 256  // max length of one text message (without the '\n')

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

// ------------------------- text transport -----------------------------------
// Build a printf-style line, append '\n', and write it atomically.
// Returns 0 on success, -1 if the reader is gone (EPIPE).
int send_line(int fd, const char* fmt, ...)
{
    char buf[MAX_MSG_SIZE + 2];  // room for text + '\n' + '\0'
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, MAX_MSG_SIZE + 1, fmt, ap);
    va_end(ap);
    if (len < 0)
        ERR("vsnprintf");
    if (len > MAX_MSG_SIZE)
        len = MAX_MSG_SIZE;  // message was truncated to MAX_MSG_SIZE
    // ensure a trailing newline so the reader's getline() frames it correctly
    if (len == 0 || buf[len - 1] != '\n')
        buf[len++] = '\n';
    ssize_t c = TEMP_FAILURE_RETRY(write(fd, buf, len));
    if (c < 0)
    {
        if (errno == EPIPE)
            return -1;
        ERR("write");
    }
    return 0;
}

// ------------------------- per-message logic (EDIT PER TASK) -----------------
// Parse and act on one received line (newline already stripped by caller).
void handle_line(const char* line)
{
    // ---- TODO: parse with sscanf / strtok and react ----
    // example:
    //   int x, y;
    //   if (sscanf(line, "SPAWN %d %d", &x, &y) == 2) { ... }
    //   else fprintf(stderr, "bad message: %s\n", line);
    (void)line;
}

// Read every line arriving on `fd` until EOF, dispatching each to handle_line().
// Wrapping the raw fd in a FILE* lets getline() do the line framing + buffering.
void read_lines(int fd)
{
    FILE* in = fdopen(fd, "r");
    if (!in)
        ERR("fdopen");
    char* line = NULL;
    size_t cap = 0;
    ssize_t len;
    while ((len = getline(&line, &cap, in)) > 0)
    {
        if (line[len - 1] == '\n')
            line[len - 1] = '\0';  // strip the framing newline
        handle_line(line);
    }
    free(line);
    if (fclose(in))  // closes the underlying fd too
        ERR("fclose");
}

// ------------------------- child / parent -----------------------------------
void child_work(int rfd, int wfd)
{
    srand(getpid() ^ time(NULL));
    // ---- TODO: typically read commands and reply. Skeleton: send one line. ----
    (void)rfd;
    if (send_line(wfd, "HELLO from %d", (int)getpid()) < 0)
    { /* parent gone */
    }
    if (TEMP_FAILURE_RETRY(close(rfd)))
        ERR("close");
    if (TEMP_FAILURE_RETRY(close(wfd)))
        ERR("close");
}

void parent_work(int rfd, int wfd)
{
    // ---- TODO: send commands down, read replies up ----
    if (send_line(wfd, "PING") < 0)
    { /* child gone */
    }
    if (TEMP_FAILURE_RETRY(close(wfd)))  // signal EOF to the child
        ERR("close");
    read_lines(rfd);  // consumes + closes rfd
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
            if (TEMP_FAILURE_RETRY(close(down[1])) || TEMP_FAILURE_RETRY(close(up[0])))
                ERR("close");
            child_work(down[0], up[1]);
            exit(EXIT_SUCCESS);
    }

    if (TEMP_FAILURE_RETRY(close(down[0])) || TEMP_FAILURE_RETRY(close(up[1])))
        ERR("close");
    parent_work(up[0], down[1]);

    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");
    return EXIT_SUCCESS;
}

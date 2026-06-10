// =============================================================================
// TEMPLATE: SIMPLE FIFO, TEXT MESSAGES  (named pipe, line-delimited commands)
// -----------------------------------------------------------------------------
// A named pipe (FIFO) carrying arbitrary TEXT lines. This is the classic
// "command server" shape: the server creates a FIFO and reads "VERB args..."
// commands line by line; ANY process (another program, or even `cat`/`echo`)
// can be the writer.
//
//        echo "SPAWN 3 4" > /tmp/cmd_fifo        # ad-hoc writer
//        ./simple_fifo_text                       # server reading the FIFO
//
// Framing choice: ONE COMMAND PER LINE ('\n'), upper-bounded by MAX_MSG_SIZE.
// The server wraps the FIFO fd in a FILE* and uses getline()+sscanf() to parse.
//
// Gotchas this template handles:
//   * open(O_RDONLY) blocks until a writer connects; opening O_RDWR keeps the
//     server alive across writers (read() never returns 0) -> we use O_RDWR so a
//     burst of short-lived writers (each `echo`) doesn't end the server early.
//   * mkfifo EEXIST not fatal; FIFO unlinked on exit.
//   * SIGINT handler flips a flag so the server can stop and clean up the FIFO.
//
// What YOU fill in:
//   * the command grammar + parsing in handle_line()
// =============================================================================
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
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

#define FIFO_NAME "/tmp/simple_text_fifo"
#define MAX_MSG_SIZE 256  // max length of one text command (without the '\n')

volatile sig_atomic_t do_stop = 0;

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

void sigint_handler(int sig)
{
    (void)sig;
    do_stop = 1;
}

// ------------------------- text transport (writer side) ---------------------
// Build a printf-style command line, append '\n', write it atomically.
// Returns 0 on success, -1 if the reader is gone (EPIPE).
int send_line(int fd, const char* fmt, ...)
{
    char buf[MAX_MSG_SIZE + 2];
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, MAX_MSG_SIZE + 1, fmt, ap);
    va_end(ap);
    if (len < 0)
        ERR("vsnprintf");
    if (len > MAX_MSG_SIZE)
        len = MAX_MSG_SIZE;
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

// ------------------------- per-command logic (EDIT PER TASK) -----------------
// Parse and act on one command line (newline already stripped).
void handle_line(const char* line)
{
    // ---- TODO: parse the command grammar ----
    // example:
    //   int x, y;
    //   if (sscanf(line, "SPAWN %d %d", &x, &y) == 2) { ... }
    //   else fprintf(stderr, "invalid command: %s\n", line);
    (void)line;
}

// ------------------------- server (FIFO reader) -----------------------------
// Reads commands line by line until SIGINT (do_stop) or a real EOF.
// fd is opened O_RDWR so the server itself is always a writer -> getline never
// hits EOF just because the last external writer closed.
void serve(int fd)
{
    FILE* in = fdopen(fd, "r");
    if (!in)
        ERR("fdopen");
    char* line = NULL;
    size_t cap = 0;
    while (!do_stop)
    {
        ssize_t len = getline(&line, &cap, in);
        if (len < 0)
        {
            if (errno == EINTR)  // interrupted by SIGINT/SIGCHLD; re-check do_stop
            {
                clearerr(in);
                errno = 0;
                continue;
            }
            break;  // genuine EOF (only reachable if FIFO opened O_RDONLY)
        }
        if (len == 0)
            continue;
        if (line[len - 1] == '\n')
            line[len - 1] = '\0';
        handle_line(line);
    }
    free(line);
    if (fclose(in))
        ERR("fclose");
}

int main(void)
{
    if (sethandler(SIG_IGN, SIGPIPE))
        ERR("sethandler SIGPIPE");
    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("sethandler SIGCHLD");
    if (sethandler(sigint_handler, SIGINT))
        ERR("sethandler SIGINT");
    srand(getpid());

    unlink(FIFO_NAME);
    if (mkfifo(FIFO_NAME, 0600) < 0 && errno != EEXIST)
        ERR("mkfifo");

    // O_RDWR: keeps a writer open (ourselves) so the server survives between
    // external writers. Use O_RDONLY instead if you WANT EOF when writers leave.
    int fd = TEMP_FAILURE_RETRY(open(FIFO_NAME, O_RDWR));
    if (fd < 0)
        ERR("open fifo");

    serve(fd);  // consumes + closes fd

    unlink(FIFO_NAME);
    return EXIT_SUCCESS;
}

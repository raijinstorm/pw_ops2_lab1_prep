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

#define MIN_STUDENTS 3
#define MAX_STUDENTS 20

// fixed-size frame: type, pid, stage, value -> one atomic write (<= PIPE_BUF)
#define MSG_INTS 4
#define MSG_SIZE (MSG_INTS * (int)sizeof(int))

// message types
#define MSG_ATTEND 1  // teacher -> student: take attendance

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
    fprintf(stderr, "USAGE: %s n\n", name);
    fprintf(stderr, "%d<=n<=%d - number of students\n", MIN_STUDENTS, MAX_STUDENTS);
    exit(EXIT_FAILURE);
}

// pack four ints into a fixed-size frame
void pack_msg(int *buf, int type, int pid, int stage, int value) {
    buf[0] = type;
    buf[1] = pid;
    buf[2] = stage;
    buf[3] = value;
}

void student_work(int in, int R) {
    srand(getpid());
    printf("Student: %d\n", getpid());

    int msg[MSG_INTS];
    // attendance: read the teacher's prompt on the individual pipe, then reply
    ssize_t c = TEMP_FAILURE_RETRY(read(in, msg, MSG_SIZE));
    if (c < 0)
        ERR("student read");
    if (c == MSG_SIZE && msg[0] == MSG_ATTEND) {
        printf("Student %d: HERE!\n", getpid());
        pack_msg(msg, MSG_ATTEND, getpid(), 0, 0);
        if (TEMP_FAILURE_RETRY(write(R, msg, MSG_SIZE)) < 0)
            ERR("student write R");
    }
}

// fork n students; teacher keeps each student's write end (to[i]), child gets its read end
void create_students(int n, int *to, int R) {
    int tmpfd[2];
    for (int i = 0; i < n; i++) {
        if (pipe(tmpfd))
            ERR("pipe");
        switch (fork()) {
            case 0:
                // child closes write ends of all individual pipes and the read end it does not own
                for (int j = 0; j < i; j++)
                    if (TEMP_FAILURE_RETRY(close(to[j])))
                        ERR("close");
                if (TEMP_FAILURE_RETRY(close(tmpfd[1])))
                    ERR("close");
                free(to);
                student_work(tmpfd[0], R);
                if (TEMP_FAILURE_RETRY(close(tmpfd[0])))
                    ERR("close");
                if (TEMP_FAILURE_RETRY(close(R)))
                    ERR("close");
                exit(EXIT_SUCCESS);
            case -1:
                ERR("fork");
        }
        if (TEMP_FAILURE_RETRY(close(tmpfd[0])))
            ERR("close");
        to[i] = tmpfd[1];
    }
}

// teacher takes attendance over the individual pipes, collects HERE replies on R
void take_attendance(int n, int *to, int R) {
    int msg[MSG_INTS];
    for (int i = 0; i < n; i++) {
        pid_t pid = 0;
        // address student i by reading its HERE reply (we know who answered from the frame)
        pack_msg(msg, MSG_ATTEND, 0, 0, 0);
        if (TEMP_FAILURE_RETRY(write(to[i], msg, MSG_SIZE)) < 0)
            ERR("teacher write attendance");
        ssize_t c = TEMP_FAILURE_RETRY(read(R, msg, MSG_SIZE));
        if (c != MSG_SIZE)
            ERR("teacher read attendance");
        pid = msg[1];
        printf("Teacher: Is %d here?\n", pid);
    }
}

int main(int argc, char **argv) {
    if (2 != argc)
        usage(argv[0]);
    int n = atoi(argv[1]);
    if (n < MIN_STUDENTS || n > MAX_STUDENTS)
        usage(argv[0]);

    if (sethandler(SIG_IGN, SIGPIPE))
        ERR("setting SIGPIPE handler");
    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("setting SIGCHLD handler");

    srand(getpid());

    int R[2];
    if (pipe(R))
        ERR("pipe");
    int *to = malloc(sizeof(int) * n);
    if (!to)
        ERR("malloc");

    create_students(n, to, R[1]);
    if (TEMP_FAILURE_RETRY(close(R[1])))
        ERR("close");

    printf("Teacher: %d\n", getpid());
    take_attendance(n, to, R[0]);

    for (int i = 0; i < n; i++)
        if (TEMP_FAILURE_RETRY(close(to[i])))
            ERR("close");
    if (TEMP_FAILURE_RETRY(close(R[0])))
        ERR("close");
    free(to);

    // reap all students
    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");

    return EXIT_SUCCESS;
}

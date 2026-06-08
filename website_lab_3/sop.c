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

void student_work(void) {
    srand(getpid());
    printf("Student: %d\n", getpid());
}

void create_students(int n) {
    for (int i = 0; i < n; i++) {
        switch (fork()) {
            case 0:
                student_work();
                exit(EXIT_SUCCESS);
            case -1:
                ERR("fork");
        }
    }
}

int main(int argc, char **argv) {
    if (2 != argc)
        usage(argv[0]);
    int n = atoi(argv[1]);
    if (n < MIN_STUDENTS || n > MAX_STUDENTS)
        usage(argv[0]);

    if (sethandler(sigchld_handler, SIGCHLD))
        ERR("setting SIGCHLD handler");

    srand(getpid());
    create_students(n);
    printf("Teacher: %d\n", getpid());

    // reap all students
    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");

    return EXIT_SUCCESS;
}

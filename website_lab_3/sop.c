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

#define NUM_STAGES 4
#define MIN_SKILL 3
#define MAX_SKILL 9
#define MIN_WAIT_MS 100
#define MAX_WAIT_MS 500
#define MIN_ATTEMPT 1
#define MAX_ATTEMPT 20
#define MIN_DIFF 1
#define MAX_DIFF 20

// fixed-size frame: type, pid, stage, value -> one atomic write (<= PIPE_BUF)
#define MSG_INTS 4
#define MSG_SIZE (MSG_INTS * (int)sizeof(int))

// message types
#define MSG_ATTEND 1   // teacher -> student: take attendance; student -> teacher: HERE reply
#define MSG_ATTEMPT 2  // student -> teacher: (pid, stage, attempt)
#define MSG_VERDICT 3  // teacher -> student: value = 1 pass, 0 fail

// base points per stage (1-indexed stage in [1,NUM_STAGES])
static const int stage_points[NUM_STAGES] = {3, 6, 7, 5};

// inclusive random integer in [lo,hi]
int rand_range(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

void ms_sleep(int ms) {
    struct timespec req = {ms / 1000, (long)(ms % 1000) * 1000000L};
    while (nanosleep(&req, &req) < 0 && errno == EINTR)
        ;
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
    int k = rand_range(MIN_SKILL, MAX_SKILL);
    printf("Student: %d\n", getpid());

    int msg[MSG_INTS];
    // attendance: read the teacher's prompt on the individual pipe, then reply
    ssize_t c = TEMP_FAILURE_RETRY(read(in, msg, MSG_SIZE));
    if (c < 0)
        ERR("student read");
    if (c != MSG_SIZE || msg[0] != MSG_ATTEND)
        return;
    printf("Student %d: HERE!\n", getpid());
    pack_msg(msg, MSG_ATTEND, getpid(), 0, 0);
    if (TEMP_FAILURE_RETRY(write(R, msg, MSG_SIZE)) < 0)
        ERR("student write R");

    // work through the stages, retrying each until it passes
    for (int stage = 1; stage <= NUM_STAGES; stage++) {
        int passed = 0;
        while (!passed) {
            ms_sleep(rand_range(MIN_WAIT_MS, MAX_WAIT_MS));
            int attempt = k + rand_range(MIN_ATTEMPT, MAX_ATTEMPT);
            pack_msg(msg, MSG_ATTEMPT, getpid(), stage, attempt);
            if (TEMP_FAILURE_RETRY(write(R, msg, MSG_SIZE)) < 0)
                ERR("student write attempt");
            c = TEMP_FAILURE_RETRY(read(in, msg, MSG_SIZE));
            if (c != MSG_SIZE)
                ERR("student read verdict");
            passed = msg[3];
        }
    }
    printf("Student %d: I NAILED IT!\n", getpid());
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
void take_attendance(int n, int *to, int *pids, int R) {
    int msg[MSG_INTS];
    for (int i = 0; i < n; i++) {
        // prompt one student at a time, then read its single HERE reply
        pack_msg(msg, MSG_ATTEND, 0, 0, 0);
        if (TEMP_FAILURE_RETRY(write(to[i], msg, MSG_SIZE)) < 0)
            ERR("teacher write attendance");
        ssize_t c = TEMP_FAILURE_RETRY(read(R, msg, MSG_SIZE));
        if (c != MSG_SIZE)
            ERR("teacher read attendance");
        pids[i] = msg[1];
        printf("Teacher: Is %d here?\n", pids[i]);
    }
}

int find_student(int *pids, int n, int pid) {
    for (int i = 0; i < n; i++)
        if (pids[i] == pid)
            return i;
    return -1;
}

// teacher grades attempts until every student has cleared all stages
void teach(int n, int *to, int *pids, int R, int *points) {
    int msg[MSG_INTS];
    int finished = 0;
    while (finished < n) {
        ssize_t c = TEMP_FAILURE_RETRY(read(R, msg, MSG_SIZE));
        if (c == 0)
            break;  // all students gone
        if (c != MSG_SIZE)
            ERR("teacher read attempt");
        if (msg[0] != MSG_ATTEMPT)
            continue;
        int pid = msg[1], stage = msg[2], attempt = msg[3];
        int i = find_student(pids, n, pid);
        if (i < 0)
            continue;
        int d = stage_points[stage - 1] + rand_range(MIN_DIFF, MAX_DIFF);
        int pass = attempt >= d;
        pack_msg(msg, MSG_VERDICT, pid, stage, pass);
        if (TEMP_FAILURE_RETRY(write(to[i], msg, MSG_SIZE)) < 0)
            ERR("teacher write verdict");
        if (pass) {
            points[i] += stage_points[stage - 1];
            printf("Teacher: Student %d finished stage %d\n", pid, stage);
            if (stage == NUM_STAGES)
                finished++;
        } else {
            printf("Teacher: Student %d needs to fix stage %d\n", pid, stage);
        }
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
    int *pids = malloc(sizeof(int) * n);
    int *points = calloc(n, sizeof(int));
    if (!to || !pids || !points)
        ERR("malloc");

    create_students(n, to, R[1]);
    if (TEMP_FAILURE_RETRY(close(R[1])))
        ERR("close");

    printf("Teacher: %d\n", getpid());
    take_attendance(n, to, pids, R[0]);
    teach(n, to, pids, R[0], points);

    printf("Teacher: IT'S FINALLY OVER!\n");

    for (int i = 0; i < n; i++)
        if (TEMP_FAILURE_RETRY(close(to[i])))
            ERR("close");
    if (TEMP_FAILURE_RETRY(close(R[0])))
        ERR("close");
    free(to);
    free(pids);
    free(points);

    // reap all students
    while (wait(NULL) > 0)
        ;
    if (errno != ECHILD)
        ERR("wait");

    return EXIT_SUCCESS;
}

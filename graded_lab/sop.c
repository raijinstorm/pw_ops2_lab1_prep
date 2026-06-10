#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define ERR(source)                                     \
    do                                                  \
    {                                                   \
        fprintf(stderr, "%s:%d\n", __FILE__, __LINE__); \
        perror(source);                                 \
        kill(0, SIGKILL);                               \
        exit(EXIT_FAILURE);                             \
    } while (0)

#define MOTHERSHIP_FIFO "/tmp/mothership"
#define SUPPLIES_CAPACITY 4
#define MAX_TOTAL 36

typedef struct
{
    int id;        // 100, 99, ..., 1, 0
    int supplies;  // Current supplies
} expedition_t;

void usage(int argc, char* argv[])
{
    fprintf(stderr, "Usage: %s M\n", argv[0]);
    fprintf(stderr, "  M - size of the board (2 <= M <= 6)\n");
    exit(EXIT_FAILURE);
}

void ms_sleep(unsigned int milli)
{
    time_t sec = (int)(milli / 1000);
    milli = milli - (sec * 1000);
    struct timespec ts = {0};
    ts.tv_sec = sec;
    ts.tv_nsec = milli * 1000000L;
    if (nanosleep(&ts, &ts))
        ERR("nanosleep");
}

int set_handler(void (*f)(int), int sig)
{
    struct sigaction act = {0};
    act.sa_handler = f;
    if (sigaction(sig, &act, NULL) == -1)
        return -1;
    return 0;
}

int count_descriptors()
{
    int count = 0;
    DIR* dir;
    struct dirent* entry;
    struct stat stats;
    if ((dir = opendir("/proc/self/fd")) == NULL)
        ERR("opendir");
    char path[PATH_MAX];
    getcwd(path, PATH_MAX);
    chdir("/proc/self/fd");
    do
    {
        errno = 0;
        if ((entry = readdir(dir)) != NULL)
        {
            if (lstat(entry->d_name, &stats))
                ERR("lstat");
            if (!S_ISDIR(stats.st_mode))
                count++;
        }
    } while (entry != NULL);
    if (chdir(path))
        ERR("chdir");
    if (closedir(dir))
        ERR("closedir");
    return count - 1;  // one descriptor for open directory
}

void child_work(int k, int M, int pipes[][2]) {
    int total = M * M;
    int x = k / M;
    int y = k % M;

    int north = ((x - 1 + M) % M) * M + y;
    int south = ((x + 1) % M) * M + y;
    int west = x * M + (y - 1 + M) % M;
    int east = x * M + (y + 1) % M;

    for (int i = 0; i < total; i++)
    {
        if (i == k)
        {
            // close only write end for own pipe, leave read end
            if (close(pipes[i][1]) < 0)
                ERR("close");
        }
        else if (i == north || i == south || i == west || i == east)
        {
            // close only read ends for neighbours, leave write ends
            if (close(pipes[i][0]) < 0)
                ERR("close");
        }
        else
        {
            // close both ends
            if (close(pipes[i][1]) < 0)
                ERR("close");
            if (close(pipes[i][0]) < 0)
                ERR("close");
        }
    }
    printf("Node[%d] (%d,%d)  Opened %d descriptors\n", k, x, y, count_descriptors());


    //handle pipe msgs in a while loop

    srand(getpid());

    int local_suplies = rand() % 3;


    expedition_t exp;
    while (1) {
        //read from own pipe
        if (read(pipes[k][0], &exp, sizeof(expedition_t)) < 0)
            ERR("read");

        if (exp.id == 0) {
            printf("Node[%d] (%d,%d) received stop msg from parent\n", k, x, y);
            break;
        }

        printf("Expedition %d: arrived at node [%d] (%d,%d)\n", exp.id, k, x, y);

        if (local_suplies > 0) {
            int room = SUPPLIES_CAPACITY - exp.supplies;
            int delta = (local_suplies < room) ? local_suplies : room;
            if (delta < 0)
                delta = 0;
            local_suplies -= delta;
            exp.supplies += delta;
            printf("Expedition %d: Good stuff\n", exp.id);
        }

        if (exp.supplies > 0) {
            printf("Expedition %d: Tomorrow comes\n", exp.id);
            exp.supplies--;
            ms_sleep(200);

            // deduped neighbor list (on a 2x2 torus N==S and W==E)
            int neighbors[4] = {north, south, west, east};
            int order[4];
            int n = 0;
            for (int i = 0; i < 4; i++) {
                bool dup = false;
                for (int j = 0; j < n; j++)
                    if (order[j] == neighbors[i])
                        dup = true;
                if (!dup)
                    order[n++] = neighbors[i];
            }

            // try a random neighbor, then the rest, skipping collapsed ones (EPIPE)
            int start = rand() % n;
            bool delivered = false;
            for (int i = 0; i < n && !delivered; i++) {
                int dst = order[(start + i) % n];
                if (write(pipes[dst][1], &exp, sizeof(expedition_t)) == sizeof(expedition_t))
                    delivered = true;
                else if (errno != EPIPE)
                    ERR("write");
            }

            // all neighbors collapsed, or 5% bad luck after forwarding -> collapse
            if (!delivered || rand() % 20 == 0) {
                printf("Node [%d] (%d, %d): Collapsing\n", k, x, y);
                break;
            }
        }
        else {
            printf("Expedition %d: For those who come after\n", exp.id);
            local_suplies+=2;
        }
    }


    //close all remaining ends
    if (close(pipes[k][0]) < 0)
        ERR("close");

    for (int i = 0; i < total; i++)
    {
        if (i == north || i == south || i == west || i == east)
        {
            if (close(pipes[i][1]) < 0)
                ERR("close");
        }
    }
    printf("Node[%d] (%d,%d)  Opened %d descriptors\n", k, x, y, count_descriptors());
    return;
}


void msleep(const int ms)
{
    struct timespec tt;
    tt.tv_sec = ms / 1000;
    tt.tv_nsec = (ms % 1000) * 1000000;
    while (nanosleep(&tt, &tt) == -1)
    {
    }
}

int main(int argc, char* argv[])
{   
    if (argc != 2)
        usage(argc, argv);

    int M = atoi(argv[1]);

    if (2 > M || 6 < M)
        usage(argc, argv);

    int total = M * M;

    // writing to a collapsed node's pipe must yield EPIPE, not kill us
    if (set_handler(SIG_IGN, SIGPIPE))
        ERR("sigaction");

    int pipes[MAX_TOTAL][2];

    for (int i = 0; i < total; i++)
        if (pipe(pipes[i]) == -1)
            ERR("pipe");

    for (int i = 0; i < total; i++) {
        switch (fork())  {
            case 0:
                child_work(i, M, pipes);
                exit(EXIT_SUCCESS);
            case -1:
                ERR("fork");
        }
    }

    // close read ends
    for (int i = 0; i < total; i++)
        if (close(pipes[i][0]) < 0)
            ERR("close");

    //create monthershit FIFO
    unlink(MOTHERSHIP_FIFO);

    if (mkfifo(MOTHERSHIP_FIFO, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP) < 0)
        if (errno != EEXIST)
            ERR("create fifo");
    
    int fifo;
    if ((fifo = open(MOTHERSHIP_FIFO, O_RDONLY)) < 0)
        ERR("open");

    printf("Mothership: Opened %d descriptors\n", count_descriptors());

    //reading from FIFO, parsing, sending through pipe
    FILE* fifo_stream = fdopen(fifo, "r");

    char* buf = NULL;
    size_t buf_size = 0;

    int curr_id = 100;
    while (1) {
        //read

        if (curr_id == 0)
            break;

        ssize_t n_bytes_read = getline(&buf, &buf_size, fifo_stream);
        if (n_bytes_read == -1)
        {   
            printf("[debug] read 0 bytes from FIFO\n");
            break;  // EOF or error
        }

        int x, y;
        if (sscanf(buf, "SPAWN %d %d", &x, &y) != 2) {
            printf("Invalid message from fifo: %s", buf);
            continue;
        }

        //check for x, y.
        if (0 > x || x >= M || 0 > y || y >= M) {
            printf("Received invalid x, y\n");
            continue;
        }

        //get index of child
        int k = x * M + y;

        expedition_t exp;
        exp.id = curr_id--;
        exp.supplies = SUPPLIES_CAPACITY;

        if (write(pipes[k][1], &exp, sizeof(expedition_t)) != sizeof(expedition_t)) {
            if (errno != EPIPE)
                ERR("write");
            printf("Expedition %d: failed\n", exp.id);  // node already collapsed
        }
    }

    free(buf);

    expedition_t exp;
    exp.id = 0;
    exp.supplies = SUPPLIES_CAPACITY;

    //send id = 0 to all child so that they can finish (skip already-collapsed nodes)
    for (int i = 0; i < total; i++)
        if (write(pipes[i][1], &exp, sizeof(expedition_t)) != sizeof(expedition_t) && errno != EPIPE)
            ERR("write");

    while (wait(NULL) > 0)
        ;

    // close write ends
    for (int i = 0; i < total; i++)
        if (close(pipes[i][1]) < 0)
            ERR("close");

    //close fifo fd
    if (close(fifo) < 0)
            ERR("close fifo:");
    printf("Mothership: %d descriptors are opened\n", count_descriptors());
    return 0;
}
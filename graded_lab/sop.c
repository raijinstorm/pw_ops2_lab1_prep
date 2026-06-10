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

    printf("Mothership: Opened %d descriptors\n", count_descriptors());

    while (wait(NULL) > 0)
        ;

    // close write ends
    for (int i = 0; i < total; i++)
        if (close(pipes[i][1]) < 0)
            ERR("close");

    printf("Mothership: %d descriptors are opened\n", count_descriptors());
    return 0;
}
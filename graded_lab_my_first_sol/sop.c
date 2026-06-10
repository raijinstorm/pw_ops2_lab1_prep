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
    fprintf(stderr, "  M - size of the board (3 <= M <= 6)\n");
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

void msleep(const int ms)
{
    struct timespec tt;
    tt.tv_sec = ms / 1000;
    tt.tv_nsec = (ms % 1000) * 1000000;
    while (nanosleep(&tt, &tt) == -1)
    {
    }
}
void node_receive_loop(int fd, int k, int x, int y, int pipes[][2], int M)
{
    expedition_t exp;
    int north = ((x - 1 + M) % M) * M + y;
    int south = ((x + 1) % M) * M + y;
    int west = x * M + (y - 1 + M) % M;
    int east = x * M + (y + 1) % M;

    int neighbours[4] = {north, south, west, east};
    srand(getpid());

    int local_supplies = rand() % 3;

    while (1)
    {
        ssize_t r = read(fd, &exp, sizeof(expedition_t));
        if (r < 0)
            ERR("read");

        if (r == 0)
            break;

        printf("Expedition %d: arrived at a node [%d] (%d,%d)\n", exp.id, k, x, y);

        if (exp.id == 0)
            break;

        if (exp.supplies <= 0)
            continue;

        if (local_supplies > 0)
        {
            int take = SUPPLIES_CAPACITY - exp.supplies;
            if (take > local_supplies)
                take = local_supplies;
            exp.supplies += take;
            local_supplies -= take;
            printf("Expedition %d: Good stuff \n", exp.id);
        }

        if (exp.supplies > 0)
        {
            printf("Expedition %d: Tomorrow comes. \n", exp.id);
            exp.supplies--;
            msleep(200);
            int next = neighbours[rand() % 4];

            if (write(pipes[next][1], &exp, sizeof(expedition_t)))
            {
                // handle cases when no one reads ;)
                if (errno != EPIPE)
                    ERR("write");
            }
        }
        else
        {
            printf("Expedition %d: For those who come after \n", exp.id);
            local_supplies += 2;
        }
    }
}

void node_work(int k, int M, int pipes[][2])
{
    int total = M * M;

    int x = k / M;
    int y = k % M;
    // printf("Node[%d] (%d,%d)  Opened %d descriptors\n", k, x, y, count_descriptors());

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

    node_receive_loop(pipes[k][0], k, x, y, pipes, M);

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
    exit(EXIT_SUCCESS);
}

int main(int argc, char* argv[])
{
    if (argc != 2)
        usage(argc, argv);

    int M = atoi(argv[1]);

    if (M < 2 || M > 6)
        usage(argc, argv);

    int total = M * M;

    printf("Descriptors cnt: %d\n", count_descriptors());
    int pipes[MAX_TOTAL][2];

    for (int i = 0; i < total; i++)
        if (pipe(pipes[i]) < 0)
            ERR("pipe");

    if (mkfifo(MOTHERSHIP_FIFO, 0600) < 0)
    {
        if (errno != EEXIST)
            ERR("mkfifo");
    }

    for (int k = 0; k < total; k++)
    {
        pid_t pid = fork();
        if (pid < 0)
            ERR("fork");
        if (pid == 0)
            node_work(k, M, pipes);
    }

    // close read ends
    for (int i = 0; i < total; i++)
        if (close(pipes[i][0]) < 0)
            ERR("close");

    printf("Mothership: Opened %d descriptors\n", count_descriptors());

    int fifo_fd = open(MOTHERSHIP_FIFO, O_RDONLY);
    if (fifo_fd < 0)
        ERR("open fifo");

    FILE* fifo_file = fdopen(fifo_fd, "r");
    if (!fifo_file)
        ERR("fdopen");

    char line[256];
    int next_id = 100;
    while (fgets(line, sizeof(line), fifo_file) != NULL)
    {
        int x, y;
        if (next_id == 0)
            break;

        if (sscanf(line, "SPAWN %d %d", &x, &y) == 2)
        {
            if (x < 0 || x >= M || y < 0 || y >= M)
                continue;

            expedition_t exp;
            exp.id = next_id--;
            exp.supplies = SUPPLIES_CAPACITY;

            int k = x * M + y;

            if (write(pipes[k][1], &exp, sizeof(expedition_t)) < 0)
                ERR("write");
        }
    }

    expedition_t term;
    term.id = 0;
    term.supplies = 0;

    for (int i = 0; i < total; i++)
    {
        if (write(pipes[i][1], &term, sizeof(expedition_t)) < 0)
            ERR("write");
    }

    if (fclose(fifo_file) < 0)
        ERR("fclose");

    if (unlink(MOTHERSHIP_FIFO) < 0)
        ERR("unlink");

    while (wait(NULL) > 0)
        ;

    // close write ends
    for (int i = 0; i < total; i++)
        if (close(pipes[i][1]) < 0)
            ERR("close");

    printf("Descriptors cnt: %d\n", count_descriptors());
    return 0;
}

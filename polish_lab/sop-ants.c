#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define ERR(source) \
    (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

#define MAX_GRAPH_NODES 32
#define MAX_PATH_LENGTH (2 * MAX_GRAPH_NODES)

#define FIFO_NAME "/tmp/colony_fifo"

int set_handler(void (*f)(int), int sig)
{
    struct sigaction act = {0};
    act.sa_handler = f;
    if (sigaction(sig, &act, NULL) == -1)
        return -1;
    return 0;
}

void msleep(int ms)
{
    struct timespec tt;
    tt.tv_sec = ms / 1000;
    tt.tv_nsec = (ms % 1000) * 1000000;
    while (nanosleep(&tt, &tt) == -1)
    {
    }
}

void usage(int argc, char* argv[])
{
    printf("%s graph start dest\n", argv[0]);
    printf("  graph - path to file containing colony graph\n");
    printf("  start - starting node index\n");
    printf("  dest - destination node index\n");
    exit(EXIT_FAILURE);
}

int read_graph(const char* path, int adj[][MAX_GRAPH_NODES], int* deg)
{
    FILE* f = fopen(path, "r");
    if (f == NULL)
        ERR("fopen");

    int V;
    if (fscanf(f, "%d", &V) != 1 || V < 1 || V > MAX_GRAPH_NODES)
    {
        fprintf(stderr, "Invalid graph file: bad vertex count\n");
        exit(EXIT_FAILURE);
    }

    int u, v;
    while (fscanf(f, "%d %d", &u, &v) == 2)
    {
        if (u < 0 || u >= V || v < 0 || v >= V)
        {
            fprintf(stderr, "Invalid graph file: edge (%d, %d) out of range\n", u, v);
            exit(EXIT_FAILURE);
        }
        adj[u][deg[u]++] = v;
    }

    if (fclose(f))
        ERR("fclose");
    return V;
}

void child_work(int id, int* neighbors, int deg)
{
    printf("%d:", id);
    for (int i = 0; i < deg; i++)
        printf(" %d", neighbors[i]);
    printf("\n");
}

int main(int argc, char* argv[])
{
    if (argc != 4)
        usage(argc, argv);

    int adj[MAX_GRAPH_NODES][MAX_GRAPH_NODES] = {{0}};
    int deg[MAX_GRAPH_NODES] = {0};

    int V = read_graph(argv[1], adj, deg);

    int start = atoi(argv[2]);
    int dest = atoi(argv[3]);
    if (start < 0 || start >= V || dest < 0 || dest >= V)
        usage(argc, argv);

    for (int i = 0; i < V; i++)
    {
        switch (fork())
        {
            case -1:
                ERR("fork");
            case 0:
                child_work(i, adj[i], deg[i]);
                exit(EXIT_SUCCESS);
        }
    }

    while (wait(NULL) > 0)
        ;

    return EXIT_SUCCESS;
}

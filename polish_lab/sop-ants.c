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

typedef struct
{
    int id;
    int path[MAX_PATH_LENGTH];
    int path_length;
} ant_t;

volatile sig_atomic_t running = 1;

void sigint_handler(int sig)
{
    (void)sig;
    running = 0;
}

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

void child_work(int id, int V, int dest, int pipes[][2], int* neighbors, int deg)
{
    printf("%d:", id);
    for (int i = 0; i < deg; i++)
        printf(" %d", neighbors[i]);
    printf("\n");

    srand(getpid());

    int is_neigh[MAX_GRAPH_NODES] = {0};
    for (int i = 0; i < deg; i++)
        is_neigh[neighbors[i]] = 1;

    // keep only: read end of own pipe + write ends of neighbor pipes
    for (int i = 0; i < V; i++)
    {
        if (i == id)
        {
            if (close(pipes[i][1]) < 0)
                ERR("close");
        }
        else
        {
            if (close(pipes[i][0]) < 0)
                ERR("close");
            if (!is_neigh[i] && close(pipes[i][1]) < 0)
                ERR("close");
        }
    }

    // listen until SIGINT interrupts the blocking read
    ant_t ant;
    while (running)
    {
        ssize_t n = read(pipes[id][0], &ant, sizeof(ant));
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            ERR("read");
        }
        if (n == 0)  // all writers closed
            break;

        // append self to the ant's path
        if (ant.path_length < MAX_PATH_LENGTH)
            ant.path[ant.path_length++] = id;

        if (id == dest)
        {
            printf("Ant %d: found food\n", ant.id);
            // report the discovered path back to the mothership via the FIFO
            int fw = open(FIFO_NAME, O_WRONLY);
            if (fw < 0)
                ERR("open fifo");
            if (write(fw, &ant, sizeof(ant)) < 0)
                ERR("write fifo");
            if (close(fw) < 0)
                ERR("close fifo");
        }
        else if (deg == 0 || ant.path_length >= MAX_PATH_LENGTH)
        {
            printf("Ant %d: got lost\n", ant.id);
        }
        else
        {
            int next = neighbors[rand() % deg];
            if (write(pipes[next][1], &ant, sizeof(ant)) < 0)
            {
                if (errno == EPIPE)  // neighbor collapsed -> ant is lost
                    printf("Ant %d: got lost\n", ant.id);
                else
                    ERR("write");
            }
        }

        msleep(100);  // ready for the next ant

        // 2% chance to collapse after an ant passes through
        if (rand() % 50 == 0)
        {
            printf("Node %d: collapsed\n", id);
            break;
        }
    }

    // release resources: own read end + neighbor write ends
    if (close(pipes[id][0]) < 0)
        ERR("close");
    for (int i = 0; i < V; i++)
        if (is_neigh[i] && i != id && close(pipes[i][1]) < 0)
            ERR("close");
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

    if (set_handler(sigint_handler, SIGINT))
        ERR("sigaction");
    // writing to a collapsed node's pipe must yield EPIPE, not kill us
    if (set_handler(SIG_IGN, SIGPIPE))
        ERR("sigaction");

    unlink(FIFO_NAME);
    if (mkfifo(FIFO_NAME, 0600) < 0)
        ERR("mkfifo");

    int pipes[MAX_GRAPH_NODES][2];
    for (int i = 0; i < V; i++)
        if (pipe(pipes[i]) < 0)
            ERR("pipe");

    pid_t pids[MAX_GRAPH_NODES];
    for (int i = 0; i < V; i++)
    {
        pid_t pid = fork();
        if (pid < 0)
            ERR("fork");
        if (pid == 0)
        {
            child_work(i, V, dest, pipes, adj[i], deg[i]);
            exit(EXIT_SUCCESS);
        }
        pids[i] = pid;
    }

    // main keeps only the write end to the start node
    for (int i = 0; i < V; i++)
    {
        if (close(pipes[i][0]) < 0)
            ERR("close");
        if (i != start && close(pipes[i][1]) < 0)
            ERR("close");
    }

    // O_RDWR so the FIFO always has a writer -> reads return EAGAIN (not EOF) when empty
    int fifo_rd = open(FIFO_NAME, O_RDWR | O_NONBLOCK);
    if (fifo_rd < 0)
        ERR("open fifo");

    // every 1000 ms send a new ant; in between, non-blockingly drain reported paths
    int next_id = 1;
    while (running)
    {
        ant_t ant = {0};
        ant.id = next_id++;
        ant.path_length = 0;
        if (write(pipes[start][1], &ant, sizeof(ant)) < 0)
        {
            if (errno == EINTR)
                continue;
            if (errno == EPIPE)  // start node collapsed -> end the whole simulation
            {
                for (int i = 0; i < V; i++)
                    kill(pids[i], SIGINT);
                break;
            }
            ERR("write");
        }

        ant_t found;
        ssize_t n;
        while ((n = read(fifo_rd, &found, sizeof(found))) == sizeof(found))
        {
            printf("Ant %d path:", found.id);
            for (int i = 0; i < found.path_length; i++)
                printf(" %d", found.path[i]);
            printf("\n");
        }
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
            ERR("read fifo");

        msleep(1000);
    }

    if (close(pipes[start][1]) < 0)
        ERR("close");

    // keep the FIFO reader open while reaping so a late food report can't block a child
    while (1)
    {
        if (wait(NULL) < 0)
        {
            if (errno == EINTR)
                continue;
            if (errno == ECHILD)
                break;
            ERR("wait");
        }
    }

    if (close(fifo_rd) < 0)
        ERR("close fifo");
    unlink(FIFO_NAME);

    return EXIT_SUCCESS;
}
